/*
 * Smart Calf Recovery Wrap (ESE5180 IoT Venture, Team T08-Baremetal)
 *
 * BLE peripheral exposing a custom "Calf Wrap" GATT service:
 *   - Session Data  (notify) : live pressure / pulse / state, 1 Hz
 *   - Config        (read, write w/ encryption) : target pressure, hold time, cycles
 *   - Command       (write w/ encryption)       : 0x01 = start session, 0x00 = stop
 *
 * The session now drives the REAL pump and valve (pneumatics.c).
 * Pressure and pulse are still SIMULATED until the MPRLS / MAX32664 are
 * integrated: swap sim_* for real readings; the BLE packet stays the same.
 *
 * Bench shell (USB serial): "cw start", "cw stop", "cw status".
 *
 * Requirement hooks:
 *   SERS-01  config writes are length- and range-checked; bad values rejected
 *   SERS-02  config/command writes require an encrypted (paired) link
 *   SERS-03  session + safety limits run locally; a BLE disconnect never stops them
 *   SRS-02   hard pressure/time limits enforced in firmware (below the ~1 psi relief valve)
 *
 * Fleet management (3.6): session/safety/pulse data is reported to Memfault
 * through fleet.c (fleet_* calls below). See fleet.c for details.
 */

#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <app_version.h>
#include "mprls.h"
#include "ppg_task.h"
#include <zephyr/drivers/hwinfo.h>

#include "fleet.h"
#include "pneumatics.h"

#if defined(CONFIG_MCUBOOT_IMG_MANAGER)
#include <zephyr/dfu/mcuboot.h>
#endif

LOG_MODULE_REGISTER(calf_wrap, LOG_LEVEL_INF);

/* Advertised name includes the firmware version, e.g. "CalfWrap-v1.0.0" */
static char adv_name[CONFIG_BT_DEVICE_NAME_MAX + 1];

/* ------------------------------------------------------------------ */
/* Safety limits (SRS-02). 1 psi ~= 51.7 mmHg, so the firmware ceiling */
/* sits below the mechanical relief valve's ~1 psi crack pressure.     */
/* ------------------------------------------------------------------ */
#define TARGET_MMHG_MIN   10
#define TARGET_MMHG_MAX   45
#define HOLD_S_MIN        5
#define HOLD_S_MAX        60
#define CYCLES_MIN        1
#define CYCLES_MAX        20
#define SESSION_MAX_S     (20 * 60) /* absolute session timeout */

#define TICK_MS           1000
#define INFLATE_RATE      6 /* mmHg per tick (simulated until the MPRLS is in) */
#define DEFLATE_RATE      15

/* ------------------------------------------------------------------ */
/* UUIDs: 7f1a000X-8c3e-4b5a-9e21-0c5a1f0b2e01                         */
/* ------------------------------------------------------------------ */
#define CW_UUID(x) BT_UUID_128_ENCODE(0x7f1a0000 + (x), 0x8c3e, 0x4b5a, 0x9e21, 0x0c5a1f0b2e01)

#define CW_SVC_UUID_VAL     CW_UUID(1)
#define CW_DATA_UUID_VAL    CW_UUID(2)
#define CW_CONFIG_UUID_VAL  CW_UUID(3)
#define CW_CMD_UUID_VAL     CW_UUID(4)

static struct bt_uuid_128 cw_svc_uuid    = BT_UUID_INIT_128(CW_SVC_UUID_VAL);
static struct bt_uuid_128 cw_data_uuid   = BT_UUID_INIT_128(CW_DATA_UUID_VAL);
static struct bt_uuid_128 cw_config_uuid = BT_UUID_INIT_128(CW_CONFIG_UUID_VAL);
static struct bt_uuid_128 cw_cmd_uuid    = BT_UUID_INIT_128(CW_CMD_UUID_VAL);

