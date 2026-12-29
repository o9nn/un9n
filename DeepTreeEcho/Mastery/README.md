# Mastery Embodiment Binding

Makes measured competence **visible in a body**. Skill systems know how good the agent is; avatar
systems know how to move a face. Nothing joined them. This does.

The core claim: **expertise is legible far more in motion economy than in facial expression.** An
expert does not visibly hurry, does not overcorrect, does not fidget, and their gaze arrives where
it needs to be before the event does. A binding that expressed mastery mainly through the mouth
would read as smugness, not skill — so competence drives `MotionEconomy`, `GazeSteadiness`,
`ReactionSharpness` and (inversely) `IdleFidget` much harder than it drives smiling.

## The invariant this exists to protect

> **UNKNOWN IS NOT EXCELLENCE.**

An avatar that carries herself like a grandmaster because her competence was never sampled is
worse than one that looks like a novice — it is a confident lie about the system's own state.

Enforced by **two independent guards**, deliberately redundant because a single guard is one edit
away from being removed:

1. **Guard 1 (per-channel).** Every channel read goes through `Get<Channel>(IfUnknown)`, forcing
   the caller to state a fallback at the point of use. All fallbacks lean novice.
2. **Guard 2 (global).** `ExpressionIntensity` is capped by `FMasterySignal::GetSignalTrust()`,
   which multiplies channel coverage × saturating evidence count × freshness. Even if Guard 1 were
   subverted, an untrusted signal cannot drive a strong pose.

Verified adversarially: a signal claiming `EvidenceCount = 10000` with **zero** measured channels
yields trust `0.0` and stays pinned at the persona's unknown-state cap.

## Architecture

```
   producers  ->  FMasterySignal  ->  [ + FMasteryPersonaProfile ]  ->  FMasteryEmbodimentPose  ->  backend
  (any system)   13 channels,          persona = pure data,            FACS AUs + body/motion      (MetaHuman,
                 each with a           never a subclass                scalars, rig-neutral         Live2D, …)
                 validity bit
```

`MasteryEmbodimentBinding::Evaluate` is a **pure function** — no rig, no component, no world.
That is what makes it testable without Unreal.

| File | Role |
|---|---|
| `MasterySignal.h` | The narrow contract. Zero deps beyond `CoreMinimal`. Mentions no skill/combo/RL type, so any producer can satisfy it. |
| `MasteryEmbodimentPose.h` | Backend-neutral output. No Live2D parameter IDs, no MetaHuman curve names — a backend cannot leak its vocabulary upward because there is nowhere to put it. |
| `MasteryPersonaProfile.h` | Persona as data. Temperament modulates presentation; it never grants competence. |
| `MasteryEmbodimentBinding.{h,cpp}` | All rule evaluation, plus frame-rate-independent smoothing. |
| `Personas/MelodyPersona.h` | Melody, as a struct literal. No class, no asset path. |
| `Personas/CompetitivePersonas.h` | Aion and Toga temperaments, plus a weighted `Blend()`. |
| `Competitive/CounterAdaptivePolicy.h` | Safe exploitation — see the competitive section below. |
| `Backends/MelodyLive2DBackend.h` | Melody's Live2D face; adds the body layer's offsets when given them. |
| `Backends/MasteryBackendBody.h` | The body: a seeded driver turning motion-quality channels into dynamics, realized on the UE5/MetaHuman skeleton and on Live2D. |
| `Tests/StandaloneBodyBackend.cpp` | Measures overshoot, wind-up, fidgets, sway and saccades — master vs novice on identical random draws. |
| `Tests/StandaloneMasteryBindingVerification.cpp` | 21 assertions, runs without UE. |
| `Tests/StandaloneCompetitiveVerification.cpp` | 10 assertions, 8-opponent tournament. |
| `Simulation/DuelGame.h` | Frame-accurate 1v1 duel — space, timing, commitment, resources. |
| `Simulation/DuelAgent.h` | Skill-parameterized agents + the telemetry → `FMasterySignal` derivation. |
| `Tests/StandaloneDuelSimulation.cpp` | 16 assertions, Tier-1 end-to-end integration. |
| `Simulation/DuelBodyCues.h` | Duel frame events → `FDriver::React()` cues, so a fighter's body answers the fight. |
| `Tests/StandaloneDuelBody.cpp` | Real matches → real binding → body: overshoot and wind-up during play, plus a same-events control. |

