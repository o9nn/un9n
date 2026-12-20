// MasteryBackendARKit.h
// Drives an ARKit-52 blendshape face from FMasteryEmbodimentPose.
//
// Third sibling of MelodyLive2DBackend.h and MasteryBackendMetaHuman.h. Same pose, third
// vocabulary. This is the standard the project's own asset spec commits the shipped avatar to
// (Documentation/ASSET_PRODUCTION_GUIDE.md: "UE5 Mannequin skeleton + 52 ARKit blendshapes";
// Documentation/Avatar/TECHNICAL_SPECIFICATION.md: "100% compatible with Apple ARKit
// 52-blendshape standard for Live Link"), so until this file existed the rig the avatar is being
// BUILT to could not be driven by the mastery layer at all - CharacterRigDispatch refused it.
//
// ---------------------------------------------------------------------------------------------
// HOW THE ACTION UNITS ARE DISTRIBUTED
//
// The decomposition follows the MetaHuman backend's catalog weights wherever ARKit splits an
// action unit the same way, so the same pose reads the same on either rig. Where MetaHuman
// splits an AU across shapes ARKit does not have, the AU's whole intensity collapses onto the
// one ARKit shape that realizes it:
//
//     AU1+2 brow raise   MH: browRaiseInner .6 + browRaiseOuter .4   ARKit: browInnerUp .6 + browOuterUp .4
//     AU4   brow furrow  MH: browDown .7 + browLateral .3            ARKit: browDown 1.0
//     AU5   upper lid    MH: eyeUpperLidUp .6 + eyeWiden .4          ARKit: eyeWide 1.0
//     AU23+24 lips       MH: mouthLipsTighten 1.0 + mouthPress .8    ARKit: mouthPress 1.0
//     AU17  chin raise   MH: jawChinRaise (lateral)                  ARKit: mouthShrugLower (central)
//
// WHAT ARKIT CANNOT SAY
//
// Two losses, both structural rather than tuning:
//   - browInnerUp and mouthShrugLower have no Left/Right. Asymmetry cannot reach the inner brow
//     or the chin. The catalog's defiant smirk keeps its one-sidedness through the mouth corners
//     (mouthSmile/Frown carry the full bias) but loses the lateral chin it has on MetaHuman.
//   - Gaze is written by ARKit as blendshapes (eyeLook*), but the pose carries only the MAGNITUDE
//     of wander, never a direction - a look-at target owns that, exactly as on MetaHuman. So the
//     eyeLook shapes are left to the look-at layer and saccades reach the eyes through the body
//     backend's eye joints instead.
// ---------------------------------------------------------------------------------------------

#pragma once

#include "CoreMinimal.h"
#include "../MasteryEmbodimentPose.h"
#include "FacialCurveSink.h"

namespace MasteryBackendARKit
{
    /**
     * Apple's 52 ARFaceAnchor blend shape locations, in Apple's own spelling.
     *
     * The authority for every name this backend writes. StandaloneARKitBackend asserts that each
     * write lands on one of these - a misspelt shape is not an error on a real rig, it is a curve
     * that silently never moves, so the list is checked rather than trusted.
     *
     * (The asset guide's day 16-17 checklist enumerates 49 of these; it omits noseSneerLeft,
     * noseSneerRight and tongueOut. None of the three is driven here, but an artist working from
     * that checklist would ship a rig that fails a "52 present" check.)
     */
    static const TCHAR* const Shapes52[52] =
    {
        // Eyes (14)
        TEXT("eyeBlinkLeft"), TEXT("eyeLookDownLeft"), TEXT("eyeLookInLeft"), TEXT("eyeLookOutLeft"),
        TEXT("eyeLookUpLeft"), TEXT("eyeSquintLeft"), TEXT("eyeWideLeft"),
        TEXT("eyeBlinkRight"), TEXT("eyeLookDownRight"), TEXT("eyeLookInRight"), TEXT("eyeLookOutRight"),
        TEXT("eyeLookUpRight"), TEXT("eyeSquintRight"), TEXT("eyeWideRight"),
        // Jaw (4)
        TEXT("jawForward"), TEXT("jawLeft"), TEXT("jawRight"), TEXT("jawOpen"),
        // Mouth (23)
        TEXT("mouthClose"), TEXT("mouthFunnel"), TEXT("mouthPucker"), TEXT("mouthLeft"), TEXT("mouthRight"),
        TEXT("mouthSmileLeft"), TEXT("mouthSmileRight"), TEXT("mouthFrownLeft"), TEXT("mouthFrownRight"),
        TEXT("mouthDimpleLeft"), TEXT("mouthDimpleRight"), TEXT("mouthStretchLeft"), TEXT("mouthStretchRight"),
        TEXT("mouthRollLower"), TEXT("mouthRollUpper"), TEXT("mouthShrugLower"), TEXT("mouthShrugUpper"),
        TEXT("mouthPressLeft"), TEXT("mouthPressRight"), TEXT("mouthLowerDownLeft"), TEXT("mouthLowerDownRight"),
        TEXT("mouthUpperUpLeft"), TEXT("mouthUpperUpRight"),
        // Brows (5)
        TEXT("browDownLeft"), TEXT("browDownRight"), TEXT("browInnerUp"),
        TEXT("browOuterUpLeft"), TEXT("browOuterUpRight"),
        // Cheeks (3)
        TEXT("cheekPuff"), TEXT("cheekSquintLeft"), TEXT("cheekSquintRight"),
        // Nose (2)
        TEXT("noseSneerLeft"), TEXT("noseSneerRight"),
        // Tongue (1)
        TEXT("tongueOut"),
    };

