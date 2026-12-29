#ifndef TERMINAL_MODE_H
#define TERMINAL_MODE_H

#include <termios.h>

typedef struct term {
	bool			init;
	int				fd;
	struct termios	orig;
	struct termios	mode;
}	t_term;

extern t_term	terminal;

void	term_init(int fd);
void	term_set_raw(void);

void	term_restore(void);

int		get_cursor_position(size_t *x, size_t *y);

#endif // TERMINAL_MODE_H
