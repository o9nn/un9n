// EukaryoticCellComponent.cpp
// See the header. Everything here is wiring; decisions live in EukaryoticML::FCell.

#include "EukaryoticCellComponent.h"

namespace EukaryoticCellComponentGlue
{
    EEukaryoticCellStatus FromCore(EukaryoticML::EStatus Status)
    {
        switch (Status)
        {
        case EukaryoticML::EStatus::Alarm:     return EEukaryoticCellStatus::Alarm;
        case EukaryoticML::EStatus::Pathology: return EEukaryoticCellStatus::Pathology;
        default:                               return EEukaryoticCellStatus::Normal;
        }
    }

    EEukaryoticEnergyStatus FromCore(EukaryoticML::EEnergyStatus Status)
    {
        switch (Status)
        {
        case EukaryoticML::EEnergyStatus::Normal:   return EEukaryoticEnergyStatus::Normal;
        case EukaryoticML::EEnergyStatus::Stressed: return EEukaryoticEnergyStatus::Stressed;
        case EukaryoticML::EEnergyStatus::Critical: return EEukaryoticEnergyStatus::Critical;
        default:                                    return EEukaryoticEnergyStatus::Invalid;
        }
    }

    int32 ToIndex(EEukaryoticHomeostat Variable)
    {
        switch (Variable)
        {
        case EEukaryoticHomeostat::CyclicAmp:   return EukaryoticML::CyclicAmp;
        case EEukaryoticHomeostat::Ip3:         return EukaryoticML::Ip3;
        case EEukaryoticHomeostat::AtpAdpRatio: return EukaryoticML::AtpAdpRatio;
        case EEukaryoticHomeostat::Ros:         return EukaryoticML::Ros;
        default:                                return EukaryoticML::Calcium;
        }
    }

    int32 FindParameter(FName Organelle, FName Parameter)
    {
        return EukaryoticML::FindParameter(TCHAR_TO_UTF8(*Organelle.ToString()), TCHAR_TO_UTF8(*Parameter.ToString()));
    }
}

UEukaryoticCellComponent::UEukaryoticCellComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.0f;
}

void UEukaryoticCellComponent::BeginPlay()
{
    Super::BeginPlay();
    ApplyConfig();
    Cell.Reset();
}

void UEukaryoticCellComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                             FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    AdvanceTime(DeltaTime);
}

void UEukaryoticCellComponent::AdvanceTime(float DeltaSeconds)
{
    const FBefore Before = Snapshot();
    Cell.Tick(static_cast<double>(DeltaSeconds));
    BroadcastChanges(Before);
}

UEukaryoticCellComponent::FBefore UEukaryoticCellComponent::Snapshot() const
{
    FBefore Before;
    const EukaryoticML::FState& State = Cell.GetState();
    Before.Worst = State.Worst;
    for (int32 p = 0; p < EukaryoticMLData::NumPathologies; ++p)
    {
        Before.bPathologyActive[p] = State.bPathologyActive[p];
    }
    return Before;
}

void UEukaryoticCellComponent::BroadcastChanges(const FBefore& Before)
{
    const EukaryoticML::FState& Now = Cell.GetState();
    for (int32 p = 0; p < EukaryoticMLData::NumPathologies; ++p)
    {
        if (Now.bPathologyActive[p] != Before.bPathologyActive[p])
        {
            OnPathologyChanged.Broadcast(FName(EukaryoticMLData::Pathologies[p].Id), Now.bPathologyActive[p]);
        }
    }
    if (Now.Worst != Before.Worst)
    {
        OnStatusChanged.Broadcast(EukaryoticCellComponentGlue::FromCore(Now.Worst));
    }
}

void UEukaryoticCellComponent::ApplyConfig()
{
    EukaryoticML::FConfig Config;
    Config.RecoveryRate = static_cast<double>(RecoveryRate);
    Cell.SetConfig(Config);
}

void UEukaryoticCellComponent::SetRecoveryRate(float Rate)
{
    RecoveryRate = Rate;
    ApplyConfig();
}

void UEukaryoticCellComponent::ResetCell()
{
    const FBefore Before = Snapshot();
    Cell.Reset();
    BroadcastChanges(Before);
}

float UEukaryoticCellComponent::GetEnergy() const
{
    return static_cast<float>(Cell.GetState().Energy);
}

float UEukaryoticCellComponent::GetStress() const
{
    return static_cast<float>(Cell.GetState().Stress);
}

EEukaryoticCellStatus UEukaryoticCellComponent::GetStatus() const
{
    return EukaryoticCellComponentGlue::FromCore(Cell.GetState().Worst);
}

FEukaryoticHomeostatReading UEukaryoticCellComponent::GetHomeostat(EEukaryoticHomeostat Variable) const
{
    const int32 Index = EukaryoticCellComponentGlue::ToIndex(Variable);
    const EukaryoticMLData::FHomeostaticDef& Def = EukaryoticMLData::Homeostatic[Index];
    const EukaryoticML::FHomeostaticState& S = Cell.GetState().Homeostatic[Index];

    FEukaryoticHomeostatReading Reading;
    Reading.Name = FName(Def.Name);
    Reading.Unit = FString(UTF8_TO_TCHAR(Def.Unit));
    Reading.Value = static_cast<float>(S.Value);
    Reading.Resting = static_cast<float>(Def.Resting);
    Reading.AlarmThreshold = static_cast<float>(Def.Alarm);
    Reading.bHasPathologyThreshold = Def.bHasPathology;
    Reading.PathologyThreshold = static_cast<float>(Def.Pathology);
    Reading.Excursion = static_cast<float>(S.Excursion);
    Reading.Status = EukaryoticCellComponentGlue::FromCore(S.Status);
    return Reading;
}

