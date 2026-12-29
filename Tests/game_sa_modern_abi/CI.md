# sa_modern bridge CI coverage

The Windows x64 job is defined in `.github/workflows/sa-modern-abi-tests.yml`.

It configures the CMake test project with the Visual Studio x64 generator, builds the C11 and C++ ABI test executables, and runs CTest. On Windows x64, `api_client_tests.cpp` also exports a test implementation of `MTA_SaModern_GetApi` from the test executable and verifies that `MtaSaModernLoadApiFromModule(nullptr, ...)` resolves the symbol from the current process and can call the returned API table.

The MTA workspace additionally contains an x64-Windows-only Premake static-library target at `Client/sdk/game_sa_modern`. That target compiles the production API resolver/validator into the actual MTA Windows x64 solution. It is not yet linked into Client Core or a game adapter.

A successful ABI test verifies the MTA-side resolver, wrapper and contract against a fake host; it does not prove that the separate sa_modern executable has built, that the two processes/targets work together at runtime, or that the MTA client is playable. The concrete 137-method `CGame` adapter remains a separate milestone.


The MTA-side `MtaSaModernGameApi` wrapper is compiled into the test library and is exercised against a fake versioned host table. Tests cover attach/bind, lifecycle state, frame snapshots, pause forwarding, local-player snapshots/setters, non-blocking model request flags, loaded-state queries, multiple model-reference lease tokens, one-time/duplicate releases, lease-backed local-player model assignment, model/lease mismatch and unloaded-model rejection, `IN_USE` checks, process-session attach/ready/frame/shutdown forwarding, explicit rejection of unsupported before-render observers, terminal detach, re-entrant callback detach, model-reference release from the shutdown observer before session reset, capability-slot validation, reset, unsupported results and struct-size compatibility.
