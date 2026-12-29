//-- ********************************************************************** --//
//--                                                                        --//
//-- Single header version made from commit.                                --//
//-- commit id: 48f0739bd2cde8d3c9c9ad5b134a085c0e9633df                    --//
//--                                                                        --//
//-- ********************************************************************** --//

#ifndef INTERM_H
#define INTERM_H

#include <stddef.h>

typedef struct interm_prompt {
	// The string to print as prompt.
	// Can have styling with escape sequences :)
	char	*cstr;

	// Prevents parsing and argument splitting of the command line.
	// The command line will be passed in full
	bool	no_parsing;

	// If true, the colored error indicator (this one: >) will not appear in the prompt.
	bool	no_err_indicator;

	// When true, will only prompt only once.
	bool	once;
	// When set and `once` is true,
	// will return the command line through this instead of calling the callback.
	// TODO: Extra spaces will be removed from the command line if `no_parsing` is false,
	// but it won't cleanup any of the "quoted arguments".
	char	*rbuffer;
	size_t	rbuffer_size;
}	t_interm_prompt;

int interm_prompter(t_interm_prompt _prompt, int (*_app_main)(size_t, char **), void (*_signal_callback)(int));

#ifdef INTERM_IMPLEMENTATION
#ifndef INTERM_IMPLEMENTED
#define INTERM_IMPLEMENTED

#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <signal.h>
#include <assert.h>

#include "libk.h"
#include "libk_sv.h"

#ifndef INTERM_PROMPT
	#define INTERM_PROMPT ">"
#endif
#define INTERM_PROMPT_SUCCESS "\033[32m"
#define INTERM_PROMPT_FAIL "\033[31m"

#ifndef INTERM_HIST_COUNT
	#define INTERM_HIST_COUNT 10
#endif
#define INTERM_CMD_BUFFER_SIZE 1024
#define INTERM_HIST_NEXT(index) ((index + 1) % INTERM_HIST_COUNT)
#define INTERM_HIST_PREV(index) ((index + INTERM_HIST_COUNT - 1) % INTERM_HIST_COUNT)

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
	if (terminal.init) tcsetattr(terminal.fd, TCSAFLUSH, &terminal.orig);
}

void	term_set_raw(void)
{
	if (!terminal.init) return;
	terminal.mode = terminal.orig;
	terminal.mode.c_lflag &= ~(ICANON | ECHO);
	terminal.mode.c_cc[VMIN] = 1;
	terminal.mode.c_cc[VTIME] = 0;
	tcsetattr(terminal.fd, TCSAFLUSH, &terminal.mode);
}

