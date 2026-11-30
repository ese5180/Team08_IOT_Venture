/*
 * PPG task - see ppg_task.h. Uses the same max32664_hub driver as the HIL
 * app (hil/ppg_max32664), only the loop around it changes.
 *
 * Shell (bench test without the phone):
 *   ppg measure   start a measurement window now (put a finger on the sensor)
 *   ppg status    hub state + newest valid reading
 */
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/atomic.h>

#include "max32664_hub.h"
#include "ppg_task.h"

LOG_MODULE_REGISTER(ppg_task, LOG_LEVEL_INF);

/* Consecutive bus/status errors in one window before restarting the hub */
#define MAX_CONSECUTIVE_ERRORS 10

/* Hub bring-up retry: fast at first, then slow so a missing sensor does not
 * flood the log (the rest of the app keeps running either way). */
#define RETRY_FAST_MS   1000
#define RETRY_SLOW_MS   10000
#define RETRY_FAST_MAX  5

/* Log what the sensor sees about once a second during a window */
#define LIVE_LOG_MS     1000

#define PPG_STACK_SIZE 2048
#define PPG_PRIORITY   7 /* preemptible, below BT/MCUmgr */

static K_SEM_DEFINE(window_req, 0, 1);
static K_MUTEX_DEFINE(latest_lock);

static struct ppg_data latest;
static int64_t latest_ms = -1; /* uptime of the newest valid reading, -1 = none */
static atomic_t hub_ok;
static atomic_t measuring;

void ppg_request_window(void)
{
	k_sem_give(&window_req);
}

bool ppg_get_latest(struct ppg_data *out, uint32_t max_age_ms)
{
	bool fresh;

	k_mutex_lock(&latest_lock, K_FOREVER);
	fresh = latest_ms >= 0 && (k_uptime_get() - latest_ms) <= (int64_t)max_age_ms;
	if (fresh) {
		*out = latest;
	}
	k_mutex_unlock(&latest_lock);

	return fresh;
}

uint8_t ppg_latest_bpm(uint32_t max_age_ms)
{
	struct ppg_data d;

	if (!ppg_get_latest(&d, max_age_ms)) {
		return 0;
	}
	/* heart_rate_x10 -> whole BPM, rounded; clamp to the uint8 BLE field */
	uint32_t bpm = (d.heart_rate_x10 + 5U) / 10U;

	return (uint8_t)MIN(bpm, 255U);
}

bool ppg_hub_ok(void)
{
	return atomic_get(&hub_ok) != 0;
}

static void store_valid(const struct ppg_data *d)
{
	k_mutex_lock(&latest_lock, K_FOREVER);
	latest = *d;
	latest_ms = k_uptime_get();
	k_mutex_unlock(&latest_lock);
}

/* Retry until the hub answers in application mode (REQ-PPG-01). */
static void hub_bring_up(void)
{
	uint32_t tries = 0;

	atomic_set(&hub_ok, 0);
	while (max32664_init() != 0) {
		tries++;
		if (tries == 1) {
			LOG_ERR("PPG hub not answering (check wiring/power), retrying");
		} else if (tries == RETRY_FAST_MAX) {
			LOG_WRN("PPG hub still missing, retrying every %d s",
				RETRY_SLOW_MS / 1000);
		}
		k_msleep(tries < RETRY_FAST_MAX ? RETRY_FAST_MS : RETRY_SLOW_MS);
	}
	atomic_set(&hub_ok, 1);

	struct max32664_version ver;

	if (max32664_read_version(&ver) == 0) {
		LOG_INF("PPG hub ready (fw %u.%u.%u)", ver.major, ver.minor, ver.revision);
	} else {
		LOG_INF("PPG hub ready");
	}
}

static void log_live(const struct ppg_data *d)
{
	if (d->valid) {
		LOG_INF("finger: yes  HR %u.%u bpm  conf %u%%", d->heart_rate_x10 / 10,
			d->heart_rate_x10 % 10, d->confidence);
	} else if (d->finger_detected) {
		LOG_INF("finger: yes  HR settling (conf %u%%)", d->confidence);
	} else {
		LOG_INF("finger: no   (state %u)", d->algo_state);
	}
}

/*
 * One measurement window: algorithm on, poll at a fixed rate (REQ-PPG-05),
 * keep the newest valid sample, algorithm off.
 * Returns false if the hub stopped answering and must be restarted.
 */