Build and run **every** harness in the repo (both `GameTraining/Tests/` and `Mastery/Tests/`):

```
./DeepTreeEcho/Tests/run_all.sh            # build + run all, exit code = number of failures
./DeepTreeEcho/Tests/run_all.sh --syntax   # also compile the real headers
```

Harnesses are **discovered**, not listed — a new `Standalone*.cpp` under any `Tests/` directory is
picked up with no edit to the runner. CI runs both modes on every push
(`.github/workflows/ci-standalone-tests.yml`).

A single harness, if you want just one:

```
g++ -std=c++17 -O2 -I Mastery/Tests/StandaloneShim -o masteryverify \
    Mastery/Tests/StandaloneMasteryBindingVerification.cpp && ./masteryverify
```

## Melody

Melody is a `FMasteryPersonaProfile` **literal** — no class of her own, no `.moc3`, no texture
path, no asset reference. Her rig attaches at the *backend* layer — which is exactly what
happened: `live2d-mel` arrived as a direct upload, and `Backends/MelodyLive2DBackend.h` was added
without changing a single line of `MelodyPersona.h`, the binding rules, or the pose struct. The
backend-agnostic boundary paid for itself.

Her profile is temperament only: demonstrative (`ConfidenceDisplayStyle 0.72`), composed
(`0.70`), legibly absorbed when in flow (`0.80`), playful (`0.55`). **Melody at competence 0.1
looks like a cheerful novice.** The profile cannot grant skill she has not demonstrated — test 3
asserts exactly this.

## Verified facts this design depends on

Established by reading the actual files, not assumed. Re-check before relying on them.

- **`un9n` HAS `Source/DeepTreeEcho/GamingMasterySystem.{h,cpp}`** with the real flow model
  (`FFlowStateMetrics`, `IsInFlowState()`, `FOnFlowStateEntered`). It has exactly **one**
  `UGamingMasterySystem`, so no duplicate-UCLASS collision.
- **`u9n` has a DIFFERENT `UGamingMasterySystem`** at `DeepTreeEcho/GameTraining/` (reflex tiers,
  combos, opponent modelling, timing windows — but no flow model), *plus* a second one at
  `Source/DeepTreeEcho/`. Those two declare the same `UCLASS` and the same `USTRUCT FOpponentModel`,
  so **they cannot both compile into one module**. Porting u9n's version into `un9n` is not merely
  undesirable, it is not compilable. Hence the narrow-interface approach.
- **`un9n` HAS a Live2D stack** at `UnrealEcho/Live2DCubism/` (`Live2DCubismAvatarComponent`,
  `ExpressionSynthesizer`, `CubismSDKIntegration`, `PhysicsDeformer`) — but `UnrealEcho/` contains
  **only one `.Build.cs`** (`TensorLogic/`). Live2D is therefore **not a linkable module**. Do not
  depend on it. This is the strong reason for backend-agnosticism, beyond mere preference.

## Status

**Built and verified:** the signal contract, the pose currency, the persona profile, the binding
rules, the Melody persona, and the standalone test (21/21).

**Also built since:** the competitive layer (below), Aion/Toga personas with blending, and
Melody's Live2D backend.

**Body backend (built).** Both face backends dropped every motion-quality channel, so a master
and a novice rendered identically except for the face. `Backends/MasteryBackendBody.h` turns
them into dynamics rather than curves, because none of them is a pose:

