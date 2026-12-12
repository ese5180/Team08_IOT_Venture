/*
 * Smart Calf Recovery Wrap (ESE5180 IoT Venture, Team T08-Baremetal)
 *
 * BLE peripheral exposing a custom "Calf Wrap" GATT service:
 *   - Session Data  (notify) : live pressure / pulse / state, 1 Hz
 *   - Config        (read, write w/ encryption) : target pressure, hold time, cycles
 *   - Command       (write w/ encryption)       : 0x01 = start session, 0x00 = stop
 *
 * Closed-loop session on REAL hardware: pump + valve (pneumatics.c), cuff
 * pressure from the MPRLS (mprls.c), heart rate from the MAX32664 (ppg_task.c).
 *
 * One cycle, like an intermittent pneumatic compression device:
 *   INFLATE  pump until the cuff reaches the target (checked every 50 ms)
 *   HOLD     pump off, valve shut; top up if it sags TOPUP_MMHG below target
 *   DEFLATE  valve open; at least DEFLATE_MIN_S of rest, done once the cuff
 *            is below VENT_DONE_MMHG (or after DEFLATE_MAX_S)
 * Safety: OVERPRESSURE_MMHG vents at once, a lost sensor vents, the pump
 * run limit (pneumatics.c) vents, and the valve vents whenever unpowered.
 *
 * Heart rate is best-effort: a PPG window starts at every HOLD (pump off,
 * so no vibration), valid readings are collected into per-session stats
 * (logged at the end, shown in "cw status", sent over BLE). Nothing in the
 * session waits for or depends on the PPG.
 *
 * Pulse safety stop: a CONFIDENT heart rate outside PULSE_SAFE_MIN/MAX_BPM
 * for PULSE_ALARM_CONFIRM_S seconds in a row vents the cuff and ends the
 * session. Heart rate can only stop a session, never add pressure; a
 * missing or low-confidence reading changes nothing.
 * Bench test: "cw simpulse <bpm>" feeds a fake confident reading for 15 s.
 *
 * Bench shell (USB serial): "cw start", "cw stop", "cw status".
 *
 * Requirement hooks:
 *   SERS-01  config writes are length- and range-checked; bad values rejected
 *   SERS-02  config/command writes require an encrypted (paired) link
 *   SERS-03  session + safety limits run locally; a BLE disconnect never stops them
 *   SRS-02   hard pressure/time limits enforced in firmware from the real cuff pressure
 *
 * Fleet management (3.6): session/safety/pulse data is reported to Memfault
 * through fleet.c (fleet_* calls below). See fleet.c for details.
 */

#include <stdio.h>
#include <stdlib.h>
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
/* Safety limits (SRS-02), all from the real MPRLS cuff pressure.     */
/* ------------------------------------------------------------------ */
#define TARGET_MMHG_MIN   10
#define TARGET_MMHG_MAX   45
#define HOLD_S_MIN        5
#define HOLD_S_MAX        60
#define CYCLES_MIN        1
#define CYCLES_MAX        20
#define SESSION_MAX_S     (20 * 60) /* absolute session timeout */

#define TICK_MS           1000

/* Closed-loop pressure control (all mmHg above room pressure) */
#define GUARD_MS          50  /* fast pressure check while a session runs */
#define TARGET_CONFIRM    2   /* consecutive fast readings >= target to stop the pump */
#define TOPUP_MMHG        3   /* HOLD: top up when pressure < target - this */
#define OVERPRESSURE_MMHG 60  /* any time: vent immediately + safety event */
#define VENT_DONE_MMHG    3   /* DEFLATE: cuff counts as empty below this */
#define DEFLATE_MIN_S     5   /* rest between squeezes (refill + pump cools) */
#define DEFLATE_MAX_S     15  /* stop waiting for the cuff to empty after this */
#define SENSOR_FAIL_MAX   10  /* consecutive failed reads (0.5 s) -> vent */
#define REZERO_MAX_MMHG   2   /* only re-zero at start if the cuff reads ~empty */

/* Heart rate (best-effort, never blocks a session) */
#define PULSE_LIVE_MS     1500  /* reading counts as "live" if newer than this */
#define PULSE_MIN_BPM     30    /* ignore implausible readings for the stats */
#define PULSE_MAX_BPM     220

