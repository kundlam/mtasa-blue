/*
 * First loadable x64 module for the sa_modern host bridge.
 *
 * This is deliberately a bootstrap boundary, not a CGame implementation.
 * All exported operations are explicit so the future Core loader can start
 * and stop the session on the engine's game thread.
 */
#include "../sdk/game_sa_modern/MtaSaModernGameSession.h"

#include <cstdint>

#if defined(_WIN32)
#  define MTA_SAMODERN_MODULE_EXPORT extern "C" __declspec(dllexport)
#else
#  define MTA_SAMODERN_MODULE_EXPORT extern "C"
#endif

namespace
{
    MtaSaModernGameSession g_session;
}

MTA_SAMODERN_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_Start(uint32_t* errorOut)
{
    if (g_session.IsAttached())
        return MTA_SAMODERN_INVALID_ARGUMENT;

    MtaSaModernApiError error = MTA_SAMODERN_API_ERROR_NONE;
    constexpr uint64_t required =
        MTA_SAMODERN_CAP_LIFECYCLE |
        MTA_SAMODERN_CAP_FRAME_CALLBACKS;

    const bool started = g_session.StartFromCurrentProcess(
        required, nullptr, nullptr, &error);

    if (errorOut)
        *errorOut = static_cast<uint32_t>(error);

    return started ? MTA_SAMODERN_OK : MTA_SAMODERN_FAILED;
}

MTA_SAMODERN_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_Stop()
{
    return g_session.Stop();
}

MTA_SAMODERN_MODULE_EXPORT uint32_t MTA_SAMODERN_CALL
MtaSaModernGame_GetState()
{
    return static_cast<uint32_t>(g_session.GetState());
}

MTA_SAMODERN_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_SetPaused(int32_t paused)
{
    if (paused != 0 && paused != 1)
        return MTA_SAMODERN_INVALID_ARGUMENT;

    if (!g_session.IsAttached())
        return MTA_SAMODERN_NOT_READY;

    return g_session.GetApi().SetWorldPaused(paused != 0);
}

MTA_SAMODERN_MODULE_EXPORT int32_t MTA_SAMODERN_CALL
MtaSaModernGame_GetFrameInfo(MtaSaModernFrameInfo* frameOut)
{
    if (!g_session.IsAttached())
        return MTA_SAMODERN_NOT_READY;

    return g_session.GetApi().GetFrameInfo(frameOut);
}
