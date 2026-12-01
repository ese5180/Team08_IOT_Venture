/*
 * Pneumatics - see pneumatics.h. Same pins and safety logic as the
 * hil/drv8833_test bench app, packaged for the session state machine.
 */
#include "pneumatics.h"

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(pneu, LOG_LEVEL_INF);

/* Bench-measured on the DK at 5 V: 70 % barely starts the pump, 80 % runs. */
#define PNEU_KICK_DUTY       100  /* % for the first moments, to get it turning */
#define PNEU_KICK_MS         300
#define PNEU_RUN_DUTY        100   /* % after the kick; keep >= 80 */
#define PNEU_PUMP_MAX_ON_MS  30000 /* pump isn't rated for continuous use */
#define PNEU_WAKE_US         1200 /* DRV8833 t_WAKE is 1 ms max */
#define PNEU_FAULT_DEGLITCH_MS 2  /* a real nFAULT stays low; a spike doesn't */

#define USER_NODE DT_PATH(zephyr_user)

#if DT_NODE_HAS_PROP(USER_NODE, pwms) && DT_NODE_HAS_PROP(USER_NODE, valve_gpios) && \
	DT_NODE_HAS_PROP(USER_NODE, motor_enable_gpios) && \
	DT_NODE_HAS_PROP(USER_NODE, motor_fault_gpios)

static const struct pwm_dt_spec pump = PWM_DT_SPEC_GET_BY_NAME(USER_NODE, pump);
static const struct gpio_dt_spec valve = GPIO_DT_SPEC_GET(USER_NODE, valve_gpios);
static const struct gpio_dt_spec enable = GPIO_DT_SPEC_GET(USER_NODE, motor_enable_gpios);
static const struct gpio_dt_spec fault = GPIO_DT_SPEC_GET(USER_NODE, motor_fault_gpios);

static K_MUTEX_DEFINE(pneu_lock);
static bool ready;
static bool awake;
static bool pump_on;
static bool valve_closed;
static atomic_t pending_fault = ATOMIC_INIT(PNEU_FAULT_NONE);
static struct gpio_callback fault_cb;

static void kick_done_handler(struct k_work *work);
static void pump_max_handler(struct k_work *work);
static void fault_check_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(kick_done, kick_done_handler);
static K_WORK_DELAYABLE_DEFINE(pump_max, pump_max_handler);
static K_WORK_DELAYABLE_DEFINE(fault_check, fault_check_handler);

/* ---- low level, call with pneu_lock held ---------------------------- */

static void pump_duty_locked(uint8_t duty)
{
	uint32_t pulse = (uint32_t)(((uint64_t)pump.period * duty) / 100U);
	int err = pwm_set_pulse_dt(&pump, pulse);

	if (err) {
		LOG_ERR("pump PWM failed (%d)", err);
	}
}

static void pump_stop_locked(void)
{
	pump_duty_locked(0);
	pump_on = false;
	k_work_cancel_delayable(&kick_done);
	k_work_cancel_delayable(&pump_max);
}

static void valve_locked(bool closed)
{
	gpio_pin_set_dt(&valve, closed ? 1 : 0);
	valve_closed = closed;
}

static void wake_locked(void)
{
	if (!awake) {
		gpio_pin_set_dt(&enable, 1);
		k_busy_wait(PNEU_WAKE_US);
		awake = true;
	}
}

/* Order matters: pump off first, then let the air out, then sleep. */
static void off_locked(void)
{
	pump_stop_locked();
	valve_locked(false);
	gpio_pin_set_dt(&enable, 0);
	awake = false;
}

/* ---- safety work items ---------------------------------------------- */

static void kick_done_handler(struct k_work *work)
{
	k_mutex_lock(&pneu_lock, K_FOREVER);
	if (pump_on) {
		pump_duty_locked(PNEU_RUN_DUTY);
	}
	k_mutex_unlock(&pneu_lock);
}

static void pump_max_handler(struct k_work *work)
{
	bool was_on;

	k_mutex_lock(&pneu_lock, K_FOREVER);
	was_on = pump_on;
	if (was_on) {
		off_locked();
	}
	k_mutex_unlock(&pneu_lock);

	if (was_on) {
		LOG_ERR("Pump ran %d s without reaching target: stopped, venting",
			PNEU_PUMP_MAX_ON_MS / 1000);
		atomic_set(&pending_fault, PNEU_FAULT_PUMP_TIMEOUT);
	}
}

