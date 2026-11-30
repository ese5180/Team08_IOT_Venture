/* MPRLS protocol helpers - pure functions, see mprls_proto.h. */
#include <errno.h>

#include "mprls_proto.h"

int mprls_status_check(uint8_t status)
{
	if (!(status & MPRLS_STATUS_POWERED)) {
		return -EIO; /* also catches an all-zero read from a missing sensor */
	}
	if (status & MPRLS_STATUS_BUSY) {
		return -EBUSY;
	}
	if (status & (MPRLS_STATUS_MEM_ERR | MPRLS_STATUS_MATH_SAT)) {
		return -EIO;
	}
	return 0;
}

uint32_t mprls_counts(const uint8_t data[3])
{
	return ((uint32_t)data[0] << 16) | ((uint32_t)data[1] << 8) | data[2];
}

int32_t mprls_counts_to_mpsi(uint32_t counts)
{
	if (counts <= MPRLS_COUNTS_MIN) {
		return 0;
	}
	if (counts >= MPRLS_COUNTS_MAX) {
		return MPRLS_PSI_MAX_MILLI;
	}
	return (int32_t)(((uint64_t)(counts - MPRLS_COUNTS_MIN) * MPRLS_PSI_MAX_MILLI) /
			 (MPRLS_COUNTS_MAX - MPRLS_COUNTS_MIN));
}

int32_t mprls_mpsi_to_cmmhg(int32_t mpsi)
{
	/* mpsi * 51.7149 mmHg/psi / 1000 * 100 = mpsi * 517149 / 100000, rounded */
	int64_t x = (int64_t)mpsi * MPRLS_MMHG_PER_PSI_X10000;

	return (int32_t)((x >= 0 ? x + 50000 : x - 50000) / 100000);
}
