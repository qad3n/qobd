#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <sys/select.h>

#define moveCursor(row,col) printf("\033[%d;%dH",(row),(col))
#define hideCursor() printf("\033[?25l")
#define showCursor() printf("\033[?25h")
#define flushOut() fflush(stdout)

static struct termios origTerm;

static inline void setRawMode(void) 
{
	struct termios raw;
	tcgetattr(STDIN_FILENO, &origTerm);

	raw = origTerm;
	raw.c_lflag &= (tcflag_t)~(ICANON | ECHO);

	tcsetattr(STDIN_FILENO, TCSANOW, &raw);
}

static inline void restoreTerm(void) { tcsetattr(STDIN_FILENO, TCSANOW, &origTerm); }

static inline int keyPressed(void) 
{
	struct timeval tv = { 0L, 0L };
	fd_set fds;

	FD_ZERO(&fds);
	FD_SET(STDIN_FILENO,&fds);

	return select(1, &fds, NULL, NULL, &tv) > 0;
}

static inline char getChar(void) 
{
	char ch = 0;
	if (keyPressed())
		read(STDIN_FILENO, &ch, 1);

	return ch;
}

#endif
