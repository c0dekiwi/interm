#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <unistd.h>

#include "libk.h"
#include "libk_sv.h"
#include "terminal_mode.h"

#define PROGRAM_PROMPT "\033[32m>\033[0m"
#define PROGRAM_PROMPT_LEN 1

void	app_main(t_ksv cmd);

enum key_code {
	KEY_BCS = 8,
	KEY_ESC = 27,
	KEY_DEL = 127,

	KEY_CTRL_LEFT = 1000,
	KEY_CTRL_RIGHT,
	KEY_UP,
	KEY_DOWN,
	KEY_RIGHT,
	KEY_LEFT,
	KEY_HOME,
	KEY_END,
};

// Used when encountering an escape character
int	get_key(void)
{
	if (!terminal.init)
		return -1;

	char	buffer[512];
	t_ksv	seq = {.str = buffer};

	// Switch to 100ms timeout mode to detect standalone Esc vs Sequences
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
		return KEY_ESC;
	else if (seq.str[0] == '[') {
		if (seq.len == 2) switch (seq.str[1]) {
			case 'A': return KEY_UP;
			case 'B': return KEY_DOWN;
			case 'C': return KEY_RIGHT;
			case 'D': return KEY_LEFT;
			case 'H': return KEY_HOME;
			case 'F': return KEY_END;
		}
		else if (!k_strncmp("[1;5C", seq.str, seq.len))
			return KEY_CTRL_RIGHT;
		else if (!k_strncmp("[1;5D", seq.str, seq.len))
			return KEY_CTRL_LEFT;
		else if (!k_strncmp("[3~", seq.str, seq.len))
			return KEY_DEL;
	}

	for (size_t i = 0; i < seq.len; ++i) {
		if (k_isprint(seq.str[i]))
			k_putchar(seq.str[i]);
		else
			k_printf("\\%#o", seq.str[i]);
	}
	return -1;
}

void	delete_char_at_cursor(t_ksv *cmd, size_t *cursor)
{
	if (!*cursor || !cmd->len)
		return;
	if (*cursor < cmd->len)
		k_memmove(&cmd->str[*cursor - 1], &cmd->str[*cursor], cmd->len - *cursor);
	--(*cursor);
	--cmd->len;
}

#include <signal.h>
static volatile sig_atomic_t	running = 1;
void	handle_signal(int signal)
{
	(void)signal;
	running = 0;
	term_restore();
}

int main(void) {
	struct sigaction	sa = {0};
	sa.sa_handler = handle_signal;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	term_init(STDIN_FILENO);
	term_set_raw();


	char	c;
	char	cmd_buffer[1024];
	t_ksv	cmd = {.str = cmd_buffer};
	size_t	cursor = 0;

	k_printf(PROGRAM_PROMPT" ");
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
						k_putnstr("\033[H\033[J", sizeof("\033[H\033[J"));
					}
					else {
						term_restore();
						app_main(cmd);
						term_set_raw();
						k_putnstr("\r\n", 2);
					}
					cursor = 0;
					cmd.len = 0;
				}
				else
					k_putnstr("\r\n", 2);
				k_putnstr(PROGRAM_PROMPT" ", sizeof(PROGRAM_PROMPT) + 1);
			}

			else if (c == 0x7f || c == 0x08) {
				if (cursor && cmd.len) {
					delete_char_at_cursor(&cmd, &cursor);
					k_printf("\r"PROGRAM_PROMPT" %.*s\033[K\033[%dG",
						cmd.len, cmd.str, cursor + PROGRAM_PROMPT_LEN + 2);
				}
			}

			else if (c == '\033') {
				int key = get_key();
				switch (key) {
					case KEY_END:
					case KEY_UP:
						cursor = cmd.len;
						break;
					case KEY_HOME:
					case KEY_DOWN:
						cursor = 0;
						break;
					case KEY_CTRL_RIGHT:
						if (cursor < cmd.len) {
							while (cursor < cmd.len && k_isspace(cmd.str[cursor]))
								++cursor;
							while (cursor < cmd.len && !k_isspace(cmd.str[cursor]))
								++cursor;
						}
						break;
					case KEY_CTRL_LEFT:
						if (cursor) {
							--cursor;
							while (cursor && !k_isspace(cmd.str[cursor]))
								--cursor;
							while (cursor && k_isspace(cmd.str[cursor]))
								--cursor;
							if (cursor)
								++cursor;
						}
						break;
					case KEY_RIGHT:
						if (cursor < cmd.len)
							++cursor;
						break;
					case KEY_LEFT:
						if (cursor)
							--cursor;
						break;
					case KEY_DEL:
						if (cursor < cmd.len) {
							++cursor;
							delete_char_at_cursor(&cmd, &cursor);
							k_printf("\r"PROGRAM_PROMPT" %.*s\033[K", cmd.len, cmd.str);
						}
						break;
					default:
						//k_printf("[%d]", key);
						break;
				}
				k_printf("\033[%dG", cursor + PROGRAM_PROMPT_LEN + 2);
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
					k_printf("\r"PROGRAM_PROMPT" %.*s\033[K\033[%dG",
						cmd.len, cmd.str, cursor + PROGRAM_PROMPT_LEN + 2);
				}
			}
		}
	}
	k_printf("\033[G\033[K");


	term_restore();
	return 0;
}
