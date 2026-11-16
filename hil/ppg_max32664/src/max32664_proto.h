/*
 * MAX32664 biometric sensor hub: protocol constants and pure parsing logic.
 *
 * This file has NO hardware dependencies (no I2C, no GPIO, no kernel calls),
 * so it can be unit-tested on qemu_cortex_m3 with ztest.
 *
 * How the hub talks (MAX32664 user guide, SparkFun Bio Sensor Hub library):
 *   1. Host writes  [family][index][optional data...]
 *   2. Host waits a command delay (the hub needs time to process)
 *   3. Host reads   [status][response data...]
 * The first byte of EVERY read is a status byte; 0x00 means success.
 */
#ifndef MAX32664_PROTO_H_
#define MAX32664_PROTO_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define MAX32664_I2C_ADDR 0x55

/* Family bytes (the "command group") */
#define MAX32664_FAM_HUB_STATUS       0x00
#define MAX32664_FAM_READ_DEVICE_MODE 0x02
#define MAX32664_FAM_OUTPUT_MODE      0x10
#define MAX32664_FAM_READ_DATA_OUTPUT 0x12
#define MAX32664_FAM_WRITE_REGISTER   0x40
#define MAX32664_FAM_READ_REGISTER    0x41
#define MAX32664_FAM_ENABLE_SENSOR    0x44
#define MAX32664_FAM_ENABLE_ALGORITHM 0x52
#define MAX32664_FAM_IDENTITY         0xFF

/* Index bytes (the command inside a family) */
#define MAX32664_IDX_SET_FORMAT       0x00 /* under OUTPUT_MODE */
#define MAX32664_IDX_SET_THRESHOLD    0x01 /* under OUTPUT_MODE */
#define MAX32664_IDX_NUM_SAMPLES      0x00 /* under READ_DATA_OUTPUT */
#define MAX32664_IDX_READ_DATA        0x01 /* under READ_DATA_OUTPUT */
#define MAX32664_IDX_MAX30101         0x03 /* under ENABLE_SENSOR and WRITE/READ_REGISTER */
#define MAX32664_IDX_AGC_ALGO         0x00 /* under ENABLE_ALGORITHM */
#define MAX32664_IDX_WHRM_ALGO        0x02 /* under ENABLE_ALGORITHM */
#define MAX32664_IDX_HUB_VERSION      0x03 /* under IDENTITY */

/* MAX30101 registers (written through the hub) */
#define MAX30101_REG_LED1_PA          0x0C /* red LED pulse amplitude, 0.2 mA/step */
#define MAX30101_REG_LED2_PA          0x0D /* IR LED pulse amplitude */

/* Values */
#define MAX32664_OUTPUT_ALGO_DATA     0x02 /* output mode: algorithm results only */
#define MAX32664_MODE_APPLICATION     0x00
#define MAX32664_MODE_BOOTLOADER      0x08

/* Delays from the SparkFun library (CMD_DELAY, ENABLE_CMD_DELAY, ...) */
#define MAX32664_CMD_DELAY_MS         2
#define MAX32664_ENABLE_DELAY_MS      45
#define MAX32664_ALGO_SETTLE_MS       1000
#define MAX32664_BOOT_WAIT_MS         1000 /* power-up/reset to first command */

/* Algorithm "mode 1" report: 6 bytes per sample after the status byte */
#define MAX32664_BPM_FRAME_LEN        6

/* Status byte values (first byte of every read) */
enum max32664_status {
	MAX32664_ST_SUCCESS        = 0x00,
	MAX32664_ST_ERR_UNAVAIL_CMD  = 0x01,
	MAX32664_ST_ERR_UNAVAIL_FUNC = 0x02,
	MAX32664_ST_ERR_DATA_FORMAT  = 0x03,
	MAX32664_ST_ERR_INPUT_VALUE  = 0x04,
	MAX32664_ST_ERR_TRY_AGAIN    = 0x05,
	MAX32664_ST_ERR_BTLDR        = 0x80,
	MAX32664_ST_ERR_UNKNOWN      = 0xFF,
};

/* Algorithm state, byte 5 of the BPM frame */
enum max32664_algo_state {
	MAX32664_ALGO_NO_OBJECT = 0,
	MAX32664_ALGO_NOT_READY = 1,
	MAX32664_ALGO_OBJECT    = 2, /* something there, not recognised as skin */
	MAX32664_ALGO_FINGER    = 3,
};

struct ppg_data {
	uint16_t heart_rate_x10; /* BPM * 10, e.g. 723 = 72.3 BPM */
	uint8_t  confidence;     /* 0..100 % */
	uint16_t spo2_x10;       /* SpO2 % * 10 */
	uint8_t  algo_state;     /* enum max32664_algo_state */
	bool     finger_detected;
	bool     valid;          /* true only if heart_rate is trustworthy */
};

/* Map a hub status byte to a negative errno (0 on success). */
int max32664_status_to_errno(uint8_t status);

/* Human-readable name of a status byte, for logs. */
const char *max32664_status_str(uint8_t status);

/*
 * Parse one 6-byte algorithm frame into @out.
 * A reading is marked valid only when a finger is detected, the confidence
 * is at least @min_confidence, and the heart rate is non-zero.
 * Returns 0, or -EINVAL on bad arguments.
 */
int max32664_parse_bpm(const uint8_t *frame, size_t len, uint8_t min_confidence,
		       struct ppg_data *out);

#endif /* MAX32664_PROTO_H_ */
