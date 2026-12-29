// StandaloneMasteryEmbodimentDriver.cpp
// The per-tick driver behind UMasteryEmbodimentComponent, tested without an engine.
//
//   [1] polling cadence     - first tick polls; then once per ProviderPollInterval
//   [2] ageing              - a cached expert reading loses its trust when providers go quiet,
//                             and the pose returns to the unmeasured one; an empty poll drops it
//   [3] external readings   - keyed by source, replaced not stacked, aged from arrival
//   [4] the body            - ticks every frame, answers ReactToCue, and an expert's body differs
//                             from an unmeasured one through the whole pipeline
//
// Build & run:
//   g++ -std=c++17 -O2 -I StandaloneShim -o driver StandaloneMasteryEmbodimentDriver.cpp

#include <cmath>
#include <cstdio>
#include <string>

#include "../Providers/MasteryEmbodimentDriver.h"
#include "../Personas/MelodyPersona.h"
#include "../MasteryEmbodimentBinding.cpp"      // real rules, single translation unit

namespace
{
int TestsFailed = 0;
void Check(bool bCond, const std::string& Label)
{
    std::printf("  [%s] %s\n", bCond ? "PASS" : "FAIL", Label.c_str());
    if (!bCond) ++TestsFailed;
}

constexpr float Dt = 1.0f / 60.0f;

/** What the adapters produce for a strong, well-evidenced player, fresh this instant. */
FMasterySignal ExpertReading()
{
    FMasterySignal S;
    S.Competence = 0.92f;          S.bCompetenceValid = true;
    S.Tier = 0.9f;                 S.bTierValid = true;
    S.DomainBreadth = 0.6f;        S.bDomainBreadthValid = true;
    S.ExecutionQuality = 0.92f;    S.bExecutionQualityValid = true;
    S.TimingPrecision = 0.95f;     S.bTimingPrecisionValid = true;
    S.ComboFlow = 0.9f;            S.bComboFlowValid = true;
    S.FlowIntensity = 0.85f;       S.bFlowIntensityValid = true;
    S.ChallengeSkillBalance = 0.52f; S.bChallengeSkillBalanceValid = true;
    S.Confidence = 0.9f;           S.bConfidenceValid = true;
    S.EvidenceCount = 2000;
    S.TimeSinceLastEvidence = 0.5f;
    return S;
}

FMasteryEmbodimentDriver MakeDriver(float PollInterval = 0.25f)
{
    FMasteryEmbodimentDriverConfig C;
    C.ProviderPollInterval = PollInterval;
    FMasteryEmbodimentDriver D(C);
    D.SetPersona(MelodyPersona::Profile());
    return D;
}

/** Run Seconds of frames; on poll ticks supply Readings (or nothing if Readings is null). */
int32 Run(FMasteryEmbodimentDriver& D, float Seconds, const TArray<FMasterySignal>* Readings)
{
    int32 Polls = 0;
    const int32 Frames = (int32)(Seconds / Dt + 0.5f);
    for (int32 i = 0; i < Frames; ++i)
    {
        if (D.ShouldPoll(Dt) && Readings != nullptr) { D.Tick(Dt, Readings); ++Polls; }
        else                                       { D.Tick(Dt, nullptr); }
    }
    return Polls;
}
} // namespace

