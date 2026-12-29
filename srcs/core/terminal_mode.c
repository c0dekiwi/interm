#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include "terminal_mode.h"
#include "libk.h"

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

int	get_cursor_position(size_t *x, size_t *y)
{
	struct termios	term, restore;

	tcgetattr(STDIN_FILENO, &term);
	restore = term;
	term.c_lflag &= ~(ICANON | ECHO);
	tcsetattr(STDIN_FILENO, TCSANOW, &term);

	write(STDOUT_FILENO, "\033[6n", 4);

	char	c, buf[30];
	size_t	len;
	errno = 0;
	for (len = 0, c = 0; len < 30 - 1 && c != 'R'; ++len) {
		int r = read(STDIN_FILENO, &c, 1);
		if (r < 0) {
			k_fprintf(STDERR_FILENO, "%s:%d: ERROR: get_cursor_position(): [%d] %s\n",
				__FILE__, __LINE__, errno, strerror(errno));
			tcsetattr(STDIN_FILENO, TCSANOW, &restore);
			return 1;
		}
		buf[len] = c;
	}
	buf[len] = 0;

	size_t	i = 0;
	while (!k_isdigit(buf[i])) ++i;
	*x = k_atoul(&buf[i]);
	while (k_isdigit(buf[i])) ++i;
	*y = k_atoul(&buf[++i]);

	tcsetattr(STDIN_FILENO, TCSANOW, &restore);
	return 0;
}
