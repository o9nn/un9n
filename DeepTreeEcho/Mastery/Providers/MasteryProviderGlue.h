// MasteryProviderGlue.h
// UE-side half of the provider adapters: fill the plain snapshots from the live components.
//
// Kept separate from MasteryProviderAdapters.h on purpose. That file is engine-independent and
// is tested against the standalone shim; this one includes real UCLASS headers and only compiles
// inside Unreal. Everything with a decision in it - what counts as evidence, which defaults are
// not measurements, how providers merge - lives in the adapters. This file only copies fields,
// so the untested surface is as small as it can be.
//
// NOT COMPILED IN THIS REPO'S CI: there is no UE toolchain there. The standalone header survey
// reports it as "skip (needs UE)".
//
// Usage, once per tick or on demand:
//
//     TArray<FMasterySignal> Readings;
//     if (SkillTraining) Readings.Add(MasteryProviders::FromSkillTraining(MasteryProviderGlue::Snapshot(*SkillTraining)));
//     if (GamingMastery) Readings.Add(MasteryProviders::FromGamingMastery(MasteryProviderGlue::Snapshot(*GamingMastery)));
//     if (RLBridge)      Readings.Add(MasteryProviders::FromRLBridge(MasteryProviderGlue::Snapshot(*RLBridge, SecondsSinceStep)));
//     const FMasterySignal Signal = MasteryProviders::Aggregate(Readings).Signal;
//     // -> MasteryEmbodimentBinding::Evaluate(Signal, Persona, ...)

#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "MasteryProviderAdapters.h"
#include "GameSkillTrainingSystem.h"
#include "GamingMasterySystem.h"
#include "ReinforcementLearningBridge.h"

namespace MasteryProviderGlue
{
    inline float WorldNow(const UActorComponent& C)
    {
        const UWorld* World = C.GetWorld();
        return World ? World->GetTimeSeconds() : 0.0f;
    }

    /** UGameSkillTrainingSystem: every registered skill, plus its most recent attempts. */
    inline FSkillTrainingSnapshot Snapshot(const UGameSkillTrainingSystem& Sys)
    {
        FSkillTrainingSnapshot S;
        S.Now = WorldNow(Sys);

        const TArray<FGameSkill> Skills = Sys.GetAllSkills();
        for (const FGameSkill& K : Skills)
        {
            FSkillTrainingSkillView V;
            V.Proficiency = K.Proficiency;
            V.MasteryLevel = static_cast<int32>(K.Mastery);
            V.PracticeCount = K.PracticeCount;
            V.Category = static_cast<int32>(K.Category);
            V.LastPracticeTime = K.LastPracticeTime;
            S.Skills.Add(V);

            for (const FSkillAttempt& A : Sys.GetRecentAttempts(K.SkillID, MasteryProviders::AttemptWindow))
            {
                FSkillAttemptView AV;
                AV.Timestamp = A.Timestamp;
                AV.bSuccess = A.bSuccess;
                AV.Quality = A.Quality;
                AV.TimingAccuracy = A.TimingAccuracy;
                // Mirrors the condition under which RecordAttempt writes TimingAccuracy; outside
                // it the field is left at 0, which FSkillAttempt defines as a PERFECT hit.
                AV.bTimingMeasured = K.InputPattern.Num() > 0 && K.TimingWindow > 0.0f
                                     && A.ActualInputs.Num() > 1;
                AV.bComboSkill = K.bIsCombo;
                S.Attempts.Add(AV);
            }
        }
        return S;
    }

    /** UGamingMasterySystem: skills plus flow metrics, with the observation count that says
     *  whether the flow metrics are measurements at all. */
    inline FGamingMasterySnapshot Snapshot(const UGamingMasterySystem& Sys)
    {
        FGamingMasterySnapshot S;
        S.Now = WorldNow(Sys);

        for (const TPair<FString, FGamingSkillComponent>& Pair : Sys.Skills)
        {
            const FGamingSkillComponent& K = Pair.Value;
            FGamingMasterySkillView V;
            V.ProficiencyLevel = K.ProficiencyLevel;
            V.Phase = static_cast<int32>(K.AcquisitionPhase);
            V.DeliberatePracticeSessions = K.DeliberatePracticeSessions;
            V.PracticeHours = K.PracticeHours;
            V.RecentSuccessRate = K.RecentSuccessRate;
            V.LastPracticeTime = K.LastPracticeTime;
            S.Skills.Add(V);
        }

        S.FlowIntensity = Sys.FlowMetrics.FlowIntensity;
        S.ChallengeSkillBalance = Sys.FlowMetrics.ChallengeSkillBalance;
        S.FlowObservationCount = Sys.FlowObservationCount;
        S.LastFlowObservationTime = Sys.LastFlowObservationTime;
        return S;
    }

    /**
     * UReinforcementLearningBridge. The bridge records no timestamp of its own, so the caller
     * passes how long it has been since the bridge last stepped (0 while it is training).
     */
    inline FRLBridgeSnapshot Snapshot(const UReinforcementLearningBridge& Bridge, float SecondsSinceLastStep)
    {
        FRLBridgeSnapshot S;
        S.AverageReward = Bridge.GetAverageReward();
        S.TotalSteps = Bridge.GetTotalSteps();
        S.bIsTraining = Bridge.IsTraining();
        S.bUseCognitiveModulation = Bridge.bUseCognitiveModulation;
        S.ModulationConfidence = Bridge.GetCognitiveModulation().Confidence;
        S.SecondsSinceLastStep = SecondsSinceLastStep;
        return S;
    }
}
