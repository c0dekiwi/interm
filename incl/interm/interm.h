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

#endif // INTERM_H
