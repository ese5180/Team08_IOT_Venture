/*
 * Fleet management (ESE5180 3.6) - Memfault / nRF Cloud integration.
 *
 * What this file adds on top of the Memfault SDK (which already handles
 * coredumps, reboot reasons and Zephyr's default metrics by itself):
 *
 *   1. MDS access control  - Memfault data is only readable over a paired,
 *                            encrypted BLE link.
 *   2. Custom metrics      - therapy time, completed sessions, pulse, safety
 *                            events, plus one Memfault "session" per
 *                            compression session (target, peak, cycles).
 *   3. Trace events        - session timeout, pressure limit, rejected config.
 *   4. Battery SoC         - SIMULATED battery (the DK is USB powered), reported
 *                            to Memfault and to the phone via the BLE Battery
 *                            Service. Replace with a fuel-gauge reading on the
 *                            real wrap.
 *   5. Reboot reason       - resets requested over MCUmgr are tagged as
 *                            "Firmware Update" when an image is pending, so FOTA
 *                            reboots are labelled correctly in the cloud.
 */

#include "fleet.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/services/bas.h>
#include <bluetooth/services/mds.h>

#include <memfault/metrics/metrics.h>
#include <memfault/metrics/platform/battery.h>
#include <memfault/core/trace_event.h>
#include <memfault/core/reboot_tracking.h>

#if defined(CONFIG_MCUMGR_GRP_OS_RESET_HOOK)
#include <zephyr/mgmt/mcumgr/mgmt/callbacks.h>
#include <zephyr/dfu/mcuboot.h>
#endif

LOG_MODULE_REGISTER(fleet, LOG_LEVEL_INF);

/* ------------------------------------------------------------------ */
/* 1. Memfault Diagnostic Service (MDS) access                         */
/* ------------------------------------------------------------------ */
/* The phone (nRF Connect Device Manager) reads Memfault chunks through MDS and
 * uploads them. Diagnostic data (crash dumps, metrics) is only handed out over
 * an encrypted link, so an unpaired phone can't read it. */
static bool mds_access_enable(struct bt_conn *conn)
{
	return bt_conn_get_security(conn) >= BT_SECURITY_L2;
}

static const struct bt_mds_cb mds_cb = {
	.access_enable = mds_access_enable,
};

/* ------------------------------------------------------------------ */
/* 4. Simulated battery                                                */
/* ------------------------------------------------------------------ */
/* State of charge in milli-percent (100000 = 100.000 %). Starts full at boot.
 * Idle drain ~0.12 %/min, pump running ~3 %/min, floor at 5 %. */
#define SOC_FULL_MPCT      100000
#define SOC_FLOOR_MPCT     5000
#define DRAIN_IDLE_MPCT_S  2
#define DRAIN_PUMP_MPCT_S  50

static uint32_t soc_mpct = SOC_FULL_MPCT;

/* Called by the Memfault battery component at boot and every heartbeat */
int memfault_platform_get_stateofcharge(sMfltPlatformBatterySoc *soc)
{
	/* Memfault expects percent * SCALE (Kconfig, default 1000) */
	soc->soc = (uint32_t)(((uint64_t)soc_mpct *
			       CONFIG_MEMFAULT_METRICS_BATTERY_SOC_PCT_SCALE_VALUE) / 1000U);
	soc->discharging = true;
	return 0;
}

static void battery_tick(bool pump_on)
{
	static uint8_t last_pct = 100;
	uint32_t drain = pump_on ? DRAIN_PUMP_MPCT_S : DRAIN_IDLE_MPCT_S;
	uint8_t pct;

	soc_mpct = (soc_mpct > SOC_FLOOR_MPCT + drain) ? soc_mpct - drain : SOC_FLOOR_MPCT;

	pct = soc_mpct / 1000U;
	if (pct != last_pct) {
		last_pct = pct;
		bt_bas_set_battery_level(pct); /* notifies a subscribed phone */
	}
}