/* Pulse safety stop (only ever vents, never adds pressure) */
#define PULSE_SAFE_MIN_BPM    40  /* below this: abnormally slow -> stop */
#define PULSE_SAFE_MAX_BPM    150 /* above this: abnormally fast -> stop */
#define PULSE_ALARM_MIN_CONF  80  /* only readings the algorithm is sure of */
#define PULSE_ALARM_CONFIRM_S 3   /* consecutive seconds out of range */
#define SIM_PULSE_S           15  /* "cw simpulse" lasts this long */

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
 *        bit2 pump running, bit3 valve closed, bit4 pump/driver fault,
 *        bit5 pulse reading is live (not an older carried-over value),
 *        bit6 session stopped by the pulse safety check */
#define CW_FLAG_TIMEOUT     BIT(0)
#define CW_FLAG_LIMIT       BIT(1)
#define CW_FLAG_PUMP_ON     BIT(2)
#define CW_FLAG_VALVE_SHUT  BIT(3)
#define CW_FLAG_PNEU_FAULT  BIT(4)
#define CW_FLAG_PULSE_FRESH BIT(5) /* pulse_bpm is from the last PULSE_LIVE_MS */
#define CW_FLAG_PULSE_ALARM BIT(6) /* session stopped: abnormal heart rate */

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
	uint16_t pressure_mmhg;  /* real cuff pressure, whole mmHg (>= 0) */
	int32_t  pressure_cmmhg; /* same, in 1/100 mmHg (may read slightly < 0) */
	uint16_t hold_elapsed_s;
	uint16_t deflate_elapsed_s;
	uint8_t  topups;         /* pump top-ups in the current hold */
	uint8_t  above_target;   /* consecutive fast readings >= target */
	uint8_t  sensor_fails;   /* consecutive failed pressure reads */
	uint32_t session_elapsed_s;
	uint8_t flags;
	bool aborted;            /* stopped early (user stop, timeout, limit) */
} sess;

/* Heart-rate stats for the current/last session (one sample per second
 * while the PPG has a live, valid reading). Call with state_lock held. */
static struct {
	uint16_t n;          /* number of 1 s samples */
	uint32_t sum_x10;    /* sum of BPM*10 */
	uint16_t min_x10;
	uint16_t max_x10;
	uint8_t  last_bpm;   /* newest live reading (0 = none) */
	uint8_t  out_of_range_s; /* consecutive confident seconds outside safe range */
	uint8_t  sim_bpm;    /* "cw simpulse" value, 0 = off */
	int64_t  sim_until;  /* uptime when the simulated reading expires */
} pulse;

static bool notify_enabled;
static struct bt_conn *current_conn;

#if DT_NODE_EXISTS(DT_ALIAS(led0))
static const struct gpio_dt_spec status_led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
#define HAVE_LED 1
#else
#define HAVE_LED 0
#endif

/* ------------------------------------------------------------------ */
/* Sensors                                                              */
/* ------------------------------------------------------------------ */
static uint8_t pulse_bpm(void)
{
	/* Newest valid PPG heart rate, 0 = no reading yet */
	return ppg_latest_bpm(PPG_FRESH_MS);
}

static void pulse_stats_reset(void)
{
	uint8_t sim = pulse.sim_bpm;
	int64_t until = pulse.sim_until;

	memset(&pulse, 0, sizeof(pulse));
	pulse.sim_bpm = sim; /* a running "cw simpulse" test survives a start */
	pulse.sim_until = until;
}

/* Pulse safety stop: once a second while a session runs (state_lock held).
 * Acts only on a fresh, confident reading; anything else resets nothing and
 * changes nothing, so a flaky sensor can never stop or block a session. */
static void session_stop(void);