int main()
{
    std::printf("=== Mastery embodiment driver: what the component does each tick ===\n\n");

    TArray<FMasterySignal> Expert;
    Expert.Add(ExpertReading());
    const TArray<FMasterySignal> Nothing;

    // The pose an unmeasured Melody converges to: the yardstick for "back to unknown".
    FMasteryEmbodimentDriver Ref = MakeDriver();
    Run(Ref, 10.0f, &Nothing);
    const FMasteryEmbodimentPose Unmeasured = Ref.GetPose();

    // ------------------------------------------------------------------ [1] cadence
    std::printf("[1] polling cadence\n");
    {
        FMasteryEmbodimentDriver D = MakeDriver(0.25f);
        Check(D.ShouldPoll(Dt), "the first tick always polls");
        const int32 Polls = Run(D, 10.0f, &Expert);
        std::printf("      10 s at 60 fps, 0.25 s interval -> %d polls\n", Polls);
        Check(Polls == 40, "then exactly once per interval: 40 polls in 10 s, not every frame");

        FMasteryEmbodimentDriver Every = MakeDriver(0.0f);
        Check(Run(Every, 1.0f, &Expert) == 60, "an interval of 0 polls every frame");
    }

    // ------------------------------------------------------------------ [2] ageing
    std::printf("\n[2] a cached reading ages; it does not stay trusted forever\n");
    {
        FMasteryEmbodimentDriver D = MakeDriver();
        Run(D, 5.0f, &Expert);
        const float LiveTrust = D.GetSignalTrust();
        const float LiveEconomy = D.GetPose().MotionEconomy;
        std::printf("      live expert: trust %.3f, motion economy %.3f\n", LiveTrust, LiveEconomy);
        Check(LiveTrust > 0.4f && LiveEconomy > Unmeasured.MotionEconomy + 0.3f,
              "while providers report, the expert reads as an expert");

        // Providers go quiet: the component stops getting readings (no poll ever supplies one).
        Run(D, 30.0f, nullptr);
        const float HalfTrust = D.GetSignalTrust();
        Run(D, 40.0f, nullptr);
        const float GoneTrust = D.GetSignalTrust();
        std::printf("      30 s after the last reading: trust %.3f;  70 s: %.3f\n", HalfTrust, GoneTrust);
        Check(HalfTrust < LiveTrust * 0.7f, "trust decays while no fresh evidence arrives");
        Check(GoneTrust == 0.0f, "and is gone a minute after the last reading");
        Check(std::fabs(D.GetPose().MotionEconomy - Unmeasured.MotionEconomy) < 0.01f
                  && std::fabs(D.GetPose().ExpressionIntensity - Unmeasured.ExpressionIntensity) < 0.01f,
              "so the pose returns to the unmeasured one - she stops looking like a stale expert");

        // A poll that finds no providers at all drops the reading immediately.
        FMasteryEmbodimentDriver E = MakeDriver();
        Run(E, 5.0f, &Expert);
        Run(E, 0.25f, &Nothing);
        Check(E.GetSignalTrust() == 0.0f && E.GetAggregate().Contributors == 0,
              "an empty poll (providers removed) drops trust to zero at once");
    }

    // ------------------------------------------------------------------ [3] external
    std::printf("\n[3] external readings\n");
    {
        FMasteryEmbodimentDriver D = MakeDriver();
        D.SetExternalReading(TEXT("SkillTraining"), ExpertReading());
        D.SetExternalReading(TEXT("SkillTraining"), ExpertReading());
        Check(D.NumExternalReadings() == 1, "a second reading from the same source replaces the first");

        Run(D, 2.0f, &Nothing);
        Check(D.GetSignalTrust() > 0.4f && D.GetAggregate().Contributors == 1,
              "an external reading counts alongside polled providers");

        // Never refreshed: it ages from arrival, like any other evidence.
        Run(D, 70.0f, &Nothing);
        Check(D.GetSignalTrust() == 0.0f, "an external reading that is never refreshed ages out");

        D.SetExternalReading(TEXT("SkillTraining"), ExpertReading());
        Run(D, 1.0f, &Nothing);
        const float Refreshed = D.GetSignalTrust();
        D.ClearExternalReading(TEXT("SkillTraining"));
        Run(D, 0.5f, &Nothing);
        Check(Refreshed > 0.4f && D.GetSignalTrust() == 0.0f && D.NumExternalReadings() == 0,
              "refreshing restores it; clearing removes it on the next poll");
    }

    // ------------------------------------------------------------------ [4] body
    std::printf("\n[4] the body\n");
    {
        FMasteryEmbodimentDriver D = MakeDriver();
        Run(D, 3.0f, &Expert);
        const int32 Before = D.GetBodyDriver().ReactionsFired();
        D.React(0.8f);
        Run(D, 1.0f, &Expert);
        Check(D.GetBodyDriver().ReactionsFired() == Before + 1, "React() reaches the body driver and is answered");

        // Whole pipeline: an expert's body against an unmeasured one, both through the driver.
        FMasteryEmbodimentDriver U = MakeDriver();
        float SwayE = 0.0f, SwayU = 0.0f;
        for (int32 i = 0; i < 20 * 60; ++i)
        {
            D.Tick(Dt, D.ShouldPoll(Dt) ? &Expert : nullptr);
            U.Tick(Dt, U.ShouldPoll(Dt) ? &Nothing : nullptr);
            SwayE += std::fabs(D.GetBodyFrame().NeckYaw);
            SwayU += std::fabs(U.GetBodyFrame().NeckYaw);
        }
        std::printf("      mean neck sway over 20 s: expert %.3f deg, unmeasured %.3f deg\n",
                    SwayE / 1200.0f, SwayU / 1200.0f);
        Check(SwayE < SwayU, "an expert's body is stiller than an unmeasured one, end to end");

        FMasteryEmbodimentDriver A = MakeDriver(), B = MakeDriver();
        Run(A, 5.0f, &Expert);
        Run(B, 5.0f, &Expert);
        Check(A.GetBodyFrame().NeckYaw == B.GetBodyFrame().NeckYaw
                  && A.GetBodyDriver().BlinksStarted() == B.GetBodyDriver().BlinksStarted(),
              "deterministic for a given seed");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== MasteryEmbodimentDriver=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
