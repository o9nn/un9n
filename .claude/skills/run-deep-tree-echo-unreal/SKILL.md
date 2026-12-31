---
name: run-deep-tree-echo-unreal
description: Build, run, drive and test the Unreal Engine integration of Deep Tree Echo (the DeepTreeEcho, UnrealEcho and DeepTreeEchoAvatar modules of UnrealEngineCog.uproject) without an Unreal install. Use when asked to run, start, launch, build, smoke-test or check the Unreal modules, to tick or interact with a component such as UTimeCrystalNeuronComponent or UMasteryEmbodimentComponent, or to verify a change under Source/ or DeepTreeEcho/ actually executes.
---

The Unreal modules of this repo, run headless. There is no Unreal Engine in a cloud container, so
this does not launch the editor. Instead `.claude/skills/run-deep-tree-echo-unreal/driver.sh`
compiles the **real** translation units under `Source/` against the engine stand-ins in
`StandaloneShim/`, links them with `host.cpp`, and gives you a line-oriented REPL that constructs
components, calls their `BeginPlay`, ticks them and reads their state.

All paths are relative to the repo root.

**What the host is not.** No reflection, no Blueprint VM, no rendering, so nothing to screenshot.
One `UWorld` with a clock and one `AActor` owning every spawned component. The actor's
`FindComponentByClass` finds nothing and delegate `Broadcast()` does nothing, so components are
not auto-wired and events are not observable. A pass here says the C++ runs; it does not say UHT
accepts the headers or that the editor loads the module.

## Prerequisites

Nothing to install on the cloud image. It already has what the driver needs:

```bash
g++ --version | head -1     # 13.3.0 here. Needs C++20: EchobeatsThreadPoolManager uses std::barrier
make --version | head -1    # GNU Make 4.3
python3 --version           # for `driver.sh check`
tmux -V                     # only for the interactive REPL
```

## Build

```bash
.claude/skills/run-deep-tree-echo-unreal/driver.sh build
```

About 12 s cold on 4 cores, 2 s when nothing changed. Expected output:

```
built 19/22 translation units, 10 component classes, 5 generated.h stubs
not hosted: Source/DeepTreeEcho/MetaHumanDNABinding.cpp (no stand-in for engine header Misc/Paths.h)
not hosted: Source/DeepTreeEchoAvatar/Private/AGICoreCommunication.cpp (no stand-in for engine header Kismet/KismetMathLibrary.h)
not hosted: Source/DeepTreeEchoAvatar/Private/AGIPCGManager.cpp (no stand-in for engine header PCGComponent.h)
```

`not hosted` is expected: `StandaloneShim/` has no stand-in for that engine header. `BROKEN:` is
not: the unit has a real compile error, or includes a project header that does not resolve through
the include paths in `Source/DeepTreeEcho/DeepTreeEcho.Build.cs`. `build` exits 1 on any `BROKEN`,
and every other command refuses to run until it is fixed. No other check in the repo compiles most
of these files, so run `build` after any change under `Source/`.

Output goes to `/tmp/dte-unreal-host` (override with `DTE_HOST_BUILD`), never into the repo.

## Run (agent path)

Pipe host commands to `driver.sh run`. It rebuilds if needed, echoes each command, and exits with
the number of commands that failed.

```bash
.claude/skills/run-deep-tree-echo-unreal/driver.sh run <<'EOF'
spawn UTimeCrystalNeuronComponent tcn
tick 2.25
tcn state
tcn perturb 8 0.25
tick 7
tcn scales
EOF
```

The mastery pipeline, which is what most recent PRs touch:

```bash
.claude/skills/run-deep-tree-echo-unreal/driver.sh run <<'EOF'
spawn UGamingMasterySystem mastery
spawn UMasteryEmbodimentComponent body
tick 1
body state
body use mastery
mastery skill parry 0.2
mastery flow 0.8 0.6
mastery practice parry 0.9 30
tick 2
body state
tick 70
body state
EOF
```

Expected: `signal-trust 0.000 … providers 0` before any evidence, `signal-trust 0.035 … providers 1`
two seconds after the practice session, and back to `0.000 … providers 0` after 70 s without new
evidence.