static void pulse_safety_check_locked(void)
{
	struct ppg_data d;
	uint16_t bpm;

	if (sess.state == CW_DEFLATE) {
		return; /* already venting */
	}

	if (pulse.sim_bpm && k_uptime_get() < pulse.sim_until) {
		bpm = pulse.sim_bpm; /* bench test reading, treated as 100% confident */
	} else {
		pulse.sim_bpm = 0;
		if (!ppg_get_latest(&d, PULSE_LIVE_MS) || !d.finger_detected ||
		    d.heart_rate_x10 == 0 || d.confidence < PULSE_ALARM_MIN_CONF) {
			return; /* no trustworthy reading: no decision */
		}
		bpm = (d.heart_rate_x10 + 5) / 10;
	}

	if (bpm >= PULSE_SAFE_MIN_BPM && bpm <= PULSE_SAFE_MAX_BPM) {
		pulse.out_of_range_s = 0;
		return;
	}

	if (++pulse.out_of_range_s < PULSE_ALARM_CONFIRM_S) {
		LOG_WRN("Pulse %u bpm outside %u-%u (%u/%u s)", bpm, PULSE_SAFE_MIN_BPM,
			PULSE_SAFE_MAX_BPM, pulse.out_of_range_s, PULSE_ALARM_CONFIRM_S);
		return;
	}

	LOG_ERR("ABNORMAL PULSE %u bpm (safe %u-%u) -> stopping session, venting",
		bpm, PULSE_SAFE_MIN_BPM, PULSE_SAFE_MAX_BPM);
	sess.flags |= CW_FLAG_PULSE_ALARM;
	fleet_safety_event(FLEET_EVT_ABNORMAL_PULSE);
	session_stop();
}

/* Once per second during a session: add the PPG reading to the stats if it
 * is live and plausible. No reading = nothing happens. */
static void pulse_sample_locked(void)
{
	struct ppg_data d;

	pulse.last_bpm = 0;
	if (!ppg_get_latest(&d, PULSE_LIVE_MS)) {
		return;
	}
	uint16_t x10 = d.heart_rate_x10;

	if (x10 < PULSE_MIN_BPM * 10 || x10 > PULSE_MAX_BPM * 10) {
		return;
	}
	pulse.last_bpm = (uint8_t)((x10 + 5) / 10);
	if (pulse.n == 0 || x10 < pulse.min_x10) {
		pulse.min_x10 = x10;
	}
	if (x10 > pulse.max_x10) {
		pulse.max_x10 = x10;
	}
	pulse.sum_x10 += x10;
	pulse.n++;
}

static void pulse_log_summary(void)
{
	if (pulse.n == 0) {
		LOG_INF("Session pulse: no valid PPG readings this session");
		return;
	}
	uint32_t avg = pulse.sum_x10 / pulse.n;

	LOG_INF("Session pulse: avg %u.%u bpm, min %u.%u, max %u.%u (%u s of readings)",
		avg / 10, avg % 10, pulse.min_x10 / 10, pulse.min_x10 % 10,
		pulse.max_x10 / 10, pulse.max_x10 % 10, pulse.n);
}

/* Read the cuff pressure into sess. Call with state_lock held.
 * Returns 0 or a negative errno (sess keeps the last good value). */
static int read_pressure_locked(void)
{
	int32_t c;
	int err = mprls_read_gauge_cmmhg(&c);

	if (err) {
		return err;
	}
	sess.pressure_cmmhg = c;
	sess.pressure_mmhg = (c <= 0) ? 0 : (uint16_t)MIN((c + 50) / 100, UINT16_MAX);
	return 0;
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
		sess.deflate_elapsed_s = 0;
		pneu_vent();
		break;
	case CW_IDLE:
	case CW_FAULT:
	default:
		pneu_off();
		break;
	}
}

static void session_stop(void);

/* ------------------------------------------------------------------ */
/* Fast pressure guard: every GUARD_MS while a session is active.       */
/* The pump adds ~15-20 mmHg/s to a wrapped cuff, so a 1 s check could  */
/* overshoot the target by that much; 50 ms keeps it to ~1 mmHg.        */
/* ------------------------------------------------------------------ */
static void guard_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(guard_work, guard_handler);

static void guard_handler(struct k_work *work)
{
	bool again;

	k_mutex_lock(&state_lock, K_FOREVER);
	if (!session_active()) {
		k_mutex_unlock(&state_lock);
		return;
	}

	if (read_pressure_locked() != 0) {
		if (++sess.sensor_fails >= SENSOR_FAIL_MAX && sess.state != CW_DEFLATE) {
			LOG_ERR("Pressure sensor not answering -> venting");
			session_stop();
		}
	} else {
		uint16_t p = sess.pressure_mmhg;

		sess.sensor_fails = 0;

		if (p >= OVERPRESSURE_MMHG && sess.state != CW_DEFLATE) {
			LOG_ERR("OVERPRESSURE %u mmHg (limit %u) -> venting", p, OVERPRESSURE_MMHG);
			sess.flags |= CW_FLAG_LIMIT;
			fleet_safety_event(FLEET_EVT_PRESSURE_LIMIT);
			session_stop();
		} else if (sess.state == CW_INFLATE) {
			/* Stop pumping once the target is reached (2 readings in a row,
			 * so one spike from the pump's air flow doesn't end it early) */
			sess.above_target = (p >= cfg.target_mmhg) ? sess.above_target + 1 : 0;
			if (sess.above_target >= TARGET_CONFIRM) {
				LOG_INF("Cycle %u: target reached (%u mmHg), holding %u s",
					sess.cycle, p, cfg.hold_s);
				sess.hold_elapsed_s = 0;
				sess.topups = 0;
				set_state(CW_HOLD);
				/* Pump is off now: best moment for a heart-rate reading */
				ppg_request_window();
			}
		} else if (sess.state == CW_HOLD && pneu_pump_running() &&
			   p >= cfg.target_mmhg) {
			pneu_hold(); /* top-up done: pump off, valve stays shut */
		}
	}

	again = session_active();
	k_mutex_unlock(&state_lock);

	if (again) {
		k_work_reschedule(&guard_work, K_MSEC(GUARD_MS));
	}
}

