#include "MtaSaModernApi.h"

#include <cstdint>

extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_Start(uint32_t* errorOut);
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_Stop();
extern "C" uint32_t MTA_SAMODERN_CALL MtaSaModernGame_GetState();
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_SetPaused(int32_t paused);
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_GetFrameInfo(MtaSaModernFrameInfo* frameOut);

int main()
{
    if (MtaSaModernGame_GetState() != 0u) // DETACHED
        return 1;
    if (MtaSaModernGame_Stop() != MTA_SAMODERN_OK)
        return 2;
    if (MtaSaModernGame_SetPaused(0) != MTA_SAMODERN_NOT_READY)
        return 3;
    if (MtaSaModernGame_SetPaused(2) != MTA_SAMODERN_INVALID_ARGUMENT)
        return 4;
    if (MtaSaModernGame_GetFrameInfo(nullptr) != MTA_SAMODERN_NOT_READY)
        return 5;

    uint32_t error = 0;
    // The test executable has no MTA_SaModern_GetApi host export.
    if (MtaSaModernGame_Start(&error) != MTA_SAMODERN_FAILED)
        return 6;
    if (error != MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND)
        return 7;
    if (MtaSaModernGame_GetState() != 7u) // FAILED
        return 8;
    if (MtaSaModernGame_Stop() != MTA_SAMODERN_OK)
        return 9;
    if (MtaSaModernGame_GetState() != 6u) // STOPPED
        return 10;

    return 0;
}
