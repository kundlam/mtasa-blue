# sa_modern ↔ MTA x64 bridge: source-level integration map

Status: source audit, versioned host contract, MTA-side API resolver/validator, typed consumer wrapper and ABI tests, and an initial sa_modern host export with lifecycle/frame, pause, local-player snapshots/mutation, non-blocking DFF streaming, leased model references and native local-player ped-model assignment. The MTA CGame/CClientPed adapter, multiplayer adapter, Core embedding refactor and playable client are still not implemented. The Core entry-point and D3D9/message-loop hook blockers are documented in `docs/SA_MODERN_CORE_EMBEDDING.md`.

## Executive decision

Do not load the retail GTA 1.0 process and do not reactivate the current x86-only client projects for x64. The x64 game process must be sa_modern itself. MTA must be hosted inside that process and talk to the engine through a deliberate adapter boundary.

The integration has three separate layers:

1. **Host/bootstrap** inside sa_modern. Starts MTA Core in the same x64 process and gives it access to the game lifecycle.
2. **Game adapter** (game_sa_modern) implementing MTA's Client/sdk/game/CGame.h contract against sa_modern.
3. **Multiplayer adapter** (multiplayer_sa_modern) implementing the networked gameplay operations using engine-facing APIs/callbacks. The current Client/multiplayer_sa implementation cannot be reused as-is because it installs hundreds of retail-address hooks.

## Verified current MTA module contract

The current MTA module loader already gives us a clean high-level seam:

- Client/core/CCore.cpp, CCore::CreateGame() loads mta/game_sa.dll and calls the exported GetGameInterface(CCoreInterface*) factory.
- Client/game_sa/gamesa_init.cpp implements that export and constructs CGameSA.
- Client/core/CCore.cpp, CCore::CreateMultiplayer() loads mta/multiplayer_sa.dll and calls InitMultiplayerInterface(CCoreInterface*).
- Client/multiplayer_sa/multiplayersa_init.cpp receives pCore->GetGame() and pCore->GetNetwork(), constructs CMultiplayerSA, then calls InitHooks().
- Client/mods/deathmatch/CClient.cpp receives the core's CGame* interface and exposes it as g_pGame to the deathmatch client.
- Client/sdk/game/CGame.h is the large abstract interface that sits between MTA Core and the engine-specific game module.

This is useful: the main Core/network/deathmatch architecture is already separated from the retail engine adapter at the module boundary. The job is to create a second implementation of that module contract for sa_modern, and then port the engine-specific multiplayer features.

## Why the existing client module cannot simply be switched to x64

The source says so directly:

- Client/game_sa/premake5.lua excludes every architecture except x86.
- Client/multiplayer_sa/premake5.lua excludes every architecture except x86.
- Client/loader/premake5.lua, Client/core/premake5.lua and Client/mods/deathmatch/premake5.lua also exclude non-x86 builds.
- Client/game_sa/CGameSA.cpp begins by binding CGameSA::ClumpOffset to a fixed address (0xB5F878) and constructs wrappers over fixed retail addresses such as the camera, pad, player-info and audio globals.
- Client/game_sa/CPoolsSA.cpp accepts DWORD* game-interface pointers and converts them into retail entity interfaces. This representation is not the engine's portable entity API.
- Client/multiplayer_sa/CMultiplayerSA.cpp has many fixed HOOKPOS_* and RETURN_* addresses and installs hooks by casting function pointers to DWORD. These are addresses in the retail executable, not stable symbols in sa_modern.
- The x64 CI run audit in X64_CLIENT_PORT.md shows that the green x64 matrix job excludes the MTA client projects. It is not evidence that these modules compile or run on x64.

The existing CMultiplayerSA::InitHooks() is therefore not a usable x64 integration path. Port its intended behaviours to engine callbacks; do not copy its absolute-address hook list into the new adapter.

## What sa_modern already provides

The sa_modern source is a real 64-bit rebuild of the GTA SA 1.0 engine, not a wrapper around the original 32-bit executable.

Relevant source areas:

