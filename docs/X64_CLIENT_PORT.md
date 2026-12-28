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
