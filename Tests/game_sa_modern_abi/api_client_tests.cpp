#include "MtaSaModernApiClient.h"

#include <cstddef>
#include <cstdint>
#include <iostream>

namespace
{
    int g_failures = 0;

#define CHECK(condition) \
    do \
    { \
        if (!(condition)) \
        { \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #condition "\n"; \
            ++g_failures; \
        } \
    } while (false)

    MtaSaModernResult MTA_SAMODERN_CALL GetRuntimeState(void*, uint32_t* stateOut)
    {
        if (stateOut)
            *stateOut = MTA_SAMODERN_STATE_READY;
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetCallbacks(void*, const MtaSaModernCallbacks*, void*)
    {
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetFrameInfo(void*, MtaSaModernFrameInfo* frameOut)
    {
        if (frameOut)
        {
            frameOut->struct_size = sizeof(MtaSaModernFrameInfo);
            frameOut->frame_number = 1;
        }
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL SetWorldPaused(void*, int32_t)
    {
        return MTA_SAMODERN_OK;
    }

    MtaSaModernResult MTA_SAMODERN_CALL GetLocalPlayer(
    void*, MtaSaModernEntityHandle* entityOut)
{
    if (!entityOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    *entityOut = 1;
    return MTA_SAMODERN_OK;
}

MtaSaModernResult MTA_SAMODERN_CALL GetEntityState(
    void*, MtaSaModernEntityHandle, MtaSaModernEntityState* stateOut)
{
    if (!stateOut)
        return MTA_SAMODERN_INVALID_ARGUMENT;
    stateOut->struct_size = static_cast<uint32_t>(sizeof(*stateOut));
    stateOut->kind = MTA_SAMODERN_ENTITY_PED;
    return MTA_SAMODERN_OK;
}

MtaSaModernApi MakeLifecycleApi()
    {
        MtaSaModernApi api{};
        api.struct_size = static_cast<uint32_t>(sizeof(api));
        api.abi_version = MTA_SAMODERN_ABI_VERSION;
        api.capabilities = MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS;
        api.get_runtime_state = &GetRuntimeState;
        api.set_callbacks = &SetCallbacks;
        api.get_frame_info = &GetFrameInfo;
        api.set_world_paused = &SetWorldPaused;
        return api;
    }

    MtaSaModernApi& HostApi()
    {
        static MtaSaModernApi api = MakeLifecycleApi();
        return api;
    }

    void TestValidLifecycleTable()
    {
        const MtaSaModernApi api = MakeLifecycleApi();
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS) == MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestValidLocalPlayerTable()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER;
        api.get_local_player = &GetLocalPlayer;
        api.get_entity_state = &GetEntityState;
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_LOCAL_PLAYER) == MTA_SAMODERN_API_ERROR_NONE);
    }

    void TestRejectsLocalPlayerWithoutStateReader()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER;
        api.get_local_player = &GetLocalPlayer;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestNullTable()
    {
        CHECK(MtaSaModernValidateApi(nullptr, 0) == MTA_SAMODERN_API_ERROR_NULL_TABLE);
    }

    void TestRejectsShortTable()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.struct_size = static_cast<uint32_t>(offsetof(MtaSaModernApi, set_remote_input));
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_STRUCT_TOO_SMALL);
    }

    void TestRejectsAbiMismatch()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.abi_version++;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ABI_MISMATCH);
    }

    void TestRejectsMissingCapability()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_REMOTE_ENTITIES) == MTA_SAMODERN_API_ERROR_CAPABILITY_MISSING);
    }

    void TestRejectsClaimedCapabilityWithoutFunctions()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_LOCAL_PLAYER;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestRejectsEntityCapabilityWithoutCompleteSlots()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.capabilities |= MTA_SAMODERN_CAP_REMOTE_ENTITIES;
        CHECK(MtaSaModernValidateApi(&api, 0) == MTA_SAMODERN_API_ERROR_ENTRY_POINT_MISSING);
    }

    void TestAcceptsAppendedFutureFields()
    {
        MtaSaModernApi api = MakeLifecycleApi();
        api.struct_size += 64;
        CHECK(MtaSaModernValidateApi(&api, MTA_SAMODERN_CAP_LIFECYCLE) == MTA_SAMODERN_API_ERROR_NONE);
    }

#if defined(_WIN32) && defined(_WIN64)
    void TestResolvesExportFromCurrentExecutable()
    {
        MtaSaModernApiError   error = MTA_SAMODERN_API_ERROR_NONE;
        const uint64_t        required = MTA_SAMODERN_CAP_LIFECYCLE | MTA_SAMODERN_CAP_FRAME_CALLBACKS;
        const MtaSaModernApi* api = MtaSaModernLoadApiFromModule(nullptr, required, &error);

        CHECK(api != nullptr);
        CHECK(error == MTA_SAMODERN_API_ERROR_NONE);
        if (api)
        {
            uint32_t state = MTA_SAMODERN_STATE_FAILED;
            CHECK(api->get_runtime_state(api->context, &state) == MTA_SAMODERN_OK);
            CHECK(state == MTA_SAMODERN_STATE_READY);
        }
    }
#endif
}  // namespace

#if defined(_WIN32) && defined(_WIN64)
/* Export a controlled host entry point from this test executable. */
extern "C" __declspec(dllexport) const MtaSaModernApi* MTA_SAMODERN_CALL MTA_SaModern_GetApi(uint32_t requestedAbiVersion, uint32_t callerStructSize)
{
    if (requestedAbiVersion != MTA_SAMODERN_ABI_VERSION || callerStructSize < sizeof(MtaSaModernApi))
        return nullptr;
    return &HostApi();
}
#endif

int main()
{
    static_assert(sizeof(MtaSaModernEntityHandle) == 8, "entity handles must remain 64-bit");
    static_assert(sizeof(MtaSaModernVec3) == 12, "vector layout is part of ABI v1");

    TestValidLifecycleTable();
    TestValidLocalPlayerTable();
    TestRejectsLocalPlayerWithoutStateReader();
    TestNullTable();
    TestRejectsShortTable();
    TestRejectsAbiMismatch();
    TestRejectsMissingCapability();
    TestRejectsClaimedCapabilityWithoutFunctions();
    TestRejectsEntityCapabilityWithoutCompleteSlots();
    TestAcceptsAppendedFutureFields();

#if defined(_WIN32) && defined(_WIN64)
    TestResolvesExportFromCurrentExecutable();
#else
    MtaSaModernApiError loadError = MTA_SAMODERN_API_ERROR_NONE;
    CHECK(MtaSaModernLoadApiFromModule(nullptr, 0, &loadError) == nullptr);
    CHECK(loadError == MTA_SAMODERN_API_ERROR_PLATFORM_UNSUPPORTED);
#endif

    if (g_failures)
    {
        std::cerr << g_failures << " ABI client test(s) failed\n";
        return 1;
    }

    std::cout << "All sa_modern API client tests passed\n";
    return 0;
}