/* ------------------------------------------------------------------ */
/* Wire formats (little-endian, packed)                                */
/* ------------------------------------------------------------------ */
enum cw_state {
	CW_IDLE = 0,
	CW_INFLATE = 1,
	CW_HOLD = 2,
	CW_DEFLATE = 3,
	CW_FAULT = 4,
};

struct cw_config {
	uint8_t target_mmhg;
	uint8_t hold_s;
	uint8_t cycles;
} __packed;

/* flags: bit0 session timeout hit, bit1 pressure limit clamp,
 *        bit2 pump running, bit3 valve closed, bit4 pump/driver fault */
#define CW_FLAG_TIMEOUT     BIT(0)
#define CW_FLAG_LIMIT       BIT(1)
#define CW_FLAG_PUMP_ON     BIT(2)
#define CW_FLAG_VALVE_SHUT  BIT(3)
#define CW_FLAG_PNEU_FAULT  BIT(4)

struct cw_data_pkt {
	uint32_t uptime_ms;
	uint16_t pressure_cmmhg; /* centi-mmHg, e.g. 3550 = 35.50 mmHg */
	uint8_t  pulse_bpm;
	uint8_t  state;          /* enum cw_state */
	uint8_t  cycle;          /* current cycle, 1-based (0 when idle) */
	uint8_t  flags;          /* CW_FLAG_* */
} __packed;

/* ------------------------------------------------------------------ */
/* Device state                                                        */
/* ------------------------------------------------------------------ */
K_MUTEX_DEFINE(state_lock);

static struct cw_config cfg = {
	.target_mmhg = 30,
	.hold_s = 10,
	.cycles = 3,
};

static struct {
	enum cw_state state;
	uint8_t cycle;
	uint16_t pressure_mmhg;
	uint16_t hold_elapsed_s;
	uint32_t session_elapsed_s;
	uint8_t flags;
	bool aborted;            /* stopped early (user stop, timeout, limit) */
} sess;

static bool notify_enabled;
static struct bt_conn *current_conn;

#if DT_NODE_EXISTS(DT_ALIAS(led0))
static const struct gpio_dt_spec status_led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
#define HAVE_LED 1
#else
#define HAVE_LED 0
#endif

/* ------------------------------------------------------------------ */
/* Simulated sensors (replace with MPRLS + MAX30101 readings)          */
/* ------------------------------------------------------------------ */
static uint8_t pulse_bpm(void)
{
	/* Newest valid PPG heart rate, 0 = no reading yet */
	return ppg_latest_bpm(PPG_FRESH_MS);
}

/* ------------------------------------------------------------------ */
/* Session state machine - runs locally regardless of BLE (SERS-03)    */
/* Call with state_lock held.                                          */
/* ------------------------------------------------------------------ */
static bool session_active(void)
{
	return sess.state != CW_IDLE && sess.state != CW_FAULT;
}

/* Every state change goes through here, so the pump/valve always match
 * the state: INFLATE = valve closed + pump on, HOLD = valve closed,
 * DEFLATE = valve open, IDLE/FAULT = everything off (venting). */
static void set_state(enum cw_state s)
{
	if (s == sess.state) {
		return;
	}
	sess.state = s;

	switch (s) {
	case CW_INFLATE:
		pneu_inflate();
		break;
	case CW_HOLD:
		pneu_hold();
		break;
	case CW_DEFLATE:
		pneu_vent();
		break;
	case CW_IDLE:
	case CW_FAULT:
	default:
		pneu_off();
		break;
	}
}

static void session_start(void)
{
	sess.cycle = 1;
	sess.pressure_mmhg = 0;
	sess.hold_elapsed_s = 0;
	sess.session_elapsed_s = 0;
	sess.flags = 0;
	sess.aborted = false;
	LOG_INF("Session start: target=%u mmHg hold=%u s cycles=%u",
		cfg.target_mmhg, cfg.hold_s, cfg.cycles);
	fleet_session_started(cfg.target_mmhg);
	ppg_request_window();
	set_state(CW_INFLATE);
}