/* ------------------------------------------------------------------ */
/* 5. Reboot reason for FOTA resets                                    */
/* ------------------------------------------------------------------ */
#if defined(CONFIG_MCUMGR_GRP_OS_RESET_HOOK)
static enum mgmt_cb_return os_reset_hook(uint32_t event, enum mgmt_cb_return prev_status,
					 int32_t *rc, uint16_t *group, bool *abort_more,
					 void *data, size_t data_size)
{
	int swap = mcuboot_swap_type();

	if (swap == BOOT_SWAP_TYPE_TEST || swap == BOOT_SWAP_TYPE_PERM) {
		/* An uploaded image is waiting: this reset installs it */
		MEMFAULT_REBOOT_MARK_RESET_IMMINENT(kMfltRebootReason_FirmwareUpdate);
		LOG_INF("Reset for firmware update");
	} else {
		MEMFAULT_REBOOT_MARK_RESET_IMMINENT(kMfltRebootReason_UserReset);
	}
	return MGMT_CB_OK; /* let the reset go ahead */
}

static struct mgmt_callback os_reset_cb = {
	.callback = os_reset_hook,
	.event_id = MGMT_EVT_OP_OS_MGMT_RESET,
};
#endif

/* ------------------------------------------------------------------ */
/* 2 + 3. Metrics, sessions and trace events                           */
/* ------------------------------------------------------------------ */
static uint16_t session_peak_mmhg;
static uint8_t session_cycles;

int fleet_init(void)
{
	int err = bt_mds_cb_register(&mds_cb);

	if (err) {
		LOG_ERR("MDS callback registration failed (%d)", err);
		return err;
	}

#if defined(CONFIG_MCUMGR_GRP_OS_RESET_HOOK)
	mgmt_callback_register(&os_reset_cb);
#endif

	LOG_INF("Fleet management ready (Memfault over BLE)");
	return 0;
}

void fleet_session_started(uint8_t target_mmhg)
{
	session_peak_mmhg = 0;
	session_cycles = 0;

	MEMFAULT_METRICS_SESSION_START(compression);
	MEMFAULT_METRIC_SESSION_SET_UNSIGNED(target_mmhg, compression, target_mmhg);
	MEMFAULT_METRIC_TIMER_START(therapy_time_ms);
}

void fleet_cycle_done(void)
{
	session_cycles++;
}

void fleet_session_ended(bool completed)
{
	MEMFAULT_METRIC_SESSION_SET_UNSIGNED(peak_mmhg, compression, session_peak_mmhg);
	MEMFAULT_METRIC_SESSION_SET_UNSIGNED(cycles_done, compression, session_cycles);
	MEMFAULT_METRIC_SESSION_SET_UNSIGNED(completed, compression, completed ? 1 : 0);
	MEMFAULT_METRICS_SESSION_END(compression); /* queued for upload now */

	MEMFAULT_METRIC_TIMER_STOP(therapy_time_ms);
	if (completed) {
		MEMFAULT_METRIC_ADD(sessions_completed, 1);
	}

	LOG_INF("Session logged to Memfault: peak %u mmHg, %u cycles, %s",
		session_peak_mmhg, session_cycles, completed ? "completed" : "stopped early");
}

void fleet_tick(uint16_t pressure_mmhg, uint8_t pulse_bpm, bool pump_on)
{
	if (pressure_mmhg > session_peak_mmhg) {
		session_peak_mmhg = pressure_mmhg;
	}
	if (pulse_bpm) {
		MEMFAULT_METRIC_SET_UNSIGNED(pulse_bpm, pulse_bpm);
	}
	battery_tick(pump_on);
}

void fleet_safety_event(enum fleet_safety_event evt)
{
	MEMFAULT_METRIC_ADD(safety_events, 1);

	switch (evt) {
	case FLEET_EVT_SESSION_TIMEOUT:
		MEMFAULT_TRACE_EVENT(session_timeout);
		break;
	case FLEET_EVT_PRESSURE_LIMIT:
		MEMFAULT_TRACE_EVENT(pressure_limit);
		break;
	case FLEET_EVT_CONFIG_REJECTED:
		MEMFAULT_TRACE_EVENT(config_rejected);
		break;
		case FLEET_EVT_DRIVER_FAULT:
		MEMFAULT_TRACE_EVENT(driver_fault);
		break;
	case FLEET_EVT_INFLATE_TIMEOUT:
		MEMFAULT_TRACE_EVENT(inflate_timeout);
		break;

	case FLEET_EVT_ABNORMAL_PULSE:
		MEMFAULT_TRACE_EVENT(abnormal_pulse);
		break;
	}
}