/*
 * Step 1 of the PPG HIL bring-up: I2C bus check for the MAX32664 hub.
 *
 * Every 100 ms we send the hub's "read device mode" command and read the
 * 2-byte reply. The protocol (from the MAX32664 user guide and SparkFun's
 * Bio Sensor Hub library) is:
 *     write  [family][index]          -> here 0x02 0x00
 *     wait   CMD_DELAY_MS              (hub needs time to process)
 *     read   [status][data...]         -> status 0x00 = success,
 *                                         data 0x00 = application mode
 *
 * With no sensor on the bus the address byte 0x55 is NACKed and Zephyr
 * returns -EIO; that is the expected result for the sensor-less bus test.
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(hil_step1, LOG_LEVEL_INF);

#define HUB_ADDR       0x55 /* 7-bit address of the MAX32664 */
#define FAMILY_DEVMODE 0x02 /* "Device mode" family */
#define INDEX_READ     0x00 /* read current mode */
#define CMD_DELAY_MS   6    /* SparkFun library CMD_DELAY */
#define POLL_MS        100

static const struct device *const i2c = DEVICE_DT_GET(DT_NODELABEL(i2c1));

int main(void)
{
	if (!device_is_ready(i2c)) {
		LOG_ERR("i2c1 not ready");
		return 0;
	}
	LOG_INF("Step 1: polling MAX32664 at 0x%02x on i2c1 (P1.02 SDA, P1.03 SCL)",
		HUB_ADDR);

	uint32_t n = 0;

	while (1) {
		const uint8_t cmd[2] = {FAMILY_DEVMODE, INDEX_READ};
		uint8_t rsp[2] = {0xff, 0xff};

		int err = i2c_write(i2c, cmd, sizeof(cmd), HUB_ADDR);

		if (err == 0) {
			k_msleep(CMD_DELAY_MS);
			err = i2c_read(i2c, rsp, sizeof(rsp), HUB_ADDR);
		}
		if (err) {
			LOG_WRN("#%u no response from 0x%02x (err %d)", n, HUB_ADDR, err);
		} else {
			LOG_INF("#%u status 0x%02x mode 0x%02x", n, rsp[0], rsp[1]);
		}
		n++;
		k_msleep(POLL_MS);
	}
	return 0;
}
