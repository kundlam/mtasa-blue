# Game SA Modern bootstrap module

This is the first loadable Windows x64 game-module boundary for the sa_modern host bridge.

The module exports `MtaSaModernGame_GetApi`, a versioned C ABI table for the future x64 Core loader. The table exposes only host-backed lifecycle, module-session and host-runtime state, frame, local-player, mutation, streaming, and model-reference operations; callers must check its ABI version, structure size, capabilities, and result codes. Module-session state and host-runtime state are separate state machines. The original `MtaSaModernGame_Start` / `Stop` exports remain available for the standalone host bootstrap.

The public SDK includes `MtaSaModernGameModuleClient`, which validates the module table and can resolve it from an already loaded Windows DLL handle without taking ownership of that handle. Its CMake tests cover ABI rejection paths and the typed lifecycle/frame calls; a separate C translation unit checks that the public module header remains C-compatible.

The module is intentionally a bootstrap probe, not a concrete MTA `CGame` implementation and not a playable client. It exports a small C ABI for the future Core loader:

- `MtaSaModernGame_Start`: resolve `MTA_SaModern_GetApi` from the current process, validate lifecycle/frame capabilities and register the session callbacks.
- `MtaSaModernGame_Stop`: unregister host callbacks. Must run on the game thread before unloading this module.
- `MtaSaModernGame_GetState`: read the session state.
- `MtaSaModernGame_SetPaused`: forward the pause request to the host on the game thread.
- `MtaSaModernGame_GetFrameInfo`: read the current host frame snapshot.

The module is built only for Windows x64 and links the `game_sa_modern_bridge` SDK static library. The retail `Game SA` target remains x86-only.

## Current limitations

- The MTA launcher/Core does not load this module yet. The companion `sa_modern` host can load it when `MTA_SAMODERN_MODULE` points to the built DLL; see [the host bootstrap instructions](https://github.com/kundlam/sa_modern/blob/dev/mta-x64-host-api/docs/MTA_X64_MODULE_BOOTSTRAP.md).
- It does not implement the 137-method MTA `CGame` interface.
- It does not create an MTA local-player wrapper or enable gameplay/networking.
- The owner must call Stop on the game thread before unloading. The session destructor intentionally fails fast if a live callback registration would otherwise outlive the module.

This target proves the next integration seam: a separately built x64 MTA game module can own the versioned host session without pulling retail x86 game-adapter code into the x64 build.

## CI smoke test

The Windows x64 ABI workflow configures this directory's CMake project, builds the real module DLL and runs the API-client, C-header and module-bootstrap smoke tests in Release mode. The module test intentionally runs without a host executable: it verifies the detached/error lifecycle and export boundary, not gameplay or a live MTA session.

Local equivalent on a Windows machine with CMake and Visual Studio installed:

```powershell
cmake -S Tests/game_sa_modern_abi -B build/sa-modern-abi -A x64
cmake --build build/sa-modern-abi --config Release
ctest --test-dir build/sa-modern-abi -C Release --output-on-failure
```
