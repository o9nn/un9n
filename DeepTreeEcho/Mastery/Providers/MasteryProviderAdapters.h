// MasteryProviderAdapters.h
// Turns what the game-training systems actually measure into FMasterySignal.
//
// Three producers exist in this repo, and until now nothing connected any of them to the
// embodiment binding - every signal it ever saw was synthetic test data:
//
//   UGameSkillTrainingSystem     (DeepTreeEcho/GameTraining)   per-skill proficiency + attempts
//   UGamingMasterySystem         (Source/DeepTreeEcho)         Dreyfus phases + flow metrics
//   UReinforcementLearningBridge (DeepTreeEcho/GameTraining)   reward-driven FCognitiveModulation
//
// The adapters here are ENGINE-INDEPENDENT. Each reads a plain snapshot struct, never a UCLASS,
// so they compile against the standalone shim and are tested there. MasteryProviderGlue.h is the
// thin UE-side half that fills the snapshots from the live components.
//
// ---------------------------------------------------------------------------------------------
// THE RULE EVERY ADAPTER FOLLOWS: A DEFAULT IS NOT A MEASUREMENT
//
// None of the three producers distinguishes "never measured" from "measured as this value",
// and each has a default that reads as a confident state:
//
//   - UGamingMasterySystem: with no performance ever reported, CalculateFlowIntensity() returns
//     0.3 + 0.3 + 0 + 0.1 = 0.700000048, which is >= its own FlowEntryThreshold of 0.7. An
//     unmeasured player is reported as IN FLOW, and ChallengeSkillBalance sits at 0, which that
//     struct defines as optimal. (Fixed at the source too; see UpdateFlowState.)
//   - FSkillAttempt::TimingAccuracy is only written when the skill has a timing window and the
//     attempt has more than one input. Otherwise it stays 0, which is defined as PERFECT timing.
//   - FCognitiveModulation::Confidence holds its 0.5 default until the bridge has run 100 steps.
//
// Passed through, each of these would put a calm, absorbed, precise expert on the rig on the
// strength of nothing - the exact failure MasterySignal.h exists to prevent. So every channel an
// adapter emits is backed by an explicit evidence test, and a channel it cannot back stays
// invalid rather than taking the producer's default.
//
// THE SECOND RULE: ONE MEASUREMENT IS ONE CHANNEL
//
// FMasterySignal::GetSignalTrust() rewards coverage (valid channels / 13). The RL bridge derives
// Arousal, Confidence, Frustration and FlowState all from the single average-reward scalar -
// FlowState only ever takes two values (0.8 or 0.4, by the sign of the reward). Emitting all four
// would count one number four times and inflate trust ~4x in coverage. So that adapter emits ONE
// channel, and the others are documented here rather than silently dropped.
// ---------------------------------------------------------------------------------------------

#pragma once

#include "CoreMinimal.h"
#include "../MasterySignal.h"

// =============================================================================================
// Snapshot views - plain data, filled by MasteryProviderGlue.h on the UE side.
// =============================================================================================

/** One UGameSkillTrainingSystem skill (FGameSkill), reduced to what the adapter reads. */
struct FSkillTrainingSkillView
{
    float Proficiency = 0.0f;       // [0,1]
    int32 MasteryLevel = 0;         // ESkillMastery: 0 Unknown, 1 Learning .. 5 Mastered
    int32 PracticeCount = 0;        // attempts recorded
    int32 Category = 0;             // EGameSkillCategory, 0..8
    float LastPracticeTime = 0.0f;  // world seconds
};

/** One FSkillAttempt, with the evidence flag the struct itself does not carry. */
struct FSkillAttemptView
{
    float Timestamp = 0.0f;         // world seconds
    bool bSuccess = false;
    float Quality = 0.0f;           // [0,1]
    float TimingAccuracy = 0.0f;    // [-1,1], 0 = perfect
    /** True only when RecordAttempt actually computed TimingAccuracy (the skill has a timing
     *  window and the attempt had more than one input). Otherwise the 0 is a default, not a
     *  perfect hit. */
    bool bTimingMeasured = false;
    bool bComboSkill = false;       // the attempted skill is a combo (FGameSkill::bIsCombo)
};

