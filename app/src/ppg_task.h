/*
 * PPG task: runs the MAX32664 hub in its own thread so the slow hub calls
 * (1 s boot wait, 45 ms enable delays, 1 s algorithm settle) never block the
 * system work queue that runs the session tick, BLE and MCUmgr.
 *
 * The thread measures in windows (CONFIG_PPG_MEAS_WINDOW_S long), either when
 * asked with ppg_request_window() or at least every CONFIG_PPG_MEAS_PERIOD_S.
 * Between windows the LEDs and algorithm are off (same low-power scheme as
 * the HIL build).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "max32664_proto.h"

/* How old a reading may be and still count as "current": one full period
 * plus one window (so the value does not drop to 0 between windows). */
#define PPG_FRESH_MS \
	((CONFIG_PPG_MEAS_PERIOD_S + CONFIG_PPG_MEAS_WINDOW_S + 5) * 1000U)

/* Start a measurement window as soon as possible. Non-blocking, safe to call
 * from any thread (work queue, BLE callback, session state machine). */
void ppg_request_window(void);

/* Copy the newest VALID reading into @out. Returns false if there is none yet
 * or it is older than @max_age_ms (so stale BPM is never reported as current). */
bool ppg_get_latest(struct ppg_data *out, uint32_t max_age_ms);

/* Newest reading as whole BPM, or 0 if there is no valid reading that fresh. */
uint8_t ppg_latest_bpm(uint32_t max_age_ms);

/* True while the hub is up and answering I2C. */
bool ppg_hub_ok(void);
