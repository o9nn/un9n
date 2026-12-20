// StandaloneBlink.cpp
// Does the character actually blink?
//
// Every face backend said "a blink driver owns the timing" and none existed, so on every rig
// BlinkRate produced at most a faint sustained squint and the eyes never closed. Blink
// suppression is one of the binding's real correlates of absorption (an absorbed player blinks
// less), so a rig that never blinks cannot show it. This checks the driver that now exists:
//
//   [1] the lid profile   - fully shut at the peak, closing faster than it opens
//   [2] the rate          - measured blinks/min match BlinkRate; focus suppresses; an untrusted
//                           signal blinks at the neutral 15/min, not the expert's suppressed rate
//   [3] the rigs          - every face standard actually closes its eyes, through dispatch
//
// Build & run:
//   g++ -std=c++17 -O2 -I StandaloneShim -o blink StandaloneBlink.cpp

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

constexpr float Dt = 1.0f / 60.0f;

FMasteryEmbodimentPose Pose(float BlinkRate, float Intensity)
{
    FMasteryEmbodimentPose P = FMasteryEmbodimentPose::Neutral();
    P.BlinkRate = BlinkRate;
    P.ExpressionIntensity = Intensity;
    return P;
}

/** Blinks per minute measured over Minutes of simulated time. */
float MeasureRate(const FMasteryEmbodimentPose& P, float Minutes, uint32 Seed)
{
    MasteryBackendBody::FDriver D(Seed);
    const int32 Frames = (int32)(Minutes * 60.0f / Dt);
    for (int32 i = 0; i < Frames; ++i) D.Tick(P, Dt);
    return (float)D.BlinksStarted() / Minutes;
}

struct FRecorder : public IMelodyRigSink, public IFacialCurveSink
{
    TArray<FString> Names; TArray<float> Values;
    void Put(const FString& N, float V)
    {
        for (int32 i = 0; i < Names.Num(); ++i) { if (Names[i] == N) { Values[i] = V; return; } }
        Names.Add(N); Values.Add(V);
    }
    float Get(const char* N) const
    {
        for (int32 i = 0; i < Names.Num(); ++i) { if (Names[i] == FString(N)) return Values[i]; }
        return -1.0f;
    }
    bool HasParameter(const FString&) const override { return true; }
    void SetParameter(const FString& N, float V) override { Put(N, V); }
    bool HasCurve(const FString&) const override { return true; }
    void SetCurve(const FString& N, float V) override { Put(N, V); }
};

FCharacterTemplate Template(EFacialRigStandard Face)
{
    FCharacterTemplate T;
    T.Expression.Standard = Face;
    T.Geometry.SkeletonId = TEXT("MetaHuman");
    T.Motion.BodyStandard = Face == EFacialRigStandard::Live2DCubism ? EBodyRigStandard::Live2DCubism
                                                                     : EBodyRigStandard::UE5Skeleton;
    if (Face == EFacialRigStandard::Custom)
    {
        T.Expression.CustomBaseStandard = EFacialRigStandard::ARKit52;
        FRigNameMapping M; M.From = TEXT("eyeBlinkLeft"); M.To = TEXT("Blink_L");
        T.Expression.CustomShapeMap.Add(M);
    }
    return T;
}
} // namespace