| Engine capability | sa_modern source |
|---|---|
| Game lifecycle and per-frame processing | src/Game/Core/Game.h, src/Game/Core/Game.cpp |
| Entity base and transforms | src/Game/Core/Entity.h, src/Game/Core/Entity.cpp |
| World queries | src/Game/Core/World.h, src/Game/Core/World.cpp |
| Ped and local player | src/Game/Peds/Ped.h, src/Game/Peds/PlayerPed.h |
| Vehicles | src/Game/Vehicles/Vehicle.h and vehicle subclasses |
| Object pools | src/Game/Core/Pools.h, src/Game/Core/Pools.cpp |
| Model and asset streaming | src/Game/Renderer/Streaming.h, src/Game/Core/FileLoader.h |
| Game-side socket interface | src/Game/Network/NetworkPC.h, src/Game/Network/NetworkPC.cpp |
| Windows process/window/input | src/Game/win/osw.cpp, src/Game/win/osw.h |
| Existing embedded mod framework | src/Game/Core/GtasamfGame.cpp, src/Game/Core/GtasamfUi.cpp |

The engine declarations are explicitly marked partial: declarations are added as decompiled units require them. That means the port must use the currently implemented engine surface and add missing engine operations deliberately; it must not assume a complete public engine SDK exists.

gtasamf is a useful reference for an embedded, versioned C ABI and lifecycle integration. It is not a substitute for the MTA engine adapter or MTA networking.

## Proposed runtime layout

The x64 process should be gta_sa.exe built from sa_modern. The MTA modules should be x64 DLLs loaded inside that process. The retail gta_sa.exe must not be launched as a second process.

Recommended module layout:

- mta/core.dll — existing Core, ported to x64 and detached from retail-only process/injection assumptions.
- mta/game_sa_modern.dll — new module exporting GetGameInterface(CCoreInterface*), implementing the MTA CGame SDK through a sa_modern host API.
- mta/multiplayer_sa_modern.dll — new x64 gameplay adapter. It must not include the retail address-hook table from CMultiplayerSA.
- mta/client.dll — deathmatch/resource/Lua client, ported only after its engine dependencies are routed through CGame and after all x64 dependencies are verified.
- sa_modern host bootstrap — starts Core after the process has established the game data directory and before gameplay begins; stops Core before engine shutdown.

The old x86 DLL names and build rules remain untouched. The new module names prevent accidental mixing of x86 retail modules and x64 modern modules.

## Host API boundary

Do not expose sa_modern C++ classes, C++ standard-library types, RenderWare structures, or raw engine pointers directly across a DLL boundary. The engine is statically built into sa_modern, and its internal C++ ABI is not the same thing as MTA's SDK ABI.

A versioned C ABI is defined in Client/sdk/game_sa_modern/MtaSaModernApi.h. The MTA-side consumer helper now exists in MtaSaModernApiClient.h/.cpp: it resolves MTA_SaModern_GetApi from the current Windows x64 process (or an explicit module handle), then validates ABI version, table size, required capabilities, and the function slots claimed by those capabilities. Standalone C11/C++ tests are in Tests/game_sa_modern_abi and a Windows x64 GitHub Actions workflow runs them. The host export MTA_SaModern_GetApi is implemented in the companion sa_modern fork (branch dev/mta-x64-host-api). It provides lifecycle/frame, pause, local-player snapshots/setters, non-blocking DFF model requests/status queries, native model/TXD reference leases and local-player ped-model assignment using a matching active lease. The MTA-side typed consumer wrapper exists, including SetLocalPlayerModel, but no concrete CGame/CClientPed adapter consumes it yet.

Initial API groups, in implementation order:

1. **Lifecycle** — implemented: API version query, runtime state, callback registration, engine-ready/shutdown notification, frame-begin callback and main-thread pause.
2. **Local player and time** — partially implemented: generation-checked local-player handle, world snapshot, frame counter, delta/time-step and elapsed game time. Basic local-player transform (position/heading), velocity, health/armour, visibility and collision changes are exposed through a separate capability. Native local-player ped-model assignment is also exposed through its own lease-backed capability; the MTA CClientPed adapter does not call it yet. Tasks, weapons and vehicle occupancy relinking are not exposed.
3. **Entity handles** — local-player mutation is implemented; remote ped/vehicle/object create/remove and remote entity mutation remain unavailable.
4. **Input and control** — not implemented: remote-player control state, weapon/aim/fire state, animation/task selection and local-player input routing.
5. **Streaming** — partially implemented: non-blocking DFF model request and loaded-state query, plus a model-reference lease that pins native model/TXD refcounts. A separate local-player model-assignment capability can replace the existing engine-owned ped's DFF clump when a matching loaded lease is supplied. Vehicle-occupancy relinking, remote models, memory-pressure management and custom-archive model support are not exposed.
6. **Presentation** — not implemented: HUD/radar/chat/nametag overlay and renderer-neutral texture/material integration.

