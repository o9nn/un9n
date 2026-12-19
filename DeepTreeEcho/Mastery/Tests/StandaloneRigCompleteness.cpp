// StandaloneRigCompleteness.cpp
// Is every rig the character template can declare actually drivable?
//
// Four questions, each answered by running the real headers rather than reading them:
//
//   [1] ARKit vocabulary  - does every shape the ARKit backend writes exist in Apple's 52? A
//                           misspelt blendshape is not an error on a real rig; it is a curve that
//                           silently never moves.
//   [2] ARKit parity      - does the same pose read the same on ARKit as on MetaHuman? Measured
//                           per side, per action unit, with the one structural exception named.
//   [3] rename tables     - does a Custom face / a non-UE5 skeleton receive exactly what the
//                           reference backend produced, renamed, with many-to-one SUMMED rather
//                           than last-writer-wins? And are unmapped channels reported?
//   [4] the matrix        - for every face standard x body standard, does dispatch reach the rig
//                           EXACTLY when Validate() accepts the template? "Complete" means no
//                           combination is accepted and then silently half-driven, and none is
//                           refused without the template having been told why.
//
// Build & run:
//   g++ -std=c++17 -O2 -I StandaloneShim -o rigcomplete StandaloneRigCompleteness.cpp

#include <cmath>
#include <cstdio>
#include <string>

#include "../Character/CharacterRigDispatch.h"

namespace
{

int TestsFailed = 0;

void Check(bool bCond, const std::string& Label)
{
    std::printf("  [%s] %s\n", bCond ? "PASS" : "FAIL", Label.c_str());
    if (!bCond) ++TestsFailed;
}

bool Near(float A, float B, float Tol = 1.0e-4f) { return std::fabs(A - B) <= Tol; }

/** Accepts every name and records name -> last value, plus how many times each was written. */
struct FRecorder : public IMelodyRigSink, public IFacialCurveSink, public IBodySkeletonSink
{
    struct FEntry { std::string Name; float Value; float P, Y, R; int Count; };
    TArray<FEntry> Curves;
    TArray<FEntry> Bones;
    TArray<FString> Params;
    TArray<FString> Accept;   // empty = accept everything

    bool Accepts(const FString& N) const { return Accept.Num() == 0 || Accept.Contains(N); }

    bool HasParameter(const FString&) const override { return true; }
    void SetParameter(const FString& Id, float) override { Params.Add(Id); }

    bool HasCurve(const FString& N) const override { return Accepts(N); }
    void SetCurve(const FString& N, float V) override
    {
        for (int32 i = 0; i < Curves.Num(); ++i)
        {
            if (Curves[i].Name == N.Str) { Curves[i].Value = V; ++Curves[i].Count; return; }
        }
        FEntry E{N.Str, V, 0, 0, 0, 1};
        Curves.Add(E);
    }

    bool HasBone(const FString& N) const override { return Accepts(N); }
    void SetBoneRotationOffset(const FString& N, float P, float Y, float R) override
    {
        for (int32 i = 0; i < Bones.Num(); ++i)
        {
            if (Bones[i].Name == N.Str) { Bones[i].P = P; Bones[i].Y = Y; Bones[i].R = R; ++Bones[i].Count; return; }
        }
        FEntry E{N.Str, 0, P, Y, R, 1};
        Bones.Add(E);
    }

