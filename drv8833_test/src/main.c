/*
 * DRV8833 bench test: pump (bridge A) + valve (bridge B) through a TXB0104.
 *
 * Shell commands (115200 baud on the DK's VCOM port):
 *   motor wake            SLEEP high, driver on (outputs still off)
 *   motor valve on|off    BIN1 high/low   -> JP3 (valve)
 *   motor pump <0-100>    AIN1 PWM duty % -> JP2 (pump), auto-off after 10 s
 *   motor status          print state + NFAULT
 *   motor stop            everything off (also: Button 1 on the DK)
 *   motor seq [hold_s]    guided test, pauses so you can measure each step
 *
 * Safety:
 *   - Boots with everything off: pump 0 %, valve off (vents), driver asleep.
 *   - Pump turns itself off after PUMP_MAX_ON_MS (pump isn't rated for
 *     continuous use, and nothing here reads pressure yet).
 *   - NFAULT going low (overcurrent / overtemp) or Button 1 -> all off.
 */
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>

LOG_MODULE_REGISTER(drv8833_test, LOG_LEVEL_INF);

#define USER_NODE DT_PATH(zephyr_user)

#define PUMP_MAX_ON_MS 10000 /* auto-off */
#define WAKE_DELAY_MS  2     /* DRV8833 t_WAKE is 1 ms max */
#define SEQ_HOLD_MAX_S 8     /* keep every pump step under the auto-off */

static const struct pwm_dt_spec pump = PWM_DT_SPEC_GET_BY_NAME(USER_NODE, pump);
static const struct gpio_dt_spec valve = GPIO_DT_SPEC_GET(USER_NODE, valve_gpios);
static const struct gpio_dt_spec enable = GPIO_DT_SPEC_GET(USER_NODE, motor_enable_gpios);
static const struct gpio_dt_spec fault = GPIO_DT_SPEC_GET(USER_NODE, motor_fault_gpios);
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);

static K_MUTEX_DEFINE(lock);
static uint8_t pump_duty;
static bool driver_awake;
static bool valve_on;

static struct gpio_callback fault_cb;
static struct gpio_callback button_cb;

static void pump_timeout_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(pump_timeout, pump_timeout_handler);

/* ------------------------------------------------------------------ */
/* Low-level helpers (call with lock held)                             */
/* ------------------------------------------------------------------ */
static int pump_set_locked(uint8_t duty)
{
	uint32_t pulse;
	int err;

	if (duty > 100) {
		duty = 100;
	}
	pulse = (uint32_t)(((uint64_t)pump.period * duty) / 100U);
	err = pwm_set_pulse_dt(&pump, pulse);
	if (err) {
		LOG_ERR("pwm_set_pulse_dt failed (%d)", err);
		return err;
	}
	pump_duty = duty;

	if (duty > 0) {
		k_work_reschedule(&pump_timeout, K_MSEC(PUMP_MAX_ON_MS));
	} else {
		k_work_cancel_delayable(&pump_timeout);
	}
	return 0;
}

static void valve_set_locked(bool on)
{
	gpio_pin_set_dt(&valve, on ? 1 : 0);
	valve_on = on;
}

static void wake_locked(void)
{
	gpio_pin_set_dt(&enable, 1);
	k_msleep(WAKE_DELAY_MS);
	driver_awake = true;
}

/* Safe state: pump off -> valve off (vents) -> driver asleep */
static void all_off_locked(void)
{
	(void)pump_set_locked(0);
	valve_set_locked(false);
	gpio_pin_set_dt(&enable, 0);
	driver_awake = false;
}

/* ------------------------------------------------------------------ */
/* Stop paths: fault pin, button, pump timeout                         */
/* ------------------------------------------------------------------ */
static void stop_work_handler(struct k_work *work)
{
	k_mutex_lock(&lock, K_FOREVER);
	all_off_locked();
	k_mutex_unlock(&lock);
	LOG_WRN("STOP: pump off, valve off, driver asleep");
}
static K_WORK_DEFINE(stop_work, stop_work_handler);

static void pump_timeout_handler(struct k_work *work)
{
	k_mutex_lock(&lock, K_FOREVER);
	if (pump_duty > 0) {
		(void)pump_set_locked(0);
		LOG_WRN("Pump auto-off after %d s", PUMP_MAX_ON_MS / 1000);
	}
	k_mutex_unlock(&lock);
}

