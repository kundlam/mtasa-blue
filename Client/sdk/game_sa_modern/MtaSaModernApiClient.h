/*
 * MTA-side loader and validator for the sa_modern host ABI.
 *
 * This is consumer-side code. It does not implement the host export; sa_modern
 * must still provide MTA_SaModern_GetApi from its executable.
 */
#pragma once

#include <stdint.h>
#include "MtaSaModernApi.h"

enum MtaSaModernApiError
{
    MTA_SAMODERN_API_ERROR_NONE = 0,
    MTA_SAMODERN_API_ERROR_NULL_TABLE,
    MTA_SAMODERN_API_ERROR_STRUCT_TOO_SMALL,
    MTA_SAMODERN_API_ERROR_ABI_MISMATCH,
    MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING,
    MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING,
    MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND,
    MTA_SAMODERN_API_ERROR_HOST_REJECTED,
    MTA_SAMODERN_API_ERROR_PLATFORM_UNSUPPORTED
};

/*
 * Validate a table returned by MTA_SaModern_GetApi before retaining or calling
 * it. Unknown capability bits and appended fields are intentionally tolerated
 * so a newer host can remain compatible with an older consumer.
 */
MtaSaModernApiError MtaSaModernValidateApi(
    const MtaSaModernApi* api,
    uint64_t requiredCapabilities);

const char* MtaSaModernApiErrorString(MtaSaModernApiError error);

/*
 * Resolve MTA_SaModern_GetApi from a module and request ABI v1. Pass nullptr to
 * inspect the current process executable (the intended sa_modern deployment).
 * The returned table is owned by the host and remains valid until host shutdown.
 */
const MtaSaModernApi* MtaSaModernLoadApiFromModule(
    void* hostModule,
    uint64_t requiredCapabilities,
    MtaSaModernApiError* errorOut);
