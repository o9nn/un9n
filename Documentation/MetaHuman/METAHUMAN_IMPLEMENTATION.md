# MetaHuman Implementation of Deep Tree Echo Avatar

**Status:** Complete v1
**Date:** 2026-10-09
**Scope:** C++ runtime, blueprint composition, materials, animation, VFX

This document is the single-page reference for the MetaHuman incarnation of the
Deep Tree Echo (DTE) avatar. The implementation uses the MetaHuman DNA rig
(bundled in `MetaHuman-DNA-Calibration/`) as the embodied substrate for the
Deep Tree Echo cognitive core, with crystal angel wings, bioluminescent
markings and a multi-pose state machine driven by the reference reels in
`videosrc/`.

## 1. Component map

```
AMetaHumanDTEAvatar  (Character)
├─ SkeletalMeshComponent "FaceMesh"            # DNA-driven head mesh (morph targets)
├─ UMetaHumanDNABindingComponent "DNABinding"  # Loads .dna, exposes rig/blend shapes
├─ UDTEExpressionSynthesizerComponent          # Mood -> catalog pose -> blend shapes
├─ UDTECrystalWingComponent "Wings"            # Angel wings + sweep attack VFX
├─ UDTEBioluminescenceComponent "Bioluminescence"
│     └─ MaterialParameterCollection: MPC_DeepTreeEcho
├─ UDTEPoseStateMachineComponent "PoseStateMachine"
└─ UEmbodiedCognitionComponent "Embodiment"    # 4E body schema, DNA-sourced
```

All six components are created in `AMetaHumanDTEAvatar::AMetaHumanDTEAvatar()`
so Blueprint subclasses only need to wire assets.

## 2. Data flow

```
DeepTreeEchoCore
  (12-step cycle, 3 streams, triadic sync)
            │
            ▼
   EDTECognitiveMood  (Idle / Perceiving / Reflecting / Engaging /
                       Discovering / CombatReady / Sneaking)
            │
   AMetaHumanDTEAvatar::SetCognitiveMood
            │
      ┌─────┴─────────────────────────────┬────────────────────┐
      ▼                                   ▼                    ▼
UDTEExpressionSynth               UDTEPoseStateMachine   UDTEBioluminescence
      │                                   │                    │
      ▼                                   ▼                    ▼
UDTEExpressionCatalog           EDTEPoseState           MaterialParamCollection
   (pose IDs)                   (ABP state picker)      (DTE_FaceMarkings,
      │                                                  DTE_ChokerLED, ...)
      ▼
UMetaHumanDNABinding
   SetBlendShapeTarget("mouth_smile_L", 1.0)
   SetBlendShapeTarget("eye_squint_L", 0.4)
   ...
      │
      ▼
AMetaHumanDTEAvatar::Tick → FaceMesh->SetMorphTarget(...)
```

## 3. DNA integration

**Source rig:** `MetaHuman-DNA-Calibration/data/mh4/dna_files/Ada.dna` (default),
`data/dna_files/Taro.dna` (alternative), or any custom Quixel Bridge export.

**Runtime loader:** `UMetaHumanDNABindingComponent::LoadDNA()`
- Resolves `DNAFilePath` relative to the project
- Populates `FMetaHumanDNARig` with joints, blend shape channels and meshes
- Marks protected joints (`neck_01`, `neck_02`, `FACIAL_C_FacialRoot`) that
  calibration operations must never remove or rename
- Builds name→index lookup tables for O(1) runtime queries

**Blend shape pipeline:**
1. `SetBlendShapeTarget(name, weight)` writes a target
2. `TickBlend(dt, rate)` interpolates current weight toward target
3. The avatar's `Tick()` pushes current weights to `FaceMesh->SetMorphTarget`

In a shipping build, swap the stub in `MetaHumanDNABinding.cpp::LoadDNA()`
for the DNACalib reader:

