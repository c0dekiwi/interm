#ifndef INTERM_H
#define INTERM_H

typedef struct interm_prompt {
	// The string to print as prompt.
	char	*cstr;

	// The length of the string after being stripped of all escape sequences.
	// This is used to place the cursor at the right position in the terminal.
	size_t	length;

	// If true, the colored error indicator (this one: >) will not appear in the prompt.
	bool	prevent_default;
}	t_interm_prompt;

int interm_prompter(t_interm_prompt _prompt, int (*_app_main)(t_ksv), void (*_signal_callback)(int));

#endif // INTERM_H
