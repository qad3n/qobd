#include <ctype.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <termios.h>
#include <unistd.h>
#include <stdbool.h>

#include "obd.h"
#include "usb.h"
#include "colors.h"
#include "logger.h"

int readPID(int serialFd, const char *cmd, unsigned char *outBuf, size_t outLen, unsigned int timeoutUs)
{
	char reply[512];

	if (sendElmCmd(serialFd, cmd, reply, sizeof(reply), timeoutUs, false) <= 0)
		return -1;

	unsigned int hexVals[512];
	size_t numVals = 0;

	char *token = strtok(reply, " \r\n");
	while (token != NULL && numVals < sizeof hexVals / sizeof hexVals[0])
	{
		// elm line prefix
		if (strchr(token, ':'))
		{
			token = strtok(NULL, " \r\n");
			continue;
		}

		unsigned int value;

		if (sscanf(token, "%x", &value) == 1)
			hexVals[numVals++] = value;

		token = strtok(NULL, " \r\n");
	}

	// two header bytes and one payload byte
	if (numVals < 3)
		return -1;

	unsigned int mode = 0, pid = 0;
	if (sscanf(cmd, "%2x%2x", &mode, &pid) != 2)
		return -1;

	// positive response sets bit 6
	const unsigned int hdrMode = (mode + 0x40U) & 0xFFU;
	const unsigned int hdrPid = pid;

	// service 09 replies carry a record index byte
	const bool mode09 = (mode == 0x09);

	size_t idx = 0;
	while (idx + 1 < numVals && !(hexVals[idx] == hdrMode && hexVals[idx + 1] == hdrPid))
		++idx;
	if (idx + 1 >= numVals)
		return -1;

	idx += 2;
	if (mode09 && idx < numVals)
		++idx;

	size_t copied = 0;
	while (idx < numVals && copied < outLen)
	{
		// some adapters repeat the header per can fragment
		if (hexVals[idx] == hdrMode && idx + 1 < numVals && hexVals[idx + 1] == hdrPid)
		{
			idx += 2;
			if (mode09 && idx < numVals)
				++idx;

			continue;
		}

		outBuf[copied++] = (unsigned char)hexVals[idx++];
	}

	return (copied == outLen) ? (int)copied : -1;
}

int initOBD(int fd)
{
	char respBuf[256];
	ssize_t len; 

	LOG_DEBUG("flushed");
	tcflush(fd, TCIOFLUSH);

	LOG_DEBUG("attempting to communicate with obd2 reciever");

	LOG_DEBUG("ELM RESET COMMAND");
	len = sendElmCmd(fd, "ATZ", respBuf, sizeof(respBuf), 500000, true);
	if (len <= 0)
	{
		LOG_ERROR("elm reset (ATZ) failed: no response");
		return -1;
	}

	LOG_DEBUG("ELM DISABLE ECHO COMMAND");
	len = sendElmCmd(fd, "ATE0", respBuf, sizeof(respBuf), 100000, true);
	if (len <= 0)
	{
		LOG_ERROR("disabling echo (ATE0) failed: no response");
		return -1;
	}

	LOG_DEBUG("OBD AUTO PROTOCOL DETECT COMMAND");
	len = sendElmCmd(fd, "AT SP 0", respBuf, sizeof(respBuf), 100000, true);
	if (len <= 0)
	{
		LOG_ERROR("setting protocol to automatic (AT SP 0) failed: no response");
		return -1;
	}
	if (strstr(respBuf, "UNABLE TO CONNECT"))
	{
		LOG_WARNING("obd2 device unreachable on first protocol attempt... retrying");

		// newer cars need the longer wait
		len = sendElmCmd(fd, "AT SP 0", respBuf, sizeof(respBuf), 5000000, true);

		if (len <= 0)
		{
			LOG_ERROR("second protocol attempt (AT SP 0) failed: no response");
			return -1;
		}
	}

	LOG_DEBUG("ELM RESPONSE RATE COMMAND");
	len = sendElmCmd(fd, "AT ST 0A", respBuf, sizeof respBuf, 100000, true);
	if (len <= 0) 
	{
		LOG_ERROR("failed to force protocol response timeout");
		return -1;
	}

	// ecu keeps responding a while after key off
	LOG_DEBUG("ELM ECU SERVICE PROBE COMMAND");
	len = sendElmCmd(fd, "0100", respBuf, sizeof(respBuf), 200000, true);
	if (len <= 0) 
	{
		LOG_ERROR("ecu did not respond at all?");
		return -1;
	}

	if (!strstr(respBuf, "41 00"))
	{
		if (strstr(respBuf, "UNABLE TO CONNECT"))
		{
			LOG_WARNING("ecu did not respond to service probe attempt\nvehicle must at least be in accessory mode");
			return -1;
		}

		LOG_WARNING("ecu responded. unexpected service pid response.");
		return -1;
	}
	else
		LOG_SUCCESS("acu active / ecu supports pids 01 through 20");

	LOG_DEBUG("ELM BATTERY COMMAND");
	len = sendElmCmd(fd, "AT RV", respBuf, sizeof(respBuf), 100000, true);
	if (len <= 0)
	{
		LOG_ERROR("reading vehicle voltage (AT RV) failed: no response");
		return -1;
	}

	float voltage = strtof(respBuf, NULL);
	// usb power alone reads near zero volts
	if (voltage <= 1.0f)
	{
		LOG_ERROR("vehicle battery not detected or health is too low: %.2fv detected\n", voltage);
		return -1;
	}

	return 0;
}
