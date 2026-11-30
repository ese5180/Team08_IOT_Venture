/*
 * MPRLS pressure sensor (I2C 0x18) on the bus the devicetree alias
 * "sensor-i2c" points to. Same code on the nRF7002 DK (through the TXS0108E
 * level shifter) and the XIAO (direct): only the overlay's alias differs.
 *
 * Usage:
 *   mprls_init();                 // check the sensor answers
 *   mprls_zero();                 // with the cuff VENTED: store atmospheric
 *   mprls_read_gauge(&cmmhg);     // cuff pressure above atmosphere, centi-mmHg
 *
 * Shell (USB/VCOM serial): "pressure read", "pressure zero", "pressure stream [s]"
 */
#ifndef MPRLS_H_
#define MPRLS_H_

#include <stdbool.h>
#include <stdint.h>

int mprls_init(void);
bool mprls_ready(void);

/* One measurement: absolute pressure in milli-psi. */
int mprls_read_abs_mpsi(int32_t *mpsi);

/* Average several readings and store them as zero (atmospheric). Call only
 * while the cuff is vented. Returns 0 or a negative errno. */
int mprls_zero(void);
bool mprls_is_zeroed(void);

/* Gauge pressure (absolute - zero) in centi-mmHg, e.g. 3012 = 30.12 mmHg. */
int mprls_read_gauge_cmmhg(int32_t *cmmhg);

#endif /* MPRLS_H_ */
