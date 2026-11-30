/*
 * MAX32664 biometric sensor hub driver for Zephyr.
 * Port of the logic in SparkFun_Bio_Sensor_Hub_Library (Arduino), using the
 * Zephyr I2C and GPIO APIs. Devicetree (board overlay):
 *   alias sensor-i2c          -> the bus the hub is on, address 0x55
 *                                (shared with the MPRLS; i2c1 on DK and XIAO)
 *   zephyr,user reset-gpios   -> hub RSTN  (used if CONFIG_MAX32664_HW_RESET)
 *   zephyr,user mfio-gpios    -> hub MFIO  (used if CONFIG_MAX32664_HW_RESET)
 */
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

#include "max32664_hub.h"

LOG_MODULE_REGISTER(max32664, CONFIG_MAX32664_LOG_LEVEL);

static const struct device *const i2c = DEVICE_DT_GET(DT_ALIAS(sensor_i2c));

#if defined(CONFIG_MAX32664_HW_RESET)
static const struct gpio_dt_spec reset_gpio =
	GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), reset_gpios);
static const struct gpio_dt_spec mfio_gpio =
	GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), mfio_gpios);
#endif

/* Max samples drained per poll; the newest one is reported. */
#define MAX_FRAMES_PER_READ 8

/*
 * One command/response exchange, the pattern every hub command follows:
 *   write [family][index][data...] -> wait delay_ms -> read [status][rsp...]
 * The write and the read are separate I2C transactions (STOP in between):
 * the hub needs the delay to process the command before it can answer.
 * Returns the negative errno for bus errors, otherwise maps the status byte.
 */
static int hub_xfer(const uint8_t *cmd, size_t cmd_len, uint32_t delay_ms,
		    uint8_t *rsp, size_t rsp_len)
{
	uint8_t buf[1 + MAX_FRAMES_PER_READ * MAX32664_BPM_FRAME_LEN];
	int err;

	if (rsp_len + 1 > sizeof(buf)) {
		return -EINVAL;
	}

	err = i2c_write(i2c, cmd, cmd_len, MAX32664_I2C_ADDR);
	if (err) {
		LOG_ERR("cmd %02x %02x: write failed (%d)", cmd[0], cmd[1], err);
		return err;
	}

	k_msleep(delay_ms);

	err = i2c_read(i2c, buf, rsp_len + 1, MAX32664_I2C_ADDR);
	if (err) {
		LOG_ERR("cmd %02x %02x: read failed (%d)", cmd[0], cmd[1], err);
		return err;
	}

	if (buf[0] != MAX32664_ST_SUCCESS) {
		LOG_WRN("cmd %02x %02x: status 0x%02x (%s)", cmd[0], cmd[1], buf[0],
			max32664_status_str(buf[0]));
		return max32664_status_to_errno(buf[0]);
	}

	if (rsp_len) {
		memcpy(rsp, &buf[1], rsp_len);
	}
	return 0;
}

/* Write [family][index][value], expect only a status byte back. */
static int hub_write_byte(uint8_t family, uint8_t index, uint8_t value, uint32_t delay_ms)
{
	const uint8_t cmd[3] = {family, index, value};

	return hub_xfer(cmd, sizeof(cmd), delay_ms, NULL, 0);
}

/* Write [family][index], read @len data bytes after the status byte. */
static int hub_read(uint8_t family, uint8_t index, uint8_t *data, size_t len)
{
	const uint8_t cmd[2] = {family, index};

	return hub_xfer(cmd, sizeof(cmd), MAX32664_CMD_DELAY_MS, data, len);
}

#if defined(CONFIG_MAX32664_HW_RESET)
/*
 * Boot sequence into APPLICATION mode (SparkFun begin()):
 * the hub samples MFIO on the rising edge of RSTN.
 *   MFIO high + RSTN pulse  -> application mode
 *   MFIO low  + RSTN pulse  -> bootloader mode (firmware update)
 * So MFIO must already be high when RSTN is released.
 */
