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

int main(void)
{
	struct max32664_version ver;
	int err;

	err = max32664_init();
	if (err) {
		LOG_ERR("hub init failed (%d)", err);
		return 0;
	}
	/* k_uptime_get() counts from nRF reset, i.e. from power-up/flash. */
	LOG_INF("REQ-PPG-01: application mode confirmed %lld ms after boot",
		k_uptime_get());

	if (max32664_read_version(&ver) == 0) {
		LOG_INF("hub firmware %u.%u.%u", ver.major, ver.minor, ver.revision);
	}

	err = max32664_config_bpm(1);
	if (err) {
		LOG_ERR("configBpm failed (%d)", err);
		return 0;
	}

	struct ppg_data d = {0};
	bool last_finger = false;
	uint32_t polls = 0, errors = 0, empty = 0;

	while (1) {
		int64_t next = k_uptime_get() + CONFIG_MAX32664_POLL_PERIOD_MS;

		err = max32664_read_bpm(&d);
		if (err == -ENODATA) {
			empty++;
		} else if (err) {
			errors++;
		} else if (d.finger_detected != last_finger) {
			last_finger = d.finger_detected;
			log_sample(&d); /* log state changes immediately */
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
