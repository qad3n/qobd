#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

#include "usb.h"
#include "obd.h"
#include "menu.h"
#include "logger.h"

int main(void)
{
	int fd = initUSB("/dev/ttyUSB0");
	if (fd < 0)
	{
		LOG_ERROR("failed to find elm obd2 device");
		return 1;
	}

	if (initOBD(fd))
	{
		LOG_ERROR("adapter/vehicle not ready");
		close(fd);
		return 1;
	}

	drawMenu(fd);

	close(fd);
	return 0;
}
