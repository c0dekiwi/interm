#include "libk.h"
#include "libk_sv.h"
#define INTERM_IMPLEMENTATION
#include "interm.h"

int	app_main(size_t ac, char **av)
{
	k_printf("%zu\n", ac);
	for (size_t i = 0; i < ac; ++i) {
		k_printf("[%s]", av[i]);
	}
//	k_printf("\n");

//	char	rbuffer[128];
//	t_interm_prompt p = {
//		.cstr = av[0],
//		.no_err_indicator = true,
//		.once = true,
//		.rbuffer = rbuffer,
//		.rbuffer_size = sizeof(rbuffer),
//	};

//	interm_prompter(p, app_main, NULL);

//	k_printf("%s\n", av[0]);
//	k_printf("%s\n", rbuffer);
	return 0;
}

int	main(void)
{
	char	rbuffer[1024]; (void)rbuffer;
	t_interm_prompt p = {
		.cstr = "InTerm",
//		.no_parsing = true,
//		.no_err_indicator = true,
//		.once = true,
//		.rbuffer = rbuffer,
//		.rbuffer_size = sizeof(rbuffer),
	};
	// init
	interm_prompter(p, app_main, NULL); // call interm
//	k_printf("%s\n", rbuffer);
	// cleanup
	return 0;
}
