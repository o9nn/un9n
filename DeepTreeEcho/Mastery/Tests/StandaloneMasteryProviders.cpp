// StandaloneMasteryProviders.cpp
// Do the provider adapters turn real measurements into a signal - and ONLY real measurements?
//
//   [1] defaults are not measurements - each producer's confident-looking default stays invalid
//   [2] measurements track skill      - an expert snapshot and a novice one, end to end through
//                                       the REAL binding, give a composed body vs a busy one
//   [3] adapter arithmetic            - recency window, practice weighting, breadth, the
//                                       challenge-balance remap
//   [4] the aggregator                - weighting, disagreement, staleness, coverage
//
// Build & run:
//   g++ -std=c++17 -O2 -I StandaloneShim -o providers StandaloneMasteryProviders.cpp

#include <cmath>
#include <cstdio>
#include <string>

#include "../Providers/MasteryProviderAdapters.h"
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
bool Near(float A, float B, float Tol = 1.0e-3f) { return std::fabs(A - B) <= Tol; }

FSkillTrainingSkillView Skill(float Prof, int32 Mastery, int32 Practice, int32 Category, float Last)
{
    FSkillTrainingSkillView K;
    K.Proficiency = Prof; K.MasteryLevel = Mastery; K.PracticeCount = Practice;
    K.Category = Category; K.LastPracticeTime = Last;
    return K;
}

FSkillAttemptView Attempt(float T, float Quality, float Timing, bool bTimed, bool bCombo = false)
{
    FSkillAttemptView A;
    A.Timestamp = T; A.bSuccess = Quality > 0.5f; A.Quality = Quality;
    A.TimingAccuracy = Timing; A.bTimingMeasured = bTimed; A.bComboSkill = bCombo;
    return A;
}

/** A player who has put in the hours: broad, accurate, clean, in flow on a matched challenge. */
void Expert(FSkillTrainingSnapshot& S, FGamingMasterySnapshot& G, FRLBridgeSnapshot& R)
{
    S.Now = 1000.0f;
    for (int32 c = 0; c < 6; ++c) S.Skills.Add(Skill(0.92f, 5, 400, c, 999.0f));
    for (int32 i = 0; i < 20; ++i) S.Attempts.Add(Attempt(980.0f + i, 0.93f, 0.04f, true, i % 4 == 0));

    G.Now = 1000.0f;
    FGamingMasterySkillView K;
    K.ProficiencyLevel = 0.9f; K.Phase = 4; K.DeliberatePracticeSessions = 120;
    K.PracticeHours = 300.0f; K.RecentSuccessRate = 0.88f; K.LastPracticeTime = 998.0f;
    G.Skills.Add(K);
    G.FlowIntensity = 0.85f; G.ChallengeSkillBalance = 0.05f;
    G.FlowObservationCount = 200; G.LastFlowObservationTime = 999.0f;

    R.TotalSteps = 50000; R.bIsTraining = true; R.bUseCognitiveModulation = true;
    R.AverageReward = 4.0f; R.ModulationConfidence = 0.9f;
}

/** Someone a few weeks in: narrow, sloppy, over-faced. */
void Novice(FSkillTrainingSnapshot& S, FGamingMasterySnapshot& G, FRLBridgeSnapshot& R)
{
    S.Now = 1000.0f;
    S.Skills.Add(Skill(0.15f, 1, 30, 0, 999.0f));
    S.Skills.Add(Skill(0.10f, 1, 12, 1, 990.0f));
    for (int32 i = 0; i < 20; ++i) S.Attempts.Add(Attempt(980.0f + i, 0.25f, 0.6f, true, i % 4 == 0));

    G.Now = 1000.0f;
    FGamingMasterySkillView K;
    K.ProficiencyLevel = 0.12f; K.Phase = 0; K.DeliberatePracticeSessions = 6;
    K.PracticeHours = 4.0f; K.RecentSuccessRate = 0.22f; K.LastPracticeTime = 998.0f;
    G.Skills.Add(K);
    G.FlowIntensity = 0.30f; G.ChallengeSkillBalance = 0.7f;
    G.FlowObservationCount = 40; G.LastFlowObservationTime = 999.0f;

    R.TotalSteps = 3000; R.bIsTraining = true; R.bUseCognitiveModulation = true;
    R.AverageReward = -3.0f; R.ModulationConfidence = 0.2f;
}

FMasterySignal All(const FSkillTrainingSnapshot& S, const FGamingMasterySnapshot& G, const FRLBridgeSnapshot& R)
{
    TArray<FMasterySignal> P;
    P.Add(MasteryProviders::FromSkillTraining(S));
    P.Add(MasteryProviders::FromGamingMastery(G));
    P.Add(MasteryProviders::FromRLBridge(R));
    return MasteryProviders::Aggregate(P).Signal;
}
} // namespace