    float Curve(const char* N) const
    {
        for (int32 i = 0; i < Curves.Num(); ++i) { if (Curves[i].Name == N) return Curves[i].Value; }
        return -1.0f;
    }
    const FEntry* Bone(const char* N) const
    {
        for (int32 i = 0; i < Bones.Num(); ++i) { if (Bones[i].Name == N) return &Bones[i]; }
        return nullptr;
    }
    int32 Writes() const { return Curves.Num() + Bones.Num() + Params.Num(); }
};

bool EndsWith(const std::string& S, const std::string& Suffix)
{
    return S.size() >= Suffix.size() && S.compare(S.size() - Suffix.size(), Suffix.size(), Suffix) == 0;
}

/** Per-side totals. Central shapes (no side) count toward both sides, since they move both. */
struct FSides { float L = 0.0f, R = 0.0f; };

FSides SideTotals(const FRecorder& Rec, bool bARKitNaming)
{
    FSides S;
    for (int32 i = 0; i < Rec.Curves.Num(); ++i)
    {
        const std::string& N = Rec.Curves[i].Name;
        const float V = Rec.Curves[i].Value;
        const bool bL = bARKitNaming ? EndsWith(N, "Left")  : EndsWith(N, "L");
        const bool bR = bARKitNaming ? EndsWith(N, "Right") : EndsWith(N, "R");
        if (bL)      { S.L += V; }
        else if (bR) { S.R += V; }
        else         { S.L += V; S.R += V; }
    }
    return S;
}

FMasteryEmbodimentPose Single(float FMasteryEmbodimentPose::*Channel, float V)
{
    FMasteryEmbodimentPose P = FMasteryEmbodimentPose::Neutral();
    P.ExpressionIntensity = 1.0f;
    P.BlinkRate = 15.0f;          // no sustained closure, so it does not leak into every AU
    P.*Channel = V;
    return P;
}

/** Complete enough for Validate() to accept, apart from whatever rig standards are set. */
FCharacterTemplate BaseTemplate()
{
    FCharacterTemplate T;
    T.CharacterName = TEXT("Melody");
    T.References.Add(FCharacterReference::FromSource(
        TEXT("bind-pose render, front"), TEXT("/ref/bind_front.png"), EReferenceSource::Render3D));
    T.References.Add(FCharacterReference::FromSource(
        TEXT("portrait, three-quarter"), TEXT("/ref/portrait_01.png"), EReferenceSource::Generated));
    T.Geometry.BindMeshPath = TEXT("/mesh/melody_bind");
    T.Geometry.BindPose = EBindPose::APose;
    T.Geometry.SkeletonId = TEXT("MetaHuman");
    T.Identity.SourceHeadMeshPath = TEXT("/mesh/melody_head");
    T.Identity.SculptTargetRefLabels.Add(TEXT("portrait, three-quarter"));
    return T;
}

void Map(TArray<FRigNameMapping>& M, const char* From, const char* To, float W = 1.0f)
{
    FRigNameMapping E; E.From = From; E.To = To; E.Weight = W;
    M.Add(E);
}

/** A three-bone spine in Mixamo's naming. Five UE5 spine joints collapse onto three. */
TArray<FRigNameMapping> MixamoRemap()
{
    TArray<FRigNameMapping> M;
    Map(M, "pelvis",     "mixamorig:Hips");
    Map(M, "spine_01",   "mixamorig:Spine");
    Map(M, "spine_02",   "mixamorig:Spine1");
    Map(M, "spine_03",   "mixamorig:Spine1");
    Map(M, "spine_04",   "mixamorig:Spine2");
    Map(M, "spine_05",   "mixamorig:Spine2");
    Map(M, "clavicle_l", "mixamorig:LeftShoulder");
    Map(M, "clavicle_r", "mixamorig:RightShoulder");
    Map(M, "neck_01",    "mixamorig:Neck");
    Map(M, "neck_02",    "mixamorig:Neck");
    return M;   // eyes deliberately unmapped - FindUnmappedBones must say so
}

/** Every shape the ARKit backend drives, renamed "C_<name>". */
TArray<FRigNameMapping> FullCustomFromARKit()
{
    FRecorder Probe;
    MasteryBackendARKit::ApplyPose(Probe, FMasteryEmbodimentPose::Neutral());
    TArray<FRigNameMapping> M;
    for (int32 i = 0; i < Probe.Curves.Num(); ++i)
    {
        FRigNameMapping E;
        E.From = FString(Probe.Curves[i].Name);
        E.To = FString("C_" + Probe.Curves[i].Name);
        M.Add(E);
    }
    return M;
}

FBodyMotionFrame SampleFrame()
{
    FBodyMotionFrame F;
    F.SpinePitch = 4.0f; F.SpineRoll = -2.0f; F.PelvisYaw = 1.5f; F.PelvisRoll = 0.5f;
    F.ClavicleRaise = 3.0f; F.NeckYaw = 2.0f; F.NeckPitch = -1.0f; F.EyeYaw = 0.3f; F.EyePitch = -0.2f;
    return F;
}

} // namespace

