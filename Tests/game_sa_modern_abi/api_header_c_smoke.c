#include "MtaSaModernApi.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(MtaSaModernEntityHandle) == 8, "entity handle must be 64-bit");
_Static_assert(sizeof(MtaSaModernVec3) == 12, "vector layout mismatch");
_Static_assert(offsetof(MtaSaModernApi, abi_version) == sizeof(uint32_t), "ABI header order changed");

int main(void)
{
    MtaSaModernApi api = {0};
    api.struct_size = (uint32_t)sizeof(api);
    api.abi_version = MTA_SAMODERN_ABI_VERSION;
    return api.abi_version == 1u ? 0 : 1;
}