struct FSkillTrainingSnapshot
{
    TArray<FSkillTrainingSkillView> Skills;
    TArray<FSkillAttemptView> Attempts;
    float Now = 0.0f;               // world seconds
};

/** One UGamingMasterySystem skill (FGamingSkillComponent). */
struct FGamingMasterySkillView
{
    float ProficiencyLevel = 0.0f;  // [0,1]
    int32 Phase = 0;                // ESkillAcquisitionPhase: 0 Novice .. 5 Master
    int32 DeliberatePracticeSessions = 0;
    float PracticeHours = 0.0f;
    float RecentSuccessRate = 0.0f; // [0,1], EMA of reported performance
    float LastPracticeTime = 0.0f;  // world seconds
};

struct FGamingMasterySnapshot
{
    TArray<FGamingMasterySkillView> Skills;

    // FFlowStateMetrics
    float FlowIntensity = 0.0f;
    float ChallengeSkillBalance = 0.0f;   // [-1,1], 0 = matched, + = too hard
    /** UpdateFlowState() calls so far. Zero means the flow fields are defaults. */
    int32 FlowObservationCount = 0;
    float LastFlowObservationTime = 0.0f; // world seconds

    float Now = 0.0f;
};

struct FRLBridgeSnapshot
{
    float AverageReward = 0.0f;
    int32 TotalSteps = 0;
    bool bIsTraining = false;
    bool bUseCognitiveModulation = false;
    /** FCognitiveModulation::Confidence, which the bridge sets to reward/10 + 0.5 once it has
     *  run more than 100 steps, and leaves at its 0.5 default before that. */
    float ModulationConfidence = 0.5f;
    /** Seconds since the bridge last stepped. The glue reports 0 while training. */
    float SecondsSinceLastStep = 0.0f;
};

// =============================================================================================
// Adapters
// =============================================================================================

namespace MasteryProviders
{
    /** Recent-attempt window for the minutes-scale channels. */
    constexpr int32 AttemptWindow = 20;

    /** Number of EGameSkillCategory values; breadth is measured against all of them. */
    constexpr int32 NumSkillCategories = 9;

    /** The bridge's own gate on Confidence (UpdateCognitiveModulation: TotalSteps > 100). */
    constexpr int32 RLConfidenceMinSteps = 100;

    inline float Clamp01(float V) { return FMath::Clamp(V, 0.0f, 1.0f); }