```cpp
dna::FileStream Stream(TCHAR_TO_UTF8(*ResolvedPath),
                       dna::FileStream::AccessMode::Read,
                       dna::FileStream::OpenMode::Binary);
dna::BinaryStreamReader Reader(&Stream, dna::DataLayer::All);
Reader.read();
if (!dna::Status::isOk()) { /* fail */ }

for (uint16 i = 0; i < Reader.getJointCount(); ++i) { /* copy joint */ }
for (uint16 i = 0; i < Reader.getBlendShapeChannelCount(); ++i) { /* copy */ }
Rig.DatabaseName = ANSI_TO_TCHAR(Reader.getDBName());
Rig.Version = DetectRigVersion(Rig.DatabaseName);
```

## 4. Expression catalog

`UDTEExpressionCatalog` is the canonical cognitive-state → face-pose table.
It mirrors `Analysis/expression_catalog.md` so documentation, reference frames
and runtime use one vocabulary.

**Categories:** Foundational, Joy, Wonder, Serenity, Speaking, Focus, Playful,
Anime, Punk.

**Pose IDs** (24 total) each resolve to a `TMap<FString,float>` of blend shape
weights plus a `BlendInSeconds` / `BlendOutSeconds` pair and a `DisplayName`.

**Microexpressions** (7) are additive overlays with a configurable duration
(`UDTEExpressionSynthesizerComponent::MicroExpressionDuration`, default 0.35s).

**Transition rules:** `SuggestTransitionMicro(From, To)` returns the micro
to fire between any two pose IDs (e.g. Contemplative→Discovery fires
`mEXP_01_UnilateralBrow`).

## 5. Pose state machine

Pose set, chosen to match the three uploaded reference reels and the two
breakdown sheets:

| State | Walk speed | Source reference |
|-------|-----------|------------------|
| `Idle`         | 0   | multi_pose_reel.mp4 (frame 0) |
| `HeroStance`   | 0   | multi_pose_reel.mp4 (combat-ready pose) |
| `Contemplate`  | 0   | multi_pose_reel.mp4 (hand-to-chin pose) |
| `CautiousWalk` | 180 | dte_player_cautious_walk.mp4 |
| `StealthSneak` | 120 | dte_stealth_sneak_to_cover.mp4 (approach) |
| `CoverCrouch`  | 0   | dte_stealth_sneak_to_cover.mp4 (cover) |
| `CombatReady`  | 220 | wing-sweep breakdown (keyframe 0) |
| `WingSweep`    | 60  | wing-sweep breakdown (0.8s full arc) |

`RequestPose(NewPose, BlendOverride)` publishes the state; the actual pose
asset selection lives in `ABP_DeepTreeEcho_Avatar` (see §8).

## 6. Crystal wings VFX

`UDTECrystalWingComponent` implements the attack timeline from the breakdown
sheet exactly:

| Normalized T | Phase      | Driven channels |
|-------------:|------------|-----------------|
| 0.00 - 0.19  | Windup     | RibbonIntensity↑, ShardShedRate↑, HeatDistortion↑ |
| 0.19 - 0.44  | ArcStart   | RibbonIntensity 0.75, ShardShed 120/s |
| 0.44 - 0.75  | FullArc    | Ribbon 1.0, Shards 240/s, Shockwave spawns |
| 0.75 - 1.00  | Impact     | ImpactFlash 1.0, Shards 320/s |
| ≥ 1.00       | FadeOut    | Returns to drifting embers |

Each `FDTEWingState` field (`RibbonIntensity`, `ShardShedRate`,
`ShockwaveAlpha`, `ImpactFlash`, `HeatDistortion`) is read by the Niagara
systems referenced from the wing Blueprint. `OnPhaseChanged` broadcasts to
BP for one-shot FX hooks.

