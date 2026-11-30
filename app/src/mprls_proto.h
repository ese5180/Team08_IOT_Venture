/*
 * Honeywell MPRLS (Adafruit 3965) protocol helpers: status decoding and
 * unit conversion. Pure functions only (no I2C, no kernel), so they can be
 * unit-tested on qemu with ztest, like max32664_proto.
 *
 * How the sensor talks (Honeywell MPR datasheet, Adafruit_MPRLS library):
 *   1. write  0xAA 0x00 0x00       start a measurement
 *   2. wait   ~5 ms (or poll the busy bit)
 *   3. read   4 bytes: [status][counts 23:16][counts 15:8][counts 7:0]
 *
 * Transfer function: 10 % .. 90 % of 2^24 counts = 0 .. 25 psi ABSOLUTE.
 * At sea level the sensor reads ~14.7 psi with nothing connected, so the
 * cuff pressure is (reading - reading taken while vented) = gauge pressure.
 */
#ifndef MPRLS_PROTO_H_
#define MPRLS_PROTO_H_

#include <stdbool.h>
#include <stdint.h>

#define MPRLS_I2C_ADDR        0x18
#define MPRLS_CMD_MEASURE     0xAA
#define MPRLS_CONVERSION_MS   5

/* Status byte bits */
#define MPRLS_STATUS_POWERED  0x40 /* 1 = device powered */
#define MPRLS_STATUS_BUSY     0x20 /* 1 = conversion in progress */
#define MPRLS_STATUS_MEM_ERR  0x04 /* 1 = memory integrity check failed */
#define MPRLS_STATUS_MATH_SAT 0x01 /* 1 = internal math saturated */

/* Transfer function B: 10 % and 90 % of 2^24 counts, 0..25 psi */
#define MPRLS_COUNTS_MIN      1677722U  /* 0x19999A */
#define MPRLS_COUNTS_MAX      15099494U /* 0xE66666 */
#define MPRLS_PSI_MAX_MILLI   25000

/* 1 psi = 51.7149 mmHg */
#define MPRLS_MMHG_PER_PSI_X10000 517149

/*
 * Check a status byte. Returns 0 if the reading is usable, -EBUSY if the
 * conversion isn't finished, -EIO for memory error / saturation / not powered.
 */
int mprls_status_check(uint8_t status);

/* 24-bit counts from the 3 data bytes (big-endian). */
uint32_t mprls_counts(const uint8_t data[3]);

/* Counts -> absolute pressure in milli-psi (clamped to 0..25000). */
int32_t mprls_counts_to_mpsi(uint32_t counts);

/* milli-psi -> centi-mmHg (e.g. 580 mpsi -> 2999 = 29.99 mmHg). Signed, so
 * a slightly negative gauge pressure (sensor noise around zero) is kept. */
int32_t mprls_mpsi_to_cmmhg(int32_t mpsi);

#endif /* MPRLS_PROTO_H_ */
