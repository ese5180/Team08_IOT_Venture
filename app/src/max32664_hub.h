/*
 * MAX32664 biometric sensor hub driver (I2C + optional RESET/MFIO GPIOs).
 *
 * Usage:
 *   max32664_init();           // boot / check application mode
 *   max32664_config_bpm(1);    // start the heart-rate algorithm
 *   max32664_read_bpm(&data);  // call every CONFIG_MAX32664_POLL_PERIOD_MS
 */
#ifndef MAX32664_HUB_H_
#define MAX32664_HUB_H_

#include <stdint.h>
#include "max32664_proto.h"

struct max32664_version {
	uint8_t major;
	uint8_t minor;
	uint8_t revision;
};

/*
 * Bring the hub up: optional hardware reset into application mode
 * (CONFIG_MAX32664_HW_RESET), then confirm the hub reports application mode.
 * Returns 0, -ENODEV if I2C is not ready, -EIO if the hub is in bootloader
 * mode or does not answer.
 */
int max32664_init(void);

/* Read the hub firmware version (family 0xFF, index 0x03). */
int max32664_read_version(struct max32664_version *ver);

/*
 * Configure the hub for heart rate / SpO2 (port of SparkFun configBpm):
 * output = algorithm data, FIFO threshold 1, AGC on, MAX30101 on,
 * MaximFast algorithm on in @mode (1 = basic report), then let it settle.
 */
int max32664_config_bpm(uint8_t mode);

/*
 * Low-power: stop the algorithm and turn off the MAX30101 (LEDs off).
 * The hub stays in application mode; call max32664_config_bpm() to restart.
 */
int max32664_stop_bpm(void);

/*
 * Read the newest algorithm sample.
 * Returns 0 with @out filled, -ENODATA if the hub has no new sample yet,
 * or a negative errno on bus / status errors.
 */
int max32664_read_bpm(struct ppg_data *out);

#endif /* MAX32664_HUB_H_ */