int main()
{
    std::printf("=== Blink: does the character actually blink? ===\n\n");

    // ------------------------------------------------------------------ [1] profile
    std::printf("[1] lid profile\n");
    {
        using namespace MasteryBackendBody;
        float Peak = 0.0f, TPeak = 0.0f;
        for (float T = 0.0f; T < BlinkDuration; T += 0.001f)
        {
            const float C = BlinkClosureAt(T);
            if (C > Peak) { Peak = C; TPeak = T; }
        }
        std::printf("      %.0f ms end to end; shut by %.0f ms, open by %.0f ms\n",
                    BlinkDuration * 1000.0f, BlinkCloseTime * 1000.0f, BlinkDuration * 1000.0f);
        Check(Peak >= 0.999f, "the lid reaches fully shut");
        Check(BlinkCloseTime < BlinkOpenTime, "it closes faster than it opens");
        Check(BlinkClosureAt(-0.01f) == 0.0f && BlinkClosureAt(BlinkDuration) == 0.0f,
              "fully open before and after");
        (void)TPeak;
    }

    // ------------------------------------------------------------------ [2] rate
    std::printf("\n[2] measured rate follows BlinkRate, gated toward neutral by trust\n");
    {
        const float Minutes = 30.0f;
        const float Normal   = MeasureRate(Pose(15.0f, 1.0f), Minutes, 11u);
        const float Absorbed = MeasureRate(Pose(6.0f,  1.0f), Minutes, 11u);
        const float Busy     = MeasureRate(Pose(60.0f, 1.0f), Minutes, 11u);
        const float Unknown  = MeasureRate(Pose(6.0f,  0.0f), Minutes, 11u);
        std::printf("      requested 15/min -> %.1f   6/min -> %.1f   60/min -> %.1f\n", Normal, Absorbed, Busy);
        std::printf("      requested 6/min at zero trust -> %.1f (neutral is 15)\n", Unknown);
        Check(std::fabs(Normal - 15.0f) <= 1.5f,   "15/min requested, 15 +/- 10% measured");
        Check(std::fabs(Absorbed - 6.0f) <= 1.0f,  "6/min (deep focus) measured as such");
        // At 60/min a quarter of every second is spent mid-blink; uncompensated, that would
        // measure about 48/min.
        Check(std::fabs(Busy - 60.0f) <= 4.0f,     "60/min measured as such - time spent mid-blink is compensated");
        Check(Absorbed < Normal * 0.6f,            "an absorbed character visibly blinks less");
        Check(std::fabs(Unknown - 15.0f) <= 1.5f,
              "an UNMEASURED character blinks like anyone, not with an expert's suppressed rate");

        MasteryBackendBody::FDriver A(7u), B(7u);
        for (int32 i = 0; i < 3600; ++i) { A.Tick(Pose(15.0f, 1.0f), Dt); B.Tick(Pose(15.0f, 1.0f), Dt); }
        Check(A.BlinksStarted() == B.BlinksStarted(), "deterministic for a given seed");
    }

    // ------------------------------------------------------------------ [3] rigs
    std::printf("\n[3] every face standard closes its eyes, through dispatch\n");
    {
        struct FCase { const char* Name; EFacialRigStandard Face; const char* Param; bool bOpenParam; };
        const FCase Cases[] =
        {
            { "Live2D",    EFacialRigStandard::Live2DCubism,        "ParamEyeLOpen", true  },
            { "MetaHuman", EFacialRigStandard::MetaHumanControlRig, "eyeBlinkL",     false },
            { "ARKit52",   EFacialRigStandard::ARKit52,             "eyeBlinkLeft",  false },
            { "Custom",    EFacialRigStandard::Custom,              "Blink_L",       false },
        };
        const FMasteryEmbodimentPose P = Pose(15.0f, 1.0f);
        for (const FCase& C : Cases)
        {
            const FCharacterTemplate T = Template(C.Face);
            MasteryBackendBody::FDriver D(3u);
            float MostClosed = 0.0f, LeastClosed = 1.0f;
            for (int32 i = 0; i < 60 * 60; ++i)   // one minute
            {
                const FBodyMotionFrame& F = D.Tick(P, Dt);
                FRecorder Rec;
                CharacterRigDispatch::ApplyEmbodiment(T, P, &F, &Rec, &Rec, nullptr);
                const float V = Rec.Get(C.Param);
                const float Closed = C.bOpenParam ? 1.0f - V : V;
                MostClosed = FMath::Max(MostClosed, Closed);
                LeastClosed = FMath::Min(LeastClosed, Closed);
            }
            std::printf("      %-9s %-14s closure range %.2f .. %.2f over %d blinks\n",
                        C.Name, C.Param, LeastClosed, MostClosed, D.BlinksStarted());
            Check(MostClosed >= 0.99f && LeastClosed <= 0.01f && D.BlinksStarted() > 0,
                  std::string(C.Name) + " eyes shut fully during a blink and open fully between");
        }

        // The face-only path has no clock, so it must not invent blinks.
        FRecorder Rec;
        CharacterRigDispatch::ApplyPose(Template(EFacialRigStandard::ARKit52), P, nullptr, &Rec);
        Check(Rec.Get("eyeBlinkLeft") == 0.0f, "face-only ApplyPose writes no blink (it has no clock)");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== Blink=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