| Channel | Becomes | Measured (Melody, master vs novice, via the real binding) |
|---|---|---|
| `MotionEconomy` | damping ratio of every postural spring (0.30 → 1.0) | overshoot 0.0% vs 9.4% |
| `ReactionSharpness` | onset latency 280 → 40 ms, spring stiffness | onset 83 vs 250 ms |
| `IdleFidget` | Poisson weight shifts, up to 8/min | 1 vs 14 in 120 s |
| `MicroMovementRate` | amplitude of incommensurate spine/neck sway | 0.40° vs 0.79° RMS |
| `SaccadeRate` (+ gaze wander) | Poisson ballistic eye jumps, reach from steadiness | 105 vs 337 in 120 s |
| `ShoulderTension` | clavicle elevation, arriving through the spring | 8° at tension 1 |

**Gating is a lerp to neutral, not a multiply.** For a face zero is neutral; for motion quality
zero is the *grandmaster* — no fidget, no sway, perfect damping. Scaling by intensity would make
an unmeasured character stand with expert stillness. Here intensity lerps each channel toward
the pose's neutral default, so an unmeasured character moves like an ordinary person.
`StandaloneBodyBackend` section 7 asserts this directly.

Realized on the UE5/MetaHuman skeleton (`pelvis`, `spine_01..05`, `clavicle_l/r`,
`neck_01/02`, `FACIAL_L/R_Eye` — names from `DNABodySchemaBinding.cpp` and the shipped DNA) and
on Melody's Live2D rig, where the body angles and eyeballs are shared with the face and so arrive
as additive offsets, within the authored ±3°. `ParamBodyAngleY` is assumed and guarded.

**Driven by the duel.** `MotionEconomy` and `ReactionSharpness` only show in how a body answers
a cue, so they need a producer. `DuelGame` now records per-frame events (attack started, hit
landed, hit taken, blocked, dodged, punished, whiffed), and `Simulation/DuelBodyCues.h` turns the
strongest one each frame into a `React()`: positive presses in, negative pulls back. Cues carry
**no skill** — a master and a novice who are hit get the identical cue — so every difference in
how they take it comes from the measured pose. Over 60 real master-vs-novice rounds, when both
bodies answer the *same* novice event stream: overshoot 1.1% vs 3.4% of travel, wind-up 9 vs 12
frames (150 vs 200 ms), and all 2,770 cues are answered.

Wiring it up exposed a driver bug the single-cue tests could not: `React()` restarted one shared
timer on every cue, so in a fight a slow character's wind-ups were reset before they finished and
dense cues were never answered. Each cue now has its own timer.