int main()
{
    std::printf("=== Rig completeness: is every declarable rig drivable? ===\n\n");

    FMasteryEmbodimentPose Expressive = FMasteryEmbodimentPose::Neutral();
    Expressive.ExpressionIntensity = 1.0f;
    Expressive.BrowRaise = 0.5f; Expressive.BrowFurrow = 0.2f; Expressive.EyeWiden = 0.3f;
    Expressive.EyeNarrow = 0.4f; Expressive.MouthCornerUp = 0.6f; Expressive.MouthCornerDown = 0.1f;
    Expressive.MouthTension = 0.3f; Expressive.ChinRaise = 0.4f; Expressive.JawTension = 0.2f;
    Expressive.Asymmetry = 0.67f; Expressive.BlinkRate = 4.0f;

    // ------------------------------------------------------------------ [1] vocabulary
    std::printf("[1] every ARKit write lands on one of Apple's 52 shapes\n");
    {
        int32 Unique = 0;
        for (int32 i = 0; i < 52; ++i)
        {
            bool bDup = false;
            for (int32 j = 0; j < i; ++j)
            {
                if (FString(MasteryBackendARKit::Shapes52[i]) == FString(MasteryBackendARKit::Shapes52[j])) bDup = true;
            }
            if (!bDup) ++Unique;
        }
        Check(Unique == 52, "the reference list holds 52 distinct names");

        FRecorder ARKit, MH;
        MasteryBackendARKit::ApplyPose(ARKit, Expressive);
        MasteryBackendMetaHuman::ApplyPose(MH, Expressive);

        int32 Foreign = 0;
        for (int32 i = 0; i < ARKit.Curves.Num(); ++i)
        {
            if (!MasteryBackendARKit::IsARKitShape(FString(ARKit.Curves[i].Name)))
            {
                std::printf("      not an ARKit shape: %s\n", ARKit.Curves[i].Name.c_str());
                ++Foreign;
            }
        }
        std::printf("      ARKit backend drives %d of the 52 shapes\n", ARKit.Curves.Num());
        Check(Foreign == 0 && ARKit.Curves.Num() > 0, "no write falls outside the 52");

        int32 Shared = 0;
        for (int32 i = 0; i < ARKit.Curves.Num(); ++i)
        {
            if (MH.Curve(ARKit.Curves[i].Name.c_str()) >= 0.0f) ++Shared;
        }
        Check(Shared == 0, "ARKit and MetaHuman vocabularies are disjoint - neither can stand in for the other");

        FMasteryEmbodimentPose Untrusted = Expressive;
        Untrusted.ExpressionIntensity = 0.0f;
        Untrusted.BlinkRate = 15.0f;
        FRecorder Gated;
        MasteryBackendARKit::ApplyPose(Gated, Untrusted);
        float MaxV = 0.0f;
        for (int32 i = 0; i < Gated.Curves.Num(); ++i) MaxV = FMath::Max(MaxV, Gated.Curves[i].Value);
        Check(MaxV == 0.0f, "zero trust -> every ARKit shape at zero (unknown is not excellence)");
    }

    // ------------------------------------------------------------------ [2] parity
    std::printf("\n[2] the same pose reads the same on ARKit as on MetaHuman, per side\n");
    {
        struct FCase { const char* Name; float FMasteryEmbodimentPose::*Channel; bool bExpectEqual; };
        const FCase Cases[] =
        {
            { "BrowRaise (AU1+2)",     &FMasteryEmbodimentPose::BrowRaise,       true  },
            { "BrowFurrow (AU4)",      &FMasteryEmbodimentPose::BrowFurrow,      true  },
            { "EyeWiden (AU5)",        &FMasteryEmbodimentPose::EyeWiden,        true  },
            { "EyeNarrow (AU7)",       &FMasteryEmbodimentPose::EyeNarrow,       true  },
            { "MouthCornerUp (AU12+6)",&FMasteryEmbodimentPose::MouthCornerUp,   true  },
            { "MouthCornerDown (AU15)",&FMasteryEmbodimentPose::MouthCornerDown, true  },
            { "ChinRaise (AU17)",      &FMasteryEmbodimentPose::ChinRaise,       true  },
            // ARKit has no lip-tightener (AU23) shape; the press carries the AU alone, so the
            // MetaHuman face moves more lip mass for the same tension. Structural, not tuning.
            { "MouthTension (AU23+24)",&FMasteryEmbodimentPose::MouthTension,    false },
        };
        for (const FCase& C : Cases)
        {
            FRecorder A, M;
            const FMasteryEmbodimentPose P = Single(C.Channel, 0.5f);
            MasteryBackendARKit::ApplyPose(A, P);
            MasteryBackendMetaHuman::ApplyPose(M, P);
            const FSides SA = SideTotals(A, true), SM = SideTotals(M, false);
            std::printf("      %-24s ARKit L/R %.3f/%.3f   MetaHuman L/R %.3f/%.3f\n",
                        C.Name, SA.L, SA.R, SM.L, SM.R);
            const bool bEqual = Near(SA.L, SM.L) && Near(SA.R, SM.R);
            Check(bEqual == C.bExpectEqual,
                  std::string(C.Name) + (C.bExpectEqual ? " matches" : " differs, as declared (no AU23 shape on ARKit)"));
        }

        // A smirk must lean the same way on both rigs.
        FMasteryEmbodimentPose Smirk = Single(&FMasteryEmbodimentPose::MouthCornerUp, 0.5f);
        Smirk.Asymmetry = 0.67f;
        FRecorder A, M;
        MasteryBackendARKit::ApplyPose(A, Smirk);
        MasteryBackendMetaHuman::ApplyPose(M, Smirk);
        const float DA = A.Curve("mouthSmileLeft") - A.Curve("mouthSmileRight");
        const float DM = M.Curve("mouthCornerPullL") - M.Curve("mouthCornerPullR");
        std::printf("      smirk lean: ARKit %+.4f   MetaHuman %+.4f\n", DA, DM);
        Check(DA > 0.0f && Near(DA, DM), "an asymmetric smile leans the same side by the same amount on both");
    }

    // ------------------------------------------------------------------ [3] rename tables
    std::printf("\n[3] rename tables: Custom faces and non-UE5 skeletons\n");
    {
        // A complete Custom map reproduces the base backend exactly, under new names.
        FCharacterTemplate T = BaseTemplate();
        T.Expression.Standard = EFacialRigStandard::Custom;
        T.Expression.CustomBaseStandard = EFacialRigStandard::ARKit52;
        T.Expression.CustomShapeMap = FullCustomFromARKit();
        T.Motion.BodyStandard = EBodyRigStandard::UE5Skeleton;

        FRecorder Ref, Out;
        MasteryBackendARKit::ApplyPose(Ref, Expressive);
        const ERigDispatchResult R = CharacterRigDispatch::ApplyPose(T, Expressive, nullptr, &Out);
        int32 Mismatch = 0;
        for (int32 i = 0; i < Ref.Curves.Num(); ++i)
        {
            if (!Near(Out.Curve(("C_" + Ref.Curves[i].Name).c_str()), Ref.Curves[i].Value)) ++Mismatch;
        }
        Check(R == ERigDispatchResult::Applied && Mismatch == 0 && Out.Curves.Num() == Ref.Curves.Num(),
              "a full Custom map reproduces every ARKit value under the custom names");
        Check(CharacterRigDispatch::FindUnmappedShapes(T).Num() == 0, "  and reports nothing unmapped");
        TArray<FString> P;
        Check(T.Validate(P) == 0, "  and validates clean");

        // Many-to-one sums; it does not let the last writer win.
        FCharacterTemplate Merge = T;
        Merge.Expression.CustomShapeMap.Reset();
        Map(Merge.Expression.CustomShapeMap, "browInnerUp", "BrowUp_L");
        Map(Merge.Expression.CustomShapeMap, "browOuterUpLeft", "BrowUp_L");
        FMasteryEmbodimentPose Brow = Single(&FMasteryEmbodimentPose::BrowRaise, 0.5f);
        FRecorder MOut;
        CharacterRigDispatch::ApplyPose(Merge, Brow, nullptr, &MOut);
        std::printf("      browInnerUp(.30) + browOuterUpLeft(.20) -> BrowUp_L %.3f\n", MOut.Curve("BrowUp_L"));
        Check(Near(MOut.Curve("BrowUp_L"), 0.5f) && MOut.Curves.Num() == 1 && MOut.Curves[0].Count == 1,
              "two shapes onto one control are SUMMED and written once, not overwritten");

        const TArray<FString> Unmapped = CharacterRigDispatch::FindUnmappedShapes(Merge);
        std::printf("      partial map leaves %d ARKit shapes unmapped\n", Unmapped.Num());
        Check(Unmapped.Num() == Ref.Curves.Num() - 2 && !Unmapped.Contains(FString("browInnerUp")),
              "  and every unmapped shape is reported - exactly the ones not in the map");

        // A Custom rig can be renamed from MetaHuman's decomposition too.
        FCharacterTemplate FromMH = T;
        FromMH.Expression.CustomBaseStandard = EFacialRigStandard::MetaHumanControlRig;
        FromMH.Expression.CustomShapeMap.Reset();
        Map(FromMH.Expression.CustomShapeMap, "mouthCornerPullL", "SmileL");
        FRecorder HOut;
        Check(CharacterRigDispatch::ApplyPose(FromMH, Expressive, nullptr, &HOut) == ERigDispatchResult::Applied
                  && HOut.Curve("SmileL") > 0.0f && HOut.Curves.Num() == 1,
              "a Custom rig based on MetaHuman receives only its mapped curves");

        // Body: five UE5 spine joints onto Mixamo's three.
        FCharacterTemplate Mix = BaseTemplate();
        Mix.Geometry.SkeletonId = TEXT("Mixamo");
        Mix.Expression.Standard = EFacialRigStandard::ARKit52;
        Mix.Motion.BodyStandard = EBodyRigStandard::UE5Skeleton;
        Mix.Motion.BoneRemap = MixamoRemap();
        const FBodyMotionFrame F = SampleFrame();

        FRecorder Native, Remapped;
        MasteryBackendBody::ApplyToSkeleton(Native, F);
        const FEmbodimentDispatchResult ER =
            CharacterRigDispatch::ApplyEmbodiment(Mix, Expressive, &F, nullptr, &Remapped, &Remapped);

        float NativeSpine = 0.0f, MixSpine = 0.0f;
        for (int32 i = 0; i < Native.Bones.Num(); ++i)
        {
            if (Native.Bones[i].Name.rfind("spine_", 0) == 0) NativeSpine += Native.Bones[i].P;
        }
        int32 MaxCount = 0;
        for (int32 i = 0; i < Remapped.Bones.Num(); ++i)
        {
            if (Remapped.Bones[i].Name.rfind("mixamorig:Spine", 0) == 0) MixSpine += Remapped.Bones[i].P;
            MaxCount = FMath::Max(MaxCount, int32(Remapped.Bones[i].Count));
        }
        std::printf("      total spine pitch: UE5 five-bone %.3f   Mixamo three-bone %.3f\n", NativeSpine, MixSpine);
        Check(ER.Body == ERigDispatchResult::Applied && Near(NativeSpine, MixSpine) && Near(MixSpine, F.SpinePitch),
              "a Mixamo skeleton receives the whole spine bend, not just the last joint's share");
        Check(MaxCount == 1, "  each Mixamo joint is written once per frame");
        const FRecorder::FEntry* Neck = Remapped.Bone("mixamorig:Neck");
        Check(Neck != nullptr && Near(Neck->Y, F.NeckYaw), "  the two UE5 neck joints sum onto Mixamo's one");
        Check(Remapped.Bone("spine_01") == nullptr, "  and no UE5 name leaks through to the Mixamo rig");

        const TArray<FString> UnmappedBones = CharacterRigDispatch::FindUnmappedBones(Mix);
        Check(UnmappedBones.Num() == 2 && UnmappedBones.Contains(FString("FACIAL_L_Eye"))
                  && UnmappedBones.Contains(FString("FACIAL_R_Eye")),
              "unmapped joints are reported - exactly the two eyes");
        TArray<FString> P2;
        Check(Mix.Validate(P2) == 0, "  and a remapped non-UE5 skeleton validates clean");

        // VerifiedBoneNames speaks the RIG's names, so it is checked after renaming.
        Mix.Motion.VerifiedBoneNames.Add(FString("mixamorig:Hips"));
        const TArray<FString> Unverified = CharacterRigDispatch::FindUnverifiedBones(Mix);
        Check(!Unverified.Contains(FString("mixamorig:Hips")) && Unverified.Contains(FString("mixamorig:Spine"))
                  && !Unverified.Contains(FString("pelvis")),
              "VerifiedBoneNames is checked against the remapped (rig) names");
    }

    // ------------------------------------------------------------------ [4] matrix
    std::printf("\n[4] every face x body combination: reaches the rig EXACTLY when Validate() accepts it\n");
    {
        enum EFace { FARKit, FMetaHuman, FLive2D, FCustomMapped, FCustomNoMap, FCustomNoBase, FNone, FaceCount };
        enum EBody { BUE5Native, BUE5Remapped, BUE5Unmapped, BLive2D, BNone, BodyCount };
        const char* FaceNames[] = { "ARKit52", "MetaHuman", "Live2D", "Custom+map", "Custom(no map)", "Custom(no base)", "None" };
        const char* BodyNames[] = { "UE5 native", "UE5 remapped", "UE5 no remap", "Live2D", "None" };

        int32 Cells = 0, Consistent = 0, Drivable = 0, SilentPartial = 0;
        const FBodyMotionFrame F = SampleFrame();
        for (int32 f = 0; f < FaceCount; ++f)
        {
            for (int32 b = 0; b < BodyCount; ++b)
            {
                FCharacterTemplate T = BaseTemplate();
                switch (f)
                {
                case FARKit:       T.Expression.Standard = EFacialRigStandard::ARKit52; break;
                case FMetaHuman:   T.Expression.Standard = EFacialRigStandard::MetaHumanControlRig; break;
                case FLive2D:      T.Expression.Standard = EFacialRigStandard::Live2DCubism; break;
                case FCustomMapped:
                    T.Expression.Standard = EFacialRigStandard::Custom;
                    T.Expression.CustomBaseStandard = EFacialRigStandard::ARKit52;
                    T.Expression.CustomShapeMap = FullCustomFromARKit();
                    break;
                // Each Custom defect alone, so neither Validate() rule can hide behind the other.
                case FCustomNoMap:
                    T.Expression.Standard = EFacialRigStandard::Custom;
                    T.Expression.CustomBaseStandard = EFacialRigStandard::ARKit52;
                    break;
                case FCustomNoBase:
                    T.Expression.Standard = EFacialRigStandard::Custom;
                    T.Expression.CustomShapeMap = FullCustomFromARKit();
                    break;
                default:           T.Expression.Standard = EFacialRigStandard::None; break;
                }
                switch (b)
                {
                case BUE5Native:   T.Motion.BodyStandard = EBodyRigStandard::UE5Skeleton; break;
                case BUE5Remapped:
                    T.Motion.BodyStandard = EBodyRigStandard::UE5Skeleton;
                    T.Geometry.SkeletonId = TEXT("Mixamo");
                    T.Motion.BoneRemap = MixamoRemap();
                    break;
                case BUE5Unmapped:
                    T.Motion.BodyStandard = EBodyRigStandard::UE5Skeleton;
                    T.Geometry.SkeletonId = TEXT("Genesis9");
                    break;
                case BLive2D:      T.Motion.BodyStandard = EBodyRigStandard::Live2DCubism; break;
                default:           T.Motion.BodyStandard = EBodyRigStandard::None; break;
                }

                TArray<FString> Problems;
                const bool bValid = T.Validate(Problems) == 0;

                FRecorder Face, Body;
                const FEmbodimentDispatchResult R =
                    CharacterRigDispatch::ApplyEmbodiment(T, Expressive, &F, &Face, &Face, &Body);
                const bool bFaceOk = R.Face == ERigDispatchResult::Applied && Face.Writes() > 0;
                const bool bBodyOk = R.Body == ERigDispatchResult::Applied
                    && (b == BLive2D ? Face.Params.Contains(FString("ParamBodyAngleY")) : Body.Bones.Num() > 0);
                const bool bDriven = bFaceOk && bBodyOk;

                ++Cells;
                if (bDriven == bValid) ++Consistent;
                if (bDriven) ++Drivable;
                if (bValid && !bDriven) ++SilentPartial;
                if (bDriven != bValid)
                {
                    std::printf("      MISMATCH %-15s x %-13s valid=%d face=%s body=%s\n",
                                FaceNames[f], BodyNames[b], bValid ? 1 : 0,
                                CharacterRigDispatch::ResultName(R.Face), CharacterRigDispatch::ResultName(R.Body));
                    for (int32 i = 0; i < Problems.Num(); ++i) std::printf("        - %s\n", *Problems[i]);
                }
            }
        }
        std::printf("      %d combinations: %d fully drivable, %d refused with a reason Validate() gives\n",
                    Cells, Drivable, Cells - Drivable);
        Check(Consistent == Cells, "dispatch and Validate() agree on every combination");
        Check(SilentPartial == 0, "no combination is accepted and then only partly driven");
        // Every face standard that names a vocabulary reaches a rig with SOME body.
        Check(Drivable >= 4 * 2, "ARKit, MetaHuman, Custom+map and Live2D each drive at least two body rigs");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== RigCompleteness=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
