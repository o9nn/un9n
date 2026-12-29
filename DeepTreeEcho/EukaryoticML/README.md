# EukaryoticML Cell

A eukaryotic cell's homeostatic state, built from the EukaryoticML (EML) specification contract:
five variables that recover toward rest, alarm and pathology detection, and two summary signals,
Energy and Stress, as an interoceptive reading for an embodied agent.

The contract (`Model/eml_contract.json`, project `x86ml`, `eml_version` 1.0.0) maps a cell onto
computing terms. It is kept here exactly as received and its manifest hash verifies.

## What is built, and what is not

The contract's own `safety` block puts it at stage `contract_only`. So this implements only what
the contract fully determines, and tabulates the rest.

| From the contract | Here |
|---|---|
| 8 organelles, 89 numeric parameters with ranges and thresholds | Data, readable and settable |
| 5 homeostatic variables with resting values and thresholds | Live state with status and recovery |
| 5 pathological error states with 11 triggers | Evaluated from state; 5 triggers are raised by the caller |
| Michaelis–Menten rate with competitive inhibition | Implemented as the contract writes it |
| Adenylate energy charge | Implemented as the contract writes it |
| 30 API methods | **Table only**: module, method, latency, error-state count |
| 8 biological timescales, 12 enzymes | Data |
| Signalling pathways, lifecycle events, protocols, chromatin, protein complexes, molecular species, versioning | **Not represented**; they are in the JSON |

The 30 API methods are not implemented because the contract gives each a signature, a latency
and error states, but not what it computes.

### Choices made here

None of these comes from the contract, and none has been fitted to data.

- **Recovery.** A disturbed variable returns to rest exponentially, with its `signal_latency_ms`
  as the time constant. The contract names the feedback loop that restores each variable but
  gives no recovery time, and elsewhere quotes different figures: SERCA re-uptake of about 300 ms
  against a 100 ms calcium latency, and a 10 s IP3 half-life against a 50 ms latency.
- **Any trigger fires a pathological state.** The contract lists triggers without saying how
  they combine.
- **Several inhibitors add**: the inhibition factor is `1 + Σ[I]/Ki`. The contract's equation
  has one inhibitor.
- **Energy charge status**: normal from 0.85, stressed from 0.70, critical below. The contract
  says healthy cells sit at 0.85–0.95 and that AMPK is triggered below 0.7.
- **Energy and Stress.** For each variable, *excursion* is how far it has moved from rest toward
  its pathology threshold (alarm threshold for IP3, which has no pathology threshold): 0 at rest,
  1 at the threshold. Stress is the largest excursion. Energy is 1 minus the ATP/ADP excursion.

## The homeostatic variables

| Variable | Rest | Alarm | Pathology | Recovers in |
|---|---|---|---|---|
| Cytoplasmic free calcium (nM) | 100 | above 500 | above 1000 | 100 ms |
| Cytoplasmic cAMP (nM) | 200 | above 2000 | above 5000 | 500 ms |
| Cytoplasmic IP3 (nM) | 10 | above 1000 | none | 50 ms |
| ATP/ADP ratio | 5 | below 2 | below 1 | 10 s |
| ROS (fraction of electron flow) | 0.01 | above 0.03 | above 0.05 | 60 s |

"Recovers in" is the time for the gap to rest to shrink by 1/e. A threshold counts only when
strictly passed, matching the contract's `<` and `>` triggers.

## Pathological states

| State | Fires when |
|---|---|
| `mitochondrial_dysfunction` | ATP/ADP < 1, or mitochondrial membrane potential > −90 mV, or ROS > 0.05 |
| `er_stress_chronic_upr` | ER folding capacity < 0.5, or `upr_activation_threshold_exceeded` raised |
| `dna_damage_checkpoint_failure` | nuclear envelope integrity < 0.5, or `unrepaired_dsb_count > 10` raised |
| `lysosomal_storage_disease` | lysosomal pH > 5.5, or `cathepsin_deficiency` raised |
| `cytoskeletal_disintegration` | `microtubule_depolymerization_signal` or `actin_severing_pathological` raised |

The five "raised" triggers name no parameter in the contract, so they cannot be computed from
cell state. They stay off until a caller raises them by their exact text.

**Parameter ranges are not clamps.** Two triggers sit exactly on a range bound: membrane
potential > −90 mV with range [−200, −90], and lysosomal pH > 5.5 with range [4.0, 5.5]. The
pathological value is therefore outside the declared range, so `SetParameter` stores any finite
value and `IsParameterInRange` reports whether it is in range.

## Files