void UEukaryoticCellComponent::SetHomeostat(EEukaryoticHomeostat Variable, float Value)
{
    const FBefore Before = Snapshot();
    Cell.SetHomeostatic(EukaryoticCellComponentGlue::ToIndex(Variable), static_cast<double>(Value));
    BroadcastChanges(Before);
}

void UEukaryoticCellComponent::Disturb(EEukaryoticHomeostat Variable, float Delta)
{
    const FBefore Before = Snapshot();
    Cell.Disturb(EukaryoticCellComponentGlue::ToIndex(Variable), static_cast<double>(Delta));
    BroadcastChanges(Before);
}

float UEukaryoticCellComponent::GetParameter(FName Organelle, FName Parameter, bool& bFound) const
{
    const int32 Index = EukaryoticCellComponentGlue::FindParameter(Organelle, Parameter);
    bFound = Index >= 0;
    return bFound ? static_cast<float>(Cell.GetParameter(Index)) : 0.0f;
}

bool UEukaryoticCellComponent::SetParameter(FName Organelle, FName Parameter, float Value)
{
    const int32 Index = EukaryoticCellComponentGlue::FindParameter(Organelle, Parameter);
    if (Index < 0)
    {
        return false;
    }
    const FBefore Before = Snapshot();
    Cell.SetParameter(Index, static_cast<double>(Value));
    BroadcastChanges(Before);
    return true;
}

bool UEukaryoticCellComponent::IsParameterInRange(FName Organelle, FName Parameter) const
{
    return Cell.IsParameterInRange(EukaryoticCellComponentGlue::FindParameter(Organelle, Parameter));
}

TArray<FName> UEukaryoticCellComponent::GetActivePathologies() const
{
    TArray<FName> Active;
    const EukaryoticML::FState& State = Cell.GetState();
    for (int32 p = 0; p < EukaryoticMLData::NumPathologies; ++p)
    {
        if (State.bPathologyActive[p])
        {
            Active.Add(FName(EukaryoticMLData::Pathologies[p].Id));
        }
    }
    return Active;
}

bool UEukaryoticCellComponent::IsPathologyActive(FName PathologyId) const
{
    const int32 Index = EukaryoticML::FindPathology(TCHAR_TO_UTF8(*PathologyId.ToString()));
    return Index >= 0 && Cell.GetState().bPathologyActive[Index];
}

bool UEukaryoticCellComponent::RaiseCondition(const FString& TriggerText, bool bActive)
{
    const int32 Trigger = EukaryoticML::FindTrigger(TCHAR_TO_UTF8(*TriggerText));
    const FBefore Before = Snapshot();
    const bool bAccepted = Cell.SetExternalTrigger(Trigger, bActive);
    BroadcastChanges(Before);
    return bAccepted;
}

FEukaryoticReactionRate UEukaryoticCellComponent::CalculateReactionRate(FName EnzymeId, float SubstrateUM,
                                                                        const TMap<FName, float>& InhibitorsUM) const
{
    FEukaryoticReactionRate Result;
    const int32 Enzyme = EukaryoticML::FindEnzyme(TCHAR_TO_UTF8(*EnzymeId.ToString()));
    if (Enzyme < 0)
    {
        return Result;
    }

    // One concentration per competitive inhibitor of this enzyme, in the table's order.
    const EukaryoticMLData::FEnzymeDef& Def = EukaryoticMLData::Enzymes[Enzyme];
    double Concentrations[EukaryoticMLData::NumInhibitors] = {};
    for (const auto& Pair : InhibitorsUM)
    {
        bool bKnown = false;
        for (int32 i = 0; i < Def.NumInhibitors; ++i)
        {
            if (Pair.Key == FName(EukaryoticMLData::Inhibitors[Def.FirstInhibitor + i].Id))
            {
                Concentrations[i] = static_cast<double>(Pair.Value);
                bKnown = true;
            }
        }
        if (!bKnown)
        {
            return Result;      // not a competitive inhibitor of this enzyme: say so, don't ignore it
        }
    }

    const EukaryoticML::FReactionRate Core = EukaryoticML::ReactionRate(Enzyme, static_cast<double>(SubstrateUM), Concentrations);
    Result.Rate = static_cast<float>(Core.Rate);
    Result.InhibitionFactor = static_cast<float>(Core.InhibitionFactor);
    Result.SaturationFraction = static_cast<float>(Core.SaturationFraction);
    Result.bValid = Core.bValid;
    return Result;
}

float UEukaryoticCellComponent::CalculateEnergyCharge(float Atp, float Adp, float Amp,
                                                      EEukaryoticEnergyStatus& OutStatus) const
{
    EukaryoticML::EEnergyStatus Status = EukaryoticML::EEnergyStatus::Invalid;
    const double Charge = EukaryoticML::EnergyCharge(static_cast<double>(Atp), static_cast<double>(Adp),
                                                     static_cast<double>(Amp), &Status);
    OutStatus = EukaryoticCellComponentGlue::FromCore(Status);
    return static_cast<float>(Charge);
}

float UEukaryoticCellComponent::GetApiLatencySeconds(FName Module, FName Method) const
{
    const int32 Index = EukaryoticML::FindApiMethod(TCHAR_TO_UTF8(*Module.ToString()), TCHAR_TO_UTF8(*Method.ToString()));
    return Index >= 0 ? static_cast<float>(EukaryoticMLData::ApiMethods[Index].LatencyMs * 1e-3) : -1.0f;
}