**Routed by the character template.** `FCharacterMotion::BodyStandard` declares the body rig
(`UE5Skeleton`, `Live2DCubism` or `None`) the same way `EFacialRigStandard` declares the face, and
`CharacterRigDispatch::ApplyEmbodiment` routes both — so the template, not the caller, decides
where the body lands. Three refusals: a `UE5Skeleton` body on a mesh whose `SkeletonId` is not
`UE5_Manny`/`MetaHuman` *and* that declares no `BoneRemap` (Genesis and Mixamo name the joints
differently, so every bone write would silently miss), a Live2D body without a Live2D face (the
body rides the face's shared parameters), and no declared body at all. `Validate()` reports all
three. The dispatch stays stateless: the caller's `FDriver` owns time and passes its frame in.
`FCharacterMotion::VerifiedBoneNames` is the body's `VerifiedShapeNames`:
`CharacterRigDispatch::FindUnverifiedBones` lists every joint the skeleton backend would drive that
the rig is not verified to have. It matters more for the body than for the face, because the
backend skips missing bones silently and a missing `clavicle_l` looks exactly like a composed
character who never raises her shoulders.

**Every declarable rig is drivable.** `ARKit52` was a declared facial standard with no backend
— the standard the asset spec commits the shipped avatar to — and dispatch refused it.
`Backends/MasteryBackendARKit.h` now speaks it, using the MetaHuman backend's catalog weights
wherever ARKit splits an action unit the same way and collapsing the AU onto ARKit's single shape
where it doesn't. Per side, per AU, the same pose produces the same total on both rigs, with one
structural exception: ARKit has no lip-tightener (AU23) shape, so `MouthTension` moves 0.5 vs
0.9 for the same input. ARKit also cannot put asymmetry on the inner brow or the chin
(`browInnerUp`, `mouthShrugLower` have no side); the smirk keeps its lean through the mouth
corners, identically on both rigs (+0.201 at asymmetry 0.67). Every name it writes is checked
against `Shapes52`, Apple's 52 — the asset guide's checklist had listed only 49, and now lists
all 52.

Rigs that speak no built-in vocabulary are driven through a rename table, never a guess:
`Custom` faces rename an ARKit or MetaHuman decomposition (`CustomBaseStandard` +
`CustomShapeMap`), and a `UE5Skeleton` body on another skeleton renames joints (`BoneRemap`).
`Character/RigRemap.h` sums many-to-one mappings and writes each target once, so five UE5 spine
joints on a three-bone Mixamo spine still receive the whole bend (4.0° in, 4.0° out; last-writer
-wins would deliver 2.4°). `FindUnmappedShapes` / `FindUnmappedBones` list what a table leaves
out. With no table, dispatch returns `MappingNotDeclared` and `Validate()` says why.

`Tests/StandaloneRigCompleteness.cpp` enumerates every face × body combination (35) and checks
that dispatch reaches the rig **exactly** when `Validate()` accepts the template: 9 are fully
driven, 26 are refused with a reason, and none is accepted and then only partly driven. The
harness was mutation-tested: summing replaced by overwriting, and each Custom validation rule
removed in turn, are all caught.

**Every channel reaches every rig.** The channel census only showed each pose channel reaching
*some* rig. Driving each of the 23 channels alone on each of the 9 drivable face × body
combinations found real gaps: `HeadTilt` reached no 3D rig (the MetaHuman backend computed a head
orientation and returned it to callers who never wrote it), and `JawTension`/`ChinRaise` reached
nothing on Melody's Live2D rig. Head tilt is now the `head` joint, driven through the body
driver's economy-shaped spring. On Live2D, a raised chin lifts the head (`ParamAngleY`), and a
clenched jaw or pressed lips shut and flatten the mouth. The Live2D tests against authored
expressions are unchanged. `StandaloneRigCompleteness` now checks 23/23 on all 9 rigs and prints
`rig=complete` only when that holds together with the 35-combination dispatch check; its header
gives the full definition.

**The rig blinks.** All three face backends said a "blink driver" owned blink timing, and none
existed, so no rig ever closed its eyes: `BlinkRate` produced at most a faint sustained squint.
The body driver, which already owns time, now starts blinks at the pose's rate (a 250 ms lid
profile, closing in 70 ms and opening more slowly), and `FBodyMotionFrame::EyeClosure` reaches
whichever face rig the template declares. Measured over 30 minutes: 15/min requested → 15.3,
6/min (deep focus) → 6.1, 60/min → 61.0, and an *untrusted* signal asking for 6/min blinks at the
neutral 15.3 — an unmeasured character does not get an expert's suppressed rate. Live2D,
MetaHuman, ARKit and Custom faces each shut fully and reopen fully. Blinks use their own random
stream, so every existing body and duel measurement is byte-for-byte unchanged
(`Tests/StandaloneBlink.cpp`).

**Fed by the real game-training systems.** `Providers/MasteryProviderAdapters.h` turns what
`UGameSkillTrainingSystem`, `UGamingMasterySystem` and `UReinforcementLearningBridge` measure into
`FMasterySignal`, and `MasteryProviders::Aggregate` merges them. The adapters read plain snapshot
structs, so they are tested here; `Providers/MasteryProviderGlue.h` is the UE-side half that fills
the snapshots from the live components and only copies fields (it needs UE to compile).

