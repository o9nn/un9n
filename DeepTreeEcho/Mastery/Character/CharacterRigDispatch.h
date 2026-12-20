// CharacterRigDispatch.h
// Routes a pose to the backend the character template actually declares.
//
// WHY THIS FILE EXISTS
//
// CharacterTemplate.h described the EXPRESSION layer as "the seam with the rest of the module"
// and said the rig standard is recorded "so the correct backend is selected rather than assumed".
// Nothing selected anything. EFacialRigStandard was written and never read, and
// FCharacterExpression::VerifiedShapeNames had no consumer at all - the template declared what
// the rig could do and the backends independently guessed at runtime, with no link between the
// two notions. The contract was documentation, not a mechanism.
//
// The gap is easy to miss because both halves look finished on their own. It shows up the moment
// you ask Christopher Alexander's question, in the form Anthony Judge gave it when he factored
// Alexander's patterns into a content-free Template plus one elaboration per domain: for every
// slot the template declares, WHERE IS THE REALIZATION? Geometry, Appearance, Expression and
// Motion each had a struct. Identity had none. Expression had a struct but no code that acted on
// it. A declared slot with no realization is not a small omission - it is the part of the design
// that was never actually built, wearing the same typeface as the parts that were.
//
// REFUSING TO GUESS IS THE POINT
//
// The dangerous outcome here is not an error, it is a near miss. Routing an ARKit52 rig to the
// MetaHuman backend writes curve names like "browRaiseInner" to a rig that only knows
// "browInnerUp": every write silently no-ops and the character sits there with a perfectly still
// face while the logs stay clean. StandaloneMetaHumanBackend already asserts the two vocabularies
// are distinct for exactly this reason. So every declared standard gets its own vocabulary
// (ARKit52 has MasteryBackendARKit), and a rig that speaks none of them - a Custom face, or a
// UE5Skeleton body on a Genesis or Mixamo skeleton - is driven only through an explicit rename
// table in the template (RigRemap.h). With no table it is refused, never approximated.
//
// COMPLETENESS
//
// Every EFacialRigStandard x EBodyRigStandard combination either reaches a rig or is refused for
// a reason the template's Validate() also reports; StandaloneRigCompleteness enumerates them.

#pragma once

#include "CoreMinimal.h"
#include "CharacterTemplate.h"
#include "../MasteryEmbodimentPose.h"
#include "../Backends/MelodyLive2DBackend.h"
#include "../Backends/MasteryBackendMetaHuman.h"
#include "../Backends/MasteryBackendARKit.h"
#include "../Backends/MasteryBackendBody.h"
#include "RigRemap.h"

/** Outcome of a dispatch attempt. Every non-Applied value means nothing was written. */
enum class ERigDispatchResult : uint8
{
    /** The pose reached a backend. */
    Applied = 0,
    /** Template declares EFacialRigStandard::None - there is nothing to target. */
    NoStandardDeclared,
    /** The declared standard cannot be realized on this template as declared: a Live2D body
     *  without a Live2D face. */
    NoBackendForStandard,
    /** Standard is supported but the caller supplied no sink of the matching type. */
    SinkNotSupplied,
    /** Body only: a body rig is declared but no FBodyMotionFrame was supplied to realize. */
    MotionNotSupplied,
    /** The rig speaks no built-in vocabulary and the template supplies no usable rename table:
     *  a Custom face without CustomBaseStandard/CustomShapeMap, or a UE5Skeleton body on a
     *  non-UE5 skeleton without BoneRemap. */
    MappingNotDeclared,
};

/** Face and body are declared separately in the template, so they succeed or fail separately. */
struct FEmbodimentDispatchResult
{
    ERigDispatchResult Face = ERigDispatchResult::NoStandardDeclared;
    ERigDispatchResult Body = ERigDispatchResult::NoStandardDeclared;
};