static void session_stop(void)
{
	/* "Stop" always means vent: go to DEFLATE, never just freeze pressure */
	if (session_active()) {
		sess.cycle = cfg.cycles; /* finish after this deflate */
		sess.aborted = true;
		set_state(CW_DEFLATE);
		LOG_INF("Session stop requested -> venting");
	}
}

/* Pump timeout or motor driver fault: pneumatics.c already turned
 * everything off (valve open), so end the session as failed. */
static void session_fault(enum pneu_fault f)
{
	LOG_ERR("Session aborted: %s",
		f == PNEU_FAULT_DRIVER ? "motor driver fault" : "pump ran too long");
	fleet_safety_event(f == PNEU_FAULT_DRIVER ? FLEET_EVT_DRIVER_FAULT
						  : FLEET_EVT_INFLATE_TIMEOUT);
	sess.flags |= CW_FLAG_PNEU_FAULT;
	sess.pressure_mmhg = 0; /* valve open: cuff vents */
	sess.cycle = 0;
	set_state(CW_FAULT);
	fleet_session_ended(false);
}

static void session_tick(void)
{
	enum pneu_fault f = pneu_take_fault();

	if (f != PNEU_FAULT_NONE && session_active()) {
		session_fault(f);
		return;
	}
	if (!session_active()) {
		return;
	}

	sess.session_elapsed_s += TICK_MS / 1000;
	if (sess.session_elapsed_s >= SESSION_MAX_S && sess.state != CW_DEFLATE) {
		sess.flags |= CW_FLAG_TIMEOUT;
		LOG_WRN("Session timeout -> venting");
		fleet_safety_event(FLEET_EVT_SESSION_TIMEOUT);
		session_stop();
	}

	switch (sess.state) {
	case CW_INFLATE:
		sess.pressure_mmhg += INFLATE_RATE;
		if (sess.pressure_mmhg >= cfg.target_mmhg) {
			sess.pressure_mmhg = cfg.target_mmhg;
			sess.hold_elapsed_s = 0;
			set_state(CW_HOLD);
		}
		break;
	case CW_HOLD:
		if (++sess.hold_elapsed_s >= cfg.hold_s) {
			set_state(CW_DEFLATE);
		}
		break;
	case CW_DEFLATE:
		sess.pressure_mmhg = (sess.pressure_mmhg > DEFLATE_RATE) ?
				     sess.pressure_mmhg - DEFLATE_RATE : 0;
		if (sess.pressure_mmhg == 0) {
			fleet_cycle_done();
			if (sess.cycle >= cfg.cycles) {
				sess.cycle = 0;
				set_state(CW_IDLE);
				LOG_INF("Session complete");
				fleet_session_ended(!sess.aborted);
			} else {
				sess.cycle++;
				set_state(CW_INFLATE);
			}
		}
		break;
	default:
		break;
	}

	/* Belt-and-braces hard ceiling (SRS-02) */
	if (sess.pressure_mmhg > TARGET_MMHG_MAX) {
		sess.pressure_mmhg = TARGET_MMHG_MAX;
		sess.flags |= CW_FLAG_LIMIT;
		fleet_safety_event(FLEET_EVT_PRESSURE_LIMIT);
		session_stop();
	}
}

/* ------------------------------------------------------------------ */
/* GATT callbacks                                                      */
/* ------------------------------------------------------------------ */
static void data_ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
	notify_enabled = (value == BT_GATT_CCC_NOTIFY);
	LOG_INF("Session data notifications %s", notify_enabled ? "ON" : "OFF");
}

static ssize_t config_read(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			   void *buf, uint16_t len, uint16_t offset)
{
	struct cw_config copy;

	k_mutex_lock(&state_lock, K_FOREVER);
	copy = cfg;
	k_mutex_unlock(&state_lock);

	return bt_gatt_attr_read(conn, attr, buf, len, offset, &copy, sizeof(copy));
}

