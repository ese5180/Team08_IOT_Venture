/*
 * Unit tests for max32664_proto.c: BPM frame parsing and status handling.
 * Runs on qemu_cortex_m3, no sensor needed.
 */
#include <errno.h>
#include <zephyr/ztest.h>

#include "max32664_proto.h"

/* 72.3 BPM, 95 % confidence, SpO2 98.1 %, finger detected */
static const uint8_t frame_finger[6] = {0x02, 0xD3, 95, 0x03, 0xD5, 3};

ZTEST(max32664_proto, test_parse_fields_big_endian)
{
	struct ppg_data d;

	zassert_ok(max32664_parse_bpm(frame_finger, 6, 50, &d));
	zassert_equal(d.heart_rate_x10, 723);
	zassert_equal(d.confidence, 95);
	zassert_equal(d.spo2_x10, 981);
	zassert_equal(d.algo_state, MAX32664_ALGO_FINGER);
	zassert_true(d.finger_detected);
	zassert_true(d.valid);
}

/* REQ-PPG-04: a BPM value without a finger must never be valid. */
ZTEST(max32664_proto, test_no_finger_is_never_valid)
{
	const uint8_t states[] = {MAX32664_ALGO_NO_OBJECT, MAX32664_ALGO_NOT_READY,
				  MAX32664_ALGO_OBJECT};
	struct ppg_data d;

	for (size_t i = 0; i < ARRAY_SIZE(states); i++) {
		uint8_t f[6] = {0x02, 0xD3, 100, 0x03, 0xD5, states[i]};

		zassert_ok(max32664_parse_bpm(f, 6, 0, &d));
		zassert_false(d.finger_detected, "state %u", states[i]);
		zassert_false(d.valid, "state %u", states[i]);
	}
}

ZTEST(max32664_proto, test_low_confidence_not_valid)
{
	uint8_t f[6] = {0x02, 0xD3, 49, 0x03, 0xD5, MAX32664_ALGO_FINGER};
	struct ppg_data d;

	zassert_ok(max32664_parse_bpm(f, 6, 50, &d));
	zassert_true(d.finger_detected);
	zassert_false(d.valid);

	f[2] = 50; /* threshold is inclusive */
	zassert_ok(max32664_parse_bpm(f, 6, 50, &d));
	zassert_true(d.valid);
}

ZTEST(max32664_proto, test_zero_bpm_not_valid)
{
	const uint8_t f[6] = {0, 0, 100, 0, 0, MAX32664_ALGO_FINGER};
	struct ppg_data d;

	zassert_ok(max32664_parse_bpm(f, 6, 0, &d));
	zassert_false(d.valid);
}

ZTEST(max32664_proto, test_parse_rejects_bad_args)
{
	struct ppg_data d;

	zassert_equal(max32664_parse_bpm(NULL, 6, 0, &d), -EINVAL);
	zassert_equal(max32664_parse_bpm(frame_finger, 5, 0, &d), -EINVAL);
	zassert_equal(max32664_parse_bpm(frame_finger, 6, 0, NULL), -EINVAL);
}

ZTEST(max32664_proto, test_status_to_errno)
{
	zassert_equal(max32664_status_to_errno(0x00), 0);
	zassert_equal(max32664_status_to_errno(0x01), -ENOTSUP);
	zassert_equal(max32664_status_to_errno(0x02), -ENOTSUP);
	zassert_equal(max32664_status_to_errno(0x03), -EINVAL);
	zassert_equal(max32664_status_to_errno(0x04), -EINVAL);
	zassert_equal(max32664_status_to_errno(0x05), -EAGAIN);
	zassert_equal(max32664_status_to_errno(0x80), -EIO);
	zassert_equal(max32664_status_to_errno(0xFF), -EIO);
	zassert_equal(max32664_status_to_errno(0x42), -EIO); /* unknown */
}

ZTEST(max32664_proto, test_status_strings)
{
	zassert_equal(strcmp(max32664_status_str(0x00), "success"), 0);
	zassert_equal(strcmp(max32664_status_str(0x05), "busy, try again"), 0);
	zassert_equal(strcmp(max32664_status_str(0x42), "unrecognised status"), 0);
}

ZTEST_SUITE(max32664_proto, NULL, NULL, NULL, NULL, NULL);
