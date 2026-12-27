#include "libk.h"
#include "libk_sv.h"
#include "interm.h"

int	app_main(t_ksv cmd)
{
	k_printf("%.*s", cmd.len, cmd.str);

	return !(cmd.len && cmd.str[0] != 'e');
}

int	main(void)
{
	// init
	interm_prompter(NULL); // call interm
	// cleanup
	return 0;
}