/* SERS-01: reject wrong length or out-of-range values */
static ssize_t config_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			    const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	struct cw_config req;

	if (offset != 0) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
	}
	if (len != sizeof(req)) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}
	memcpy(&req, buf, sizeof(req));

	if (req.target_mmhg < TARGET_MMHG_MIN || req.target_mmhg > TARGET_MMHG_MAX ||
	    req.hold_s < HOLD_S_MIN || req.hold_s > HOLD_S_MAX ||
	    req.cycles < CYCLES_MIN || req.cycles > CYCLES_MAX) {
		LOG_WRN("Rejected config: %u mmHg / %u s / %u cycles",
			req.target_mmhg, req.hold_s, req.cycles);
		fleet_safety_event(FLEET_EVT_CONFIG_REJECTED);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}

	k_mutex_lock(&state_lock, K_FOREVER);
	if (session_active()) {
		k_mutex_unlock(&state_lock);
		LOG_WRN("Rejected config: session running");
		fleet_safety_event(FLEET_EVT_CONFIG_REJECTED);
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}
	cfg = req;
	k_mutex_unlock(&state_lock);

	LOG_INF("Config set: %u mmHg / %u s / %u cycles",
		req.target_mmhg, req.hold_s, req.cycles);
	return len;
}

/* Start/stop from BLE or the shell. Returns 0, -EBUSY, -ENODEV or -EINVAL. */
static int session_command(uint8_t cmd)
{
	int ret = 0;

	k_mutex_lock(&state_lock, K_FOREVER);
	switch (cmd) {
	case 0x01:
		if (!pneu_ready()) {
			LOG_ERR("Start refused: pump/valve not initialised");
			ret = -ENODEV;
		} else if (session_active()) {
			ret = -EBUSY;
		} else {
			session_start();
		}
		break;
	case 0x00:
		session_stop();
		break;
	default:
		ret = -EINVAL;
		break;
	}
	k_mutex_unlock(&state_lock);
	return ret;
}

static ssize_t cmd_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
			 const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	if (offset != 0 || len != 1) {
		return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
	}

	int ret = session_command(*(const uint8_t *)buf);

	if (ret == -EINVAL || ret == -ENODEV) {
		return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
	}
	return len; /* -EBUSY (start while running) is ignored, as before */
}

