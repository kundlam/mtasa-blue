# 64-bit client port: engineering status

## Goal
Create a 64-bit Windows MTA:SA client targeting the decompiled GTA San Andreas 1.0 PC engine in sa_modern, without breaking the existing 32-bit client or the upstream-compatible master branch.

## Current findings
- The workspace already declares Windows platforms x86, x64, and arm64.
- win-build.bat accepts x64 as its second argument and passes it to MSBuild.
- This is only a build-configuration capability; it does not make the GTA:SA client engine integration 64-bit safe.
- Client/game_sa contains pervasive 32-bit assumptions: absolute GTA 1.0 addresses, DWORD storage of pointers, x86 inline assembly, fixed-size engine structures and offsets.
- Example: Client/game_sa/CColModelSA.cpp casts m_pInterface to DWORD and uses MSVC inline assembly to invoke 32-bit thiscall entry points.
- Example: Client/game_sa/CPlayerPedSA.cpp allocates GTA objects and invokes constructor entry points using x86 inline assembly.
- Example: Client/game_sa/CPoolsSA.cpp stores game pool addresses in DWORD* and dereferences fixed x86 addresses.
- premake5.lua currently uses DirectX SDK Lib/x86 for Windows in a shared configuration block. This must be architecture-conditioned, but fixing the path alone is insufficient.
- sa_modern is a separate decompiled/reconstructed GTA SA 1.0 engine with Windows x64 support and D3D9/OpenGL/Vulkan renderers. It is not a drop-in replacement for the existing MTA game_sa adapter.

## Required architecture
A real x64 client needs an engine adapter that targets sa_modern's 64-bit interfaces. Do not attempt to load the existing 32-bit GTA executable, 32-bit DLLs, or x86 inline assembly into a 64-bit process.

Keep these boundaries explicit:
1. Preserve the existing Win32 GTA 1.0 adapter and client.
2. Introduce a new x64 engine abstraction / adapter boundary.
3. Port the engine-facing gameplay hooks, entity/pool access, rendering integration, audio and input against sa_modern.
4. Reuse higher-level MTA systems only where their dependencies are genuinely architecture-neutral.
5. Keep network protocol, Lua/resources and launcher compatibility as separate milestones.
6. Build and runtime-test each milestone before marking it complete.

## First milestones
- M0: x64 build inventory and dependency audit.
- M1: compile-time separation of Win32 GTA adapter from x64 adapter; no x64 success claims until this builds.
- M2: minimal x64 engine adapter that boots sa_modern and exposes lifecycle, frame and input hooks.
- M3: MTA networking/session integration.
- M4: Lua/resource and remote-player synchronization.
- M5: launcher, updater and packaging.

## Acceptance criteria
- x64 PE binaries confirmed with dumpbin/llvm-readobj.
- No DWORD pointer truncation or x86 inline assembly in x64 compilation units.
- CI builds x64 cleanly.
- Runtime starts with the user's own GTA SA 1.0 data.
- Local client can connect to a test MTA server and synchronize at least one remote player before calling it a multiplayer client.
- Existing Win32 build remains unchanged.

## Current status
Architecture audit only. No x64 MTA client has been implemented or built yet.


## Critical CI finding (2026-12-28 audit)

The upstream Windows x64 CI success on 2026-12-25 is **not a successful x64 MTA client build**:
- Workflow: https://github.com/multitheftauto/mtasa-blue/blob/master/.github/workflows/build.yaml
- Run: https://github.com/multitheftauto/mtasa-blue/actions/runs/51726118322/job/159904048114
- The job log explicitly says these projects are "not selected for building in solution configuration Release|x64":
  - Client Launcher
  - Client Core
  - Client Deathmatch
  - Client SDK
  - Client Webbrowser
  - Game SA
  - Loader
  - Loader Proxy
  - Multiplayer SA
  - GUI / CEGUI-related client projects
  - Lua_Client and other client-only vendor projects
- The project scripts explain why: Client/game_sa/premake5.lua, Client/core/premake5.lua, Client/multiplayer_sa/premake5.lua, Client/loader/premake5.lua, and Client/mods/deathmatch/premake5.lua each contain an architecture:not x86 filter followed by ExcludeFromBuild.
- Therefore the Windows x64 matrix entry builds only the projects allowed in the x64 solution configuration. It does not produce a usable MTA x64 client. Treating the green x64 matrix job as x64 client support would be incorrect.

## Revised critical path

1. Preserve the current x86 client exactly as-is.
2. Create a separate Game SA Modern adapter project for Windows x64. Do not remove the existing architecture:not x86 exclusions until the replacement adapter exists.
3. Build/host the sa_modern engine as the game process. sa_modern currently builds a complete gta_sa.exe, not a drop-in game_sa.dll; its Windows x64 build uses its own source/project model and three renderers.
4. Integrate MTA networking and gameplay above the new engine adapter. The current gtasamf embed framework is lifecycle/modding infrastructure, not an MTA protocol implementation and not a substitute for the MTA client.
5. The first meaningful x64 milestone is a standalone host process that starts the sa_modern engine and loads a native MTA bridge. Only after frame, input, entity, streaming and render interfaces are exposed should the MTA network client be attached.
6. Re-enable x64 builds for one client component at a time only after it has no dependency on the x86 engine adapter.

## Known engine integration distinction

gtasa-multiplatform-modding (gtasamf) supports an embedded x64 framework inside sa_modern. It has a versioned C ABI and lifecycle/frame hooks, but its documented gameplay interface is intentionally narrow (for example, gang-war callbacks and HUD/menu integration). It does not currently expose the full set of entity, ped, vehicle, model-streaming, collision and rendering operations required by the MTA client. Extending or bypassing that interface is part of the engine bridge work; do not describe gtasamf alone as an MTA port.