It was not mechanical. None of the three producers separates "never measured" from "measured",
and each has a default that reads as a confident state:

- `UGamingMasterySystem` with no performance reported computed flow as 0.700000048, at its own
  0.7 entry threshold, so an unmeasured player was reported **in flow** on the first tick, with a
  challenge balance of 0 (defined as perfectly matched). Fixed at the source:
  `FlowObservationCount` now counts `UpdateFlowState()` calls, and the tick does not compute flow
  until there has been one. The adapter also refuses flow until that count is non-zero.
- `FSkillAttempt::TimingAccuracy` stays at 0, defined as *perfect*, whenever the skill has no
  timing window or the attempt has one input. The glue marks which attempts were actually timed.
- `FCognitiveModulation::Confidence` holds its 0.5 default for the bridge's first 100 steps.

The RL bridge's `Arousal`, `Confidence`, `Frustration` and `FlowState` are all functions of one
number, the average reward (`FlowState` only ever takes 0.8 or 0.4), so that adapter emits **one**
channel. Emitting four would count one measurement four times in the signal's trust. Together the
three providers cover 9 of 13 channels; nothing in the repo measures reflex latency, prediction
accuracy, frustration or arousal. The aggregator weights each provider by its evidence and its own
freshness, drops wholly stale ones, and reports disagreement between providers rather than
averaging it away. Measured end to end through the real binding, an expert snapshot gives motion
economy 0.90 against a novice's 0.33, and three unmeasured providers give exactly the pose of an
empty signal (`Tests/StandaloneMasteryProviders.cpp`, mutation-tested).

**Run every tick by a component.** `UMasteryEmbodimentComponent`
(`Source/DeepTreeEcho/MasteryEmbodimentComponent.h/.cpp`) is the engine-side caller: each tick it
snapshots the providers on its actor, aggregates them, evaluates the binding and ticks the body
driver, and exposes the pose, the body frame and `ApplyToRig()`. It is deliberately thin. Every
decision is in `Providers/MasteryEmbodimentDriver.h`, which is tested standalone
(`Tests/StandaloneMasteryEmbodimentDriver.cpp`, mutation-tested):

- Providers are polled every `ProviderPollInterval` (0.25 s), not every frame; the first tick
  always polls. Counting the polling frame itself matters: without it 0.25 s at 60 fps polled every
  16 frames.
- Between polls the cached reading **ages**. A component that aggregated once and reused the
  result would freeze the signal's age, and a player who stopped playing ten minutes ago would keep
  an expert's carriage indefinitely. An empty poll (providers removed) drops trust to zero at once.
- Readings from producers the module cannot see arrive through `SetExternalReading(Source, …)`,
  one per source, ageing from arrival.

Three things had to change for that to work in the engine at all:

- **The binding was never compiled into the module.** `MasteryEmbodimentBinding.cpp` is outside
  `Source/DeepTreeEcho/`, so anything calling it would have failed to link.
  `Source/DeepTreeEcho/MasteryEmbodimentBindingUnit.cpp` now compiles it there, and its helpers moved
  inside `namespace MasteryEmbodimentBinding` so a unity build cannot collide them with other files.
- **Stale readings kept an expert's body.** Staleness only ever capped expression intensity; the
  channel values ignored it, so a minute-old master at zero trust still had motion economy 0.73,
  fidget 0.07 and gaze steadiness 0.92 (unmeasured: 0.25, 0.65, 0.30). The contract always said
  "stale signals should decay toward neutral"; the binding now blends each channel toward its
  unmeasured fallback by freshness alone (full up to 5 s, none by 60 s). Every pre-existing harness
  produces byte-identical output, because live readings are under 5 s old.
- **Only one provider is reachable from the engine.** `UGamingMasterySystem` is in the module and
  is found automatically. `UGameSkillTrainingSystem` and `UReinforcementLearningBridge` are in
  `DeepTreeEcho/GameTraining/`, which UBT does not compile, so the component cannot name them; feed
  them through `SetExternalReading()` until GameTraining moves into the module.

