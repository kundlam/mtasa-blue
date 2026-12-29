# sa_modern host-side integration map

Status: initial host implementation committed to `kundlam/sa_modern` branch `dev/mta-x64-host-api`, with a shared C ABI, lifecycle/frame callbacks, main-thread pause, local-player snapshots/mutation, DFF streaming and model-reference leases. The MTA-side resolver/validator, typed `MtaSaModernGameApi` consumer wrapper, ABI tests and Windows x64 Premake SDK target are committed in this repository. The original x86 MTA local-player ownership path has been audited and documented; there is still no modern CPlayerPed/CPed adapter, embedded MTA Core or playable client. Cross-repository build and latest wrapper tests are queued or pending.

## Verified host lifecycle seams

The current sa_modern source already embeds gtasamf using a versioned C ABI. That is a useful implementation precedent, but the MTA API remains separate and must not reuse gtasamf's modding API as if it were the engine SDK.

| sa_modern source | Existing behaviour | MTA bridge use |
|---|---|---|
| `src/Game/win/osw.cpp::WinMain` | Starts gtasamf after `isAlreadyRunning()` and before `RsEventHandler(rsINITIALIZE)`; now also captures the MTA host thread and shuts down the host on early exits and normal exit. | Process-lifetime host API table is exported as `MTA_SaModern_GetApi`; MTA Core is not yet loaded. |
| `src/Game/Core/Game.cpp::CGame::Process` | Calls `gtasamf_embed_frame()` at the start of each game frame, before `CPad::UpdatePads()`; now calls `MtaSaModernHostOnFrameBegin()` at the same seam. | First process frame marks the engine `READY`; subsequent calls update the frame snapshot and call registered MTA frame-begin callbacks. |
| `src/Game/Core/Game.cpp::CGame::Shutdown` | Calls `gtasamf_embed_game_end()` at shutdown; now calls `MtaSaModernHostOnEngineShutdown()` before world teardown. | MTA shutdown callback is delivered before engine-owned objects are invalidated. |
| `src/Game/Core/Game.cpp::CGame::ShutDownForRestart` | Sends the gtasamf game-end notification before restart teardown; now invalidates the exposed local-player handle. | Stale local-player handles do not survive a world restart. |
| `src/Game/Core/Main.cpp` | Draws the HUD and owns the central game rendering flow. | Add a renderer callback only after selecting an exact safe render phase; do not assume the D3D9-only MTA hooks apply to Vulkan. |
| `src/Game/Core/Timer.h` / `.cpp` | Exposes frame counter, game clocks, elapsed milliseconds and time-step values. | Populate frame number, game delta and elapsed time without exposing CTimer or other C++ types across the ABI. |

## Bootstrap sequence

1. The executable starts and resolves its data/user paths through the existing Windows startup.
2. The executable-owned MTA API table becomes available from `MTA_SaModern_GetApi`; its initial state is `STARTING`.
3. The first `CGame::Process` call marks the host `READY` after game initialization and before the normal frame body. The next state is `RUNNING`.
4. The future MTA Core module will resolve the export using `MtaSaModernLoadApiFromModule(nullptr, ...)` and register callbacks through `set_callbacks`.
5. Each `CGame::Process` frame updates the snapshot and invokes the registered frame-begin callback on the game thread.
6. The current local-player functions return generation-checked handles and vehicle-aware snapshots. Basic position/heading, velocity, health/armour, visibility and collision setters mutate only the native local player. The lease-backed model-assignment call can replace the native local player's ped model when the player is on foot; it does not spawn a second ped or enable multiplayer player synchronization.
7. Shutdown and restart paths invalidate handles and notify registered consumers before engine objects are destroyed; Core shutdown ordering is still to be implemented.

The current engine-ready point is the first `CGame::Process` call, after the game's initialization path has completed. The host API exists earlier in `WinMain`, but reports `READY` only at that first game-frame boundary.

## MTA adapter scope

The current MTA SDK contract in `Client/sdk/game/CGame.h` contains 137 pure virtual methods. The inherited ped hierarchy is also substantial: `CPed.h` declares 80 pure virtual methods and `CPlayerPed.h` adds 6 of its own (in addition to inherited methods). A concrete `CGame` adapter must implement the full vtable even if the first runtime milestone supports only a subset. A local-player wrapper therefore needs a real CPed/CPlayerPed implementation, not just a handle-forwarding shell. Returning success from empty stubs would make the client appear initialized while leaving gameplay calls unsupported; the adapter must instead return explicit failure/default behaviour and gate dependent MTA subsystems until their operations exist.

