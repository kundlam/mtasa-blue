# sa_modern: local-player ownership and the MTA adapter

This document records the ownership semantics the modern x64 adapter must preserve. The current host API exposes a generation-checked player handle, a read-only snapshot, basic local-player mutation, non-blocking model streaming, balanced model-reference leases and native local-player ped-model assignment. The MTA CPlayerPed/CClientPed adapter and multiplayer player ownership are still not implemented.

## What the retail x86 adapter actually does

The current MTA game adapter does not spawn a second local player:

1. CGameSA::InitLocalPlayer(CClientPed*) asks CPoolsSA for the native player ped at game reference 1.
2. It calls CPoolsSA::AddPed(pClientPed, pInterface) with that existing native ped interface. The pool maps its existing ped slot to an MTA wrapper and the CClientPed.
3. If the pool does not already have a wrapper, CPoolsSA::AddPed creates CPlayerPedSA(pInterface). That constructor wraps the existing object, sets m_bIsLocal = true and DoNotRemoveFromGame = true, and points its player-data view at the native player's existing data. It does not allocate or construct a second game ped.
4. CClientPed::_CreateLocalModel() calls InitLocalPlayer(this), obtains the wrapper from pool reference 1, keeps the task manager, stores its own pointer, takes a model reference and applies the selected player model/state.
5. CClientPed::_DestroyLocalModel() invalidates the MTA client-entity mapping, restores the native player to its default state/model, releases MTA's model reference, and clears its wrapper/task-manager pointers. It deliberately does not destroy the game's native local player.

The implementation is visible in Client/game_sa/CGameSA.cpp, Client/game_sa/CPoolsSA.cpp, Client/game_sa/CPlayerPedSA.cpp, and Client/mods/deathmatch/logic/CClientPed.cpp.

## Modern x64 equivalent

The new host boundary must preserve the same ownership rule without exporting an engine pointer:

- get_local_player returns an opaque, generation-checked 64-bit handle.
- get_entity_state reads the current player state through that handle.
- The handle is invalidated on native CPlayerPed destruction, restart and engine shutdown. A pointer address reused by a later ped must not revive the old handle.
- The MTA-side MtaSaModernGameApi wrapper owns only the API table pointer and scalar handle values. It never stores or returns CPlayerPed*, CPed*, CEntity* or RenderWare objects.
- The future x64 game adapter must create an MTA-side CPlayerPed implementation that delegates to the host API. It must not reuse CPlayerPedSA, CPedSA or any CPedSAInterface layout: those are coupled to the retail 32-bit engine and its fixed-address implementation.
- On CClientPed::_DestroyLocalModel() the adapter must detach the MTA client entity and release model references, but it must not delete the native game player. On full game shutdown, the host lifecycle callback invalidates the handle before native player destruction.

## Required API work before the full local-player adapter

The current ABI supports read-only local-player state, basic position/heading, velocity, health/armour, visibility and collision mutation, non-blocking DFF model requests, balanced model-reference leases and a native local-player ped-model assignment operation. The host setter assigns only a loaded PED clump using the matching lease; it rejects vehicle occupants. The MTA CClientPed adapter still needs to call this safely and coordinate model changes, state restoration and lease release. The following operations are still missing:

1. **MTA model lifecycle integration.** The native host provides set_local_player_model with a matching model-reference lease and verifies the new ped clump. The MTA CClientPed/_CreateLocalModel/_DestroyLocalModel path still needs to call it, keep the new lease while the skin is active, release the previous lease only after a successful swap, and restore the intended default model on detach/reconnect. The host setter rejects swaps while the player is in a vehicle until occupant/seat relinking is implemented.
2. **Player state and tasks.** The adapter needs supported task-manager, weapon, animation, clothes and player-data operations used by CClientPed.
3. **Vehicle occupancy.** Enter/exit, vehicle seat and occupant links must be synchronized by engine operations, not just by copying a transform.
4. **Lifecycle.** Handle invalidation and model reference release must be balanced across model changes, respawns, reconnects and shutdown.

The adapter should advertise only the subset for which every required operation exists. Until then, MTA's local-player and remote-player subsystems must stay disabled rather than receive success-shaped placeholders.

## Current milestone

Implemented: versioned host export, game-thread lifecycle/frame callbacks, pause control, generation-checked local-player handle/snapshot, local-player position/heading/velocity/health/armour/visibility/collision setters, non-blocking DFF streaming, balanced native model-reference leases, native local-player ped-model assignment with lease protection, and an MTA-side typed consumer wrapper.

Not implemented: concrete CPlayerPed / CPed adapter, CClientPed skin/model lifecycle integration, task/weapon/clothes/animation synchronization, vehicle occupancy synchronization/relinking, remote entities and network synchronization. No playable x64 MTA client is available yet.