The component is syntax-checked against `StandaloneShim/` by `Scripts/verify-mastery-module.sh`
(now a CI step). It has **not** been through a real UnrealBuildTool/UHT build.

**Still not built:** the GameTraining migration that would let the component snapshot all three
providers itself, and engine-side rig sinks (`IFacialCurveSink`, `IBodySkeletonSink`) over a real
skeletal mesh for `ApplyToRig()` to write into.

Two design coefficients were corrected by the test rather than by review:

- `Ease` originally summed to 1.3 and saturated, pinning a demonstrative persona at a
  near-maximum grin and making the mouth a *bigger* skill-tell than motion economy — inverting
  the design principle. Coefficients now sum to 1.0.
- Motion economy is not perfectly persona-invariant: composure reduces strain, and less strain
  protects execution. That effect is real and kept; the test isolates the skill-derived component
  at zero strain rather than denying it.

---

## Competitive layer — "undefeated"

`Competitive/CounterAdaptivePolicy.h` + `Tests/StandaloneCompetitiveVerification.cpp`.

**Undefeated is defined as: no opponent achieves a winning record.** Not "wins every match" —
that claim is false and unachievable. Against a Nash-equilibrium opponent nobody gains expected
value, ever; that is arithmetic, not skill. A benchmark demanding "always wins" could only be
passed by rigging it.

The policy interpolates equilibrium ↔ soft best-response by an exploitation weight λ that must be
*earned*, held down by two independent brakes (mirroring the embodiment binding's two-guard
pattern):

- **Brake 1 (evidence)** — λ scales with the opponent's distance from equilibrium × saturating
  sample count, taken over whichever of the **marginal** or **sequential** model currently
  predicts better.
- **Brake 2 (results)** — a performance monitor. Sustained negative results while deviating is
  the signature of being counter-read, so λ is cut multiplicatively and recovers slowly (much
  slower than it retreats, so an opponent cannot bait it back out with a few soft rounds).

### Anti-rigging

Five of the eight opponents exist specifically to defeat an exploiter: `FrequencyCounter`
(best-responds to *our* history), `RegretMatcher` (no-regret learner), `NashPlayer`
(mathematically unbeatable), `Trapper` (plays exploitably to bait deviation, then counters the
bias it induced), and `Oracle` (**sees our exact mixed strategy each round**). Greedy exploitation
loses to all five; pure equilibrium beats nobody. Passing requires the tradeoff to genuinely work.

### Results (3000 rounds × 5 seeds)

| Opponent | EV/round | Record |
|---|---|---|
| Nash (equilibrium) | +0.004 | draw — optimal |
| Biased (70% rock) | +0.189 | win |
| Cycler (R,P,S…) | +0.703 | win |
| FrequencyCounter | +0.190 | win |
| RegretMatcher | +0.020 | win |
| WinStayLoseShift | +0.053 | win |
| Trapper | +0.152 | win |
| Oracle (sees our strategy) | +0.023 | draw — brake retreats to 0.70 |

### Two honest notes on the numbers

- **A pure best-response scores ~0.55 against the biased opponent; we score ~0.19.** That gap is
  the price of the safety property, not a defect — a pure BR is itself a pure strategy and loses
  outright to the five counter-exploiters. The assertion bar is set at "meaningfully exploits"
  rather than at the unconstrained optimum, because tuning until 0.55 would mean overfitting this
  benchmark and forfeiting the record it exists to verify. `MaxExploitation` was swept
  (0.75/0.85/0.95); all stayed undefeated, and 0.85 was kept as the middle with margin.
- **The sequential model was added because the harness caught its absence.** A deterministic
  cycler is perfectly predictable yet has an exactly *uniform* marginal distribution, so the
  original frequency-only model scored **0.004** against it — seeing equilibrium where there was
  total predictability. Conditioning on the opponent's previous action took it to **0.703**.

