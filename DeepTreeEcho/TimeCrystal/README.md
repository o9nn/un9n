# Time Crystal Neuron

Nine nested oscillators, with periods from 8 ms to 1 s, that clock the 12-step cognitive cycle and
say which time scales each consciousness stream is running on at any moment.

The model comes from the `time-crystal-neuron` skill (the generalized neuron of Nanobrain
Fig 6.14), generated for the context "deep tree echo agent" with structure `Neuron [3,4,3,3]`:
3 domains × 4 layers, each layer spanning 3 neighbouring time scales.

## How it maps onto Deep Tree Echo

| Neuron model | Deep Tree Echo |
|---|---|
| 3 domains | 3 streams: dendrite = Perceiving, soma = Reflecting, axon = Acting |
| 4 layers per domain | the 4 steps each stream owns in the 12-step cycle |
| 12 layers | 12 cognitive steps, one to one |
| slowest oscillator (1 s) | one cognitive step, so the cycle is 12 s as in `UCognitiveCycleManager` |
| universal sets (0.5 s, 1 s) | a gate that is fully open at each step boundary |
| cycle length 1716 s | all nine oscillators back at phase zero: exactly 143 cognitive cycles |

Each step runs on the three time scales of its layer:

| Step | Stream | Layer | Time scales | Triad |
|---|---|---|---|---|
| 1 | Perceiving | dendrite 1 | 8 ms, 26 ms, 52 ms | 1 |
| 2 | Acting | axon 1 | 1 s, 8 ms, 26 ms | 2 |
| 3 | Reflecting | soma 1 | 160 ms, 250 ms, 330 ms | 3 |
| 4 | Perceiving | dendrite 2 | 26 ms, 52 ms, 110 ms | 4 |
| 5 | Acting | axon 2 | 8 ms, 26 ms, 52 ms | 1 |
| 6 | Reflecting | soma 2 | 250 ms, 330 ms, 500 ms | 2 |
| 7 | Perceiving | dendrite 3 | 52 ms, 110 ms, 160 ms | 3 |
| 8 | Acting | axon 3 | 26 ms, 52 ms, 110 ms | 4 |
| 9 | Reflecting | soma 3 | 330 ms, 500 ms, 1 s | 1 |
| 10 | Perceiving | dendrite 4 | 110 ms, 160 ms, 250 ms | 2 |
| 11 | Acting | axon 4 | 52 ms, 110 ms, 160 ms | 3 |
| 12 | Reflecting | soma 4 | 500 ms, 1 s, 8 ms | 4 |

Nothing in this repository chooses those scales. They fall out of the generator's layout once the
domains are paired with the streams: perception lands on fast scales (mean layer period 93 ms) and
reflection on slow ones (430 ms). The harness checks that this still holds after a regeneration.

### What is given and what is chosen

- **From the generated model:** the nine periods, the 12 layers and their scales, the component
  list, the universal/particular split, the 1716 s cycle length.
- **Chosen here:** which domain is which stream, one step = 1 s, the entrainment rule, and the
  role names in the table below. None of it has been fitted to data.

### Component roles

The generator names components for "language", "financial" and "audio" contexts only. For this
context `Model/regenerate.py` supplies the names. They are a reading of the neuron diagram onto
this architecture, useful as labels and nothing more.

| Scale | Components → role |
|---|---|
| 8 ms | Ax → `reservoir_state_propagation`, Pr-Ch(3) → `sensory_sample_channel` |
| 26 ms | Io-Ch → `input_gate`, Li → `reservoir_leak`, Ax → `echo_propagation` |
| 52 ms | Me → `membrane_boundary`, Ac → `proprioceptive_antenna`, Li → `body_schema_surface` |
| 110 ms | AIS[3] → `action_initiation`, An-n → `local_pattern_detection`, En-re-Mi → `interoceptive_energy_budget` |
| 160 ms | Ch-Co → `nested_shell_recursion`, Ac → `sensorimotor_contingency`, Se-n → `afferent_perception` |
| 250 ms | Ca → `working_memory_buffer`, Mu-p → `cross_reservoir_coupling`, Fi-lo → `prediction_error_feedback` |
| 330 ms | Rh → `stream_phase_rhythm`, Ep → `salience_polarization`, Io → `neurochemical_modulation` |
| 500 ms | Bu → `action_commitment`, Au → `homeostatic_regulation`, Gl-S → `triadic_synchronization` |
| 1 s | Me-Rh → `cognitive_step_clock`, Fi-lo → `reflective_feedback`, Ui-p → `global_context` |

## Files

