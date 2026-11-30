/*
 * MPRLS pressure sensor driver + bench shell - see mprls.h.
 */
#include <errno.h>
#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>

#include "mprls.h"
#include "mprls_proto.h"

LOG_MODULE_REGISTER(mprls, LOG_LEVEL_INF);

#define ZERO_SAMPLES      8
#define BUSY_RETRIES      5

#if DT_NODE_EXISTS(DT_ALIAS(sensor_i2c))

static const struct device *const bus = DEVICE_DT_GET(DT_ALIAS(sensor_i2c));

static K_MUTEX_DEFINE(mprls_lock);
static bool ready;
static bool zeroed;
static int32_t zero_mpsi;

int mprls_read_abs_mpsi(int32_t *mpsi)
{
	static const uint8_t cmd[3] = {MPRLS_CMD_MEASURE, 0x00, 0x00};
	uint8_t buf[4];
	int err;

	k_mutex_lock(&mprls_lock, K_FOREVER);
	err = i2c_write(bus, cmd, sizeof(cmd), MPRLS_I2C_ADDR);
	if (err) {
		goto out;
	}

	for (int i = 0; i < BUSY_RETRIES; i++) {
		k_msleep(MPRLS_CONVERSION_MS);
		err = i2c_read(bus, buf, sizeof(buf), MPRLS_I2C_ADDR);
		if (err) {
			goto out;
		}
		err = mprls_status_check(buf[0]);
		if (err != -EBUSY) {
			break;
		}
	}
	if (!err) {
		*mpsi = mprls_counts_to_mpsi(mprls_counts(&buf[1]));
	} else {
		LOG_WRN("status 0x%02x (%d)", buf[0], err);
	}
out:
	k_mutex_unlock(&mprls_lock);
	return err;
}

int mprls_init(void)
{
	int32_t mpsi;
	int err;

	if (!device_is_ready(bus)) {
		LOG_ERR("sensor I2C bus not ready");
		return -ENODEV;
	}
	err = mprls_read_abs_mpsi(&mpsi);
	if (err) {
		LOG_ERR("MPRLS not answering at 0x%02x (%d) - check wiring / level shifter",
			MPRLS_I2C_ADDR, err);
		return err;
	}
	ready = true;
	LOG_INF("MPRLS ready: %d.%03d psi absolute", mpsi / 1000, mpsi % 1000);
	return 0;
}

bool mprls_ready(void)
{
	return ready;
}

int mprls_zero(void)
{
	int64_t sum = 0;
	int32_t mpsi;
	int err;

	for (int i = 0; i < ZERO_SAMPLES; i++) {
		err = mprls_read_abs_mpsi(&mpsi);
		if (err) {
			return err;
		}
		sum += mpsi;
	}
	zero_mpsi = (int32_t)(sum / ZERO_SAMPLES);
	zeroed = true;
	LOG_INF("Zeroed at %d.%03d psi absolute", zero_mpsi / 1000, zero_mpsi % 1000);
	return 0;
}

bool mprls_is_zeroed(void)
{
	return zeroed;
}

int mprls_read_gauge_cmmhg(int32_t *cmmhg)
{
	int32_t mpsi;
	int err = mprls_read_abs_mpsi(&mpsi);

	if (err) {
		return err;
	}
	if (!zeroed) {
		return -EAGAIN;
	}
	*cmmhg = mprls_mpsi_to_cmmhg(mpsi - zero_mpsi);
	return 0;
}

/* ------------------------------------------------------------------ */
/* Bench shell                                                         */
/* ------------------------------------------------------------------ */
static void print_cmmhg(const struct shell *sh, int32_t c)
{
	shell_print(sh, "%s%d.%02d mmHg", c < 0 ? "-" : "", abs(c) / 100, abs(c) % 100);
}

static int cmd_read(const struct shell *sh, size_t argc, char **argv)
{
	int32_t mpsi, c;
	int err = mprls_read_abs_mpsi(&mpsi);

	if (err) {
		shell_error(sh, "read failed (%d)", err);
		return err;
	}
	shell_print(sh, "absolute: %d.%03d psi", mpsi / 1000, mpsi % 1000);
	if (zeroed) {
		c = mprls_mpsi_to_cmmhg(mpsi - zero_mpsi);
		shell_fprintf(sh, SHELL_NORMAL, "gauge:    ");
		print_cmmhg(sh, c);
	} else {
		shell_print(sh, "gauge:    not zeroed yet - run 'pressure zero' with the cuff vented");
	}
	return 0;
}

static int cmd_zero(const struct shell *sh, size_t argc, char **argv)
{
	int err = mprls_zero();

	if (err) {
		shell_error(sh, "zero failed (%d)", err);
		return err;
	}
	shell_print(sh, "zeroed at %d.%03d psi absolute", zero_mpsi / 1000, zero_mpsi % 1000);
	return 0;
}

static int cmd_stream(const struct shell *sh, size_t argc, char **argv)
{
	int seconds = (argc > 1) ? atoi(argv[1]) : 10;
	int32_t c;

	if (seconds < 1 || seconds > 60) {
		shell_error(sh, "seconds must be 1..60");
		return -EINVAL;
	}
	if (!zeroed && mprls_zero() != 0) {
		shell_error(sh, "zero failed");
		return -EIO;
	}
	for (int i = 0; i < seconds * 10; i++) {
		if (mprls_read_gauge_cmmhg(&c) == 0) {
			print_cmmhg(sh, c);
		}
		k_msleep(100);
	}
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(pressure_cmds,
	SHELL_CMD(read, NULL, "One reading (absolute psi + gauge mmHg)", cmd_read),
	SHELL_CMD(zero, NULL, "Store atmospheric as zero (cuff vented!)", cmd_zero),
	SHELL_CMD_ARG(stream, NULL, "Gauge mmHg at 10 Hz: stream [seconds]", cmd_stream, 1, 1),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(pressure, &pressure_cmds, "MPRLS pressure sensor", NULL);

#else /* no "sensor-i2c" alias in this board's overlay yet (e.g. the XIAO) */

int mprls_init(void)
{
	LOG_WRN("No sensor-i2c alias in this board's devicetree: MPRLS disabled");
	return -ENODEV;
}
bool mprls_ready(void) { return false; }
int mprls_read_abs_mpsi(int32_t *mpsi) { return -ENODEV; }
int mprls_zero(void) { return -ENODEV; }
bool mprls_is_zeroed(void) { return false; }
int mprls_read_gauge_cmmhg(int32_t *cmmhg) { return -ENODEV; }

#endif
