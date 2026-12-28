#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "info.h"
#include "obd.h"
#include "logger.h"

// tested on one vehicle only
int readVIN(int fd, char *vin, size_t len)
{
	if (!vin || len < 18)
	{
		LOG_ERROR("readVIN: vin buffer not correct length\n");
		return -1;
	}

	unsigned char raw[17];
	if (readPID(fd, "0902", raw, 17, 1000000) != 17)
	{
		LOG_ERROR("readVIN: PID 0902 failed\n");
		return -1;
	}

	memcpy(vin, raw, 17);
	vin[17] = '\0';
	
	return 0;
}

int readRPM(int fd, int *rpmOut)
{
	if (!rpmOut)
		return -1;

	unsigned char raw[2];

	if (readPID(fd, "010C", raw, 2, 50000) != 2)
	{
		LOG_ERROR("readRPM: PID 010C failed\n");
		return -1;
	}
	// sae j1979 rpm formula
	*rpmOut = (int)(((raw[0] << 8) | raw[1]) / 4);
	return 0;
}
