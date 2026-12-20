# StandaloneShim

Minimal stand-ins for Unreal Engine headers (`CoreMinimal.h`, `Components/`, `GameFramework/`,
`HAL/`, `Misc/`, ...) and empty `*.generated.h` files. They let module code be syntax-checked with
plain `g++`, without an engine install:

```bash
g++ -std=c++17 -fsyntax-only -I StandaloneShim -I Source/DeepTreeEcho <file>.cpp
```

`Scripts/verify-avatar-module.sh` uses this directory.

## Why this is not under `Source/`

These files used to live in `Source/DeepTreeEcho/`, the module directory. There, a quoted include
such as `#include "CoreMinimal.h"` in any module file looks in the file's own directory first, so a
real UnrealBuildTool build would have picked up these stubs instead of the engine headers. The empty
`*.generated.h` stubs would likewise have shadowed UHT's real output. The result would be a broken
`GENERATED_BODY()` in every reflected class.

Keep them here. Never add a `CoreMinimal.h` or a hand-written `*.generated.h` anywhere under
`Source/`. CI checks this in the "Module Membership Ratchet" job.

These stubs cover only what existing code needs. When a standalone check fails on a missing engine
API, extend the stub here. Don't add a stub to the module.