static void session_start(void)
{
	sess.cycle = 1;
	sess.hold_elapsed_s = 0;
	sess.deflate_elapsed_s = 0;
	sess.session_elapsed_s = 0;
	sess.topups = 0;
	sess.above_target = 0;
	sess.sensor_fails = 0;
	sess.flags = 0;
	sess.aborted = false;

	/* Re-zero against room pressure (the valve vents while idle), but only
	 * if the cuff already reads ~empty: zeroing on a still-full cuff would
	 * make every later reading too low and over-inflate. */
	if (read_pressure_locked() == 0 && sess.pressure_mmhg <= REZERO_MAX_MMHG) {
		(void)mprls_zero();
		(void)read_pressure_locked();
	}

	LOG_INF("Session start: target=%u mmHg hold=%u s cycles=%u (cuff at %u mmHg)",
		cfg.target_mmhg, cfg.hold_s, cfg.cycles, sess.pressure_mmhg);
	fleet_session_started(cfg.target_mmhg);
	pulse_stats_reset();
	set_state(CW_INFLATE);
	k_work_reschedule(&guard_work, K_MSEC(GUARD_MS));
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
	sess.cycle = 0; /* valve is open: the cuff vents by itself */
	set_state(CW_FAULT);
	fleet_session_ended(false);
	pulse_log_summary();
}