    inline bool IsARKitShape(const FString& Name)
    {
        for (int32 i = 0; i < 52; ++i)
        {
            if (Name == FString(Shapes52[i])) return true;
        }
        return false;
    }

    /** Write only if the rig exposes the shape - a partial rig degrades one channel at a time. */
    inline void Apply(IFacialCurveSink& Rig, const FString& Shape, float Value)
    {
        if (Rig.HasCurve(Shape))
        {
            Rig.SetCurve(Shape, FMath::Clamp(Value, 0.0f, 1.0f));
        }
    }

    /** Left/right pair; the bias is added on the left and subtracted on the right, matching the
     *  MetaHuman backend so a smirk leans the same way on both rigs. */
    inline void ApplyLR(IFacialCurveSink& Rig, const TCHAR* Base, float Value, float AsymBias)
    {
        Apply(Rig, FString(Base) + TEXT("Left"),  Value + AsymBias);
        Apply(Rig, FString(Base) + TEXT("Right"), Value - AsymBias);
    }

    /**
     * Push a pose onto an ARKit-52 rig.
     *
     * Intensity gating is identical to the MetaHuman backend: every shape scales with
     * ExpressionIntensity, which upstream has already capped by signal trust, so an unmeasured
     * character cannot pull a confident face on this rig either.
     */
    inline void ApplyPose(IFacialCurveSink& Rig, const FMasteryEmbodimentPose& Pose,
                          float BlinkClosure = 0.0f)
    {
        const float I = FMath::Clamp(Pose.ExpressionIntensity, 0.0f, 1.0f);
        const float Asym = I * Pose.Asymmetry * 0.10f;

        // AU1 + AU2 - inner (central, no laterality on ARKit) and outer brow raise.
        const float BrowRaise = I * Pose.BrowRaise;
        Apply(Rig, TEXT("browInnerUp"), BrowRaise * 0.6f);
        ApplyLR(Rig, TEXT("browOuterUp"), BrowRaise * 0.4f, Asym);

        // AU4 - one ARKit shape carries what MetaHuman splits into down + lateral.
        ApplyLR(Rig, TEXT("browDown"), I * Pose.BrowFurrow, Asym * 0.5f);

        // AU5 - one shape for upper-lid raise + widen.
        ApplyLR(Rig, TEXT("eyeWide"), I * Pose.EyeWiden, 0.0f);

        // AU7 - lid tightener.
        ApplyLR(Rig, TEXT("eyeSquint"), I * Pose.EyeNarrow, 0.0f);

        // AU12 - lip corner puller; asymmetry lands hardest here, as on MetaHuman.
        ApplyLR(Rig, TEXT("mouthSmile"), I * Pose.MouthCornerUp, Asym * 1.5f);

        // AU6 - Duchenne cheek raise, derived from the smile and suppressed by strain.
        const float Duchenne = I * Pose.MouthCornerUp * (1.0f - Pose.MouthTension);
        ApplyLR(Rig, TEXT("cheekSquint"), Duchenne * 0.7f, 0.0f);

        // AU15 - lip corner depressor.
        ApplyLR(Rig, TEXT("mouthFrown"), I * Pose.MouthCornerDown, Asym * 0.5f);

        // AU23 + AU24 - ARKit has no lip-tightener shape; the press carries both.
        ApplyLR(Rig, TEXT("mouthPress"), I * Pose.MouthTension, 0.0f);

        // AU17 - chin raiser. Same composition as MetaHuman (deliberate ChinRaise dominant, jaw
        // clench minor) but central: ARKit's shape has no side, so no asymmetry is applied.
        Apply(Rig, TEXT("mouthShrugLower"), I * (Pose.ChinRaise + 0.25f * Pose.JawTension));

        // AU43 - the body driver's blink (BlinkClosure) over the sustained narrowing a very low
        // blink rate implies. Unscaled by intensity, as on MetaHuman.
        const float SustainedClosure = FMath::Clamp((10.0f - Pose.BlinkRate) / 20.0f, 0.0f, 0.25f);
        ApplyLR(Rig, TEXT("eyeBlink"), FMath::Max(SustainedClosure, BlinkClosure), 0.0f);
    }
}
