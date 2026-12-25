#include "libk.h"
#include "libk_sv.h"

void	app_main(t_ksv cmd)
{
	k_printf("%.*s", cmd.len, cmd.str);
}