static int hub_hw_reset(void)
{
	if (!gpio_is_ready_dt(&reset_gpio) || !gpio_is_ready_dt(&mfio_gpio)) {
		return -ENODEV;
	}
	gpio_pin_configure_dt(&mfio_gpio, GPIO_OUTPUT_ACTIVE);  /* MFIO high */
	gpio_pin_configure_dt(&reset_gpio, GPIO_OUTPUT_ACTIVE); /* RSTN low (active-low) */
	k_msleep(10);
	gpio_pin_set_dt(&reset_gpio, 0);                         /* RSTN high: boot */
	k_msleep(1000);                                          /* app firmware start-up */
	/* Library then releases MFIO as an input for the data-ready interrupt. */
	gpio_pin_configure_dt(&mfio_gpio, GPIO_INPUT | GPIO_PULL_UP);
	return 0;
}
#endif

int max32664_init(void)
{
	uint8_t mode;
	int err;

	if (!device_is_ready(i2c)) {
		LOG_ERR("sensor I2C bus not ready");
		return -ENODEV;
	}

#if defined(CONFIG_MAX32664_HW_RESET)
	err = hub_hw_reset();
	if (err) {
		LOG_ERR("RESET/MFIO GPIOs not ready (%d)", err);
		return err;
	}
#else
	/*
	 * RESET/MFIO not wired: the hub boots by itself at power-up. On our
	 * board it came up in application mode with MFIO floating (Saleae,
	 * HIL_LOG iteration 6). The mode check below catches the case where
	 * it does not. Without RESET we cannot recover a hub that is stuck
	 * in bootloader mode.
	 */
	LOG_INF("HW reset disabled, relying on power-up boot");
	/*
	 * If the hub was powered up together with the nRF (e.g. the PPK2
	 * switching the sensor on resets the DK too), give it the same 1 s the
	 * SparkFun library waits after reset before the first command.
	 * Configuring it ~250 ms after power-up left it answering 0xFF
	 * (HIL_LOG iteration 15).
	 */
	int64_t up = k_uptime_get();

	if (up < MAX32664_BOOT_WAIT_MS) {
		k_msleep((int32_t)(MAX32664_BOOT_WAIT_MS - up));
	}
#endif

	err = hub_read(MAX32664_FAM_READ_DEVICE_MODE, 0x00, &mode, 1);
	if (err) {
		return err;
	}
	if (mode != MAX32664_MODE_APPLICATION) {
		LOG_ERR("hub in mode 0x%02x, expected application (0x00)%s", mode,
			mode == MAX32664_MODE_BOOTLOADER ? ": bootloader, check MFIO" : "");
		return -EIO;
	}
	LOG_INF("hub in application mode");
	return 0;
}

int max32664_read_version(struct max32664_version *ver)
{
	uint8_t v[3];
	int err = hub_read(MAX32664_FAM_IDENTITY, MAX32664_IDX_HUB_VERSION, v, sizeof(v));

	if (!err) {
		ver->major = v[0];
		ver->minor = v[1];
		ver->revision = v[2];
	}
	return err;
}

