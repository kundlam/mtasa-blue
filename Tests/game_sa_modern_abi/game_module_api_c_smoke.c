#include "MtaSaModernGameModuleApi.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(MtaSaModernGameModuleApi) >=
                   offsetof(MtaSaModernGameModuleApi, get_local_player),
               "module API prefix layout mismatch");
_Static_assert(offsetof(MtaSaModernGameModuleApi, abi_version) == sizeof(uint32_t),
               "module API header order changed");

int main(void)
{
    MtaSaModernGameModuleApi api = {0};
    api.struct_size = (uint32_t)sizeof(api);
    api.abi_version = MTA_SAMODERN_GAME_MODULE_ABI_VERSION;
    return api.abi_version == 1u ? 0 : 1;
}
