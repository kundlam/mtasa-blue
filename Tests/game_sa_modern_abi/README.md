# sa_modern ABI consumer tests

These tests verify the MTA-side ABI v2 consumer, typed wrappers and session bootstrap against a fake host independently of either game engine. They do **not** prove that the companion sa_modern executable has compiled or runs the host export, and they do not constitute a concrete CGame/CPlayerPed adapter or a playable MTA client.

The tests cover:

- C11 compatibility of MtaSaModernApi.h;
- fixed-width entity handles and the ABI v1 vector layout;
- null, short, and version-mismatched API tables;
- required capability checks;
- rejection of capabilities whose function slots are missing;
- typed MTA consumer wrapper calls for runtime state, frontend/game-state flags, frame snapshots, pause, local-player snapshots/mutation setters, effective controller mappings, native pad snapshots/writeback, non-blocking model streaming, balanced model-reference leases and lease-backed local-player model assignment;
- explicit `UNSUPPORTED` results when a wrapper requests an unadvertised capability;
- compatibility with a shorter ABI v2 table prefix when only lifecycle/frame capabilities are requested;
- rejection of a truncated local-player mutation table;
- validation of required model-reference and streaming slots;
- multiple live model-reference tokens, one-time release and duplicate-release rejection;
- model-assignment dependency and function-slot validation;
- lease-backed local-player model assignment, wrong-model token and unloaded-model rejection;
- in-use lease protection while a model is bound to the local player;
- process session attach and late-ready handling;
- frame observer forwarding and controller/game-state forwarding through both host and game-module ABI tables;
- explicit rejection of a before-render observer until a renderer-neutral host seam exists;
- orderly callback unregister, terminal host shutdown and re-entrant READY callback detach;
- model-reference release from the engine-shutdown observer before the host flushes remaining leases;
- forward-compatible appended table size and explicit rejection of stale ABI v1 host/module tables.

Build and run with CMake:

    cmake -S Tests/game_sa_modern_abi -B build/sa-modern-abi
    cmake --build build/sa-modern-abi --config Release
    ctest --test-dir build/sa-modern-abi -C Release --output-on-failure

On Windows, run the test project with a Visual Studio x64 generator. The
runtime module resolver is enabled only for Windows x64; portable tests exercise
the table validator without requiring the sa_modern executable.