    /**
     * UGameSkillTrainingSystem -> signal.
     *
     * Sustained channels come from the skill registry, weighted by how often each skill has
     * actually been practised (so a skill drilled 500 times outweighs one tried twice).
     * Minutes-scale channels come from the most recent AttemptWindow attempts.
     *
     * Not measured by this system, so left invalid: ReflexReadiness, PredictionAccuracy, and
     * every momentary channel (flow, challenge balance, frustration, confidence, arousal).
     */
    inline FMasterySignal FromSkillTraining(const FSkillTrainingSnapshot& S)
    {
        FMasterySignal Out;

        // ---- Sustained: practised skills only ------------------------------------------------
        float WSum = 0.0f, ProfSum = 0.0f, TierSum = 0.0f;
        int32 TotalPractice = 0;
        float LastPractice = -1.0f;
        bool bCategoryCompetent[NumSkillCategories] = {};
        for (int32 i = 0; i < S.Skills.Num(); ++i)
        {
            const FSkillTrainingSkillView& K = S.Skills[i];
            if (K.PracticeCount <= 0) continue;   // registered but never attempted: no evidence
            const float W = (float)K.PracticeCount;
            WSum += W;
            ProfSum += W * Clamp01(K.Proficiency);
            TierSum += W * Clamp01((float)K.MasteryLevel / 5.0f);
            TotalPractice += K.PracticeCount;
            LastPractice = FMath::Max(LastPractice, K.LastPracticeTime);
            if (K.Proficiency >= 0.5f && K.Category >= 0 && K.Category < NumSkillCategories)
            {
                bCategoryCompetent[K.Category] = true;
            }
        }
        if (WSum > 0.0f)
        {
            Out.Competence = ProfSum / WSum;            Out.bCompetenceValid = true;
            Out.Tier = TierSum / WSum;                  Out.bTierValid = true;
            int32 Covered = 0;
            for (int32 c = 0; c < NumSkillCategories; ++c) Covered += bCategoryCompetent[c] ? 1 : 0;
            Out.DomainBreadth = (float)Covered / (float)NumSkillCategories;
            Out.bDomainBreadthValid = true;
        }

        // ---- Minutes-scale: the most recent attempts ------------------------------------------
        // Selected by timestamp rather than trusting input order, since the glue gathers them
        // skill by skill.
        bool bTaken[512] = {};
        const int32 N = FMath::Min(S.Attempts.Num(), 512);
        float QSum = 0.0f, TSum = 0.0f, CSum = 0.0f;
        int32 QN = 0, TN = 0, CN = 0;
        float LastAttempt = -1.0f;
        for (int32 k = 0; k < AttemptWindow; ++k)
        {
            int32 Best = -1;
            for (int32 i = 0; i < N; ++i)
            {
                if (!bTaken[i] && (Best < 0 || S.Attempts[i].Timestamp > S.Attempts[Best].Timestamp)) Best = i;
            }
            if (Best < 0) break;
            bTaken[Best] = true;
            const FSkillAttemptView& A = S.Attempts[Best];
            LastAttempt = FMath::Max(LastAttempt, A.Timestamp);
            QSum += Clamp01(A.Quality); ++QN;
            if (A.bTimingMeasured) { TSum += 1.0f - FMath::Min(FMath::Abs(A.TimingAccuracy), 1.0f); ++TN; }
            if (A.bComboSkill)     { CSum += Clamp01(A.Quality); ++CN; }
        }
        if (QN > 0) { Out.ExecutionQuality = QSum / QN; Out.bExecutionQualityValid = true; }
        if (TN > 0) { Out.TimingPrecision = TSum / TN;  Out.bTimingPrecisionValid = true; }
        if (CN > 0) { Out.ComboFlow = CSum / CN;        Out.bComboFlowValid = true; }

        // ---- Provenance -----------------------------------------------------------------------
        Out.EvidenceCount = TotalPractice;
        const float Last = FMath::Max(LastPractice, LastAttempt);
        Out.TimeSinceLastEvidence = Last >= 0.0f ? FMath::Max(S.Now - Last, 0.0f) : 0.0f;
        return Out;
    }

    /**
     * UGamingMasterySystem -> signal.
     *
     * Competence and Tier (its Dreyfus phase) from practised skills, weighted by practice hours.
     * ExecutionQuality from RecentSuccessRate - an EMA of the performance scores the game has
     * reported. Flow and challenge balance ONLY once UpdateFlowState() has run at least once;
     * before that they are the 0.70 "in flow" and 0 "perfectly matched" defaults.
     *
     * Not used, deliberately: FOpponentModel::ModelConfidence is ObservationCount / 100 - a count
     * of how much it has watched, not how accurately it predicts - so it cannot stand in for
     * PredictionAccuracy. AnxietyLevel/BoredomLevel move in fixed 0.1 steps off the challenge
     * balance and would double-count it.
     */
    inline FMasterySignal FromGamingMastery(const FGamingMasterySnapshot& S)
    {
        FMasterySignal Out;

        float WSum = 0.0f, ProfSum = 0.0f, TierSum = 0.0f, SuccSum = 0.0f;
        int32 Sessions = 0;
        float Last = -1.0f;
        for (int32 i = 0; i < S.Skills.Num(); ++i)
        {
            const FGamingMasterySkillView& K = S.Skills[i];
            if (K.PracticeHours <= 0.0f && K.DeliberatePracticeSessions <= 0) continue;
            // Hours where they exist; a session counts for a minimum weight so a skill logged
            // only by session still contributes.
            const float W = FMath::Max(K.PracticeHours, 0.05f * (float)FMath::Max(K.DeliberatePracticeSessions, 1));
            WSum += W;
            ProfSum += W * Clamp01(K.ProficiencyLevel);
            TierSum += W * Clamp01((float)K.Phase / 5.0f);
            SuccSum += W * Clamp01(K.RecentSuccessRate);
            Sessions += FMath::Max(K.DeliberatePracticeSessions, 1);
            Last = FMath::Max(Last, K.LastPracticeTime);
        }
        if (WSum > 0.0f)
        {
            Out.Competence = ProfSum / WSum;       Out.bCompetenceValid = true;
            Out.Tier = TierSum / WSum;             Out.bTierValid = true;
            Out.ExecutionQuality = SuccSum / WSum; Out.bExecutionQualityValid = true;
        }

        if (S.FlowObservationCount > 0)
        {
            Out.FlowIntensity = Clamp01(S.FlowIntensity);
            Out.bFlowIntensityValid = true;
            // Producer: [-1,1], 0 = matched, + = too hard. Signal: 0.5 = matched, > 0.5 = anxious.
            Out.ChallengeSkillBalance = Clamp01(0.5f + 0.5f * S.ChallengeSkillBalance);
            Out.bChallengeSkillBalanceValid = true;
            Last = FMath::Max(Last, S.LastFlowObservationTime);
        }

        Out.EvidenceCount = Sessions + S.FlowObservationCount;
        Out.TimeSinceLastEvidence = Last >= 0.0f ? FMath::Max(S.Now - Last, 0.0f) : 0.0f;
        return Out;
    }