static void fault_check_handler(struct k_work *work)
{
	bool real;

	k_mutex_lock(&pneu_lock, K_FOREVER);
	real = awake && gpio_pin_get_dt(&fault) > 0;
	if (real) {
		off_locked();
	}
	k_mutex_unlock(&pneu_lock);

	if (real) {
		LOG_ERR("DRV8833 fault (overcurrent/overtemperature, or no motor power): all off");
		atomic_set(&pending_fault, PNEU_FAULT_DRIVER);
	}
}

static void fault_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	k_work_reschedule(&fault_check, K_MSEC(PNEU_FAULT_DEGLITCH_MS));
}

/* ---- public API ------------------------------------------------------ */

int pneu_init(void)
{
	int err;

	if (!pwm_is_ready_dt(&pump) || !gpio_is_ready_dt(&valve) ||
	    !gpio_is_ready_dt(&enable) || !gpio_is_ready_dt(&fault)) {
		LOG_ERR("pump/valve pins not ready - check the board overlay");
		return -ENODEV;
	}

	err = gpio_pin_configure_dt(&valve, GPIO_OUTPUT_INACTIVE);
	err = err ? err : gpio_pin_configure_dt(&enable, GPIO_OUTPUT_INACTIVE);
	err = err ? err : gpio_pin_configure_dt(&fault, GPIO_INPUT);
	err = err ? err : gpio_pin_interrupt_configure_dt(&fault, GPIO_INT_EDGE_TO_ACTIVE);
	if (err) {
		LOG_ERR("pin setup failed (%d)", err);
		return err;
	}
	gpio_init_callback(&fault_cb, fault_isr, BIT(fault.pin));
	gpio_add_callback(fault.port, &fault_cb);

	k_mutex_lock(&pneu_lock, K_FOREVER);
	off_locked();
	ready = true;
	k_mutex_unlock(&pneu_lock);

	LOG_INF("Pneumatics ready (pump %u kHz PWM, run duty %d %%)",
		1000000U / pump.period, PNEU_RUN_DUTY);
	return 0;
}

bool pneu_ready(void)
{
	return ready;
}

void pneu_inflate(void)
{
	if (!ready) {
		return;
	}
	k_mutex_lock(&pneu_lock, K_FOREVER);
	wake_locked();
	valve_locked(true); /* close before pumping, or the air just escapes */
	pump_duty_locked(PNEU_KICK_DUTY);
	pump_on = true;
	k_work_reschedule(&kick_done, K_MSEC(PNEU_KICK_MS));
	k_work_reschedule(&pump_max, K_MSEC(PNEU_PUMP_MAX_ON_MS));
	k_mutex_unlock(&pneu_lock);
}

void pneu_hold(void)
{
	if (!ready) {
		return;
	}
	k_mutex_lock(&pneu_lock, K_FOREVER);
	wake_locked();
	pump_stop_locked();
	valve_locked(true);
	k_mutex_unlock(&pneu_lock);
}

void pneu_vent(void)
{
	if (!ready) {
		return;
	}
	k_mutex_lock(&pneu_lock, K_FOREVER);
	pump_stop_locked();
	valve_locked(false);
	k_mutex_unlock(&pneu_lock);
}

void pneu_off(void)
{
	if (!ready) {
		return;
	}
	k_mutex_lock(&pneu_lock, K_FOREVER);
	off_locked();
	k_mutex_unlock(&pneu_lock);
}

enum pneu_fault pneu_take_fault(void)
{
	return (enum pneu_fault)atomic_set(&pending_fault, PNEU_FAULT_NONE);
}

bool pneu_pump_running(void)
{
	return pump_on;
}

bool pneu_valve_closed(void)
{
	return valve_closed;
}

#else /* this board's overlay has no pump/valve pins yet */

int pneu_init(void)
{
	LOG_WRN("No pump/valve pins in this board's devicetree: pneumatics disabled");
	return -ENODEV;
}
bool pneu_ready(void) { return false; }
void pneu_inflate(void) {}
void pneu_hold(void) {}
void pneu_vent(void) {}
void pneu_off(void) {}
enum pneu_fault pneu_take_fault(void) { return PNEU_FAULT_NONE; }
bool pneu_pump_running(void) { return false; }
bool pneu_valve_closed(void) { return false; }

#endif