| command | what it does |
|---|---|
| `classes` | component classes that built and can be spawned |
| `spawn <Class> [name]` | construct it (zeroed memory, as the engine does) and call `BeginPlay` |
| `objects` | what is spawned, and whether it ticks |
| `tick <seconds> [hz]` | `TickComponent` on everything that ticks, default 60 Hz; advances world time |
| `time` | world seconds so far |
| `<name> help` | verbs for that object |
| `<name> <verb> [args]` | call into the component (see below) |
| `help`, `quit` | |

| class | verbs |
|---|---|
| `UTimeCrystalNeuronComponent` | `state`, `scales`, `roles <step>`, `perturb <scale> <turns>`, `perturb-stream <perceiving\|acting\|reflecting> <turns>`, `sync <step> [phase]`, `advance <seconds>`, `reset`, `set <step-duration\|entrainment\|self-clocked> <value>` |
| `UGamingMasterySystem` | `skill <id> [proficiency]`, `practice <id> <score> <minutes>`, `flow <performance> <challenge>`, `state` |
| `UMasteryEmbodimentComponent` | `use <mastery object>`, `persona <default\|melody\|aion\|toga>`, `cue <magnitude>`, `state` |
| `UEukaryoticCellComponent` | `state`, `set <calcium\|camp\|ip3\|atp-adp\|ros> <value>`, `disturb <variable> <delta>`, `param <organelle> <parameter> [value]`, `raise <trigger text>`, `clear <trigger text>`, `rate <enzyme> <substrate uM> [inhibitor=uM ...]`, `charge <ATP> <ADP> <AMP>`, `latency <module> <method>`, `reset` |

The other six classes can be spawned and ticked but have no verbs yet. To add some, write a
`Probe<Class>` function in `host.cpp` beside the existing three and call it from `Probe()`. Guard it
with `#ifdef DTE_HAS_<Class>` so the host still builds when that unit does not.

**Smoke every component** (spawn, `BeginPlay`, 120 ticks, one process each so a crash names its class):

```bash
.claude/skills/run-deep-tree-echo-unreal/driver.sh smoke
```

**Interactive**, under tmux:

```bash
tmux new-session -d -s dte -x 150 -y 40 "$PWD/.claude/skills/run-deep-tree-echo-unreal/driver.sh repl"
timeout 60 bash -c 'until tmux capture-pane -t dte -p | grep -q "dte-host ready"; do sleep 0.2; done'
tmux send-keys -t dte 'spawn UTimeCrystalNeuronComponent tcn' Enter 'tick 5' Enter 'tcn state' Enter
sleep 0.5; tmux capture-pane -t dte -p
tmux send-keys -t dte 'quit' Enter
```

**With sanitizers** (about 35 s to build; use a separate build directory). All 10 classes pass:

```bash
DTE_HOST_BUILD=/tmp/dte-unreal-host-san \
DTE_HOST_CXXFLAGS="-g -fsanitize=address,undefined -fno-omit-frame-pointer" \
.claude/skills/run-deep-tree-echo-unreal/driver.sh smoke
```

## Direct invocation

Most logic lives in engine-independent headers under `DeepTreeEcho/` (`Mastery/`, `TimeCrystal/`,
`GameTraining/`, `Fractal/`), each with `Tests/Standalone*.cpp` harnesses. For a change there, run
the one harness instead of the host:

```bash
g++ -std=c++17 -O2 -I DeepTreeEcho/Mastery/Tests/StandaloneShim -o /tmp/harness \
    DeepTreeEcho/Mastery/Tests/StandaloneMasteryBindingVerification.cpp && /tmp/harness | tail -1
```

## Test

```bash
.claude/skills/run-deep-tree-echo-unreal/driver.sh check
```

Runs every engine-free check the repo has, about 45 s: `DeepTreeEcho/Tests/run_all.sh --syntax`
(19 harnesses), each `Scripts/verify-*.sh`, and `Scripts/uht_parity_check.py`. Expected last line:
`check: 0 failed`.

## The real engine

