/*
 * Fleet management (ESE5180 3.6) - Memfault / nRF Cloud integration.
 *
 * main.c reports what the device is doing through these calls; fleet.c turns
 * that into Memfault metrics, sessions and trace events, simulates the battery,
 * and exposes the Memfault Diagnostic Service (MDS) over Bluetooth.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum fleet_safety_event {
	FLEET_EVT_SESSION_TIMEOUT,
	FLEET_EVT_PRESSURE_LIMIT,
	FLEET_EVT_CONFIG_REJECTED,
	FLEET_EVT_DRIVER_FAULT,    /* DRV8833 nFAULT: overcurrent/overtemp/no motor power */
	FLEET_EVT_INFLATE_TIMEOUT, /* pump ran too long: leak or disconnected tube */
};

/* Call once in main(), BEFORE bt_enable(). */
int fleet_init(void);

/* Compression session lifecycle */
void fleet_session_started(uint8_t target_mmhg);
void fleet_cycle_done(void);
void fleet_session_ended(bool completed);

/* Called every tick (1 s) with the current readings. pump_on = inflating. */
void fleet_tick(uint16_t pressure_mmhg, uint8_t pulse_bpm, bool pump_on);

/* Something safety-relevant happened */
void fleet_safety_event(enum fleet_safety_event evt);
