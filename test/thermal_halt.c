/* Copyright 2026 The ChromiumOS Authors
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 *
 * Test the thermal halt debounce and its record.
 */

#include "common.h"
#include "fan.h"
#include "hooks.h"
#include "temp_sensor.h"
#include "test_util.h"
#include "thermal.h"
#include "thermal_halt.h"
#include "timer.h"
#include "util.h"

#include "../zephyr/program/framework/src/thermal_halt.c"

struct ec_thermal_config thermal_params[TEMP_SENSOR_COUNT];

BUILD_ASSERT(TEMP_SENSOR_COUNT == 4);

static int mock_temp[TEMP_SENSOR_COUNT];
static int cpu_shutdown;
static struct thermal_halt_record stored;

int mock_temp_get_val(int idx, int *temp_ptr)
{
	if (mock_temp[idx] >= 0) {
		*temp_ptr = mock_temp[idx];
		return EC_SUCCESS;
	}

	return EC_ERROR_NOT_POWERED;
}

void chipset_force_shutdown(void)
{
	cpu_shutdown = 1;
}

void chipset_throttle_cpu(int throttled)
{
}

void host_throttle_cpu(int throttled)
{
}

void fan_set_percent_needed(int fan, int pct)
{
}

void smi_sensor_failure_warning(void)
{
}

int thermal_halt_load(struct thermal_halt_record *record)
{
	*record = stored;
	return EC_SUCCESS;
}

void thermal_halt_store(const struct thermal_halt_record *record)
{
	stored = *record;
}

#define COOL C_TO_K(37)
#define HALT_LIMIT C_TO_K(98)
#define FALSE_READING C_TO_K(127)

/* The sensor that reads over, of several that each have a halt limit */
#define HOT_SENSOR 2

static void all_temps(int t)
{
	for (int i = 0; i < TEMP_SENSOR_COUNT; i++)
		mock_temp[i] = t;
}

static void start_cool(void)
{
	memset(thermal_params, 0, sizeof(thermal_params));
	for (int i = 0; i < TEMP_SENSOR_COUNT; i++)
		thermal_params[i].temp_host[EC_TEMP_THRESH_HALT] = HALT_LIMIT;

	all_temps(COOL);
	crec_sleep(2);

	memset(&stored, 0, sizeof(stored));
	cpu_shutdown = 0;
}

static int test_one_reading_over_does_not_halt(void)
{
	start_cool();

	mock_temp[HOT_SENSOR] = FALSE_READING;
	crec_sleep(1);
	mock_temp[HOT_SENSOR] = COOL;
	crec_sleep(2);

	TEST_ASSERT(cpu_shutdown == 0);
	TEST_ASSERT(stored.trips == 0);
	TEST_ASSERT(stored.spikes == 1);
	TEST_ASSERT(stored.spike_sensor == HOT_SENSOR);
	TEST_ASSERT(stored.spike_temp == 127);
	TEST_ASSERT(stored.spike_passes >= 1);
	TEST_ASSERT(stored.spike_passes < THERMAL_HALT_PASSES);

	return EC_SUCCESS;
}

static int test_spikes_apart_do_not_add_up(void)
{
	start_cool();

	for (int i = 0; i < 5; i++) {
		mock_temp[HOT_SENSOR] = FALSE_READING;
		crec_sleep(1);
		mock_temp[HOT_SENSOR] = COOL;
		crec_sleep(1);
	}
	crec_sleep(1);

	TEST_ASSERT(cpu_shutdown == 0);
	TEST_ASSERT(stored.trips == 0);
	TEST_ASSERT(stored.spikes == 5);

	return EC_SUCCESS;
}

static int test_staying_over_halts_and_records(void)
{
	start_cool();

	mock_temp[HOT_SENSOR] = FALSE_READING;
	crec_sleep(THERMAL_HALT_PASSES + 2);

	TEST_ASSERT(cpu_shutdown == 1);
	TEST_ASSERT(stored.trips == 1);
	TEST_ASSERT(stored.trip_sensor == HOT_SENSOR);
	TEST_ASSERT(stored.trip_temps[0] == 37);
	TEST_ASSERT(stored.trip_temps[1] == 37);
	TEST_ASSERT(stored.trip_temps[HOT_SENSOR] == 127);
	TEST_ASSERT(stored.trip_temps[3] == 37);
	TEST_ASSERT(stored.spikes == 0);

	return EC_SUCCESS;
}

static int test_counts_carry_over_from_storage(void)
{
	start_cool();
	stored = (struct thermal_halt_record){ .trips = 2, .spikes = 255 };

	mock_temp[HOT_SENSOR] = FALSE_READING;
	crec_sleep(1);
	mock_temp[HOT_SENSOR] = COOL;
	crec_sleep(2);

	TEST_ASSERT(stored.trips == 2);
	TEST_ASSERT(stored.spikes == 255);
	TEST_ASSERT(stored.spike_sensor == HOT_SENSOR);

	return EC_SUCCESS;
}

void run_test(int argc, const char **argv)
{
	test_reset();

	RUN_TEST(test_one_reading_over_does_not_halt);
	RUN_TEST(test_spikes_apart_do_not_add_up);
	RUN_TEST(test_staying_over_halts_and_records);
	RUN_TEST(test_counts_carry_over_from_storage);

	test_print_result();
}