namespace CharacterRigDispatch
{
    inline const TCHAR* ResultName(ERigDispatchResult R)
    {
        switch (R)
        {
        case ERigDispatchResult::Applied:              return TEXT("Applied");
        case ERigDispatchResult::NoStandardDeclared:   return TEXT("NoStandardDeclared");
        case ERigDispatchResult::NoBackendForStandard: return TEXT("NoBackendForStandard");
        case ERigDispatchResult::MotionNotSupplied:    return TEXT("MotionNotSupplied");
        case ERigDispatchResult::MappingNotDeclared:   return TEXT("MappingNotDeclared");
        default:                                       return TEXT("SinkNotSupplied");
        }
    }

    /** True if this module can drive the given standard at all (Custom given a mapping). */
    inline bool IsStandardSupported(EFacialRigStandard Standard)
    {
        return Standard != EFacialRigStandard::None;
    }

    /** True if a Custom face's declared base and map are usable. */
    inline bool HasUsableCustomMapping(const FCharacterExpression& E)
    {
        return (E.CustomBaseStandard == EFacialRigStandard::ARKit52 ||
                E.CustomBaseStandard == EFacialRigStandard::MetaHumanControlRig)
            && E.CustomShapeMap.Num() > 0;
    }

    /** True if a UE5Skeleton body can be realized on this template's skeleton. */
    inline bool HasUsableSkeleton(const FCharacterTemplate& T)
    {
        return IsUE5BodySkeleton(T.Geometry.SkeletonId) || T.Motion.BoneRemap.Num() > 0;
    }

    /**
     * Apply a pose through whichever backend the template declares.
     *
     * Both sinks are passed and the unused one may be null; the template decides, not the caller.
     * That ordering matters - a caller that picks the backend itself has already made the
     * assumption this file exists to prevent.
     */
    namespace Detail
    {
    inline ERigDispatchResult ApplyFace(const FCharacterTemplate& Template,
                                        const FMasteryEmbodimentPose& Pose,
                                        IMelodyRigSink* Live2DSink,
                                        IFacialCurveSink* CurveSink,
                                        const MasteryBackendBody::FLive2DBodyOffsets* Live2DBody,
                                        float BlinkClosure)
    {
        switch (Template.Expression.Standard)
        {
        case EFacialRigStandard::Live2DCubism:
            if (Live2DSink == nullptr)
            {
                return ERigDispatchResult::SinkNotSupplied;
            }
            MelodyLive2DBackend::ApplyPose(*Live2DSink, Pose, Live2DBody, BlinkClosure);
            return ERigDispatchResult::Applied;

        case EFacialRigStandard::MetaHumanControlRig:
            if (CurveSink == nullptr)
            {
                return ERigDispatchResult::SinkNotSupplied;
            }
            MasteryBackendMetaHuman::ApplyPose(*CurveSink, Pose, BlinkClosure);
            return ERigDispatchResult::Applied;

        case EFacialRigStandard::ARKit52:
            if (CurveSink == nullptr)
            {
                return ERigDispatchResult::SinkNotSupplied;
            }
            MasteryBackendARKit::ApplyPose(*CurveSink, Pose, BlinkClosure);
            return ERigDispatchResult::Applied;

        case EFacialRigStandard::Custom:
        {
            // Never guessed: a Custom rig is driven only through its declared rename table, from
            // a base whose decomposition is already verified. See the header note on near misses.
            if (!HasUsableCustomMapping(Template.Expression))
            {
                return ERigDispatchResult::MappingNotDeclared;
            }
            if (CurveSink == nullptr)
            {
                return ERigDispatchResult::SinkNotSupplied;
            }
            RigRemap::FCurveSink Renamed(*CurveSink, Template.Expression.CustomShapeMap);
            if (Template.Expression.CustomBaseStandard == EFacialRigStandard::ARKit52)
            {
                MasteryBackendARKit::ApplyPose(Renamed, Pose, BlinkClosure);
            }
            else
            {
                MasteryBackendMetaHuman::ApplyPose(Renamed, Pose, BlinkClosure);
            }
            Renamed.Flush();
            return ERigDispatchResult::Applied;
        }

        default:
            return ERigDispatchResult::NoStandardDeclared;
        }
    }
    } // namespace Detail