void	term_init(int fd)
{
	if (terminal.init) return;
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

static size_t	__interm_prompt_length = 0;

static void	interm_print_prompt(t_interm_prompt _prompt, int error_code)
{
	if (!_prompt.cstr) {
		if (_prompt.no_err_indicator) k_printf("\r");
		else k_printf("\r%s"INTERM_PROMPT"\033[0m ",
				error_code ? INTERM_PROMPT_FAIL : INTERM_PROMPT_SUCCESS);
	}
	else if (_prompt.no_err_indicator) k_printf("\r%s ", _prompt.cstr);
	else k_printf("\r%s %s"INTERM_PROMPT"\033[0m ",
			_prompt.cstr, error_code ? INTERM_PROMPT_FAIL : INTERM_PROMPT_SUCCESS);
}

static void	interm_print_cli(t_interm_prompt _prompt, int error_code, t_ksv cmd, size_t cursor)
{
	interm_print_prompt(_prompt, error_code);
	k_printf("%.*s\033[K\033[%zuG", (int)cmd.len, cmd.str, cursor + __interm_prompt_length);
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
	if (!*cursor || !cmd->len) return;
	if (*cursor < cmd->len)
		k_memmove(&cmd->str[*cursor - 1], &cmd->str[*cursor], cmd->len - *cursor);
	--(*cursor);
	--cmd->len;
}

static volatile sig_atomic_t	interrupt = 0;
static void	(*signal_callback)(int) = NULL;
static void	interm_handle_signal(int signal)
{
	interrupt = 1;
	term_restore();
	if (signal_callback) signal_callback(signal);
}

typedef struct interm_hist {
	// Rolling buffer
	size_t	current;
	size_t	head;
	size_t	tail; // First command
	char	hist[INTERM_HIST_COUNT+1][INTERM_CMD_BUFFER_SIZE+1];
}	t_interm_hist;

static int	interm_send_cmd(t_interm_hist *hist, t_ksv cmd, t_interm_prompt _prompt, int (*_app_main)(size_t, char **))
{
	cmd.str[cmd.len] = 0;
	if (!_prompt.once) {
		char	*prev = hist->hist[INTERM_HIST_PREV(hist->head)];
		if (k_strcmp(prev, cmd.str)) {
			k_strncpy(hist->hist[hist->head], cmd.str, cmd.len);
			hist->head = INTERM_HIST_NEXT(hist->head);
			if (hist->head == hist->tail)
				hist->tail = INTERM_HIST_NEXT(hist->tail);
		}
		hist->current = hist->head;
	}
	char	*parsed_command[22];
	size_t	n = 0;
	if (_prompt.no_parsing) {
		if (_prompt.once && _prompt.rbuffer)
			k_snprintf(_prompt.rbuffer, _prompt.rbuffer_size, "%.*s", cmd.len, cmd.str);
		else {
			parsed_command[n++] = cmd.str;
			parsed_command[n] = NULL;
		}
	}
	else {
		char	*str = cmd.str;
		if (_prompt.once && _prompt.rbuffer) {
			size_t	i = 0;
			while (i < _prompt.rbuffer_size - 1 && *str) {
				_prompt.rbuffer[i++] = *str;
				if (*str == '"') {
					bool	skip = false;
					++str;
					while (i < _prompt.rbuffer_size - 1 && *str && (skip || *str != '"')) {
						_prompt.rbuffer[i++] = *str;
						skip = !skip && *str == '\\';
						++str;
					}
					if (i < _prompt.rbuffer_size - 1 && *str)
						_prompt.rbuffer[i++] = *(str++);
				}
				else if (k_isspace(*str)) while (k_isspace(*str)) ++str;
				else ++str;
			}
			_prompt.rbuffer[i] = 0;
		}
		else {
			while (*str && n < 20) {
				while (k_isspace(*str)) ++str;
				if (!*str) break;
				if (*str == '"' && str[1]) {
					parsed_command[n] = str + 1;
					while (*str && *(++str) != '"') if (*str == '\\') ++str;
					if (*str) *(str++) = 0;
					char *arg = parsed_command[n];
					size_t a = 0;
					while (arg[a]) {
						if (arg[a] == '\\') ++a;
						*arg = arg[a];
						++arg;
					}
					*arg = 0;
				}
				else {
					parsed_command[n] = str;
					while (*str && !k_isspace(*str)) ++str;
					if (*str) *(str++) = 0;
				}
				++n;
			}
			if (*str) parsed_command[n++] = str;
			parsed_command[n] = NULL;
		}
	}
	if (!_prompt.once) return _app_main(n, (char **)parsed_command);
	else if (!_prompt.rbuffer) return _app_main(n, (char **)parsed_command);
	return 0;
}

int interm_prompter(t_interm_prompt _prompt, int (*_app_main)(size_t, char **), void (*_signal_callback)(int)) {
	assert(_app_main != NULL || (_prompt.once && _prompt.rbuffer && _prompt.rbuffer_size > 0));

	struct sigaction	sa = {0};
	if (_signal_callback)
		signal_callback = _signal_callback;
	sa.sa_handler = interm_handle_signal;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
	interm_print_prompt(_prompt, 0);
	get_cursor_position(&(size_t){0}, &__interm_prompt_length);
	term_init(STDIN_FILENO);
	term_set_raw();
	t_interm_hist	history = {0};

	char	c;
	char	cmd_buffer[INTERM_CMD_BUFFER_SIZE+1];
	t_ksv	cmd = {.str = cmd_buffer};
	size_t	cursor = 0;
	int		error_code = 0;
	while (!interrupt) {
		errno = 0;
		int r = read(terminal.fd, &c, 1);
		if (r < 0 && !(errno == EINTR)) {
			k_fprintf(2, "\n%s:%d: ERROR: InTerm: Failed read. [%d] %s\n",
				__FILE__, __LINE__, errno, strerror(errno));
			error_code = 1;
		}
		else if (r > 0) {
			if (c == '\n') {
				if (cmd.len || _prompt.once) {
					k_putnstr("\r\n", 2);
					if (!_prompt.once && cmd.len >= 4 && !k_strncmp("exit", cmd.str, cmd.len)) break;
					else if (!_prompt.once && cmd.len >= 5 && !k_strncmp("clear", cmd.str, cmd.len))
						k_putnstr("\033[H\033[J", sizeof("\033[H\033[J") - 1);
					else {
						term_restore();
						error_code = interm_send_cmd(&history, cmd, _prompt, _app_main);
						if (interrupt || _prompt.once) break;
						size_t	y = 0;
						get_cursor_position(&(size_t){0}, &y);
						if (y != 1) k_putchar('\n');
						term_set_raw();
					}
					cursor = 0;
					cmd.len = 0;
				}
				else k_putnstr("\r\n", 2);
				interm_print_prompt(_prompt, error_code);
			}
			else if (c == 0x7f || c == 0x08) {
				if (cursor && cmd.len) {
					interm_delete_char_at_cursor(&cmd, &cursor);
					interm_print_cli(_prompt, error_code, cmd, cursor);
				}
			}
			else if (c == '\033') {
				int key = interm_get_key();
				switch (key) {
					case INTERM_KEY_UP:
						if (history.current != history.tail) {
							history.current = INTERM_HIST_PREV(history.current);
							k_strcpy(cmd.str, history.hist[history.current]);
							cmd.len = k_strlen(history.hist[history.current]);
							cursor = cmd.len;
							interm_print_cli(_prompt, error_code, cmd, cursor);
						} break;
					case INTERM_KEY_DOWN:
						if (history.current != history.head) {
							history.current = INTERM_HIST_NEXT(history.current);
							if (history.current == history.head)
								cmd.len = 0;
							else {
								k_strcpy(cmd.str, history.hist[history.current]);
								cmd.len = k_strlen(history.hist[history.current]);
							}
							cursor = cmd.len;
							interm_print_cli(_prompt, error_code, cmd, cursor);
						} break;
					case INTERM_KEY_END: cursor = cmd.len; break;
					case INTERM_KEY_HOME: cursor = 0; break;
					case INTERM_KEY_CTRL_RIGHT:
						if (cursor < cmd.len) {
							while (cursor < cmd.len && k_isspace(cmd.str[cursor]))
								++cursor;
							while (cursor < cmd.len && !k_isspace(cmd.str[cursor]))
								++cursor;
						} break;
					case INTERM_KEY_CTRL_LEFT:
						if (cursor) {
							--cursor;
							while (cursor && !k_isspace(cmd.str[cursor]))
								--cursor;
							while (cursor && k_isspace(cmd.str[cursor]))
								--cursor;
							if (cursor)
								++cursor;
						} break;
					case INTERM_KEY_RIGHT: if (cursor < cmd.len) ++cursor; break;
					case INTERM_KEY_LEFT: if (cursor) --cursor; break;
					case INTERM_KEY_DEL:
						if (cursor < cmd.len) {
							++cursor;
							interm_delete_char_at_cursor(&cmd, &cursor);
							interm_print_cli(_prompt, error_code, cmd, cursor);
						} break;
				}
			}
			else if (k_isprint(c)) {
				if (cmd.len + r <= sizeof(cmd_buffer)) {
					if (cursor < cmd.len)
						k_memmove(&cmd.str[cursor + 1], &cmd.str[cursor], cmd.len - cursor);
					if (cursor > cmd.len) cursor = cmd.len;
					cmd.str[cursor] = c;
					++cmd.len;
					++cursor;
					interm_print_cli(_prompt, error_code, cmd, cursor);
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