/* A real NFAULT stays low; a glitch doesn't. Re-check 2 ms later and only
 * stop if it's still active and the driver is actually awake. */
static void fault_check_handler(struct k_work *work)
{
	if (gpio_pin_get_dt(&fault) > 0 && driver_awake) {
		LOG_ERR("NFAULT active (overcurrent or overtemperature)");
		k_work_submit(&stop_work);
	}
}
static K_WORK_DELAYABLE_DEFINE(fault_check, fault_check_handler);

static void fault_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	k_work_reschedule(&fault_check, K_MSEC(2));
}

static void button_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	LOG_WRN("Button 1 pressed");
	k_work_submit(&stop_work);
}

/* ------------------------------------------------------------------ */
/* Shell commands                                                      */
/* ------------------------------------------------------------------ */
static void print_status(const struct shell *sh)
{
	int f = gpio_pin_get_dt(&fault);

	shell_print(sh, "driver: %s | valve: %s | pump: %u %% | NFAULT: %s",
		    driver_awake ? "AWAKE" : "asleep", valve_on ? "ON" : "off", pump_duty,
		    f > 0 ? "FAULT" : (f == 0 ? "ok" : "read error"));
}

static int cmd_wake(const struct shell *sh, size_t argc, char **argv)
{
	k_mutex_lock(&lock, K_FOREVER);
	wake_locked();
	print_status(sh);
	k_mutex_unlock(&lock);
	return 0;
}

static int cmd_stop(const struct shell *sh, size_t argc, char **argv)
{
	k_mutex_lock(&lock, K_FOREVER);
	all_off_locked();
	print_status(sh);
	k_mutex_unlock(&lock);
	return 0;
}

static int cmd_status(const struct shell *sh, size_t argc, char **argv)
{
	k_mutex_lock(&lock, K_FOREVER);
	print_status(sh);
	k_mutex_unlock(&lock);
	return 0;
}

