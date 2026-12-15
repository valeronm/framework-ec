/* Copyright 2026 The ChromiumOS Authors
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

#include <zephyr/drivers/bbram.h>

#include "bbram.h"
#include "board_host_command.h"
#include "console.h"
#include "host_command.h"
#include "thermal_halt.h"

#define CPRINTS(format, args...) cprints(CC_THERMAL, format, ##args)

/* Marks a region this code has written; any other content is not counts. */
#define THERMAL_HALT_MAGIC 0xa5

struct stored_record {
	uint8_t magic;
	struct thermal_halt_record record;
} __packed;

BUILD_ASSERT(sizeof(struct stored_record) == BBRAM_REGION_SIZE(thermal_halt));

static const struct device *const bbram_dev =
	DEVICE_DT_GET(DT_CHOSEN(cros_ec_bbram));

int thermal_halt_load(struct thermal_halt_record *record)
{
	struct stored_record stored;
	int rv = bbram_read(bbram_dev, BBRAM_REGION_OFFSET(thermal_halt),
			    sizeof(stored), (uint8_t *)&stored);

	if (rv) {
		CPRINTS("thermal halt record not read");
		return rv;
	}

	if (stored.magic == THERMAL_HALT_MAGIC)
		*record = stored.record;
	else
		memset(record, 0, sizeof(*record));

	return 0;
}

void thermal_halt_store(const struct thermal_halt_record *record)
{
	struct stored_record stored = {
		.magic = THERMAL_HALT_MAGIC,
		.record = *record,
	};

	if (bbram_write(bbram_dev, BBRAM_REGION_OFFSET(thermal_halt),
			sizeof(stored), (uint8_t *)&stored))
		CPRINTS("thermal halt record not stored");
}

static enum ec_status
cmd_get_thermal_halt_record(struct host_cmd_handler_args *args)
{
	struct thermal_halt_record *r = args->response;

	if (thermal_halt_load(r))
		return EC_RES_ERROR;

	args->response_size = sizeof(*r);

	return EC_RES_SUCCESS;
}
DECLARE_HOST_COMMAND(EC_CMD_GET_THERMAL_HALT_RECORD,
		     cmd_get_thermal_halt_record, EC_VER_MASK(0));
