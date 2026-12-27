//-- ********************************************************************** --//
//--                                                                        --//
//-- Single header version made from commit.                                --//
//-- commit id: b1e0f40d685d3a1c1b6890d5dcbd8e4c43260e66                    --//
//--                                                                        --//
//-- ********************************************************************** --//

#ifndef INTERM_H
#define INTERM_H

int	interm_prompter(void (*_signal_callback)(int));

#ifdef INTERM_IMPLEMENTATION
#ifndef INTERM_IMPLEMENTED
#define INTERM_IMPLEMENTED

#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#include <signal.h>

#include "libk.h"
#include "libk_sv.h"

int	app_main(t_ksv cmd);

#define INTERM_PROMPT ">"
#define INTERM_PROMPT_SUCCESS "\r\033[32m"INTERM_PROMPT"\033[0m"
#define INTERM_PROMPT_FAIL "\r\033[31m"INTERM_PROMPT"\033[0m"

enum interm_key_code {
	INTERM_KEY_BCS = 8,
	INTERM_KEY_ESC = 27,
	INTERM_KEY_DEL = 127,
	INTERM_KEY_CTRL_LEFT = 1000,
	INTERM_KEY_CTRL_RIGHT,
	INTERM_KEY_UP,
	INTERM_KEY_DOWN,
	INTERM_KEY_RIGHT,
	INTERM_KEY_LEFT,
	INTERM_KEY_HOME,
	INTERM_KEY_END,
};

typedef struct term {
	bool			init;
	int				fd;
	struct termios	orig;
	struct termios	mode;
}	t_term;

static t_term	terminal = {.init = false};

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

void	interm_print_prompt(int error_code)
{
	if (error_code)
		k_putnstr(INTERM_PROMPT_FAIL " ", sizeof(INTERM_PROMPT_FAIL));
	else
		k_putnstr(INTERM_PROMPT_SUCCESS " ", sizeof(INTERM_PROMPT_SUCCESS));
}

int	interm_get_key(void)
{
	if (!terminal.init)
		return -1;
	char	buffer[512];
	t_ksv	seq = {.str = buffer};
	terminal.mode.c_cc[VMIN] = 0;
	terminal.mode.c_cc[VTIME] = 1;
	tcsetattr(terminal.fd, TCSANOW, &terminal.mode);
	int	r;
	while (seq.len < sizeof(buffer) && (r = read(terminal.fd, &seq.str[seq.len], 1)) > 0)
		++seq.len;
	terminal.mode.c_cc[VMIN] = 1;
	terminal.mode.c_cc[VTIME] = 0;
	tcsetattr(terminal.fd, TCSANOW, &terminal.mode);
	if (r < 0)
		return -1;
	else if (!seq.len)
		return INTERM_KEY_ESC;
	else if (seq.str[0] == '[') {
		if (seq.len == 2) switch (seq.str[1]) {
			case 'A': return INTERM_KEY_UP;
			case 'B': return INTERM_KEY_DOWN;
			case 'C': return INTERM_KEY_RIGHT;
			case 'D': return INTERM_KEY_LEFT;
			case 'H': return INTERM_KEY_HOME;
			case 'F': return INTERM_KEY_END;
		}
		else if (!k_strncmp("[1;5C", seq.str, seq.len))
			return INTERM_KEY_CTRL_RIGHT;
		else if (!k_strncmp("[1;5D", seq.str, seq.len))
			return INTERM_KEY_CTRL_LEFT;
		else if (!k_strncmp("[3~", seq.str, seq.len))
			return INTERM_KEY_DEL;
	}
	for (size_t i = 0; i < seq.len; ++i) {
		if (k_isprint(seq.str[i]))
			k_putchar(seq.str[i]);
		else
			k_printf("\\%#o", seq.str[i]);
	}
	return -1;
}

static void	interm_delete_char_at_cursor(t_ksv *cmd, size_t *cursor)
{
	if (!*cursor || !cmd->len)
		return;
	if (*cursor < cmd->len)
		k_memmove(&cmd->str[*cursor - 1], &cmd->str[*cursor], cmd->len - *cursor);
	--(*cursor);
	--cmd->len;
}