| File | Role |
|---|---|
| `Model/eml_contract.json` | The contract, as received. |
| `Model/regenerate.py` | Generates the data header; `--check` verifies; `--lint` reports inconsistencies. |
| `EukaryoticCellData.h` | The contract's plain data as `constexpr` tables. **Generated — do not edit.** |
| `EukaryoticCell.h` | The core: lookups, status, recovery, pathologies, the two equations. Standard C++ only. |
| `Tests/StandaloneEukaryoticCell.cpp` | 40 checks against the real headers; runs without Unreal. |
| `Source/DeepTreeEcho/EukaryoticCellComponent.{h,cpp}` | `UEukaryoticCellComponent`, a thin wrapper for actors and Blueprints. |
| `Scripts/verify-eukaryoticml-module.sh` | Syntax-checks the component and runs `regenerate.py --check`. |

## Using it

Add `UEukaryoticCellComponent` to an actor. It recovers every frame. **Nothing feeds it**: it
holds the cell's state but does not decide what disturbs the cell. Call `Disturb`,
`SetHomeostat`, `SetParameter` or `RaiseCondition` from whatever models exertion, damage or load.

- **Read:** `GetEnergy`, `GetStress`, `GetStatus`, `GetHomeostat`, `GetParameter`,
  `IsParameterInRange`, `GetActivePathologies`, `IsPathologyActive`.
- **Drive:** `Disturb`, `SetHomeostat`, `SetParameter`, `RaiseCondition`, `ResetCell`,
  `SetRecoveryRate`, `AdvanceTime`.
- **Equations:** `CalculateReactionRate`, `CalculateEnergyCharge`, `GetApiLatencySeconds`.
- **Events:** `OnStatusChanged`, `OnPathologyChanged`.

`UEmbodiedCognitionComponent`, the natural consumer of Energy and Stress, lives in the root
`DeepTreeEcho/` tree that UnrealBuildTool does not compile, so the component cannot reference
it from C++. Wire the two in Blueprint.

From native code, with no engine:

```cpp
#include "EukaryoticCell.h"

EukaryoticML::FCell Cell;
Cell.Disturb(EukaryoticML::Calcium, 500.0);
const EukaryoticML::FState& State = Cell.Tick(DeltaSeconds);
// State.Energy, State.Stress, State.Worst, State.Homeostatic[i], State.bPathologyActive[p]
```

To run the component headless, use the host from `.claude/skills/run-deep-tree-echo-unreal/`:

```bash
.claude/skills/run-deep-tree-echo-unreal/driver.sh run <<'EOF'
spawn UEukaryoticCellComponent cell
cell set ros 0.06
cell state
tick 120
cell state
EOF
```

## Verification

```bash
./DeepTreeEcho/Tests/run_all.sh --syntax          # every harness, plus the header syntax survey
./Scripts/verify-eukaryoticml-module.sh           # component against StandaloneShim/, and the contract
python3 DeepTreeEcho/EukaryoticML/Model/regenerate.py --lint
```

**Not verified:** `UEukaryoticCellComponent` has been syntax-checked against the stand-in engine
headers and run in the headless host, not built with UnrealBuildTool or run through UHT. Its
reflection macros, Blueprint exposure and behaviour in a running game are untested.

## What `--lint` finds in the contract

The contract's hash, counts and parameter ranges all verify. It also disagrees with itself in
places. The contract is not edited to resolve these; where the generated header needs a decision,
it is made in `regenerate.py` and written down there.

- **Two ids for one organelle.** `endoplasmic_reticulum` in the config schema, `er` in the API,
  protocols and triggers. Both are accepted here.
- **`cytoplasm`** takes part in five protocols but is neither an organelle nor an API module.
- **Copy numbers stated twice, differently:** Complex I 500,000 and 50,000; ATP synthase
  1,000,000 and 100,000; ribosomes 10,000,000 and 4,000,000; nuclear pores 3,000 and 2,000.
- **ATP synthase:** the listed subunits add up to 20, more than `total_subunits` 16.
- **Stress types do not line up.** `trigger_stress_response` accepts `heat_shock`, `hypoxia`,
  `er_stress`; the stress pathways are typed `thermal`, `hypoxic`, `proteotoxic`.
- **`genotoxic_stress_response`** has terminal outcome "adaptation" while its own outputs
  include senescence and apoptosis.
- **Hexokinase:** glucose 6-phosphate is an allosteric inhibitor with Ki 50 µM and a competitive
  one with Ki 100 µM. The rate equation here uses the competitive list.
- **ATP/ADP:** cytoplasmic ATP 3 mM over ADP 0.3 mM is a ratio of 10; the homeostatic variable
  rests at 5.
- **Two triggers cannot fire inside their parameter's range** (see "Parameter ranges are not
  clamps" above).
- **Five triggers name no parameter** (see "Pathological states" above).
- **Two parameters are not single numbers** and are left out of the tables:
  `mitochondria.network_state`, `cell_membrane.signaling_modes`.

One more that `--lint` cannot compute: the `vesicle_trafficking` timescale has a range of
5–60 s, while its own stated basis is "ER→cis-Golgi ~10 min".