int main()
{
    std::printf("=== Mastery providers: real measurements in, and only real measurements ===\n\n");
    const FMasteryPersonaProfile Melody = MelodyPersona::Profile();

    // ------------------------------------------------------------------ [1] defaults
    std::printf("[1] a producer's default is not a measurement\n");
    {
        // A fresh UGameSkillTrainingSystem: skills registered, none attempted.
        FSkillTrainingSnapshot S;
        S.Now = 10.0f;
        for (int32 c = 0; c < 9; ++c) S.Skills.Add(Skill(0.0f, 0, 0, c, 0.0f));
        const FMasterySignal Fresh = MasteryProviders::FromSkillTraining(S);
        Check(Fresh.IsWhollyUnknown() && Fresh.GetSignalTrust() == 0.0f,
              "registered-but-never-attempted skills emit nothing");

        // Attempts whose TimingAccuracy was never computed sit at 0 = 'perfect'.
        FSkillTrainingSnapshot U;
        U.Now = 10.0f;
        U.Skills.Add(Skill(0.4f, 2, 10, 0, 9.0f));
        for (int32 i = 0; i < 10; ++i) U.Attempts.Add(Attempt(i, 0.5f, 0.0f, false));
        const FMasterySignal Untimed = MasteryProviders::FromSkillTraining(U);
        Check(Untimed.bExecutionQualityValid && !Untimed.bTimingPrecisionValid,
              "an attempt with no timing data does not read as PERFECT timing");

        // A fresh UGamingMasterySystem: the component's own tick produced 0.700000048 flow, at its
        // 0.7 entry threshold, with a 'perfectly matched' challenge balance.
        FGamingMasterySnapshot G;
        G.Now = 10.0f;
        G.FlowIntensity = 0.3f * 1.0f + 0.3f * 1.0f + 0.2f * 0.0f + 0.2f * 0.5f;
        G.ChallengeSkillBalance = 0.0f;
        G.FlowObservationCount = 0;
        std::printf("      unmeasured component's flow value: %.9f (entry threshold 0.7)\n", G.FlowIntensity);
        const FMasterySignal GS = MasteryProviders::FromGamingMastery(G);
        Check(!GS.bFlowIntensityValid && !GS.bChallengeSkillBalanceValid && GS.IsWhollyUnknown(),
              "default 'in flow, perfectly matched' metrics stay invalid until UpdateFlowState has run");

        // The RL bridge before 100 steps: Confidence is still its 0.5 default.
        FRLBridgeSnapshot R;
        R.TotalSteps = 80; R.bUseCognitiveModulation = true; R.ModulationConfidence = 0.5f; R.bIsTraining = true;
        Check(MasteryProviders::FromRLBridge(R).IsWhollyUnknown(),
              "RL confidence is ignored before the bridge's own 100-step gate");
        R.bUseCognitiveModulation = false; R.TotalSteps = 5000;
        Check(MasteryProviders::FromRLBridge(R).IsWhollyUnknown(),
              "and ignored entirely when the bridge is not computing modulation");

        // End to end: nothing measured anywhere must give EXACTLY the pose of a signal nobody
        // filled in - the adapters add nothing. (That pose is not blank: the binding keeps an
        // unmeasured persona alive up to her unknown-state cap, 0.30 for Melody, and its own
        // guards keep the body out of the expert range. The adapters' job is not to move it.)
        TArray<FMasterySignal> P;
        P.Add(Fresh); P.Add(GS); P.Add(MasteryProviders::FromRLBridge(R));
        const MasteryProviders::FAggregate Agg = MasteryProviders::Aggregate(P);
        const FMasteryEmbodimentPose Pose = MasteryEmbodimentBinding::Evaluate(Agg.Signal, Melody);
        const FMasteryEmbodimentPose Blank = MasteryEmbodimentBinding::Evaluate(FMasterySignal(), Melody);
        std::printf("      three unmeasured providers -> trust %.3f, intensity %.3f (cap %.2f), motion economy %.3f\n",
                    Agg.Signal.GetSignalTrust(), Pose.ExpressionIntensity, Melody.UnknownStateIntensityCap,
                    Pose.MotionEconomy);
        Check(Agg.Contributors == 0 && Agg.Signal.GetSignalTrust() == 0.0f,
              "three unmeasured providers aggregate to zero trust");
        Check(Pose.ExpressionIntensity == Blank.ExpressionIntensity && Pose.MotionEconomy == Blank.MotionEconomy
                  && Pose.GazeSteadiness == Blank.GazeSteadiness && Pose.MouthCornerUp == Blank.MouthCornerUp,
              "and give exactly the pose of an empty signal - the adapters add nothing");
    }

    // ------------------------------------------------------------------ [2] skill
    std::printf("\n[2] real measurements, through the real binding\n");
    {
        FSkillTrainingSnapshot ES, NS; FGamingMasterySnapshot EG, NG; FRLBridgeSnapshot ER, NR;
        Expert(ES, EG, ER);
        Novice(NS, NG, NR);
        const FMasterySignal E = All(ES, EG, ER), N = All(NS, NG, NR);
        std::printf("      expert : competence %.2f  quality %.2f  timing %.2f  flow %.2f  trust %.2f  (%d channels)\n",
                    E.Competence, E.ExecutionQuality, E.TimingPrecision, E.FlowIntensity, E.GetSignalTrust(), E.NumValidChannels());
        std::printf("      novice : competence %.2f  quality %.2f  timing %.2f  flow %.2f  trust %.2f  (%d channels)\n",
                    N.Competence, N.ExecutionQuality, N.TimingPrecision, N.FlowIntensity, N.GetSignalTrust(), N.NumValidChannels());
        Check(E.Competence > 0.85f && N.Competence < 0.2f, "competence separates them");
        Check(E.TimingPrecision > 0.9f && N.TimingPrecision < 0.5f, "timing precision separates them");
        // Skill training: competence, tier, breadth, quality, timing, combo (6). Gaming mastery
        // adds flow and challenge balance (2). The RL bridge adds confidence (1). No producer in
        // the repo measures reflex latency, opponent-prediction accuracy, frustration or arousal.
        Check(E.NumValidChannels() == 9 && N.NumValidChannels() == 9 && !E.bReflexReadinessValid
                  && !E.bPredictionAccuracyValid && !E.bFrustrationValid && !E.bArousalValid,
              "together the three cover 9 of 13 channels; reflex, prediction, frustration, arousal have no source");

        const FMasteryEmbodimentPose PE = MasteryEmbodimentBinding::Evaluate(E, Melody);
        const FMasteryEmbodimentPose PN = MasteryEmbodimentBinding::Evaluate(N, Melody);
        std::printf("      pose   : motion economy %.2f vs %.2f   fidget %.2f vs %.2f   intensity %.2f vs %.2f\n",
                    PE.MotionEconomy, PN.MotionEconomy, PE.IdleFidget, PN.IdleFidget,
                    PE.ExpressionIntensity, PN.ExpressionIntensity);
        Check(PE.MotionEconomy > PN.MotionEconomy + 0.2f, "the expert's body is visibly more economical");
        Check(PE.IdleFidget < PN.IdleFidget, "and fidgets less");
    }

    // ------------------------------------------------------------------ [3] arithmetic
    std::printf("\n[3] adapter arithmetic\n");
    {
        // Only the most recent window counts, whatever order the glue delivered them in.
        FSkillTrainingSnapshot S;
        S.Now = 100.0f;
        S.Skills.Add(Skill(0.5f, 3, 30, 0, 99.0f));
        for (int32 i = 0; i < 20; ++i) S.Attempts.Add(Attempt(50.0f + i, 0.9f, 0.0f, true));   // recent, good
        for (int32 i = 0; i < 10; ++i) S.Attempts.Add(Attempt(10.0f + i, 0.1f, 0.0f, true));   // old, bad
        const FMasterySignal W = MasteryProviders::FromSkillTraining(S);
        Check(Near(W.ExecutionQuality, 0.9f), "only the 20 most recent attempts count, delivered out of order");
        Check(Near(W.TimeSinceLastEvidence, 100.0f - 99.0f), "recency comes from the newest practice or attempt");

        // Practice weighting: drilled skills dominate.
        FSkillTrainingSnapshot P;
        P.Now = 10.0f;
        P.Skills.Add(Skill(0.9f, 5, 500, 0, 9.0f));
        P.Skills.Add(Skill(0.1f, 1, 2, 1, 9.0f));
        const FMasterySignal PW = MasteryProviders::FromSkillTraining(P);
        Check(Near(PW.Competence, (0.9f * 500 + 0.1f * 2) / 502.0f), "competence is weighted by practice count");
        Check(Near(PW.DomainBreadth, 1.0f / 9.0f), "breadth counts categories with a competent (>= 0.5) skill");
        Check(PW.EvidenceCount == 502, "evidence is every recorded attempt");

        // A skill that was registered with a preset proficiency but never attempted is a claim,
        // not evidence: it must not widen breadth or make the signal look recent.
        FSkillTrainingSnapshot Claimed = P;
        Claimed.Now = 500.0f;
        Claimed.Skills.Add(Skill(0.8f, 3, 0, 5, 499.0f));
        const FMasterySignal CW = MasteryProviders::FromSkillTraining(Claimed);
        Check(Near(CW.DomainBreadth, 1.0f / 9.0f) && Near(CW.TimeSinceLastEvidence, 500.0f - 9.0f),
              "an unattempted skill adds neither breadth nor recency");

        // Challenge balance remap: producer [-1,1] with 0 matched -> signal [0,1] with 0.5 matched.
        FGamingMasterySnapshot G;
        G.FlowObservationCount = 1;
        G.ChallengeSkillBalance = 1.0f;
        const float Hard = MasteryProviders::FromGamingMastery(G).ChallengeSkillBalance;
        G.ChallengeSkillBalance = -1.0f;
        const float Easy = MasteryProviders::FromGamingMastery(G).ChallengeSkillBalance;
        G.ChallengeSkillBalance = 0.0f;
        const float Matched = MasteryProviders::FromGamingMastery(G).ChallengeSkillBalance;
        Check(Near(Hard, 1.0f) && Near(Easy, 0.0f) && Near(Matched, 0.5f),
              "challenge balance: too hard -> anxious (1), too easy -> bored (0), matched -> 0.5");

        // The RL bridge's four reward-derived fields become ONE channel.
        FRLBridgeSnapshot R;
        R.TotalSteps = 5000; R.bUseCognitiveModulation = true; R.ModulationConfidence = 0.8f; R.bIsTraining = true;
        const FMasterySignal RS = MasteryProviders::FromRLBridge(R);
        Check(RS.NumValidChannels() == 1 && RS.bConfidenceValid && Near(RS.Confidence, 0.8f),
              "RL bridge: one reward scalar -> exactly one channel (Confidence)");
    }

    // ------------------------------------------------------------------ [4] aggregator
    std::printf("\n[4] aggregator\n");
    {
        FMasterySignal A;
        A.Competence = 0.8f; A.bCompetenceValid = true; A.EvidenceCount = 300; A.TimeSinceLastEvidence = 1.0f;
        A.ExecutionQuality = 0.7f; A.bExecutionQualityValid = true;
        FMasterySignal B;
        B.Competence = 0.2f; B.bCompetenceValid = true; B.EvidenceCount = 100; B.TimeSinceLastEvidence = 2.0f;
        B.FlowIntensity = 0.6f; B.bFlowIntensityValid = true;

        TArray<FMasterySignal> One; One.Add(A);
        const MasteryProviders::FAggregate Solo = MasteryProviders::Aggregate(One);
        Check(Near(Solo.Signal.Competence, 0.8f) && Solo.Signal.NumValidChannels() == 2
                  && Solo.Signal.EvidenceCount == 300 && Near(Solo.Signal.TimeSinceLastEvidence, 1.0f),
              "a single provider passes through unchanged");

        TArray<FMasterySignal> Two; Two.Add(A); Two.Add(B);
        const MasteryProviders::FAggregate Both = MasteryProviders::Aggregate(Two);
        std::printf("      competence 0.8 (300 obs) + 0.2 (100 obs) -> %.3f; disagreement %.2f on %s\n",
                    Both.Signal.Competence, Both.MaxDisagreement, Both.MostDisputedChannel);
        Check(Near(Both.Signal.Competence, 0.65f), "shared channels are evidence-weighted");
        Check(Both.Signal.bExecutionQualityValid && Both.Signal.bFlowIntensityValid && Both.Signal.NumValidChannels() == 3,
              "channels only one provider measures are kept (union)");
        Check(Near(Both.MaxDisagreement, 0.6f) && std::string(Both.MostDisputedChannel) == "Competence",
              "disagreement between providers is reported, not averaged away");
        Check(Both.Signal.GetSignalTrust() > Solo.Signal.GetSignalTrust(),
              "a second, independent provider raises trust (more coverage, more evidence)");

        // A provider that went quiet a minute ago cannot be refreshed by one that just ticked.
        FMasterySignal Stale = B;
        Stale.Competence = 0.05f; Stale.TimeSinceLastEvidence = 120.0f;
        TArray<FMasterySignal> Mixed; Mixed.Add(A); Mixed.Add(Stale);
        const MasteryProviders::FAggregate M = MasteryProviders::Aggregate(Mixed);
        Check(M.Contributors == 1 && Near(M.Signal.Competence, 0.8f) && !M.Signal.bFlowIntensityValid
                  && M.Signal.EvidenceCount == 300,
              "a fully stale provider contributes no channels and no evidence");

        TArray<FMasterySignal> None; None.Add(FMasterySignal()); None.Add(FMasterySignal());
        Check(MasteryProviders::Aggregate(None).Signal.IsWhollyUnknown(), "nothing measured in, nothing out");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== MasteryProviders=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
