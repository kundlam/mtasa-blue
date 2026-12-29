#pragma once

#include "MtaSaModernControlComposer.h"
#include "MtaSaModernGameModuleClient.h"

/*
 * Converts the host's opaque local-player handle/state into the small,
 * engine-independent context consumed by MtaSaModernControlComposer.
 * Gameplay/frontend state remains an MTA-owned input to this query.
 */
class MtaSaModernLocalPlayerContext
{
public:
    static MtaSaModernResult Read(
        const MtaSaModernGameModuleClient& client,
        bool gameplayActive,
        MtaSaModernControlComposer::Context& context) noexcept
    {
        context = {};
        context.gameplayActive = gameplayActive;

        if (!gameplayActive)
            return MTA_SAMODERN_OK;
        if (!client.IsBound())
            return MTA_SAMODERN_NOT_READY;
        if (!client.HasCapability(MTA_SAMODERN_CAP_LOCAL_PLAYER))
            return MTA_SAMODERN_UNSUPPORTED;

        MtaSaModernEntityHandle player = MTA_SAMODERN_INVALID_ENTITY;
        MtaSaModernResult result = client.GetLocalPlayer(&player);
        if (result != MTA_SAMODERN_OK)
            return result;
        if (player == MTA_SAMODERN_INVALID_ENTITY)
            return MTA_SAMODERN_OK;

        MtaSaModernEntityState state{};
        state.struct_size = sizeof(state);
        result = client.GetEntityState(player, &state);
        if (result != MTA_SAMODERN_OK)
            return result;

        context.hasLocalPlayer = true;
        context.entityFlags = state.flags;
        return MTA_SAMODERN_OK;
    }
};
