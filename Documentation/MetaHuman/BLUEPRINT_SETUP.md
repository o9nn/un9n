# BP_DeepTreeEcho_Avatar — Blueprint Wiring Recipe

Step-by-step editor setup for the MetaHuman Deep Tree Echo avatar on top of
the C++ foundation in `UnrealEcho/Avatar/MetaHuman/`.

## 1. Prerequisites

- MetaHuman character downloaded via Quixel Bridge (any 5.5 or earlier)
- `MetaHuman-DNA-Calibration/data/mh4/dna_files/Ada.dna` present (bundled)
- MPC_DeepTreeEcho material parameter collection created with the scalars /
  vectors listed in `UnrealEcho/Avatar/MetaHuman/DTEMaterialParameters.h`
- Groom asset for platinum-silver hair (any Alembic strand groom)
- Three Niagara systems authored: shards, shockwave, feather embers

## 2. Create the character Blueprint

1. Content Browser → right-click → Blueprint Class → `AMetaHumanDTEAvatar`.
   Name it `BP_DeepTreeEcho_Avatar`.
2. In the Components panel:
   - `Mesh` (inherited) → Skeletal Mesh = `SKEL_MetaHuman_Body`
   - `FaceMesh` → Skeletal Mesh = `SKEL_MetaHuman_Face_Ada`
   - Add `Groom Component` as child of `Mesh` socket `head` → Groom asset =
     `Groom_DTE_PlatinumSilver`
3. In the Details panel of the character defaults:
   - `DNA File` = `MetaHuman-DNA-Calibration/data/mh4/dna_files/Ada.dna`
   - `Initial Persona` = `Photorealistic Cyberpunk`

## 3. Bind the material parameter collection

1. Open the `Bioluminescence` component in the component tree
2. `Parameter Collection` = `MPC_DeepTreeEcho`

## 4. Wing VFX attachments

1. Select the `Wings` component (child of `Mesh[spine_05]`)
2. Add child components:
   - `NS_DTE_WingShards` (Niagara)
   - `NS_DTE_WingShockwave`
   - `NS_DTE_WingImpactBurst`
   - `NS_DTE_FeatherEmbers`
3. In the Event Graph, bind `Wings.OnPhaseChanged` to:
   - `FullArc` → activate `NS_DTE_WingShockwave`
   - `Impact`  → activate `NS_DTE_WingImpactBurst`
4. In each Niagara emitter's user parameters, bind:
   - `ShardShedRate` ← `Wings.State.ShardShedRate`
   - `RibbonIntensity` ← `Wings.State.RibbonIntensity`
   - `Tint` ← `Wings.State.Tint`

## 5. Animation Blueprint

Create `ABP_DeepTreeEcho_Avatar` targeting `SKEL_MetaHuman_Body`.

### State machine

Add a state machine `LowerBody` with one state per `EDTEPoseState`:

```
Idle → CautiousWalk  (condition: PoseStateMachine.CurrentPose == CautiousWalk)
Idle → StealthSneak  (condition: PoseStateMachine.CurrentPose == StealthSneak)
Any → WingSweep      (condition: PoseStateMachine.CurrentPose == WingSweep)
WingSweep → Idle     (condition: PoseStateMachine.IsSettled())
```

Each state plays a loop/one-shot pose asset:

| State          | Pose asset                     |
|----------------|-------------------------------|
| Idle           | `Pose_DTE_Idle`               |
| HeroStance     | `Pose_DTE_HeroStance`         |
| Contemplate    | `Pose_DTE_Contemplate`        |
| CautiousWalk   | `Anim_DTE_CautiousWalk_Loop`  |
| StealthSneak   | `Anim_DTE_StealthSneak_Loop`  |
| CoverCrouch    | `Pose_DTE_CoverCrouch`        |
| CombatReady    | `Pose_DTE_CombatReady`        |
| WingSweep      | `Anim_DTE_WingSweep_0_8s`     |

### Face layer

Add `Layered blend per bone` with a face bone mask. Input: identity pose,
blend input: identity pose. The DNA morph targets are already written each
tick by `AMetaHumanDTEAvatar::Tick`, so no explicit `ModifyCurve` node is
needed - the face mesh reads them directly.

### Procedural additions

- `Blink Rate` : timer-driven curve on `eye_close_L` / `eye_close_R`,
  rate `0.3 + 0.2 * Bioluminescence.State.ChokerLED`
- `LookAt`     : `Look At` controller targeting the current attention focus
- `BreathingRate` : subtle spine curl, 0.25 Hz baseline

## 6. Audio hook

In the voice synthesis actor, forward the current audio envelope each tick:
```
Avatar->Bioluminescence->FeedAudioEnvelope(CurrentRMS);
```

## 7. Testing

Play-in-editor, then from any Blueprint event:

```
Avatar->SetCognitiveMood(EDTECognitiveMood::Discovering);  // face lights up
Avatar->TriggerWingSweep();                                // 0.8s attack arc
Avatar->SetPersona(EDTEAvatarPersona::AnimeCombat);        // magenta switch
```

Confirm:
- Face morph targets interpolate smoothly (no popping)
- Wings deploy on first non-Idle mood
- Choker LED pulses visibly at `PulseHz` (default 0.5 Hz)
- Pose state machine events fire with correct blend times

## 8. Known editor-side TODOs

These require asset work beyond C++ scope:

- `Groom_DTE_PlatinumSilver` strand asset
- `Pose_DTE_*` and `Anim_DTE_*` from retargeted motion capture
- Niagara authoring for shard shedding / shockwave rings
- `M_DTE_Skin` subsurface-scattering shader graph
- MPC_DeepTreeEcho material parameter collection
