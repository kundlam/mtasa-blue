# x64 CGame adapter architecture

## Verified constraints

- `Client/sdk/game/CGame.h` currently declares 137 pure virtual methods. The interface combines engine services, game lifecycle/time, player and world operations, rendering/audio, streaming, configuration, and MTA-specific hooks.
- `Client/core/CCore.cpp::CreateGame` currently loads the `game_sa` module and resolves `GetGameInterface`. The current startup path assumes the retail game adapter.
- `Client/game_sa/CGameSA.cpp` constructs wrappers around retail San Andreas globals and fixed addresses (for example the player info, camera, pad, weapon table, and game managers). That implementation is not a safe x64 backend and must not be reused by the modern adapter.
- `Client/game_sa_modern` now exports a versioned `MtaSaModernGame_GetApi` table for lifecycle, frame, local-player, mutation, streaming, and model-reference calls. It remains a narrow runtime bridge, not a `CGame` implementation.
- The current host ABI provides lifecycle/frame callbacks, pause, local-player snapshots/mutation, model streaming and leased model/TXD references. Remote entity creation/mutation and remote input are not yet available.

## Architectural decision

Do not generate a 137-method class filled with empty methods, fake pointers, or success-shaped defaults. Such a class would satisfy the compiler while allowing existing Core and module code to dereference unsupported services or silently corrupt game state.

The x64 path needs an explicit capability boundary between the generic MTA Core and engine-specific services:

1. Keep the existing x86 `CGame` / `CGameSA` path unchanged.
2. Introduce a modern runtime contract for the small set of services required by the first x64 vertical slice: lifecycle, frame timing, pause, local-player state/mutation, model streaming/leases, and shutdown.
3. Make the Core select the runtime backend at module creation time, rather than loading `game_sa` on x64.
4. Migrate Core and dependent modules to request only the service interfaces they actually need. Do not expose unsupported legacy services as valid pointers.
5. For each legacy operation, record one of: implemented by the host ABI, implemented in the MTA x64 layer, deliberately unavailable with a checked error, or not yet migrated. A caller must not treat an unavailable operation as success.
6. Expand the C ABI only when the host can provide a stable, versioned, ownership-safe implementation. Continue to pass fixed-width C data and opaque handles only; never pass C++ engine objects or raw RenderWare pointers across the DLL boundary.

## First vertical slice

The first milestone should prove a real x64 Core lifecycle without claiming multiplayer readiness:

- Read both module-session lifecycle state and the underlying host runtime state; these are distinct state machines and must not be conflated.
- Load the x64 game module from the Core.
- Attach to the host API and validate ABI version, structure sizes, and required capabilities.
- Receive engine-ready, frame-begin, before-render, and shutdown callbacks on the game thread.
- Read frame timing and pause/unpause through the host API.
- Resolve the local-player handle and read/write only the operations currently supported by the host.
- Acquire and release model references with deterministic ownership.
- Tear down callbacks before unloading the module.
- Keep network/entity replication disabled until remote entities, remote input, and their lifetime rules are implemented.

## Migration inventory

The 137-method interface naturally separates into these groups:

- Engine service accessors: pools, player info, radar, clock, checkpoints, world, camera, pad, audio, stats, tasks, settings, RenderWare, animation, streaming, FX, water, weapons, collision, renderer, and related managers.
- Runtime and lifecycle: system time/frame counter, menu state, start, system state, pause, time scale, FPS/time-step, initialize/reset/terminate.
- Player/world operations: local-player initialization, gravity, game speed, minute duration, blur, ped context, world removal/restoration.
- Game-specific settings: cheats and world-special-property toggles.
- Rendering and asset operations: weapon rendering, shader replacement statistics, model LOD/flags/times, alpha transparency, VSync, asynchronous loading and IPL restream.
- Extension hooks and IDs: weapon/task callbacks, object-group properties, file-ID ranges, validation/checks, and building-pool sizing.

This grouping is an implementation inventory, not a claim that all groups are supported by the current ABI. Each method still needs a caller audit before it can be migrated safely.

## Acceptance criteria

- The x64 build never compiles or links the retail `CGameSA` implementation.
- The x86 build and its `game_sa` module remain unchanged.
- No unsupported getter returns a fabricated non-null object.
- No unsupported mutator silently reports success.
- Module unload is impossible while host callbacks remain registered.
- The first vertical slice has automated ABI/lifecycle tests and a live Windows x64 smoke test against the actual host executable.

## Newly verified Core build gate

The current Premake project explicitly excludes `Client/core` for every architecture other than x86 (`filter "architecture:not x86" / ExcludeFromBuild`). The Core project therefore does not currently produce an x64 DLL, even though the workspace offers an x64 platform and the modern bridge SDK/module are x64-only.

This is a prerequisite ahead of switching `CCore::CreateGame`: first make the Core project compile as x64 without pulling in the retail `game_sa` implementation, then link the modern module client SDK, then add a separate modern-runtime ownership path. The x64-only Premake link/include dependency on `game_sa_modern_bridge` is now prepared, but the Core's existing `architecture:not x86` exclusion remains in place. Do not remove that filter blindly: the Core contains Direct3D 9, legacy module-loader, and widespread `m_pGame` call sites that must be audited for x64 behavior.

The module client SDK now has a validated `MtaSaModernGameModuleClient` facade. It can bind a versioned API table or resolve `MtaSaModernGame_GetApi` from an already loaded Windows module handle. `CModuleLoader` now exposes its `HMODULE` through a read-only accessor so the future Core loader can pass the exact loaded module to this facade without taking a second module reference. The facade does not own the module handle and does not start/stop the host session unless explicitly asked.
