/*
 * PPG HIL app: MAX32664 heart-rate readout on the nRF7002 DK.
 *
 * 1. Boot / check the hub is in application mode       (REQ-PPG-01)
 * 2. Log the hub firmware version                      (Step 2)
 * 3. Either:
 *    - continuous mode (default): algorithm always on, poll every
 *      CONFIG_MAX32664_POLL_PERIOD_MS (REQ-PPG-05); or
 *    - duty-cycled mode (CONFIG_PPG_DUTY_CYCLE, low-power feature):
 *      sensor on for a short window each period, off in between.
 */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "max32664_hub.h"

LOG_MODULE_REGISTER(ppg_app, LOG_LEVEL_INF);

/* Consecutive poll errors before we assume the hub reset and start over. */
#define MAX_CONSECUTIVE_ERRORS 10

static void log_sample(const struct ppg_data *d)
{
	if (d->valid) {
		LOG_INF("finger: yes  HR %u.%u bpm  conf %u%%  SpO2 %u.%u%%",
			d->heart_rate_x10 / 10, d->heart_rate_x10 % 10, d->confidence,
			d->spo2_x10 / 10, d->spo2_x10 % 10);
	} else if (d->finger_detected) {
		LOG_INF("finger: yes  HR not valid yet (conf %u%%)", d->confidence);
	} else {
		LOG_INF("finger: no   HR --- (state %u)", d->algo_state);
	}
}

/*
 * Bring the hub up (application mode check + version). Retries forever,
 * 1 s apart, so a hub that is still booting or was power-cycled by a loose
 * wire is picked up again instead of the app going silent.
 */
static void hub_bring_up(void)
{
	struct max32664_version ver;
	int err;

	while ((err = max32664_init()) != 0) {
		LOG_ERR("hub init failed (%d), retrying in 1 s", err);
		k_msleep(1000);
	}
	/* k_uptime_get() counts from nRF reset. */
	LOG_INF("REQ-PPG-01: application mode confirmed %lld ms after boot", k_uptime_get());
	if (max32664_read_version(&ver) == 0) {
		LOG_INF("hub firmware %u.%u.%u", ver.major, ver.minor, ver.revision);
	}
}

/* Start the BPM algorithm, re-initialising the hub until it works. */
static void bpm_start(void)
{
	while (max32664_config_bpm(1) != 0) {
		LOG_ERR("configBpm failed, re-initialising hub");
		hub_bring_up();
	}
}

/*
 * One fixed-rate poll. Returns false after too many errors in a row, which
 * means the hub probably reset and must be started again.
 */
static bool poll_once(struct ppg_data *d, uint32_t *consecutive_errors)
{
	int64_t next = k_uptime_get() + CONFIG_MAX32664_POLL_PERIOD_MS;
	int err = max32664_read_bpm(d);

	if (err && err != -ENODATA) {
		if (++*consecutive_errors >= MAX_CONSECUTIVE_ERRORS) {
			LOG_ERR("%u errors in a row, restarting hub", *consecutive_errors);
			*consecutive_errors = 0;
			return false;
		}
	} else {
		*consecutive_errors = 0;
	}

	/* Sleep until the next period boundary (fixed rate, REQ-PPG-05). */
	int64_t now = k_uptime_get();

	if (next > now) {
		k_msleep((int32_t)(next - now));
	}
	return true;
}

#if !defined(CONFIG_PPG_DUTY_CYCLE)
/* Baseline: algorithm always on, log once per second + on finger change. */
static void run_continuous(void)
{
	struct ppg_data d = {0};
	bool last_finger = false;
	uint32_t polls = 0, errs = 0;

	bpm_start();
	while (1) {
		if (!poll_once(&d, &errs)) {
			hub_bring_up();
			bpm_start();
			continue;
		}
		if (d.finger_detected != last_finger) {
			last_finger = d.finger_detected;
			log_sample(&d);
		}
		if (++polls % CONFIG_MAX32664_LOG_STATS_EVERY == 0) {
			log_sample(&d);
		}
	}
}
#else
/*
 * Low-power: every PPG_MEAS_PERIOD_S, turn the sensor on for
 * PPG_MEAS_WINDOW_S, keep the last valid reading, then turn it off.
 */
static void run_duty_cycled(void)
{
	LOG_INF("duty-cycled: %d s window every %d s", CONFIG_PPG_MEAS_WINDOW_S,
		CONFIG_PPG_MEAS_PERIOD_S);

	while (1) {
		int64_t period_start = k_uptime_get();
		int64_t window_end = period_start + CONFIG_PPG_MEAS_WINDOW_S * 1000LL;
		struct ppg_data d = {0}, best = {0};
		uint32_t errs = 0;
		bool ok = true;

		bpm_start(); /* includes the 1 s algorithm settle */
		while (k_uptime_get() < window_end && ok) {
			ok = poll_once(&d, &errs);
			if (d.valid) {
				best = d; /* keep the newest valid reading */
			}
		}
		if (!ok) {
			hub_bring_up();
			continue;
		}
		if (best.valid) {
			log_sample(&best);
		} else {
			log_sample(&d); /* no valid HR this window: say why */
		}
		if (max32664_stop_bpm() != 0) {
			LOG_WRN("could not turn sensor off");
		}

		int64_t sleep_ms = period_start + CONFIG_PPG_MEAS_PERIOD_S * 1000LL -
				   k_uptime_get();
		if (sleep_ms > 0) {
			k_msleep((int32_t)sleep_ms);
		}
	}
}
#endif

int main(void)
{
	hub_bring_up();
#if defined(CONFIG_PPG_DUTY_CYCLE)
	run_duty_cycled();
#else
	run_continuous();
#endif
	return 0;
}
