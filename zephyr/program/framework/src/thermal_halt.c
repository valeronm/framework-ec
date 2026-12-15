/* Copyright 2026 The ChromiumOS Authors
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

#include "temp_sensor.h"
#include "thermal.h"
#include "thermal_halt.h"
#include "util.h"

#ifdef CONFIG_ZEPHYR
#include "temp_sensor/temp_sensor.h"
#endif

BUILD_ASSERT(TEMP_SENSOR_COUNT <= THERMAL_HALT_SENSORS);

/* Consecutive over-limit readings of each sensor, up to the halt */
static uint8_t streak[TEMP_SENSOR_COUNT];
static uint8_t streak_peak[TEMP_SENSOR_COUNT];
static uint8_t latest[THERMAL_HALT_SENSORS];

static uint8_t celsius(int kelvin)
{
	return CLAMP(K_TO_C(kelvin), 0, UINT8_MAX);
}

static void count(uint8_t *counter)
{
	if (*counter < UINT8_MAX)
		(*counter)++;
}

static void record_trip(int sensor)
{
	struct thermal_halt_record record;

	if (thermal_halt_load(&record))
		return;

	count(&record.trips);
	record.trip_sensor = sensor;
	memcpy(record.trip_temps, latest, sizeof(record.trip_temps));
	thermal_halt_store(&record);
}

static void record_spike(int sensor)
{
	struct thermal_halt_record record;

	if (thermal_halt_load(&record))
		return;

	count(&record.spikes);
	record.spike_sensor = sensor;
	record.spike_temp = streak_peak[sensor];
	record.spike_passes = streak[sensor];
	thermal_halt_store(&record);
}

bool thermal_halt_reading_over(int sensor, int temp, int limit)
{
	latest[sensor] = celsius(temp);

	if (temp <= limit) {
		if (streak[sensor] && streak[sensor] < THERMAL_HALT_PASSES)
			record_spike(sensor);
		streak[sensor] = 0;
		return false;
	}

	if (!streak[sensor] || latest[sensor] > streak_peak[sensor])
		streak_peak[sensor] = latest[sensor];
	if (streak[sensor] < THERMAL_HALT_PASSES) {
		streak[sensor]++;
		if (streak[sensor] == THERMAL_HALT_PASSES)
			record_trip(sensor);
	}

	return streak[sensor] == THERMAL_HALT_PASSES;
}