Two further test errors were mine, not the code's: the brake assertion originally fired against
`FrequencyCounter`, which she had *started beating* (a brake is a losing-position mechanism, so
`Oracle` was added to test it properly); and the first threshold pair was set from intuition
rather than from the game's theoretical maxima.

## Personas

`Personas/CompetitivePersonas.h` adds Aion (chaotic, near-total composure, deliberately illegible
effort) and Toga (predatory focus, low composure, highest flow legibility), plus a weighted
`Blend()`.

`Blend` takes the **minimum** `UnknownStateIntensityCap` rather than the weighted average — the
"unknown is not excellence" ceiling must be the most conservative of its parents, or persona
fusion becomes a laundering route around the invariant.

## Melody's rig

`Backends/MelodyLive2DBackend.h` — the only file in the module that knows a rig-specific
parameter name.

Her model binary (`miara_pro_t03.moc3`) is served from external storage and is not in the
`live2d-mel` repository, so her parameter list could not be fully enumerated. **Confirmed** from
`melody.model3.json`: `ParamEyeLOpen`, `ParamEyeROpen` (EyeBlink), `ParamMouthOpenY` (LipSync),
and motion groups `Idle` / `Tap` / `Flick`. Everything else is standard-Cubism naming and is
marked **assumed**, written through `ApplyOptional()` so a missing ID degrades one channel
silently instead of erroring or writing to the wrong parameter. Verify and promote the assumed
list when the `.moc3` is available.


---

## Tier-1 integration — the stack on a real game

`Simulation/DuelGame.h` + `Simulation/DuelAgent.h` + `Tests/StandaloneDuelSimulation.cpp`.

Every other harness tests a pure function against hand-written input. Those proved the binding
rules are self-consistent; they proved nothing about whether the contract can be **satisfied from
real play**. This closes that gap:

```
gameplay -> telemetry -> FMasterySignal -> embodiment binding -> pose
```

The duel is the smallest game with genuine skill depth: **space** (attacks only reach inside a
range), **timing** (startup / active / recovery frames, so a whiff leaves you punishable), and
**resources** (stamina gates blocking and dodging, so turtling is not free). Those three are what
let mastery be measured rather than declared.

Notably this test compiles the **real** `MasterySignal.h` via a two-typedef shim
(`Tests/StandaloneShim/CoreMinimal.h`) rather than mirroring the struct — so the contract header
itself is under test. If that shim ever needs to grow, it means a header has acquired an engine
dependency it should not have.

### Results (60 rounds per matchup)

| Matchup | Record | Reading |
|---|---|---|
| master vs novice | 60–0–0 | game rewards skill |
| master vs average | 59–0–1 | monotone |
| average vs novice | 55–0–5 | monotone |
| master vs master | 24–12–24 | even, no seat advantage |

Signals derived from that play, master vs novice:

| Channel | Master | Novice |
|---|---|---|
| Competence | 0.830 | 0.118 |
| ExecutionQuality | 0.555 | 0.357 |
| TimingPrecision | 0.665 | 0.093 |
| ReflexReadiness | 0.929 | 0.143 |
| Signal trust | 0.759 | 0.765 |

### Three things the numbers say

- **Punish conversion separates players; hit rate barely does.** `TimingPrecision` spans
  0.093 → 0.665 while `ExecutionQuality` moves only 0.357 → 0.555. That matches how real
  fighting games actually differentiate skill, and it emerged from the mechanics rather than
  being designed in.
- **Signal trust is near-identical for both (0.759 vs 0.765), and that is correct.** Trust
  measures *evidence quality*, not skill — a novice generates just as much evidence (more
  attacks, in fact). Conflating the two would have been a design error.
- **Sensitivity is weak at the top.** A 60–0 master-vs-novice result means this test cannot
  detect a regression that makes the master merely *somewhat* worse. The skill dials are far
  apart by design (it is the load-bearing "does skill matter" check), but a graded ladder of
  closer matchups would make a better regression detector. Worth adding.