/* attrs[0] svc, [1] data decl, [2] data value, [3] CCC, ... */
BT_GATT_SERVICE_DEFINE(cw_svc,
	BT_GATT_PRIMARY_SERVICE(&cw_svc_uuid),

	BT_GATT_CHARACTERISTIC(&cw_data_uuid.uuid, BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_NONE, NULL, NULL, NULL),
	BT_GATT_CCC(data_ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	/* SERS-02: writes require an encrypted link (triggers pairing) */
	BT_GATT_CHARACTERISTIC(&cw_config_uuid.uuid,
			       BT_GATT_CHRC_READ | BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_READ | BT_GATT_PERM_WRITE_ENCRYPT,
			       config_read, config_write, NULL),

	BT_GATT_CHARACTERISTIC(&cw_cmd_uuid.uuid, BT_GATT_CHRC_WRITE,
			       BT_GATT_PERM_WRITE_ENCRYPT,
			       NULL, cmd_write, NULL),
);

#define DATA_ATTR (&cw_svc.attrs[2])

/* ------------------------------------------------------------------ */
/* Periodic tick: advance session + notify phone                       */
/* ------------------------------------------------------------------ */
static void tick_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(tick_work, tick_handler);

static void tick_handler(struct k_work *work)
{
	struct cw_data_pkt pkt;
	uint16_t pressure;
	bool pump_running;

	k_mutex_lock(&state_lock, K_FOREVER);
	session_tick();
	pressure           = sess.pressure_mmhg;
	pump_running       = pneu_pump_running();
	pkt.uptime_ms      = sys_cpu_to_le32(k_uptime_get_32());
	pkt.pressure_cmmhg = sys_cpu_to_le16(pressure * 100);
	pkt.pulse_bpm      = pulse_bpm();
	pkt.state          = sess.state;
	pkt.cycle          = sess.cycle;
	pkt.flags          = sess.flags |
			     (pump_running ? CW_FLAG_PUMP_ON : 0) |
			     (pneu_valve_closed() ? CW_FLAG_VALVE_SHUT : 0);
	k_mutex_unlock(&state_lock);

	/* Fleet management: peak pressure, pulse metric, battery drain */
	fleet_tick(pressure, pkt.pulse_bpm, pump_running);

	if (current_conn && notify_enabled) {
		int err = bt_gatt_notify(current_conn, DATA_ATTR, &pkt, sizeof(pkt));

		if (err && err != -ENOTCONN) {
			LOG_WRN("notify failed (%d)", err);
		}
	}

	k_work_schedule(&tick_work, K_MSEC(TICK_MS));
}

/* ------------------------------------------------------------------ */
/* Bench shell: run a session without the phone                        */
/* ------------------------------------------------------------------ */
static const char *const state_names[] = {
	[CW_IDLE] = "IDLE", [CW_INFLATE] = "INFLATE", [CW_HOLD] = "HOLD",
	[CW_DEFLATE] = "DEFLATE", [CW_FAULT] = "FAULT",
};

static int cmd_cw_start(const struct shell *sh, size_t argc, char **argv)
{
	int ret = session_command(0x01);

	if (ret == -EBUSY) {
		shell_warn(sh, "session already running");
	} else if (ret) {
		shell_error(sh, "start refused (%d)", ret);
	} else {
		shell_print(sh, "session started: %u mmHg, hold %u s, %u cycles",
			    cfg.target_mmhg, cfg.hold_s, cfg.cycles);
	}
	return ret;
}

static int cmd_cw_stop(const struct shell *sh, size_t argc, char **argv)
{
	session_command(0x00);
	shell_print(sh, "stop requested (venting)");
	return 0;
}

static int cmd_cw_status(const struct shell *sh, size_t argc, char **argv)
{
	k_mutex_lock(&state_lock, K_FOREVER);
	shell_print(sh, "state %s | cycle %u/%u | %u mmHg (sim) | pump %s | valve %s | t=%u s",
		    state_names[sess.state], sess.cycle, cfg.cycles, sess.pressure_mmhg,
		    pneu_pump_running() ? "ON" : "off",
		    pneu_valve_closed() ? "closed" : "open",
		    sess.session_elapsed_s);
	k_mutex_unlock(&state_lock);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(cw_cmds,
	SHELL_CMD(start, NULL, "Start a session with the current config", cmd_cw_start),
	SHELL_CMD(stop, NULL, "Stop and vent", cmd_cw_stop),
	SHELL_CMD(status, NULL, "Session state", cmd_cw_status),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(cw, &cw_cmds, "Calf Wrap session", NULL);

/* ------------------------------------------------------------------ */
/* Advertising + connection management                                 */
/* ------------------------------------------------------------------ */
/* Not const: the name length is filled in at boot (see main) */
static struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	{ .type = BT_DATA_NAME_COMPLETE, .data_len = 0, .data = (const uint8_t *)adv_name },
};

static const struct bt_data sd[] = {
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, CW_SVC_UUID_VAL),
};

static void adv_work_handler(struct k_work *work)
{
	int err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ad, ARRAY_SIZE(ad),
				  sd, ARRAY_SIZE(sd));

	if (err && err != -EALREADY) {
		LOG_ERR("Advertising failed to start (%d)", err);
		return;
	}
	LOG_INF("Advertising as \"%s\"", adv_name);
}
static K_WORK_DEFINE(adv_work, adv_work_handler);

static void set_led(bool on)
{
#if HAVE_LED
	gpio_pin_set_dt(&status_led, on);
#endif
}

