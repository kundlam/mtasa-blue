#include "MtaSaModernApi.h"

#include <cassert>
#include <cstdint>

extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_Start(uint32_t* errorOut);
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_Stop();
extern "C" uint32_t MTA_SAMODERN_CALL MtaSaModernGame_GetState();
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_SetPaused(int32_t paused);
extern "C" int32_t MTA_SAMODERN_CALL MtaSaModernGame_GetFrameInfo(MtaSaModernFrameInfo* frameOut);

int main()
{
    assert(MtaSaModernGame_GetState() == 0u); // DETACHED
    assert(MtaSaModernGame_Stop() == MTA_SAMODERN_OK);
    assert(MtaSaModernGame_SetPaused(0) == MTA_SAMODERN_NOT_READY);
    assert(MtaSaModernGame_SetPaused(2) == MTA_SAMODERN_INVALID_ARGUMENT);
    assert(MtaSaModernGame_GetFrameInfo(nullptr) == MTA_SAMODERN_NOT_READY);

    uint32_t error = 0;
    // The test executable has no MTA_SaModern_GetApi host export.
    assert(MtaSaModernGame_Start(&error) == MTA_SAMODERN_FAILED);
    assert(error == MTA_SAMODERN_API_ERROR_EXPORT_NOT_FOUND);
    assert(MtaSaModernGame_GetState() == 7u); // FAILED
    assert(MtaSaModernGame_Stop() == MTA_SAMODERN_OK);
    assert(MtaSaModernGame_GetState() == 6u); // STOPPED
    return 0;
}
