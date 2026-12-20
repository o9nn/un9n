// RigRemap.h
// Sink adapters that rename a reference backend's output onto a rig with different names.
//
// Used for the two cases the template can declare but no backend speaks natively:
//   - a Custom facial rig, renamed from ARKit52 or MetaHuman curves (CustomShapeMap);
//   - a UE5Skeleton body on a Genesis / Mixamo / other skeleton (BoneRemap).
//
// Both adapters ACCUMULATE and are flushed once per frame, because a mapping is routinely
// many-to-one: five UE5 spine joints onto a three-bone spine, or browRaiseInner + browRaiseOuter
// onto a single custom "browUp". Forwarding each write straight through would make the last
// writer win and silently discard the rest, which is the same quiet loss these adapters exist to
// prevent.

#pragma once

#include "CoreMinimal.h"
#include "CharacterTemplate.h"
#include "../Backends/FacialCurveSink.h"
#include "../Backends/MasteryBackendBody.h"

namespace RigRemap
{
    inline const FRigNameMapping* Find(const TArray<FRigNameMapping>& Map, const FString& From)
    {
        for (int32 i = 0; i < Map.Num(); ++i)
        {
            if (Map[i].From == From) return &Map[i];
        }
        return nullptr;
    }

    /** Curve adapter. Values are summed per target and clamped to [0,1] on Flush(). */
    class FCurveSink : public IFacialCurveSink
    {
    public:
        FCurveSink(IFacialCurveSink& InTarget, const TArray<FRigNameMapping>& InMap)
            : Target(InTarget), Map(InMap) {}

        bool HasCurve(const FString& Name) const override
        {
            const FRigNameMapping* M = Find(Map, Name);
            return M != nullptr && Target.HasCurve(M->To);
        }

        void SetCurve(const FString& Name, float Value) override
        {
            const FRigNameMapping* M = Find(Map, Name);
            if (M == nullptr) return;
            for (int32 i = 0; i < Pending.Num(); ++i)
            {
                if (Pending[i].Name == M->To) { Pending[i].Value += Value * M->Weight; return; }
            }
            FEntry E{M->To, Value * M->Weight};
            Pending.Add(E);
        }

        void Flush()
        {
            for (int32 i = 0; i < Pending.Num(); ++i)
            {
                Target.SetCurve(Pending[i].Name, FMath::Clamp(Pending[i].Value, 0.0f, 1.0f));
            }
            Pending.Reset();
        }

    private:
        struct FEntry { FString Name; float Value; };
        IFacialCurveSink& Target;
        const TArray<FRigNameMapping>& Map;
        TArray<FEntry> Pending;
    };

    /** Bone adapter. Rotation offsets are summed per target joint on Flush(). Summation is the
     *  small-angle approximation of composing the rotations; the body layer writes offsets of a
     *  few degrees, where the error is far below anything visible. */
    class FSkeletonSink : public IBodySkeletonSink
    {
    public:
        FSkeletonSink(IBodySkeletonSink& InTarget, const TArray<FRigNameMapping>& InMap)
            : Target(InTarget), Map(InMap) {}

        bool HasBone(const FString& Bone) const override
        {
            const FRigNameMapping* M = Find(Map, Bone);
            return M != nullptr && Target.HasBone(M->To);
        }

        void SetBoneRotationOffset(const FString& Bone, float P, float Y, float R) override
        {
            const FRigNameMapping* M = Find(Map, Bone);
            if (M == nullptr) return;
            const float W = M->Weight;
            for (int32 i = 0; i < Pending.Num(); ++i)
            {
                if (Pending[i].Name == M->To)
                {
                    Pending[i].P += P * W; Pending[i].Y += Y * W; Pending[i].R += R * W;
                    return;
                }
            }
            FEntry E{M->To, P * W, Y * W, R * W};
            Pending.Add(E);
        }

        void Flush()
        {
            for (int32 i = 0; i < Pending.Num(); ++i)
            {
                Target.SetBoneRotationOffset(Pending[i].Name, Pending[i].P, Pending[i].Y, Pending[i].R);
            }
            Pending.Reset();
        }

    private:
        struct FEntry { FString Name; float P, Y, R; };
        IBodySkeletonSink& Target;
        const TArray<FRigNameMapping>& Map;
        TArray<FEntry> Pending;
    };
}