Persona tint is driven by `AMetaHumanDTEAvatar::ApplyPersona`:
- Photorealistic Cyberpunk → cyan `(0.33, 0.80, 1.00)`
- Anime Combat → magenta `(1.00, 0.20, 0.65)`
- Punk → amber `(1.00, 0.45, 0.00)`

## 7. Bioluminescence

`UDTEBioluminescenceComponent` writes to `MPC_DeepTreeEcho`
(a `UMaterialParameterCollection` referenced by all skin / hair / choker
materials). Channel names are defined once in
`UnrealEcho/Avatar/MetaHuman/DTEMaterialParameters.h`.

- `BaseLevel` + `IntensityMultiplier` × `(1 + PulseDepth · sin(2π·PulseHz·t))`
- Mood multipliers: Sneak 0.3 / Reflect 0.7 / Idle 1.0 / Discover 1.3 /
  Combat 1.6
- Ear device also responds to `FeedAudioEnvelope(e)` so markings pulse with
  spoken syllables

## 8. Blueprint / asset setup

Create `BP_DeepTreeEcho_Avatar` subclassed from `AMetaHumanDTEAvatar` and
wire the following in the editor:

1. **Mesh**
   - Set `Mesh` to the MetaHuman body `SKEL_MetaHuman_Body`
   - Set `FaceMesh` to the DNA face `SKEL_MetaHuman_Face_Ada`
   - Attach a `GroomComponent` for the platinum/silver hair (Groom asset slot:
     `Groom_DTE_PlatinumSilver`)

2. **Materials** (create `MPC_DeepTreeEcho` material parameter collection with
   the scalar + vector parameters listed in `DTEMaterialParameters.h`)
   - `M_DTE_Skin` : subsurface scattering + cyan teardrop mask bound to
     `DTE_FaceMarkings` and `DTE_EmissiveTint`
   - `M_DTE_Hair` : anisotropic highlights + rim glow bound to `DTE_HairRim`
     and `DTE_HairTint`
   - `M_DTE_Eye` : refraction + caustics bound to `DTE_EyeColor`
   - `M_DTE_Choker` : LED emissive bound to `DTE_ChokerLED`
   - `M_DTE_EarDevice` : amber emissive bound to `DTE_EarDevice`
   - `M_DTE_Wing_Membrane` : crystal shimmer bound to `DTE_WingShimmer`
   - `M_DTE_Wing_Ribbon` : trailing ribbon bound to `DTE_WingRibbonIntensity`

3. **Niagara systems** attached to the `Wings` component:
   - `NS_DTE_WingShards` : reads `DTE_WingShardShedRate` for spawn rate
   - `NS_DTE_WingShockwave` : spawns on `OnPhaseChanged(FullArc)`
   - `NS_DTE_WingImpactBurst` : spawns on `OnPhaseChanged(Impact)`
   - `NS_DTE_FeatherEmbers` : loop; intensity bound to `DTE_WingShimmer`

4. **Animation**
   - Create `ABP_DeepTreeEcho_Avatar` with a state machine whose entries map
     1:1 to `EDTEPoseState`
   - In the ABP event graph, read `PoseStateMachine->CurrentPose` and
     `BlendAlpha` to drive state transitions
   - Add a layered blend per bone with a face mask that applies the DNA
     morph targets written by `AMetaHumanDTEAvatar::Tick`

5. **DNA file**
   - Set `DNAFile` on the Blueprint instance:
     `MetaHuman-DNA-Calibration/data/mh4/dna_files/Ada.dna`

## 9. Driving the avatar from the cognitive core

```cpp
// Inside UDeepTreeEchoCore when the current cognitive state advances:
if (AMetaHumanDTEAvatar* Avatar = GetBoundAvatar())
{
    switch (CurrentPhase)
    {
    case ECognitivePhase::Perception:  Avatar->SetCognitiveMood(EDTECognitiveMood::Perceiving); break;
    case ECognitivePhase::Action:      Avatar->SetCognitiveMood(EDTECognitiveMood::Engaging);   break;
    case ECognitivePhase::Simulation:  Avatar->SetCognitiveMood(EDTECognitiveMood::Reflecting); break;
    case ECognitivePhase::Pivotal:     Avatar->SetCognitiveMood(EDTECognitiveMood::Discovering); break;
    }
}
```