A real UnrealHeaderTool pass exists only in CI: `.github/workflows/ci-uht-fullengine.yml` runs
`UnrealBuildTool … -SkipBuild` inside `ghcr.io/epicgames/unreal-engine:dev-slim-5.3.2`. It is
gated on the repo variable `ENABLE_FULL_UHT` and the secret `GHCR_EPIC_PAT` (a token from a GitHub
account linked to Epic Games). It cannot be reproduced in a cloud session: see Gotchas.

## Gotchas

- **`Engine/` in this repo is not a buildable engine.** It has `Source/`, `Config/`, `Shaders/` but
  no `Engine/Build` or `Engine/Binaries`. `./Setup.sh` fails with `GitSetup ERROR: This script does
  not appear to be located in the root UE directory`.
- **The engine image is private.** `ghcr.io/v2/epicgames/unreal-engine/manifests/dev-slim-5.3.2`
  answers 401 without Epic-linked credentials. The `docker` client is installed but no daemon is
  running (`/var/run/docker.sock` is missing), and there is no `dotnet`.
- **Only `Source/` is built.** That is 22 translation units. The 106 `.cpp` files under
  `DeepTreeEcho/` and the 87 under `UnrealEcho/` sit outside every module directory, so neither
  UnrealBuildTool nor this driver compiles them. A component implemented there cannot be spawned.
- **The host uses the include paths from `Build.cs`, not `-I DeepTreeEcho`.** The repo's
  `verify-*.sh` scripts add the `DeepTreeEcho/` root, which UnrealBuildTool does not. A new
  directory under `DeepTreeEcho/` needs a `Path.Combine(DeepTreeEchoRoot, "<Dir>")` line in
  `Build.cs`, or the unit that includes it shows up as `BROKEN` here while the verify scripts pass.
- **World and owner come from opt-in hooks in `StandaloneShim/CoreMinimal.h`.**
  `StandaloneShimWorld()`, `UActorComponent::StandaloneShimOwner` and
  `UWorld::StandaloneShimTimeSeconds` default to null and zero, which is what every syntax-only
  check sees. `host.cpp` sets them. Without them the module makes 21 calls of the form
  `GetWorld()->…` / `GetOwner()->…` on a null pointer, which only appear to work because the stub
  methods ignore `this`, and world time is stuck at 0 so evidence never ages.
- **Components are constructed into zeroed memory.** The engine zero-fills a `UObject` before its
  constructor runs and module code relies on it: `UUnrealGamingMasteryIntegration::EchobeatsIntegration`
  has no initializer. With a plain `new` it is garbage and the sanitizer build reports
  `member access within misaligned address 0xbebebebebebebebe`.
- **`body use mastery` is required.** In the engine `UMasteryEmbodimentComponent::BeginPlay` finds
  its `UGamingMasterySystem` through the owner. Here the owner finds nothing, so `providers` stays 0
  until you wire it by hand.
- **A registered skill is not evidence.** `mastery skill parry 0.9` alone leaves `signal-trust` at
  0. Trust needs a `practice` session or a `flow` reading, then a tick (the provider is polled every
  0.25 s).
- **Fast oscillators alias at 60 Hz.** In `tcn scales`, rows with `resolved no` have meaningless
  `phase`/`value`; `fires` is exact. Use `tick <seconds> 1000` to resolve the 8 ms oscillator.
- **5 `*.generated.h` stubs are written into the build directory**, because `StandaloneShim/` has
  none for `MetaHumanDNABinding.h` or the four `DeepTreeEchoAvatar` headers. That is why no
  `verify-*.sh` script can parse those headers.

## Troubleshooting

- **`BROKEN: … fatal error: <Header>.h: No such file or directory`** and the header exists under
  `DeepTreeEcho/`: its directory has no include path in `Source/DeepTreeEcho/DeepTreeEcho.Build.cs`.
  Add one.
- **`error: 'barrier' is not a member of 'std'`**: something compiled the module with `-std=c++17`.
  The driver uses `-std=c++20`.
- **`driver: the module does not build - fix the BROKEN units above`** from `run`, `repl` or
  `smoke`: a unit has a real compile error. The first error is printed; the full log is
  `$DTE_HOST_BUILD/log/<Unit>.err`.
- **`error: unknown class '<X>' - see `classes``**: its `.cpp` is `not hosted`, or the class does
  not derive directly from `UActorComponent` (the registry only picks those up).
