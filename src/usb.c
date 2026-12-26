#include <stdio.h>
#include <termios.h>
#include <unistd.h>
#include <sys/uio.h>
#include <fcntl.h>
#include <string.h>

#include "math.h"
#include "logger.h"
#include "usb.h"

int initUSB(const char *path)
{
	int fd = open(path, O_RDWR | O_NOCTTY);
	if (fd < 0) 
		return -1;
		
	if (cfgUSB(fd))
	{ 
		close(fd);
		return -1;
	}

	return fd;
}

int cfgUSB(int fd)
{
	struct termios cfg;

	LOG_DEBUG("initializing usb");
	if (tcgetattr(fd, &cfg))
	{
		LOG_ERROR("failed to get usb attributes");
		return -1;
	}

	cfsetispeed(&cfg, B38400);
	cfsetospeed(&cfg, B38400);

	cfg.c_cflag |= CLOCAL | CREAD;

	cfg.c_cflag &= ~((tcflag_t)(CSIZE | PARENB | CSTOPB | CRTSCTS));
	cfg.c_cflag |= CS8;

	cfg.c_iflag &= ~(tcflag_t)(IXON | IXOFF | IXANY);

	cfg.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ECHOE | ISIG);

	cfg.c_oflag &= ~(tcflag_t)OPOST;

	cfg.c_cc[VMIN] = 0;
	// tenths of a second
	cfg.c_cc[VTIME] = 10;

	LOG_DEBUG("setting baud rate");
	if (tcsetattr(fd, TCSANOW, &cfg))
	{
		LOG_ERROR("failed to set baud rate");
		return -1;
	}

	LOG_SUCCESS("usb baud fixed to 38400");
	return 0;
}

ssize_t sendElmCmd(int fd, const char *cmd, char *resp, size_t max, useconds_t delayUs, bool debug)
{
	size_t cmdLen = strlen(cmd);
	char outBuf[128];

	snprintf(outBuf, sizeof(outBuf), "%s\r", cmd);

	if (debug)
		LOG_ELM("TX ASCII: %s", cmd);

	if (write(fd, outBuf, cmdLen + 1) < 0)
	{
		LOG_ERROR("failed to write command to elm");
		return -1;
	}

	usleep(delayUs);

	ssize_t total = 0;
	int idleLoops = 0;

	while (total + 1 < (ssize_t)max)
	{
		ssize_t r = read(fd, resp + total, 1);
		
		if (r < 0)
		{
			LOG_ERROR("elm communication failed");
			return -1;
		}

		if (r == 0)
		{
			if (++idleLoops > 20)
				break;

			usleep(50000);
			continue;
		}

		idleLoops = 0;
		total += r;

		// elm prompt ends the response
		if (resp[total - 1] == '>')
			break;
	}

	if (total >= (ssize_t)max)
		total = (ssize_t)max - 1;

	resp[total] = '\0';

	if (debug)
	{
		size_t dataLen = (total > 0) ? (size_t)total : 0;

		char ascii[512];
		toASCII(resp, dataLen, ascii, sizeof(ascii));
		LOG_ELM("RX ASCII: %s", ascii);

		char hex[1024];
		toHEX((const unsigned char*)resp, dataLen, hex, sizeof(hex));
		LOG_ELM("RX HEX: %s", hex);
	}

	return total;
}