For explicit expression triggers:
```cpp
Avatar->ExpressionSynth->SetExpression(EDTEExpressionID::JOY_02_Laughing);
Avatar->ExpressionSynth->FireMicroExpression(EDTEMicroExpressionID::mEXP_03_NoseWrinkle);
```

For a wing-sweep action beat:
```cpp
Avatar->TriggerWingSweep();  // 0.8s full attack arc
```

## 10. 4E embodied cognition hooks

`UEmbodiedCognitionComponent` reads the following from the DNA rig during
`BeginPlay`:

- **Embodied** - `FBodySchema::JointAngles` seeded from
  `UMetaHumanDNABindingComponent::Rig.Joints` (facial + spinal)
- **Enacted** - `FSensorimotorContingency` entries seeded from the facial
  blend-shape set (each shape = an available action primitive)
- **Embedded** - Peripersonal radius derived from arm-joint neutral
  translation
- **Extended** - Wing component treated as an extended-cognition instrument
  (deployment maps to attentional reach)

The specific wiring lives in a planned `DNA → Body Schema binding` task
(tracked in `IMPROVEMENT_ANALYSIS.md`).

## 11. Testing & validation

Unit tests to add under `Source/Tests/MetaHuman/`:

- `DNABindingTest.cpp`      — loads bundled Ada.dna, asserts joint count ≥ 20
- `ExpressionCatalogTest.cpp` — asserts every `EDTEExpressionID` resolves
- `WingTimelineTest.cpp`    — drives the sweep 0→1 and asserts phase order
- `BioluminescencePulseTest.cpp` — asserts pulse mean ≈ `BaseLevel*Multiplier`
- `PoseStateMachineTest.cpp` — asserts `RequestPose` fires `OnPoseChanged`
                               and `IsSettled` after `DefaultBlendTime`

## 12. File index

| Path | Purpose |
|------|---------|
| `Source/DeepTreeEcho/MetaHumanDNABinding.h/.cpp` | DNA loader + runtime rig (compiled module) |
| `UnrealEcho/Avatar/MetaHuman/MetaHumanDTEAvatar.h/.cpp` | Character actor |
| `UnrealEcho/Avatar/MetaHuman/DTEExpressionCatalog.h/.cpp` | Pose + micro catalog |
| `UnrealEcho/Avatar/MetaHuman/DTEExpressionSynthesizerComponent.h/.cpp` | Mood → blend shapes |
| `UnrealEcho/Avatar/MetaHuman/DTECrystalWingComponent.h/.cpp` | Wing VFX state machine |
| `UnrealEcho/Avatar/MetaHuman/DTEBioluminescenceComponent.h/.cpp` | Emissive channels |
| `UnrealEcho/Avatar/MetaHuman/DTEMaterialParameters.h` | MPC parameter name constants |
| `UnrealEcho/Animation/MetaHuman/DTEPoseStateMachineComponent.h/.cpp` | Pose state machine |
| `Documentation/MetaHuman/METAHUMAN_IMPLEMENTATION.md` | This document |
| `Documentation/MetaHuman/BLUEPRINT_SETUP.md` | Blueprint wiring recipe |

## 13. References

- `Analysis/expression_catalog.md` — full expression taxonomy & morph target list
- `Analysis/image_analysis.md` — character design and video reel transcription
- `IMPROVEMENT_ANALYSIS.md` — integration path for the 4E cognition binding
- `MetaHuman-DNA-Calibration/docs/dna.md` — MetaHuman DNA format reference
- `videosrc/photorealistic-cyberpunk/` — reference reels used for pose set
