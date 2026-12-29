# sa_modern MTA host API

This folder contains the versioned C ABI shared between the sa_modern game executable and the x64 MTA game adapter.

- MtaSaModernApi.h defines ABI version 1 and the initial lifecycle, frame, local-player, entity, streaming and input function table.
- MtaSaModernApiClient.h/.cpp implements the MTA-side export resolver and defensive API-table validator. It can resolve MTA_SaModern_GetApi from the current process executable or an explicitly supplied Windows module handle.
- MtaSaModernGameApi.h/.cpp is the typed consumer wrapper used by the future game adapter. It exposes runtime state, callback registration, frame info, pause, local-player handles/snapshots and setters, non-blocking model requests/status queries, balanced model-reference leases, and the leased SetLocalPlayerModel operation without exposing raw engine pointers.
- MtaSaModernGameSession.h/.cpp owns a process-level host session: it resolves/binds the current-process export, registers lifecycle/frame observers, tracks session state, and detaches callbacks on the game thread. The reserved before-render observer is rejected until the host exposes a verified renderer-neutral callback. The owner must call Stop() on the game thread before module destruction; the destructor fails fast rather than leaving a dangling host callback. It is not a CGame implementation and does not embed MTA Core by itself.
- premake5.lua defines an x64-Windows-only static library target, included in the main MTA workspace, so the resolver is compiled by the real Windows x64 Premake build. It is not linked into Client Core yet.
- `Client/game_sa_modern` is the first Windows x64 shared-module bootstrap. It exports explicit Start/Stop/state/pause/frame-info functions and owns `MtaSaModernGameSession`; it is not loaded by the launcher yet and is not a `CGame` implementation.
- The host implementation is committed in the companion fork at `kundlam/sa_modern`, branch `dev/mta-x64-host-api`: it exports MTA_SaModern_GetApi and implements lifecycle/frame callbacks, main-thread pause, local-player snapshots and mutation, non-blocking DFF streaming, and model-reference leases backed by native model/TXD refcounts. Remote entity creation/mutation and remote input remain unavailable. Native local-player ped-model assignment is implemented by the host but is not yet called from MTA CClientPed.
- No MTA CGame/CClientPed implementation consumes the session yet. This is the host connection/bootstrap layer, not a game adapter and not a playable client.

## ABI rules

1. Keep the interface C-compatible. Do not expose C++ classes, STL types, RenderWare structures or raw pointers to game entities.
2. Append fields to MtaSaModernApi only. Do not reorder or change existing fields once an implementation ships.
3. Check both abi_version and struct_size before calling a field. The MTA-side validator does this before reading capability function slots.
4. Use fixed-width integer types and opaque 64-bit entity handles.
5. Engine mutations must run on the game main thread. Off-thread calls must return MTA_SAMODERN_WRONG_THREAD unless a function is explicitly documented as thread-safe.
6. Unsupported operations must return MTA_SAMODERN_UNSUPPORTED; they must never report success without applying the operation.
7. Callbacks are invoked by the engine on documented lifecycle points. Registration, replacement and teardown must be safe against shutdown and re-entrancy.
8. Handles must become invalid when the entity is destroyed. Reused engine slots must not accidentally validate stale handles; use a generation component internally.

## Consumer validation

Before retaining a host table, call MtaSaModernLoadApiFromModule. Passing nullptr as the module handle resolves the export from the current process executable, which is the intended deployment when the MTA Core is embedded into sa_modern.

The validator rejects a null or header-truncated table, ABI mismatch, missing required capabilities, or a host that advertises a capability without providing its mandatory function slots. The streaming capability requires both request_model and is_model_loaded. MODEL_REFERENCES additionally requires both streaming slots and the acquire_model_reference/release_model_reference pair. LOCAL_PLAYER_MODEL_ASSIGNMENT requires LOCAL_PLAYER, STREAMING and MODEL_REFERENCES plus set_local_player_model. It checks struct_size before reading optional function slots, so older ABI v1 hosts can still provide their earlier capabilities to a newer consumer. Appended fields and unknown future capability bits are tolerated.

## Tests

A standalone CMake test project is in Tests/game_sa_modern_abi. It verifies C11 header compatibility, ABI layout assumptions, version/size checks, required capabilities, capability/function-slot consistency, and the typed consumer wrapper's lifecycle/frame/pause/local-player snapshot/mutation, streaming model-reference lease calls, lease-backed local-player model assignment, and session lifecycle/frame callback forwarding. The Windows x64 workflow runs these tests when the bridge SDK or tests change.

Port planning: see [the source-derived CGame and ped adapter matrix](../../../docs/SA_MODERN_CGAME_PORT_MATRIX.md) for all 137 CGame methods and the 171-slot CPlayerPed inheritance chain, [the deathmatch bootstrap audit](../../../docs/SA_MODERN_DEATHMATCH_BOOTSTRAP.md) for constructor-time engine/GUI/network dependencies, and [the Core embedding audit](../../../docs/SA_MODERN_CORE_EMBEDDING.md) for the actual Core initialization, D3D9 and shutdown blockers.

## Next implementation steps

1. Add the x64 `game_sa_modern` MTA game module. Resolve the host export and implement the lifecycle/timing/pause subset of the MTA `CGame` interface.
2. Embed MTA Core into the sa_modern process with explicit startup, shutdown and restart ordering; keep the retail x86 launcher/injection path separate.
3. Wire the host's local-player snapshot, mutation, streaming, model-reference and model-assignment calls into an MTA-side `CPlayerPed/CPed` adapter and the existing `CClientPed::_CreateLocalModel/_DestroyLocalModel` lifecycle. Retain the active skin lease and release the old lease only after a successful swap.
4. Add the missing task manager, weapon, clothes, animation and vehicle occupancy operations before enabling those CClientPed paths.
5. Implement remote ped/vehicle/object handles and networking/resource synchronization, then replace retail absolute-address hooks with sa_modern callbacks.