int max32664_config_bpm(uint8_t mode)
{
	int err;

	if (mode != 1 && mode != 2) {
		return -EINVAL;
	}
	/* Same order as SparkFun configBpm(). Each step returns a status byte. */
	err = hub_write_byte(MAX32664_FAM_OUTPUT_MODE, MAX32664_IDX_SET_FORMAT,
			     MAX32664_OUTPUT_ALGO_DATA, MAX32664_CMD_DELAY_MS);
	if (err) {
		return err;
	}
	/* FIFO threshold = 1 sample: MFIO "data ready" fires per sample. */
	err = hub_write_byte(MAX32664_FAM_OUTPUT_MODE, MAX32664_IDX_SET_THRESHOLD, 1,
			     MAX32664_CMD_DELAY_MS);
	if (err) {
		return err;
	}
	/* Automatic gain control: adjusts LED current to the skin/finger. */
	err = hub_write_byte(MAX32664_FAM_ENABLE_ALGORITHM, MAX32664_IDX_AGC_ALGO, 1,
			     MAX32664_ENABLE_DELAY_MS);
	if (err) {
		return err;
	}
	/* Turn on the MAX30101 optical sensor (LEDs + photodiode). */
	err = hub_write_byte(MAX32664_FAM_ENABLE_SENSOR, MAX32664_IDX_MAX30101, 1,
			     MAX32664_ENABLE_DELAY_MS);
	if (err) {
		return err;
	}
	/* Start the MaximFast heart-rate / SpO2 algorithm. */
	err = hub_write_byte(MAX32664_FAM_ENABLE_ALGORITHM, MAX32664_IDX_WHRM_ALGO, mode,
			     MAX32664_ENABLE_DELAY_MS);
	if (err) {
		return err;
	}
	k_msleep(MAX32664_ALGO_SETTLE_MS);
	LOG_INF("BPM algorithm running (mode %u)", mode);
	return 0;
}

int max32664_stop_bpm(void)
{
	int err;

	/*
	 * Low-power: undo config_bpm in reverse order. Turning off the
	 * MAX30101 stops the LED pulses, which is where most of the sensor's
	 * current goes. The hub stays in application mode and keeps answering
	 * I2C, so config_bpm() can start it again without RESET/MFIO.
	 */
	err = hub_write_byte(MAX32664_FAM_ENABLE_ALGORITHM, MAX32664_IDX_WHRM_ALGO, 0,
			     MAX32664_ENABLE_DELAY_MS);
	if (err) {
		return err;
	}
	err = hub_write_byte(MAX32664_FAM_ENABLE_SENSOR, MAX32664_IDX_MAX30101, 0,
			     MAX32664_ENABLE_DELAY_MS);
	if (err) {
		return err;
	}
	err = hub_write_byte(MAX32664_FAM_ENABLE_ALGORITHM, MAX32664_IDX_AGC_ALGO, 0,
			     MAX32664_ENABLE_DELAY_MS);
	if (err) {
		return err;
	}
	LOG_INF("sensor + algorithm off");
	return 0;
}

int max32664_read_bpm(struct ppg_data *out)
{
	uint8_t buf[MAX_FRAMES_PER_READ * MAX32664_BPM_FRAME_LEN];
	uint8_t hub_status;
	uint8_t n;
	int err;

	/* Hub status (family 0x00): bit 0 set = sensor communication error. */
	err = hub_read(MAX32664_FAM_HUB_STATUS, 0x00, &hub_status, 1);
	if (err) {
		return err;
	}
	if (hub_status & 0x01) {
		LOG_WRN("hub reports sensor comm error (0x%02x)", hub_status);
		return -EIO;
	}

	err = hub_read(MAX32664_FAM_READ_DATA_OUTPUT, MAX32664_IDX_NUM_SAMPLES, &n, 1);
	if (err) {
		return err;
	}
	if (n == 0) {
		return -ENODATA;
	}

	/*
	 * Drain up to MAX_FRAMES_PER_READ samples in one read and report the
	 * newest. Anything left over is read on the next poll.
	 */
	if (n > MAX_FRAMES_PER_READ) {
		n = MAX_FRAMES_PER_READ;
	}
	err = hub_read(MAX32664_FAM_READ_DATA_OUTPUT, MAX32664_IDX_READ_DATA, buf,
		       (size_t)n * MAX32664_BPM_FRAME_LEN);
	if (err) {
		return err;
	}
	return max32664_parse_bpm(&buf[(n - 1) * MAX32664_BPM_FRAME_LEN],
				  MAX32664_BPM_FRAME_LEN, CONFIG_MAX32664_MIN_CONFIDENCE, out);
}
