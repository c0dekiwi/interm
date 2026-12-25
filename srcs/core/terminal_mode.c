#include <stdlib.h>
#include "terminal_mode.h"

t_term	terminal = {.init = false};

void	term_restore(void)
{
	if (terminal.init)
		tcsetattr(terminal.fd, TCSAFLUSH, &terminal.orig);
}

void	term_set_raw(void)
{
	if (!terminal.init)
		return;
	terminal.mode = terminal.orig;
	terminal.mode.c_lflag &= ~(ICANON | ECHO);
	terminal.mode.c_cc[VMIN] = 1;
	terminal.mode.c_cc[VTIME] = 0;
	tcsetattr(terminal.fd, TCSAFLUSH, &terminal.mode);
}

void	term_init(int fd)
{
	if (terminal.init)
		return;
	terminal.init = true;
	terminal.fd = fd;
	tcgetattr(fd, &terminal.orig);
	terminal.mode = terminal.orig;
	atexit(term_restore);
}
