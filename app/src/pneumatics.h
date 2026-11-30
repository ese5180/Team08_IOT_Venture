/*
 * Pneumatics: air pump (DRV8833 bridge A) + vent valve (bridge B).
 *
 * Pins come from devicetree (zephyr,user: pwms "pump", valve-gpios,
 * motor-enable-gpios, motor-fault-gpios), so the same code runs on the
 * nRF7002 DK (through the level shifter) and later on the XIAO (direct).
 *
 * Valve convention: ENERGISED = closed (holds pressure), OFF = vents.
 * Plumb it so an unpowered valve opens the cuff to air: a reset, crash,
 * brown-out or unplugged battery then always deflates the wrap.
 *
 * Safety built in here (independent of the session code):
 *   - pump never runs longer than PNEU_PUMP_MAX_ON_MS in one go
 *   - DRV8833 nFAULT (overcurrent/overtemp) -> everything off
 *   Either one turns everything off and is reported by pneu_take_fault().
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum pneu_fault {
	PNEU_FAULT_NONE = 0,
	PNEU_FAULT_DRIVER,       /* DRV8833 nFAULT held low */
	PNEU_FAULT_PUMP_TIMEOUT, /* pump on too long: leak, popped tube, no bladder */
};

/* Configure pins, start in the safe state (pump off, valve venting, driver asleep). */
int pneu_init(void);
bool pneu_ready(void);

/* Close the valve and run the pump (kick-start at 100 %, then run duty). */
void pneu_inflate(void);
/* Pump off, valve stays closed: hold pressure. */
void pneu_hold(void);
/* Pump off, valve open: let the air out. */
void pneu_vent(void);
/* Safe state: pump off, valve open, driver asleep. */
void pneu_off(void);

/* Returns and clears the last fault (PNEU_FAULT_NONE if none). */
enum pneu_fault pneu_take_fault(void);

bool pneu_pump_running(void);
bool pneu_valve_closed(void);