static void session_tick(void)
{
	enum pneu_fault f = pneu_take_fault();

	if (f != PNEU_FAULT_NONE && session_active()) {
		session_fault(f);
		return;
	}
	if (!session_active()) {
		/* Idle: keep the reading fresh for the phone / cw status */
		(void)read_pressure_locked();
		return;
	}

	sess.session_elapsed_s += TICK_MS / 1000;
	pulse_sample_locked();
	pulse_safety_check_locked();
	if (!session_active()) {
		return;
	}
	if (sess.session_elapsed_s >= SESSION_MAX_S && sess.state != CW_DEFLATE) {
		sess.flags |= CW_FLAG_TIMEOUT;
		LOG_WRN("Session timeout -> venting");
		fleet_safety_event(FLEET_EVT_SESSION_TIMEOUT);
		session_stop();
	}

	/* INFLATE and the over-pressure check are handled by guard_handler */
	switch (sess.state) {
	case CW_HOLD:
		if (++sess.hold_elapsed_s >= cfg.hold_s) {
			LOG_INF("Cycle %u: hold done at %u mmHg (%u top-ups) -> venting",
				sess.cycle, sess.pressure_mmhg, sess.topups);
			set_state(CW_DEFLATE);
		} else if (!pneu_pump_running() &&
			   sess.pressure_mmhg + TOPUP_MMHG <= cfg.target_mmhg) {
			sess.topups++;
			LOG_INF("Top-up: %u mmHg < %u - %u", sess.pressure_mmhg,
				cfg.target_mmhg, TOPUP_MMHG);
			pneu_inflate(); /* guard_handler stops it at the target */
		}
		break;
	case CW_DEFLATE:
		sess.deflate_elapsed_s++;
		if ((sess.deflate_elapsed_s >= DEFLATE_MIN_S &&
		     sess.pressure_mmhg <= VENT_DONE_MMHG) ||
		    sess.deflate_elapsed_s >= DEFLATE_MAX_S) {
			if (sess.pressure_mmhg > VENT_DONE_MMHG) {
				LOG_WRN("Cuff still at %u mmHg after %u s venting - "
					"check the valve exhaust", sess.pressure_mmhg,
					sess.deflate_elapsed_s);
			}
			fleet_cycle_done();
			if (sess.cycle >= cfg.cycles) {
				sess.cycle = 0;
				set_state(CW_IDLE);
				LOG_INF("Session complete");
				fleet_session_ended(!sess.aborted);
				pulse_log_summary();
			} else {
				sess.cycle++;
				sess.above_target = 0;
				set_state(CW_INFLATE);
			}
		}
		break;
	default:
		break;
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
		} else if (!mprls_ready() || !mprls_is_zeroed()) {
			/* No pressure feedback = no safe way to inflate */
			LOG_ERR("Start refused: pressure sensor not ready");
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
	int32_t cmmhg;
	bool pump_running;

	k_mutex_lock(&state_lock, K_FOREVER);
	session_tick();
	pressure           = sess.pressure_mmhg;
	cmmhg              = CLAMP(sess.pressure_cmmhg, 0, UINT16_MAX);
	pump_running       = pneu_pump_running();
	pkt.uptime_ms      = sys_cpu_to_le32(k_uptime_get_32());
	pkt.pressure_cmmhg = sys_cpu_to_le16((uint16_t)cmmhg);
	pkt.pulse_bpm      = pulse_bpm();
	pkt.state          = sess.state;
	pkt.cycle          = sess.cycle;
	pkt.flags          = sess.flags |
			     (ppg_latest_bpm(PULSE_LIVE_MS) ? CW_FLAG_PULSE_FRESH : 0) |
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
	int32_t c = sess.pressure_cmmhg;

	shell_print(sh, "state %s | cycle %u/%u | %s%d.%02d mmHg (target %u) | pump %s | "
		    "valve %s | t=%u s",
		    state_names[sess.state], sess.cycle, cfg.cycles,
		    c < 0 ? "-" : "", (int)(abs(c) / 100), (int)(abs(c) % 100),
		    cfg.target_mmhg,
		    pneu_pump_running() ? "ON" : "off",
		    pneu_valve_closed() ? "closed" : "open",
		    sess.session_elapsed_s);

	uint8_t live = ppg_latest_bpm(PULSE_LIVE_MS);
	uint8_t recent = pulse_bpm();

	if (live) {
		shell_print(sh, "pulse %u bpm (live)", live);
	} else if (recent) {
		shell_print(sh, "pulse %u bpm (last valid, not live)", recent);
	} else {
		shell_print(sh, "pulse: no valid reading");
	}
	if (pulse.n) {
		uint32_t avg = pulse.sum_x10 / pulse.n;

		shell_print(sh, "session pulse: avg %u.%u, min %u.%u, max %u.%u bpm (%u s)",
			    avg / 10, avg % 10, pulse.min_x10 / 10, pulse.min_x10 % 10,
			    pulse.max_x10 / 10, pulse.max_x10 % 10, pulse.n);
	}
	k_mutex_unlock(&state_lock);
	return 0;
}

/* Bench test for the pulse safety stop: pretend the PPG confidently reads
 * <bpm> for SIM_PULSE_S seconds. Only the safety check sees it. */
static int cmd_cw_simpulse(const struct shell *sh, size_t argc, char **argv)
{
	long bpm = strtol(argv[1], NULL, 10);

	if (bpm < 1 || bpm > 250) {
		shell_error(sh, "usage: cw simpulse <1-250 bpm>");
		return -EINVAL;
	}
	k_mutex_lock(&state_lock, K_FOREVER);
	pulse.sim_bpm = (uint8_t)bpm;
	pulse.sim_until = k_uptime_get() + SIM_PULSE_S * 1000;
	k_mutex_unlock(&state_lock);
	shell_print(sh, "simulating a confident %ld bpm reading for %d s (safe range %d-%d)",
		    bpm, SIM_PULSE_S, PULSE_SAFE_MIN_BPM, PULSE_SAFE_MAX_BPM);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(cw_cmds,
	SHELL_CMD(start, NULL, "Start a session with the current config", cmd_cw_start),
	SHELL_CMD(stop, NULL, "Stop and vent", cmd_cw_stop),
	SHELL_CMD(status, NULL, "Session state", cmd_cw_status),
	SHELL_CMD_ARG(simpulse, NULL, "Test the pulse safety stop: cw simpulse <bpm>",
		      cmd_cw_simpulse, 2, 0),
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