| File | Role |
|---|---|
| `TimeCrystalNeuron.h` | The core: step ↔ stream ↔ layer mapping, the clock, entrainment. Standard C++ only. |
| `TimeCrystalNeuronData.h` | The model as `constexpr` tables. **Generated — do not edit.** |
| `Model/dte_tcn.json` | The model. |
| `Model/dte_tcn.lua` | Torch `nn` skeleton from the generator (structure and comments; no layers defined). |
| `Model/dte_tcn_sysn.md` | sys-n state specification from the generator. |
| `Model/regenerate.py` | Runs the skill's generator with the Deep Tree Echo roles and writes the four files above. |
| `Tests/StandaloneTimeCrystalNeuron.cpp` | 40 checks against the real headers; runs without Unreal. |
| `Source/DeepTreeEcho/TimeCrystalNeuronComponent.{h,cpp}` | `UTimeCrystalNeuronComponent`, a thin wrapper for actors and Blueprints. |
| `Scripts/verify-timecrystal-module.sh` | Syntax-checks the component and checks the data header against the JSON. |

## Behaviour

**The clock.** Time is kept in integer nanoseconds and phases are computed from it, so nothing
drifts and the 1716 s recurrence is exact. Sub-nanosecond remainders are carried: ten minutes of
1/60 s ticks stays within 2 ns.

**Fires.** Each reading reports how many period boundaries the oscillator crossed during the last
tick. This is exact at any frame rate (the 8 ms oscillator fires twice in a 60 Hz frame) and is
the value to drive sub-stepping from.

**Sampling.** A frame is far longer than the fast periods, so an instantaneous phase reading of a
fast oscillator is aliasing noise. Every reading carries `bResolved` (false when the last tick was
longer than half the period), and the aggregates — stream activation and the universal gate —
count an unresolved oscillator at its long-run mean of 0.5.

**Entrainment.** `Perturb(scale, turns)` shifts one oscillator by up to half a period. Each
oscillator then relaxes toward the offset of the next slower one, and the slowest toward the
clock. Coupling runs one way, slow to fast:

- A kick to a fast oscillator dies out in a few of its own periods and disturbs nothing slower.
- A kick to the 1 s oscillator travels down the hierarchy. With the default rate, a 0.25 s kick
  reaches the 8 ms oscillator about 7 s later as a 0.10 s shift, and everything is back on the
  lattice within a minute.

`LatticeLock` is 1 when undisturbed and drops while a perturbation settles. `EntrainmentRate`
(default 0.25: a gap shrinks by 1/e in four of the oscillator's own periods) sets how stiff the
hierarchy is; 0 turns entrainment off.

## Using it

Add `UTimeCrystalNeuronComponent` to an actor. By default it advances from the frame's delta time
and owns the step. Blueprint surface:

- **Read:** `GetCognitiveStep`, `GetStepPhase`, `GetActiveStream`, `GetTriad`,
  `GetStreamActivation`, `GetStreamReading` (step, scales and roles), `GetScaleReading`,
  `GetUniversalGate`, `GetLatticeLock`, `GetCrystalPhase`, `GetRolesForStep`.
- **Drive:** `Perturb`, `PerturbStream`, `ResetCrystal`, `SetStepDuration`, `SetEntrainmentRate`.
- **Events:** `OnStepChanged(Step, Stream)`, `OnRecurrence(CrystalCycle)`.

To follow an existing cycle manager instead, clear `bSelfClocked`, bind the manager's
`OnStepChanged` to `SyncToCognitiveStep`, and call `AdvanceTime` for the time in between.
`SyncToCognitiveStep` only ever moves forward. This has to be done in Blueprint:
`UCognitiveCycleManager` and `UEchobeatsStreamEngine` live in the root `DeepTreeEcho/` tree, which
UnrealBuildTool does not compile, so the component cannot reference them from C++.

From native code, `TimeCrystal::FNeuron` can be used directly with no engine at all:

```cpp
#include "TimeCrystalNeuron.h"

TimeCrystal::FNeuron Neuron;
const TimeCrystal::FState& State = Neuron.Tick(DeltaSeconds);
// State.Step, State.Streams[k].Activation, State.Scales[i].Fires, State.LatticeLock, ...
```

## Regenerating

```bash
python3 DeepTreeEcho/TimeCrystal/Model/regenerate.py \
    --generator <skill dir>/time-crystal-neuron/scripts/generate_tcn_model.py
```

Change the role table in `regenerate.py`, or the structure, and rerun. The compile-time checks in
`TimeCrystalNeuron.h` (12 layers, 3 domains, cycle length = LCM of the periods) and the harness
will say if the new model no longer fits the mapping.

`regenerate.py --check` needs only this repository and confirms the committed header is what the
committed JSON produces. CI runs it.

## Verification

```bash
./DeepTreeEcho/Tests/run_all.sh --syntax       # every harness, plus the header syntax survey
./Scripts/verify-timecrystal-module.sh         # component against StandaloneShim/, data vs JSON
```

**Not verified:** `UTimeCrystalNeuronComponent` has been syntax-checked against the stand-in
engine headers in `StandaloneShim/`, not built with UnrealBuildTool or run through UHT. Its
reflection macros, Blueprint exposure and behaviour in a running game are untested.

## Notes

- The generator files `Gl-S` under category `other`: its category list spells that component
  `GlS`. The data is kept as generated.
- `UOpenCogBridge` (`DeepTreeEcho/Integration/`) has its own "time crystal" — 12 levels with
  periods doubling from a base. It is unrelated to this model and nothing here touches it.