    /** Face only. Kept for callers with no body layer; ApplyEmbodiment is the full route.
     *  CurveSink receives MetaHuman, ARKit or Custom curves - whichever the template declares. */
    inline ERigDispatchResult ApplyPose(const FCharacterTemplate& Template,
                                        const FMasteryEmbodimentPose& Pose,
                                        IMelodyRigSink* Live2DSink,
                                        IFacialCurveSink* CurveSink)
    {
        return Detail::ApplyFace(Template, Pose, Live2DSink, CurveSink, nullptr, 0.0f);
    }

    /**
     * Apply a pose AND a body frame through whichever backends the template declares.
     *
     * The body frame comes from the caller's MasteryBackendBody::FDriver, which owns time; this
     * stays stateless so the template, not the caller, still decides where everything lands.
     *
     * Live2D is the awkward case and the reason this cannot be two independent calls: Melody's
     * body and head angles are the SAME parameters her face writes, so her body motion has to
     * travel inside the face call as additive offsets. Writing it separately would leave
     * whichever backend ran last. So a Live2D body only reaches the rig if the Live2D face does,
     * and reports the face's outcome.
     *
     * A UE5Skeleton body on a mesh whose SkeletonId is not UE5_Manny/MetaHuman goes through
     * Motion.BoneRemap, and is REFUSED when there is none: the UE5 bone names would not exist,
     * every write would no-op, and a motionless body is exactly what expertise looks like.
     */
    inline FEmbodimentDispatchResult ApplyEmbodiment(const FCharacterTemplate& Template,
                                                     const FMasteryEmbodimentPose& Pose,
                                                     const FBodyMotionFrame* Body,
                                                     IMelodyRigSink* Live2DSink,
                                                     IFacialCurveSink* CurveSink,
                                                     IBodySkeletonSink* SkeletonSink)
    {
        FEmbodimentDispatchResult R;

        const bool bLive2DBody = Template.Motion.BodyStandard == EBodyRigStandard::Live2DCubism
            && Template.Expression.Standard == EFacialRigStandard::Live2DCubism
            && Body != nullptr;
        const MasteryBackendBody::FLive2DBodyOffsets Offsets =
            bLive2DBody ? MasteryBackendBody::ToLive2D(*Body) : MasteryBackendBody::FLive2DBodyOffsets();

        // Blinks come from the body driver because it owns time, but they land on the FACE - on
        // whichever face rig is declared, whatever the body standard is.
        R.Face = Detail::ApplyFace(Template, Pose, Live2DSink, CurveSink,
                                   bLive2DBody ? &Offsets : nullptr,
                                   Body != nullptr ? Body->EyeClosure : 0.0f);

        switch (Template.Motion.BodyStandard)
        {
        case EBodyRigStandard::UE5Skeleton:
            if (!HasUsableSkeleton(Template))
            {
                R.Body = ERigDispatchResult::MappingNotDeclared;
            }
            else if (Body == nullptr)
            {
                R.Body = ERigDispatchResult::MotionNotSupplied;
            }
            else if (SkeletonSink == nullptr)
            {
                R.Body = ERigDispatchResult::SinkNotSupplied;
            }
            else if (IsUE5BodySkeleton(Template.Geometry.SkeletonId))
            {
                MasteryBackendBody::ApplyToSkeleton(*SkeletonSink, *Body);
                R.Body = ERigDispatchResult::Applied;
            }
            else
            {
                RigRemap::FSkeletonSink Renamed(*SkeletonSink, Template.Motion.BoneRemap);
                MasteryBackendBody::ApplyToSkeleton(Renamed, *Body);
                Renamed.Flush();
                R.Body = ERigDispatchResult::Applied;
            }
            break;

        case EBodyRigStandard::Live2DCubism:
            if (Template.Expression.Standard != EFacialRigStandard::Live2DCubism)
            {
                R.Body = ERigDispatchResult::NoBackendForStandard;
            }
            else if (Body == nullptr)
            {
                R.Body = ERigDispatchResult::MotionNotSupplied;
            }
            else
            {
                R.Body = R.Face;   // carried inside the face call - see above
            }
            break;

        default:
            R.Body = ERigDispatchResult::NoStandardDeclared;
            break;
        }
        return R;
    }