static void connected(struct bt_conn *conn, uint8_t err)
{
	if (err) {
		LOG_WRN("Connection failed (0x%02x)", err);
		return;
	}
	current_conn = bt_conn_ref(conn);
	set_led(true);
	LOG_INF("Connected");
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	LOG_INF("Disconnected (reason 0x%02x) - session keeps running locally", reason);
	if (current_conn) {
		bt_conn_unref(current_conn);
		current_conn = NULL;
	}
	notify_enabled = false;
	set_led(false);
}

static void recycled(void)
{
	/* Connection object freed -> safe to advertise again */
	k_work_submit(&adv_work);
}

static void security_changed(struct bt_conn *conn, bt_security_t level,
			     enum bt_security_err err)
{
	if (err) {
		LOG_WRN("Security failed: level %d err %d", level, err);
	} else {
		LOG_INF("Security level %d (link encrypted)", level);
	}
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = recycled,
	.security_changed = security_changed,
};


/* Short per-board ID for the BLE name: last 2 bytes of the chip's hardware
 * ID as 4 hex digits (e.g. "A3F2"). Same ID Memfault uses for the device,
 * so the phone list and the Memfault fleet can be matched up. */
static void make_short_id(char *out, size_t len)
{
	uint8_t id[16];
	ssize_t n = hwinfo_get_device_id(id, sizeof(id));

	if (n >= 2) {
		snprintf(out, len, "%02X%02X", id[n - 2], id[n - 1]);

		char full[2 * sizeof(id) + 1];

		for (ssize_t i = 0; i < n; i++) {
			snprintf(&full[2 * i], 3, "%02X", id[i]);
		}
		LOG_INF("Device ID %s (short %s)", full, out);
	} else {
		snprintf(out, len, "0000");
	}
}
/* ------------------------------------------------------------------ */

int main(void)
{
	int err;

	LOG_INF("Calf Wrap firmware v%s starting", APP_VERSION_STRING);

#if HAVE_LED
	if (gpio_is_ready_dt(&status_led)) {
		gpio_pin_configure_dt(&status_led, GPIO_OUTPUT_INACTIVE);
	}
#endif

	/* Pump + valve: safe state first (pump off, valve venting) */
	err = pneu_init();
	if (err) {
		LOG_ERR("pneu_init failed (%d) - sessions will be refused", err);
	}

		/* Pressure sensor: zero at boot while the valve is venting */
	if (mprls_init() == 0) {
		(void)mprls_zero();
	}

	/* Fleet management: register the Memfault BLE service callbacks
	 * (must happen before Bluetooth is enabled) */
	err = fleet_init();
	if (err) {
		LOG_ERR("fleet_init failed (%d)", err);
	}

	err = bt_enable(NULL);
	if (err) {
		LOG_ERR("bt_enable failed (%d)", err);
		return 0;
	}

	/* Load stored bonds so paired phones reconnect without re-pairing */
	settings_load();

	char short_id[5];

	make_short_id(short_id, sizeof(short_id));
	snprintf(adv_name, sizeof(adv_name), "CalfWrap-%s-v%s", short_id, APP_VERSION_STRING);
	ad[1].data_len = strlen(adv_name);
	bt_set_name(adv_name);

	k_work_submit(&adv_work);
	k_work_schedule(&tick_work, K_MSEC(TICK_MS));

#if defined(CONFIG_MCUBOOT_IMG_MANAGER)
	/*
	 * FOTA failure handling: after an update, MCUboot boots the new image in
	 * "test" mode. We only mark it permanent once the app has come up far
	 * enough to bring Bluetooth up (which is what a future update needs).
	 * If a signed-but-broken image crashes before this point, the next reset
	 * makes MCUboot revert to the previous working image.
	 */
	if (!boot_is_img_confirmed()) {
		err = boot_write_img_confirmed();
		if (err) {
			LOG_ERR("Failed to confirm new image (%d)", err);
		} else {
			LOG_INF("New image v%s confirmed", APP_VERSION_STRING);
		}
	}
#endif

	return 0;
}