    /**
     * UReinforcementLearningBridge -> signal. ONE channel: Confidence.
     *
     * UpdateCognitiveModulation() derives all four of its affect fields from GetAverageReward():
     *     Arousal     = 0.5 + 0.1 * reward
     *     Confidence  = 0.5 + reward / 10          (only once TotalSteps > 100)
     *     Frustration = max(0, -0.05 * reward)
     *     FlowState   = 0.8 if reward > 0, else 0.4
     * That is one measurement wearing four names. Confidence is the one emitted: it is the
     * signed reading (Frustration is its negative half, clipped) and the only one the bridge
     * itself gates on evidence. FlowState in particular is not flow - it is the sign of the
     * reward - and would put a constant 0.8 "flow" on the rig whenever the agent is winning.
     */
    inline FMasterySignal FromRLBridge(const FRLBridgeSnapshot& S)
    {
        FMasterySignal Out;
        if (S.bUseCognitiveModulation && S.TotalSteps > RLConfidenceMinSteps)
        {
            Out.Confidence = Clamp01(S.ModulationConfidence);
            Out.bConfidenceValid = true;
            Out.EvidenceCount = S.TotalSteps;
            Out.TimeSinceLastEvidence = S.bIsTraining ? 0.0f : FMath::Max(S.SecondsSinceLastStep, 0.0f);
        }
        return Out;
    }

    // =========================================================================================
    // Aggregator
    // =========================================================================================

    /** Same staleness curve as FMasterySignal::GetSignalTrust: full for 5 s, zero by 60 s. */
    inline float Freshness(float SecondsSince)
    {
        if (SecondsSince <= 5.0f) return 1.0f;
        return Clamp01(1.0f - (SecondsSince - 5.0f) / 55.0f);
    }

    struct FChannelRef
    {
        const TCHAR* Name;
        float FMasterySignal::*Value;
        bool FMasterySignal::*Valid;
    };

    inline const FChannelRef* Channels()
    {
        static const FChannelRef Table[13] =
        {
            { TEXT("Competence"),            &FMasterySignal::Competence,            &FMasterySignal::bCompetenceValid },
            { TEXT("Tier"),                  &FMasterySignal::Tier,                  &FMasterySignal::bTierValid },
            { TEXT("DomainBreadth"),         &FMasterySignal::DomainBreadth,         &FMasterySignal::bDomainBreadthValid },
            { TEXT("ExecutionQuality"),      &FMasterySignal::ExecutionQuality,      &FMasterySignal::bExecutionQualityValid },
            { TEXT("TimingPrecision"),       &FMasterySignal::TimingPrecision,       &FMasterySignal::bTimingPrecisionValid },
            { TEXT("ReflexReadiness"),       &FMasterySignal::ReflexReadiness,       &FMasterySignal::bReflexReadinessValid },
            { TEXT("ComboFlow"),             &FMasterySignal::ComboFlow,             &FMasterySignal::bComboFlowValid },
            { TEXT("PredictionAccuracy"),    &FMasterySignal::PredictionAccuracy,    &FMasterySignal::bPredictionAccuracyValid },
            { TEXT("FlowIntensity"),         &FMasterySignal::FlowIntensity,         &FMasterySignal::bFlowIntensityValid },
            { TEXT("ChallengeSkillBalance"), &FMasterySignal::ChallengeSkillBalance, &FMasterySignal::bChallengeSkillBalanceValid },
            { TEXT("Frustration"),           &FMasterySignal::Frustration,           &FMasterySignal::bFrustrationValid },
            { TEXT("Confidence"),            &FMasterySignal::Confidence,            &FMasterySignal::bConfidenceValid },
            { TEXT("Arousal"),               &FMasterySignal::Arousal,               &FMasterySignal::bArousalValid },
        };
        return Table;
    }