static bool run_window(void)
{
	struct ppg_data d = {0};
	struct ppg_data best = {0};
	bool have_sample = false;
	uint32_t errs = 0;
	int64_t end;
	int64_t next_log;

	if (max32664_config_bpm(1) != 0) {
		return false;
	}

	atomic_set(&measuring, 1);
	end = k_uptime_get() + CONFIG_PPG_MEAS_WINDOW_S * 1000LL;
	next_log = k_uptime_get() + LIVE_LOG_MS;

	while (k_uptime_get() < end) {
		int64_t next = k_uptime_get() + CONFIG_MAX32664_POLL_PERIOD_MS;
		int err = max32664_read_bpm(&d);

		if (err == 0) {
			errs = 0;
			have_sample = true;
			if (d.valid) { /* finger/skin + confidence + HR > 0 (REQ-PPG-04) */
				best = d;
				store_valid(&d);
			}
		} else if (err != -ENODATA) {
			if (++errs >= MAX_CONSECUTIVE_ERRORS) {
				atomic_set(&measuring, 0);
				return false;
			}
		}

		int64_t now = k_uptime_get();

		if (have_sample && now >= next_log) {
			log_live(&d);
			next_log = now + LIVE_LOG_MS;
		}
		if (next > now) {
			k_msleep((int32_t)(next - now));
		}
	}
	atomic_set(&measuring, 0);

	if (best.valid) {
		LOG_INF("window done: HR %u.%u bpm, conf %u%%", best.heart_rate_x10 / 10,
			best.heart_rate_x10 % 10, best.confidence);
	} else {
		LOG_INF("window done: no valid HR (state %u, conf %u%%)", d.algo_state,
			d.confidence);
	}

	if (max32664_stop_bpm() != 0) {
		LOG_WRN("could not turn sensor off");
	}
	return true;
}

static void ppg_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	hub_bring_up();

	while (1) {
		/* Measure when asked, or at least once per period */
		(void)k_sem_take(&window_req, K_SECONDS(CONFIG_PPG_MEAS_PERIOD_S));

		if (!run_window()) {
			LOG_WRN("PPG hub stopped answering, restarting it");
			hub_bring_up();
		}
	}
}

K_THREAD_DEFINE(ppg_tid, PPG_STACK_SIZE, ppg_thread, NULL, NULL, NULL,
		PPG_PRIORITY, 0, 0);

/* ------------------------------------------------------------------ */
/* Shell                                                               */
/* ------------------------------------------------------------------ */
static int cmd_ppg_measure(const struct shell *sh, size_t argc, char **argv)
{
	if (!ppg_hub_ok()) {
		shell_error(sh, "PPG hub not ready (check wiring, see log)");
		return -ENODEV;
	}
	if (atomic_get(&measuring)) {
		shell_print(sh, "already measuring");
		return 0;
	}
	ppg_request_window();
	shell_print(sh, "measuring for %d s - rest a fingertip lightly on the sensor",
		    CONFIG_PPG_MEAS_WINDOW_S);
	return 0;
}

static int cmd_ppg_status(const struct shell *sh, size_t argc, char **argv)
{
	struct ppg_data d;
	int64_t age_ms;

	k_mutex_lock(&latest_lock, K_FOREVER);
	d = latest;
	age_ms = latest_ms < 0 ? -1 : k_uptime_get() - latest_ms;
	k_mutex_unlock(&latest_lock);

	shell_print(sh, "hub %s | %s", ppg_hub_ok() ? "ready" : "NOT ready",
		    atomic_get(&measuring) ? "measuring" : "idle");
	if (age_ms < 0) {
		shell_print(sh, "no valid reading yet (try: ppg measure)");
	} else {
		shell_print(sh, "last HR %u.%u bpm, conf %u%%, %u s ago",
			    d.heart_rate_x10 / 10, d.heart_rate_x10 % 10, d.confidence,
			    (uint32_t)(age_ms / 1000));
	}
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(ppg_cmds,
	SHELL_CMD(measure, NULL, "Start a measurement window now", cmd_ppg_measure),
	SHELL_CMD(status, NULL, "Hub state and newest reading", cmd_ppg_status),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(ppg, &ppg_cmds, "PPG heart-rate sensor", NULL);