    /**
     * Pre-flight check: which parameters would the backend try to write that the template does
     * NOT list in VerifiedShapeNames?
     *
     * This is what finally gives VerifiedShapeNames a job. The backends already degrade
     * gracefully at runtime - MelodyLive2DBackend::ApplyOptional and the MetaHuman Apply() both
     * skip anything the sink does not expose - but graceful degradation is invisible. A channel
     * that silently never reaches the rig looks identical to a channel the character simply is
     * not using, which is precisely how the Live2D brow-angle gap survived until it was measured.
     *
     * An empty VerifiedShapeNames means the template makes no claim, so nothing can be missing
     * from it; that returns empty rather than reporting every parameter as absent.
     */
    inline TArray<FString> FindUnverifiedParameters(const FCharacterTemplate& Template,
                                                    const FMasteryEmbodimentPose& Pose,
                                                    const FBodyMotionFrame* Body = nullptr)
    {
        TArray<FString> Missing;

        if (Template.Expression.VerifiedShapeNames.Num() == 0)
        {
            return Missing;   // no claim made, nothing to contradict
        }

        // Recording sink that accepts everything, so we learn what the backend WOULD drive on a
        // fully-featured rig rather than what it settles for on this one.
        struct FProbe : public IMelodyRigSink, public IFacialCurveSink
        {
            TArray<FString> Written;
            bool HasParameter(const FString&) const override { return true; }
            void SetParameter(const FString& Id, float) override { Written.Add(Id); }
            bool HasCurve(const FString&) const override { return true; }
            void SetCurve(const FString& Name, float) override { Written.Add(Name); }
        };

        // With a body frame, the probe also sees what the body layer adds to a Live2D rig (e.g.
        // ParamBodyAngleY, which only the body writes). Skeleton bones are not shapes, so no
        // skeleton sink is passed - VerifiedShapeNames makes no claim about joints.
        FProbe Probe;
        if (ApplyEmbodiment(Template, Pose, Body, &Probe, &Probe, nullptr).Face != ERigDispatchResult::Applied)
        {
            return Missing;
        }

        for (int32 i = 0; i < Probe.Written.Num(); ++i)
        {
            bool bFound = false;
            for (int32 j = 0; j < Template.Expression.VerifiedShapeNames.Num(); ++j)
            {
                if (Template.Expression.VerifiedShapeNames[j] == Probe.Written[i])
                {
                    bFound = true;
                    break;
                }
            }
            if (!bFound)
            {
                bool bAlreadyReported = false;
                for (int32 k = 0; k < Missing.Num(); ++k)
                {
                    if (Missing[k] == Probe.Written[i]) { bAlreadyReported = true; break; }
                }
                if (!bAlreadyReported)
                {
                    Missing.Add(Probe.Written[i]);
                }
            }
        }
        return Missing;
    }

