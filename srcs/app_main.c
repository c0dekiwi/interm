#include "libk.h"
#include "libk_sv.h"
#define INTERM_IMPLEMENTATION
#include "interm.h"

int	app_main(t_ksv cmd)
{
//	k_printf("%.*s", cmd.len, cmd.str);
//
//	return !(cmd.len && cmd.str[0] != 'e');

	cmd.str[cmd.len] = 0;
	t_interm_prompt p = {
		.cstr = cmd.str,
		.length = cmd.len
	};
	// init
	interm_prompter(p, app_main, NULL); // call interm
	// cleanup
	return 0;
}

int	main(void)
{
	t_interm_prompt p = {
		.cstr = "my prompt",
		.length = 9
	};
	// init
	interm_prompter(p, app_main, NULL); // call interm
	// cleanup
	return 0;
}
