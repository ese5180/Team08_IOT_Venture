/*
 * MAX32664 protocol helpers: status decoding and BPM frame parsing.
 * Pure functions only, see max32664_proto.h.
 */
#include <errno.h>
#include <string.h>

#include "max32664_proto.h"

int max32664_status_to_errno(uint8_t status)
{
	switch (status) {
	case MAX32664_ST_SUCCESS:
		return 0;
	case MAX32664_ST_ERR_TRY_AGAIN:
		return -EAGAIN; /* hub busy: caller may retry */
	case MAX32664_ST_ERR_UNAVAIL_CMD:
	case MAX32664_ST_ERR_UNAVAIL_FUNC:
		return -ENOTSUP;
	case MAX32664_ST_ERR_DATA_FORMAT:
	case MAX32664_ST_ERR_INPUT_VALUE:
		return -EINVAL;
	default:
		return -EIO; /* bootloader errors, 0xFF, anything unexpected */
	}
}

const char *max32664_status_str(uint8_t status)
{
	switch (status) {
	case MAX32664_ST_SUCCESS:          return "success";
	case MAX32664_ST_ERR_UNAVAIL_CMD:  return "unavailable command";
	case MAX32664_ST_ERR_UNAVAIL_FUNC: return "unavailable function";
	case MAX32664_ST_ERR_DATA_FORMAT:  return "bad data format";
	case MAX32664_ST_ERR_INPUT_VALUE:  return "bad input value";
	case MAX32664_ST_ERR_TRY_AGAIN:    return "busy, try again";
	case MAX32664_ST_ERR_BTLDR:        return "bootloader error";
	case MAX32664_ST_ERR_UNKNOWN:      return "unknown error";
	default:                           return "unrecognised status";
	}
}

int max32664_parse_bpm(const uint8_t *frame, size_t len, uint8_t min_confidence,
		       struct ppg_data *out)
{
	if (frame == NULL || out == NULL || len < MAX32664_BPM_FRAME_LEN) {
		return -EINVAL;
	}

	/*
	 * Frame layout (algorithm mode 1, big-endian 16-bit values):
	 *   [0..1] heart rate * 10   [2] confidence %
	 *   [3..4] SpO2 * 10         [5] algorithm state
	 */
	memset(out, 0, sizeof(*out));
	out->heart_rate_x10 = (uint16_t)((frame[0] << 8) | frame[1]);
	out->confidence = frame[2];
	out->spo2_x10 = (uint16_t)((frame[3] << 8) | frame[4]);
	out->algo_state = frame[5];
	out->finger_detected = (out->algo_state == MAX32664_ALGO_FINGER);

	/*
	 * REQ-PPG-04: never present a BPM as valid without a finger. The BPM
	 * field can hold a stale or zero estimate when no finger is present,
	 * so the state byte, not the BPM value, decides validity.
	 */
	out->valid = out->finger_detected && out->heart_rate_x10 > 0 &&
		     out->confidence >= min_confidence;
	return 0;
}