    struct FAggregate
    {
        FMasterySignal Signal;
        /** Providers that contributed at least one channel (fresh enough, with evidence). */
        int32 Contributors = 0;
        /** Largest spread between providers that measured the same channel, and which one.
         *  Surfaced rather than averaged away: two systems disagreeing by 0.6 about the same
         *  player's competence is something to look at, not to blend silently. */
        float MaxDisagreement = 0.0f;
        const TCHAR* MostDisputedChannel = TEXT("");
    };

    /**
     * Merge several providers' signals into one.
     *
     * Each provider is weighted by EvidenceCount x its OWN freshness, applied before merging.
     * That order matters: merging first and then reading one combined TimeSinceLastEvidence
     * would let a fresh provider "refresh" a stale one's channels, so a competence reading from
     * an hour ago would be presented as current because a different system ticked a second ago.
     *
     * What this does and does not prevent: a WHOLLY stale provider (60 s or more) contributes
     * no channels and no evidence. A PARTLY stale one is down-weighted against fresher sources
     * of the same channel, but where it is the only source of a channel that channel keeps its
     * value, and the combined signal reports the freshest contributor's age. FMasterySignal has
     * one staleness for the whole signal, so per-channel staleness cannot be expressed in it.
     */
    inline FAggregate Aggregate(const TArray<FMasterySignal>& Providers)
    {
        FAggregate R;
        const FChannelRef* C = Channels();

        TArray<float> W;
        for (int32 p = 0; p < Providers.Num(); ++p)
        {
            const FMasterySignal& P = Providers[p];
            const float Weight = (P.EvidenceCount > 0 && P.NumValidChannels() > 0)
                ? (float)P.EvidenceCount * Freshness(P.TimeSinceLastEvidence) : 0.0f;
            W.Add(Weight);
        }

        bool bContributed[64] = {};
        for (int32 c = 0; c < 13; ++c)
        {
            float Num = 0.0f, Den = 0.0f, Lo = 1.0f, Hi = 0.0f;
            int32 Count = 0;
            for (int32 p = 0; p < Providers.Num() && p < 64; ++p)
            {
                if (W[p] <= 0.0f || !(Providers[p].*(C[c].Valid))) continue;
                const float V = Providers[p].*(C[c].Value);
                Num += W[p] * V;
                Den += W[p];
                Lo = FMath::Min(Lo, V);
                Hi = FMath::Max(Hi, V);
                ++Count;
                bContributed[p] = true;
            }
            if (Den > 0.0f)
            {
                R.Signal.*(C[c].Value) = Num / Den;
                R.Signal.*(C[c].Valid) = true;
                if (Count > 1 && Hi - Lo > R.MaxDisagreement)
                {
                    R.MaxDisagreement = Hi - Lo;
                    R.MostDisputedChannel = C[c].Name;
                }
            }
        }

        // Provenance: observations add up across independent systems; recency is the freshest
        // CONTRIBUTING provider (a stale one was already weighted out above).
        float Newest = -1.0f;
        for (int32 p = 0; p < Providers.Num() && p < 64; ++p)
        {
            if (!bContributed[p]) continue;
            ++R.Contributors;
            R.Signal.EvidenceCount += Providers[p].EvidenceCount;
            const float T = Providers[p].TimeSinceLastEvidence;
            Newest = Newest < 0.0f ? T : FMath::Min(Newest, T);
        }
        R.Signal.TimeSinceLastEvidence = Newest < 0.0f ? 0.0f : Newest;
        return R;
    }
}