static volatile sig_atomic_t	running = 1;
static void	(*signal_callback)(int) = NULL;
static void	interm_handle_signal(int signal)
{
	running = 0;
	term_restore();
	if (signal_callback) signal_callback(signal);
}

int	interm_prompter(void (*_signal_callback)(int)) {
	struct sigaction	sa = {0};
	if (_signal_callback)
		signal_callback = _signal_callback;
	sa.sa_handler = interm_handle_signal;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
	term_init(STDIN_FILENO);
	term_set_raw();

	char	c;
	char	cmd_buffer[1024];
	t_ksv	cmd = {.str = cmd_buffer};
	size_t	cursor = 0;
	int		error_code = 0;
	interm_print_prompt(error_code);
	while (running) {
		int r = read(terminal.fd, &c, 1);
		if (r > 0) {
			if (c == '\n') {
				if (cmd.len) {
					k_putnstr("\r\n", 2);
					if (!k_strncmp("exit", cmd.str, cmd.len)) {
						running = 0;
						break;
					}
					else if (!k_strncmp("clear", cmd.str, cmd.len)) {
						k_putnstr("\033[H\033[J", sizeof("\033[H\033[J") - 1);
					}
					else {
						term_restore();
						error_code = app_main(cmd);
						term_set_raw();
						k_putnstr("\r\n", 2);
						k_printf("Exit code: %d\n", error_code);
					}
					cursor = 0;
					cmd.len = 0;
				}
				else
					k_putnstr("\r\n", 2);
				interm_print_prompt(error_code);
			}
			else if (c == 0x7f || c == 0x08) {
				if (cursor && cmd.len) {
					interm_delete_char_at_cursor(&cmd, &cursor);
					interm_print_prompt(error_code);
					k_printf("%.*s\033[K\033[%dG",
						cmd.len, cmd.str, cursor + sizeof(INTERM_PROMPT) + 1);
				}
			}
			else if (c == '\033') {
				int key = interm_get_key();
				switch (key) {
					case INTERM_KEY_END:
					case INTERM_KEY_UP:
						cursor = cmd.len;
						break;
					case INTERM_KEY_HOME:
					case INTERM_KEY_DOWN:
						cursor = 0;
						break;
					case INTERM_KEY_CTRL_RIGHT:
						if (cursor < cmd.len) {
							while (cursor < cmd.len && k_isspace(cmd.str[cursor]))
								++cursor;
							while (cursor < cmd.len && !k_isspace(cmd.str[cursor]))
								++cursor;
						}
						break;
					case INTERM_KEY_CTRL_LEFT:
						if (cursor) {
							--cursor;
							while (cursor && !k_isspace(cmd.str[cursor])) --cursor;
							while (cursor && k_isspace(cmd.str[cursor])) --cursor;
							if (cursor) ++cursor;
						}
						break;
					case INTERM_KEY_RIGHT:
						if (cursor < cmd.len)
							++cursor;
						break;
					case INTERM_KEY_LEFT:
						if (cursor)
							--cursor;
						break;
					case INTERM_KEY_DEL:
						if (cursor < cmd.len) {
							++cursor;
							interm_delete_char_at_cursor(&cmd, &cursor);
							interm_print_prompt(error_code);
							k_printf("%.*s\033[K", cmd.len, cmd.str);
						}
						break;
				}
				k_printf("\033[%dG", cursor + sizeof(INTERM_PROMPT) + 1);
			}
			else if (k_isprint(c)) {
				if (cmd.len + r <= sizeof(cmd_buffer)) {
					if (cursor < cmd.len)
						k_memmove(&cmd.str[cursor + 1], &cmd.str[cursor], cmd.len - cursor);
					if (cursor > cmd.len)
						cursor = cmd.len;
					cmd.str[cursor] = c;
					++cmd.len;
					++cursor;
					interm_print_prompt(error_code);
					k_printf("%.*s\033[K\033[%dG",
						cmd.len, cmd.str, cursor + sizeof(INTERM_PROMPT) + 1);
				}
			}
		}
	}
	k_printf("\033[G\033[K");
	term_restore();
	return 0;
}

#endif // INTERM_IMPLEMENTED
#endif // INTERM_IMPLEMENTATION
#endif // INTERM_H