The current Premake layout is also explicit: the root workspace offers an x64 platform, but `Client/core`, `Client/game_sa`, `Client/multiplayer_sa`, `Client/loader` and `Client/mods/deathmatch` mark non-x86 builds as `ExcludeFromBuild`. `Client/sdk` itself is excluded from build as a header-only project. Enabling the platform selector alone therefore does not produce an x64 MTA client. The bridge work needs a new x64 game adapter target and a separate, carefully scoped Core port; the retail game adapter must remain x86-only.

The adapter should be introduced in stages: (1) prove that the x64 game module loads and resolves the host ABI; (2) implement lifecycle, timing and pause/state calls; (3) build a native-player wrapper that preserves the existing GTA player object and the x86 MTA ownership semantics; (4) wire the implemented model streaming, model-reference lease and local-player assignment APIs into CClientPed, then implement the task, weapon, clothes and animation operations that are still missing; (5) add remote ped/vehicle/object operations; (6) enable MTA subsystems only as their dependencies are genuinely supported. Multiplayer hooks that assume retail absolute addresses must be replaced with host callbacks, not re-enabled on x64.

## First supported capability set

The host currently advertises only capabilities with real implementations. The MTA-side `MtaSaModernGameApi` wrapper binds the table and exposes typed methods for runtime state, callbacks, frame info, pause, local-player snapshots/mutations, streaming and model leases:

- `LIFECYCLE`: runtime state, callback registration and world pause contract.
- `FRAME_CALLBACKS`: frame information and frame callbacks.
- `LOCAL_PLAYER` (read-only): generation-checked local-player handle and world-state snapshot. Handles are invalidated on ped destruction, game restart and engine shutdown.
- `LOCAL_PLAYER_MUTATION`: position/heading, velocity, health/armour, visibility and collision setters for that local-player handle.
- `STREAMING`: non-blocking DFF model requests and loaded-state queries. A request alone does not pin a model or assign it to the ped.
- `MODEL_REFERENCES`: lease-based native model/TXD `AddRef/RemoveRef` ownership through unique opaque tokens. Duplicate/unknown release tokens are rejected; a token bound to the current local-player model returns `IN_USE` until a later model swap or player invalidation.
- `LOCAL_PLAYER_MODEL_ASSIGNMENT`: assign a loaded `MI_TYPE_PED` clump to the native local player using a matching active model-reference lease. It is rejected while the player is in a vehicle. This is a host operation only; the MTA CClientPed adapter does not call it yet. Custom archives and remote entities remain unavailable.
- `MODEL_REFERENCES`: lease-based native model/TXD `AddRef/RemoveRef` ownership through unique opaque tokens. Duplicate/unknown release tokens are rejected, and outstanding leases are released during engine shutdown. Model assignment, custom archives and remote entities are still unavailable.

Remote entity creation/mutation and remote input remain unavailable until each operation has a real implementation and tests. In particular, never report success from a placeholder that does not mutate the game.

## ABI and threading rules

- The export has C linkage and the exact symbol `MTA_SaModern_GetApi`; Windows x64 calling convention is explicit in the shared header.
- Return a stable, process-lifetime API table. The table and every function pointer remain valid until the host's shutdown callback completes.
- Validate `requested_abi_version` and `caller_struct_size`; never read beyond a caller-provided structure size.
- Game mutations and lifecycle/frame callbacks run on the game main thread unless an individual API entry is documented otherwise.
- The host owns the engine objects. The MTA side receives opaque 64-bit handles only, never raw `CEntity*`, `CPed*`, RenderWare pointers or C++ class instances.
- Entity handles must include generation checking to prevent a recycled pool slot from reviving a stale MTA handle.
- Register, replace and unregister callbacks with defined re-entrancy and shutdown behaviour.
- The MTA API's error codes are meaningful: unsupported work must return `MTA_SAMODERN_UNSUPPORTED`, a wrong-thread call must return `MTA_SAMODERN_WRONG_THREAD`.

## Why this has not been committed to sa_modern

The upstream `Almamu/sa_modern` repository remains untouched. The initial host implementation is committed to the user's fork `kundlam/sa_modern` on `dev/mta-x64-host-api` and is tracked in draft PR #1. The MTA-side consumer code and tests are committed to `kundlam/mtasa-blue` on `dev/x64-client-port`. The two sides are connected by the shared header and a cross-repository Windows x64 build workflow; CI has not yet been confirmed green.
