/*
 * PPG HIL app: MAX32664 heart-rate readout on the nRF7002 DK.
 *
 * 1. Boot / check the hub is in application mode       (REQ-PPG-01)
 * 2. Log the hub firmware version                      (Step 2)
 * 3. Start the BPM algorithm                           (configBpm)
 * 4. Poll every CONFIG_MAX32664_POLL_PERIOD_MS          (REQ-PPG-05)
 *    and log once per CONFIG_MAX32664_LOG_STATS_EVERY polls, plus on
 *    every finger on/off change.
 */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "max32664_hub.h"

LOG_MODULE_REGISTER(ppg_app, LOG_LEVEL_INF);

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

/* Consecutive poll errors before we assume the hub reset and start over. */
#define MAX_CONSECUTIVE_ERRORS 10

/*
 * Bring the hub up and start the BPM algorithm. Retries forever (1 s apart)
 * instead of giving up: if the hub is still booting, or was power-cycled by
 * a loose wire, the app recovers on its own instead of going silent.
 */
static void hub_start(void)
{
	struct max32664_version ver;
	int err;

	while (1) {
		err = max32664_init();
		if (!err) {
			/* k_uptime_get() counts from nRF reset. */
			LOG_INF("REQ-PPG-01: application mode confirmed %lld ms after boot",
				k_uptime_get());
			if (max32664_read_version(&ver) == 0) {
				LOG_INF("hub firmware %u.%u.%u", ver.major, ver.minor,
					ver.revision);
			}
			err = max32664_config_bpm(1);
			if (!err) {
				return;
			}
			LOG_ERR("configBpm failed (%d)", err);
		} else {
			LOG_ERR("hub init failed (%d)", err);
		}
		LOG_WRN("retrying hub start in 1 s");
		k_msleep(1000);
	}
}

int main(void)
{
	struct ppg_data d = {0};
	bool last_finger = false;
	uint32_t polls = 0, errors = 0, consecutive = 0;
	int err;

	hub_start();

	while (1) {
		int64_t next = k_uptime_get() + CONFIG_MAX32664_POLL_PERIOD_MS;

		err = max32664_read_bpm(&d);
		if (err == -ENODATA) {
			consecutive = 0; /* hub answered, just no new sample */
		} else if (err) {
			errors++;
			if (++consecutive >= MAX_CONSECUTIVE_ERRORS) {
				LOG_ERR("%u errors in a row, restarting hub", consecutive);
				consecutive = 0;
				hub_start();
				continue;
			}
		} else {
			consecutive = 0;
			if (d.finger_detected != last_finger) {
				last_finger = d.finger_detected;
				log_sample(&d); /* log finger on/off immediately */
			}
		}

		if (++polls % CONFIG_MAX32664_LOG_STATS_EVERY == 0) {
			log_sample(&d);
			if (errors) {
				LOG_WRN("%u errors so far", errors);
			}
		}

		/* Fixed-rate polling: sleep until the next period boundary. */
		int64_t now = k_uptime_get();

		if (next > now) {
			k_msleep((int32_t)(next - now));
		}
	}
	return 0;
}
