// MasteryEmbodimentComponent.cpp
// See the header. Everything here is wiring; decisions live in FMasteryEmbodimentDriver.

#include "MasteryEmbodimentComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/World.h"
#include "GamingMasterySystem.h"
#include "Personas/MelodyPersona.h"
#include "Personas/CompetitivePersonas.h"

namespace MasteryEmbodimentComponentGlue
{
    /**
     * UGamingMasterySystem -> plain snapshot for MasteryProviders::FromGamingMastery. Only copies
     * fields: whether the flow metrics count as measurements (FlowObservationCount) is decided by
     * the adapter, where it is tested.
     */
    FGamingMasterySnapshot Snapshot(const UGamingMasterySystem& Sys)
    {
        FGamingMasterySnapshot S;
        const UWorld* World = Sys.GetWorld();
        S.Now = World ? World->GetTimeSeconds() : 0.0f;

        for (const auto& Pair : Sys.Skills)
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

    FMasteryPersonaProfile PresetProfile(EMasteryPersonaPreset Preset)
    {
        switch (Preset)
        {
        case EMasteryPersonaPreset::Melody: return MelodyPersona::Profile();
        case EMasteryPersonaPreset::Aion:   return CompetitivePersonas::Aion();
        case EMasteryPersonaPreset::Toga:   return CompetitivePersonas::Toga();
        default:                            return FMasteryPersonaProfile();
        }
    }
}

UMasteryEmbodimentComponent::UMasteryEmbodimentComponent()
{
    // Every frame: the body driver's springs and blinks need a continuous clock. Provider polling
    // is throttled separately by ProviderPollInterval.
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.0f;
}

void UMasteryEmbodimentComponent::BeginPlay()
{
    Super::BeginPlay();

    if (GamingMastery == nullptr && bAutoFindProviders && GetOwner() != nullptr)
    {
        GamingMastery = GetOwner()->FindComponentByClass<UGamingMasterySystem>();
    }
    ApplyConfig();
}

void UMasteryEmbodimentComponent::ApplyConfig()
{
    FMasteryEmbodimentDriverConfig Config = Driver.GetConfig();
    Config.ProviderPollInterval = FMath::Max(ProviderPollInterval, 0.0f);
    Config.SmoothingHalfLife = FMath::Max(SmoothingHalfLife, 0.0f);
    Driver.SetConfig(Config);
    Driver.SetPersona(MasteryEmbodimentComponentGlue::PresetProfile(Persona));
}

void UMasteryEmbodimentComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (Driver.ShouldPoll(DeltaTime))
    {
        // An empty array is a real poll that found nothing: it takes the pose back to unmeasured
        // rather than leaving the last reading in place.
        TArray<FMasterySignal> Readings;
        if (GamingMastery != nullptr)
        {
            Readings.Add(MasteryProviders::FromGamingMastery(
                MasteryEmbodimentComponentGlue::Snapshot(*GamingMastery)));
        }
        Driver.Tick(DeltaTime, &Readings);
    }
    else
    {
        Driver.Tick(DeltaTime, nullptr);
    }
}

void UMasteryEmbodimentComponent::SetPersonaPreset(EMasteryPersonaPreset NewPersona)
{
    Persona = NewPersona;
    Driver.SetPersona(MasteryEmbodimentComponentGlue::PresetProfile(Persona));
}

void UMasteryEmbodimentComponent::ReactToCue(float Magnitude)
{
    Driver.React(Magnitude);
}

float UMasteryEmbodimentComponent::GetSignalTrust() const
{
    return Driver.GetSignalTrust();
}

float UMasteryEmbodimentComponent::GetExpressionIntensity() const
{
    return Driver.GetPose().ExpressionIntensity;
}

float UMasteryEmbodimentComponent::GetMotionEconomy() const
{
    return Driver.GetPose().MotionEconomy;
}

int32 UMasteryEmbodimentComponent::GetContributingProviders() const
{
    return Driver.GetAggregate().Contributors;
}

float UMasteryEmbodimentComponent::GetProviderDisagreement(FString& OutChannel) const
{
    OutChannel = FString(Driver.GetAggregate().MostDisputedChannel);
    return Driver.GetAggregate().MaxDisagreement;
}

void UMasteryEmbodimentComponent::SetExternalReading(const FString& Source, const FMasterySignal& Signal)
{
    Driver.SetExternalReading(Source, Signal);
}

void UMasteryEmbodimentComponent::ClearExternalReading(const FString& Source)
{
    Driver.ClearExternalReading(Source);
}

FEmbodimentDispatchResult UMasteryEmbodimentComponent::ApplyToRig(const FCharacterTemplate& Template,
                                                                   IMelodyRigSink* Live2DSink,
                                                                   IFacialCurveSink* CurveSink,
                                                                   IBodySkeletonSink* SkeletonSink) const
{
    const FBodyMotionFrame& Body = Driver.GetBodyFrame();
    return CharacterRigDispatch::ApplyEmbodiment(Template, Driver.GetPose(), &Body,
                                                 Live2DSink, CurveSink, SkeletonSink);
}
