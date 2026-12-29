# sa_modern ABI consumer tests

These tests verify the MTA-side ABI contract independently of either game
engine. They do **not** prove that sa_modern exports MTA_SaModern_GetApi, and
they do not constitute a game adapter or a playable MTA client.

The tests cover:

- C11 compatibility of MtaSaModernApi.h;
- fixed-width entity handles and the ABI v1 vector layout;
- null, short, and version-mismatched API tables;
- required capability checks;
- rejection of capabilities whose function slots are missing;
- typed MTA consumer wrapper calls for runtime state, frame snapshots, pause, local-player snapshots/mutation setters, non-blocking model streaming, and balanced model-reference leases;
- explicit `UNSUPPORTED` results when a wrapper requests an unadvertised capability;
- compatibility with a shorter older ABI v1 table for lifecycle/frame use;
- rejection of a truncated local-player mutation table;
- validation of required model-reference and streaming slots;
- multiple live model-reference tokens, one-time release and duplicate-release rejection.
- forward-compatible appended table size.

Build and run with CMake:

    cmake -S Tests/game_sa_modern_abi -B build/sa-modern-abi
    cmake --build build/sa-modern-abi --config Release
    ctest --test-dir build/sa-modern-abi -C Release --output-on-failure

On Windows, run the test project with a Visual Studio x64 generator. The
runtime module resolver is enabled only for Windows x64; portable tests exercise
the table validator without requiring the sa_modern executable.