Handles should be opaque fixed-width IDs (for example uint64_t), not DWORD* and not dereferenceable pointers. The API must reject stale handles and calls from the wrong thread. Every function should be optional only when a corresponding capability flag is absent; the adapter must not silently return fake success.

## MTA interface coverage matrix

The first adapter must implement the CGame interface groups needed for startup and basic player ownership. The retail x86 local-player path has been audited and its ownership rule is documented in docs/SA_MODERN_LOCAL_PLAYER_ADAPTER.md: MTA wraps the game's existing player ped rather than spawning a second local ped, and detaching MTA must not destroy the engine-owned player. The x64 adapter must preserve that rule using the opaque handle, not a raw engine pointer. It will eventually need:

- GetPools, GetPlayerInfo, GetWorld, GetCamera, GetPad, GetStreaming, GetModelInfo, GetRenderWare.
- Game state, pause, time-step, FPS and game lifecycle methods.
- Local player creation and teardown.
- The entity/ped/vehicle/object operations used by Client/mods/deathmatch for remote players and synchronized vehicles.
- Streaming/model request and release.
- Rendering bridge for MTA custom models, textures, shaders, GUI and HUD overlays.

The rest of the virtual interface must be classified as:
- implemented by sa_modern and mapped;
- implemented in the adapter using existing engine primitives;
- unsupported and deliberately gated;
- not needed by the first playable milestone.

A pure-virtual stub that returns success is not an acceptable implementation. A stub may only return a documented failure/unsupported result where the caller correctly handles it.

## Porting the multiplayer module

Client/multiplayer_sa is not just a network transport. It implements many game behaviours via retail hooks (player movement, vehicle collision, tasks, weapons, animation, streaming, rendering, script integration). A replacement should be data/event driven:

- Replace per-function address hooks with calls at explicit sa_modern engine lifecycle points.
- Use typed engine operations for remote ped/vehicle creation, transforms, animation, weapons, damage, and streaming.
- Preserve the MTA network packet format and server protocol wherever possible; keep wire compatibility as a separately tested requirement.
- Move renderer integration from D3D9-specific entry points to sa_modern's renderer-neutral frame/render extension points.
- Port game-specific customizations one feature at a time and verify them against an MTA test server.

Do not claim server compatibility merely because the MTA Core can connect at the socket layer.

## FPS and renderer

Client/core/FPSLimiter.cpp currently supports an unlimited target (FPSLimits::FPS_UNLIMITED) but obtains the display refresh rate through CProxyDirect3D9. That coupling must be removed or abstracted for sa_modern's Vulkan/OpenGL renderers. VSync and frame pacing should be owned by the active renderer; the MTA limiter should only apply an explicit server/client/user cap.

The sa_modern settings already support a frame limit, including unlimited, and VSync across its renderers. The integrated client must avoid double-throttling (sa_modern frame limiter plus MTA limiter).

## Build and verification gates

Do not call a milestone complete unless these pass:

1. game_sa_modern.dll is x64 and loads inside the sa_modern x64 process.
2. MTA Core starts and shuts down without retail-GTA process checks or injection.
3. MTA Core receives a valid CGame implementation and creates a local player.
4. multiplayer_sa_modern.dll joins an MTA server using the existing protocol.
5. Two clients on a controlled test server see each other and synchronize position, rotation, animation, vehicle occupancy, health and weapons.
6. Lua/resource download, startup and teardown work.
7. HUD, radar, chat, nametags, custom models, textures and shaders work on the selected renderer.
8. The 32-bit retail MTA build remains unchanged.
9. PE headers, dependency architecture, and CI artifacts prove every shipped client component is x64.

## Current milestone

- Source audit: complete enough to define the runtime boundary.
- sa_modern host ABI v1: implemented for lifecycle/frame, pause, local-player snapshots/mutation, DFF streaming and model-reference leases; Windows x64 build validation is pending.
- MTA-side ABI resolver/validator and typed consumer wrapper: implemented in the x64-only SDK target; latest host-table and wrapper test runs are pending.
- Retail x86 local-player ownership semantics: audited and documented; modern CPlayerPed/CPed wrapper is not yet implemented.
- x64 Core and concrete 137-method `CGame` adapter: not implemented.
- MTA multiplayer protocol integration, remote entity creation, remote-input synchronization and renderer integration: not implemented. Basic DFF streaming, model-reference leases and native local-player model assignment are implemented; the MTA CClientPed skin/model lifecycle does not yet call the host setter. Vehicle relinking, remote models, memory-pressure management and custom archives are not.
- Playable x64 MTA client: not available.