    /**
     * Pre-flight check for the body: which joints would the skeleton backend drive that the
     * template does NOT list in Motion.VerifiedBoneNames?
     *
     * The body analogue of FindUnverifiedParameters, for the same reason. ApplyToSkeleton skips
     * any bone the sink lacks, so a rig missing clavicle_l looks exactly like a character who
     * never raises her shoulders - and stillness is what expertise looks like, so the gap would
     * read as a trait rather than a fault.
     *
     * Returns empty when no claim is made (empty VerifiedBoneNames) or when the template's body
     * would not be routed to a skeleton at all.
     */
    inline TArray<FString> FindUnverifiedBones(const FCharacterTemplate& Template)
    {
        TArray<FString> Missing;
        if (Template.Motion.VerifiedBoneNames.Num() == 0)
        {
            return Missing;   // no claim made, nothing to contradict
        }

        struct FBoneProbe : public IBodySkeletonSink
        {
            TArray<FString> Written;
            bool HasBone(const FString&) const override { return true; }
            void SetBoneRotationOffset(const FString& Bone, float, float, float) override { Written.AddUnique(Bone); }
        };

        // Which bones are driven does not depend on the frame's values, so a neutral frame is
        // enough - and routing it through ApplyEmbodiment means a refused template (wrong
        // skeleton, no body) reports nothing rather than a list of bones it will never touch.
        FBoneProbe Probe;
        const FBodyMotionFrame Frame;
        if (ApplyEmbodiment(Template, FMasteryEmbodimentPose::Neutral(), &Frame,
                            nullptr, nullptr, &Probe).Body != ERigDispatchResult::Applied)
        {
            return Missing;
        }

        for (int32 i = 0; i < Probe.Written.Num(); ++i)
        {
            if (!Template.Motion.VerifiedBoneNames.Contains(Probe.Written[i]))
            {
                Missing.Add(Probe.Written[i]);
            }
        }
        return Missing;
    }

    /**
     * Pre-flight check for a Custom face: which shapes would the BASE backend drive that
     * CustomShapeMap does not rename? Those action units never reach the rig, silently - the
     * same invisible loss FindUnverifiedParameters exists for, one layer earlier.
     *
     * Empty when the face is not Custom or the mapping is unusable (Validate reports that).
     */
    inline TArray<FString> FindUnmappedShapes(const FCharacterTemplate& Template)
    {
        TArray<FString> Missing;
        if (Template.Expression.Standard != EFacialRigStandard::Custom ||
            !HasUsableCustomMapping(Template.Expression))
        {
            return Missing;
        }

        struct FCurveProbe : public IFacialCurveSink
        {
            TArray<FString> Written;
            bool HasCurve(const FString&) const override { return true; }
            void SetCurve(const FString& Name, float) override { Written.AddUnique(Name); }
        };

        // Which curves a backend drives does not depend on the pose's values.
        FCurveProbe Probe;
        if (Template.Expression.CustomBaseStandard == EFacialRigStandard::ARKit52)
        {
            MasteryBackendARKit::ApplyPose(Probe, FMasteryEmbodimentPose::Neutral());
        }
        else
        {
            MasteryBackendMetaHuman::ApplyPose(Probe, FMasteryEmbodimentPose::Neutral());
        }

        for (int32 i = 0; i < Probe.Written.Num(); ++i)
        {
            if (RigRemap::Find(Template.Expression.CustomShapeMap, Probe.Written[i]) == nullptr)
            {
                Missing.Add(Probe.Written[i]);
            }
        }
        return Missing;
    }

    /**
     * Pre-flight check for a remapped body: which UE5 joints would the skeleton backend drive
     * that BoneRemap does not map? Empty when the skeleton is native UE5 or there is no remap.
     */
    inline TArray<FString> FindUnmappedBones(const FCharacterTemplate& Template)
    {
        TArray<FString> Missing;
        if (Template.Motion.BodyStandard != EBodyRigStandard::UE5Skeleton ||
            IsUE5BodySkeleton(Template.Geometry.SkeletonId) ||
            Template.Motion.BoneRemap.Num() == 0)
        {
            return Missing;
        }

        struct FBoneProbe : public IBodySkeletonSink
        {
            TArray<FString> Written;
            bool HasBone(const FString&) const override { return true; }
            void SetBoneRotationOffset(const FString& Bone, float, float, float) override { Written.AddUnique(Bone); }
        };

        FBoneProbe Probe;
        MasteryBackendBody::ApplyToSkeleton(Probe, FBodyMotionFrame());
        for (int32 i = 0; i < Probe.Written.Num(); ++i)
        {
            if (RigRemap::Find(Template.Motion.BoneRemap, Probe.Written[i]) == nullptr)
            {
                Missing.Add(Probe.Written[i]);
            }
        }
        return Missing;
    }
}