static int cmd_valve(const struct shell *sh, size_t argc, char **argv)
{
	bool on;

	if (strcmp(argv[1], "on") == 0) {
		on = true;
	} else if (strcmp(argv[1], "off") == 0) {
		on = false;
	} else {
		shell_error(sh, "usage: motor valve on|off");
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	if (on && !driver_awake) {
		shell_warn(sh, "driver is asleep - run 'motor wake' first (output won't change)");
	}
	valve_set_locked(on);
	print_status(sh);
	k_mutex_unlock(&lock);
	return 0;
}

static int cmd_pump(const struct shell *sh, size_t argc, char **argv)
{
	char *end;
	long duty = strtol(argv[1], &end, 10);

	if (*end != '\0' || duty < 0 || duty > 100) {
		shell_error(sh, "usage: motor pump <0-100>");
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	if (duty > 0 && !driver_awake) {
		shell_warn(sh, "driver is asleep - run 'motor wake' first (output won't change)");
	}
	(void)pump_set_locked((uint8_t)duty);
	if (duty > 0) {
		shell_print(sh, "(auto-off in %d s)", PUMP_MAX_ON_MS / 1000);
	}
	print_status(sh);
	k_mutex_unlock(&lock);
	return 0;
}

static void seq_step(const struct shell *sh, int n, const char *what, const char *expect,
		     int hold_s)
{
	shell_print(sh, "");
	shell_print(sh, "Step %d: %s", n, what);
	shell_print(sh, "  Expect: %s", expect);
	shell_print(sh, "  Holding %d s...", hold_s);
	k_msleep(hold_s * 1000);
}

static int cmd_seq(const struct shell *sh, size_t argc, char **argv)
{
	int hold_s = 5;

	if (argc > 1) {
		hold_s = atoi(argv[1]);
		if (hold_s < 1 || hold_s > SEQ_HOLD_MAX_S) {
			shell_error(sh, "hold must be 1..%d s", SEQ_HOLD_MAX_S);
			return -EINVAL;
		}
	}

	shell_print(sh, "=== DRV8833 guided test (hold %d s per step) ===", hold_s);
	shell_print(sh, "Probe JP2 (pump) and JP3 (valve) with a multimeter on DC volts.");

	k_mutex_lock(&lock, K_FOREVER);
	all_off_locked();
	k_mutex_unlock(&lock);
	seq_step(sh, 1, "driver asleep, all off", "0 V across JP2 and JP3", hold_s);

	k_mutex_lock(&lock, K_FOREVER);
	wake_locked();
	k_mutex_unlock(&lock);
	seq_step(sh, 2, "driver awake, inputs low", "still 0 V across JP2 and JP3", hold_s);

	k_mutex_lock(&lock, K_FOREVER);
	valve_set_locked(true);
	k_mutex_unlock(&lock);
	seq_step(sh, 3, "valve channel ON (BIN1 high)",
		 "~5 V across JP3 (valve clicks if connected)", hold_s);

	k_mutex_lock(&lock, K_FOREVER);
	valve_set_locked(false);
	(void)pump_set_locked(100);
	k_mutex_unlock(&lock);
	seq_step(sh, 4, "valve off, pump 100 %",
		 "0 V on JP3, ~5 V across JP2 (pump runs if connected)", hold_s);

	k_mutex_lock(&lock, K_FOREVER);
	(void)pump_set_locked(50);
	k_mutex_unlock(&lock);
	seq_step(sh, 5, "pump 50 %",
		 "~2.5 V average across JP2 - needs a load (pump or 1 kOhm dummy)", hold_s);

	k_mutex_lock(&lock, K_FOREVER);
	all_off_locked();
	print_status(sh);
	k_mutex_unlock(&lock);
	shell_print(sh, "=== done, everything off ===");
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(motor_cmds,
	SHELL_CMD(wake, NULL, "Wake the driver (SLEEP high)", cmd_wake),
	SHELL_CMD_ARG(valve, NULL, "Valve channel: on|off", cmd_valve, 2, 0),
	SHELL_CMD_ARG(pump, NULL, "Pump PWM duty: 0-100", cmd_pump, 2, 0),
	SHELL_CMD(status, NULL, "Show state and NFAULT", cmd_status),
	SHELL_CMD(stop, NULL, "Everything off", cmd_stop),
	SHELL_CMD_ARG(seq, NULL, "Guided test: seq [hold_s]", cmd_seq, 1, 1),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(motor, &motor_cmds, "DRV8833 pump/valve test", NULL);

/* ------------------------------------------------------------------ */

int main(void)
{
	int err;

	if (!pwm_is_ready_dt(&pump) || !gpio_is_ready_dt(&valve) ||
	    !gpio_is_ready_dt(&enable) || !gpio_is_ready_dt(&fault) ||
	    !gpio_is_ready_dt(&button)) {
		LOG_ERR("PWM/GPIO devices not ready - check the overlay");
		return 0;
	}

	/* Outputs start inactive: valve off, driver asleep */
	gpio_pin_configure_dt(&valve, GPIO_OUTPUT_INACTIVE);
	gpio_pin_configure_dt(&enable, GPIO_OUTPUT_INACTIVE);

	k_mutex_lock(&lock, K_FOREVER);
	all_off_locked();
	k_mutex_unlock(&lock);

	/* NFAULT: open-drain from the DRV8833, pull-up from the nRF (DT flags) */
	err = gpio_pin_configure_dt(&fault, GPIO_INPUT);
	if (!err) {
		err = gpio_pin_interrupt_configure_dt(&fault, GPIO_INT_EDGE_TO_ACTIVE);
	}
	if (!err) {
		gpio_init_callback(&fault_cb, fault_isr, BIT(fault.pin));
		gpio_add_callback(fault.port, &fault_cb);
	} else {
		LOG_WRN("NFAULT interrupt setup failed (%d)", err);
	}

	/* Button 1 = emergency stop */
	err = gpio_pin_configure_dt(&button, GPIO_INPUT);
	if (!err) {
		err = gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_TO_ACTIVE);
	}
	if (!err) {
		gpio_init_callback(&button_cb, button_isr, BIT(button.pin));
		gpio_add_callback(button.port, &button_cb);
	}

	LOG_INF("DRV8833 test ready: everything off. Type 'motor help'.");
	LOG_INF("Pump PWM period %u ns (%u kHz)", pump.period, 1000000U / pump.period);
	return 0;
}
