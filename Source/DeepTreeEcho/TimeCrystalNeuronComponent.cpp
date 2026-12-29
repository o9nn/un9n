// TimeCrystalNeuronComponent.cpp
// See the header. Everything here is wiring; decisions live in TimeCrystal::FNeuron.

#include "TimeCrystalNeuronComponent.h"

namespace TimeCrystalNeuronComponentGlue
{
    TimeCrystal::EStream ToCore(ETimeCrystalStream Stream)
    {
        switch (Stream)
        {
        case ETimeCrystalStream::Acting:     return TimeCrystal::EStream::Acting;
        case ETimeCrystalStream::Reflecting: return TimeCrystal::EStream::Reflecting;
        default:                             return TimeCrystal::EStream::Perceiving;
        }
    }

    ETimeCrystalStream FromCore(TimeCrystal::EStream Stream)
    {
        switch (Stream)
        {
        case TimeCrystal::EStream::Acting:     return ETimeCrystalStream::Acting;
        case TimeCrystal::EStream::Reflecting: return ETimeCrystalStream::Reflecting;
        default:                               return ETimeCrystalStream::Perceiving;
        }
    }

    void AppendRoles(const TimeCrystalData::FLayerDef& Layer, TArray<FString>& OutRoles)
    {
        for (int32 c = 0; c < Layer.NumComponents; ++c)
        {
            OutRoles.Add(FString(TimeCrystalData::Components[Layer.FirstComponent + c].Role));
        }
    }
}

UTimeCrystalNeuronComponent::UTimeCrystalNeuronComponent()
{
    // Every frame: Fires is only exact if no frame is skipped.
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.0f;
}

void UTimeCrystalNeuronComponent::BeginPlay()
{
    Super::BeginPlay();
    ApplyConfig();
    Neuron.Reset();
}

void UTimeCrystalNeuronComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (bSelfClocked)
    {
        AdvanceTime(DeltaTime);
    }
}

void UTimeCrystalNeuronComponent::AdvanceTime(float DeltaSeconds)
{
    const TimeCrystal::FState& Before = Neuron.GetState();
    const int32 StepBefore = Before.Step;
    const int64 CognitiveCycleBefore = Before.CognitiveCycle;
    const int64 CrystalCycleBefore = Before.CrystalCycle;

    Neuron.Tick(static_cast<double>(DeltaSeconds));
    BroadcastChanges(StepBefore, CognitiveCycleBefore, CrystalCycleBefore);
}

float UTimeCrystalNeuronComponent::SyncToCognitiveStep(int32 Step, float StepPhase)
{
    const TimeCrystal::FState& Before = Neuron.GetState();
    const int32 StepBefore = Before.Step;
    const int64 CognitiveCycleBefore = Before.CognitiveCycle;
    const int64 CrystalCycleBefore = Before.CrystalCycle;

    const double Skipped = Neuron.SyncToStep(Step, static_cast<double>(StepPhase));
    BroadcastChanges(StepBefore, CognitiveCycleBefore, CrystalCycleBefore);
    return static_cast<float>(Skipped);
}

void UTimeCrystalNeuronComponent::BroadcastChanges(int32 StepBefore, int64 CognitiveCycleBefore,
                                                   int64 CrystalCycleBefore)
{
    const TimeCrystal::FState& Now = Neuron.GetState();
    if (Now.Step != StepBefore || Now.CognitiveCycle != CognitiveCycleBefore)
    {
        OnStepChanged.Broadcast(Now.Step, TimeCrystalNeuronComponentGlue::FromCore(Now.ActiveStream));
    }
    if (Now.CrystalCycle != CrystalCycleBefore)
    {
        OnRecurrence.Broadcast(static_cast<int32>(Now.CrystalCycle));
    }
}

void UTimeCrystalNeuronComponent::Perturb(int32 Scale, float Turns)
{
    Neuron.Perturb(Scale, static_cast<double>(Turns));
}

void UTimeCrystalNeuronComponent::PerturbStream(ETimeCrystalStream Stream, float Turns)
{
    Neuron.PerturbStream(TimeCrystalNeuronComponentGlue::ToCore(Stream), static_cast<double>(Turns));
}

void UTimeCrystalNeuronComponent::ResetCrystal()
{
    Neuron.Reset();
}

void UTimeCrystalNeuronComponent::SetStepDuration(float Seconds)
{
    StepDuration = Seconds;
    ApplyConfig();
}

void UTimeCrystalNeuronComponent::SetEntrainmentRate(float Rate)
{
    EntrainmentRate = Rate;
    ApplyConfig();
}

void UTimeCrystalNeuronComponent::ApplyConfig()
{
    TimeCrystal::FConfig Config;
    Config.StepDurationSeconds = static_cast<double>(StepDuration);
    Config.EntrainmentRate = static_cast<double>(EntrainmentRate);
    Neuron.SetConfig(Config);
}

int32 UTimeCrystalNeuronComponent::GetCognitiveStep() const
{
    return Neuron.GetState().Step;
}

float UTimeCrystalNeuronComponent::GetStepPhase() const
{
    return static_cast<float>(Neuron.GetState().StepPhase);
}

ETimeCrystalStream UTimeCrystalNeuronComponent::GetActiveStream() const
{
    return TimeCrystalNeuronComponentGlue::FromCore(Neuron.GetState().ActiveStream);
}

int32 UTimeCrystalNeuronComponent::GetTriad(TArray<int32>& OutSteps) const
{
    const int32 Triad = Neuron.GetState().Triad;
    OutSteps.Reset();
    for (int32 Member = 0; Member < TimeCrystal::NumStreams; ++Member)
    {
        OutSteps.Add(TimeCrystal::TriadStep(Triad, Member));
    }
    return Triad;
}

int32 UTimeCrystalNeuronComponent::GetCognitiveCycle() const
{
    return static_cast<int32>(Neuron.GetState().CognitiveCycle);
}

float UTimeCrystalNeuronComponent::GetCrystalPhase() const
{
    return static_cast<float>(Neuron.GetState().CrystalPhase);
}

float UTimeCrystalNeuronComponent::GetLatticeLock() const
{
    return static_cast<float>(Neuron.GetState().LatticeLock);
}

float UTimeCrystalNeuronComponent::GetUniversalGate() const
{
    return static_cast<float>(Neuron.GetState().UniversalGate);
}

float UTimeCrystalNeuronComponent::GetStreamActivation(ETimeCrystalStream Stream) const
{
    const int32 Index = static_cast<int32>(TimeCrystalNeuronComponentGlue::ToCore(Stream));
    return static_cast<float>(Neuron.GetState().Streams[Index].Activation);
}

FTimeCrystalStreamReading UTimeCrystalNeuronComponent::GetStreamReading(ETimeCrystalStream Stream) const
{
    const TimeCrystal::EStream Core = TimeCrystalNeuronComponentGlue::ToCore(Stream);
    const TimeCrystal::FStreamState& S = Neuron.GetState().Streams[static_cast<int32>(Core)];
    const TimeCrystalData::FLayerDef& Layer = TimeCrystalData::Layers[S.Layer];

    FTimeCrystalStreamReading Reading;
    Reading.Stream = Stream;
    Reading.Step = static_cast<int32>(Core) + 1 + S.Beat * TimeCrystal::NumStreams;
    Reading.Activation = static_cast<float>(S.Activation);
    for (int32 s = 0; s < TimeCrystalData::ScalesPerLayer; ++s)
    {
        Reading.Scales.Add(static_cast<int32>(Layer.Scales[s]));
    }
    TimeCrystalNeuronComponentGlue::AppendRoles(Layer, Reading.Roles);
    return Reading;
}

FTimeCrystalScaleReading UTimeCrystalNeuronComponent::GetScaleReading(int32 Scale) const
{
    FTimeCrystalScaleReading Reading;
    if (Scale < 0 || Scale >= TimeCrystal::NumScales)
    {
        return Reading;
    }

    const TimeCrystalData::FScaleDef& Def = TimeCrystalData::Scales[Scale];
    const TimeCrystal::FScaleState& S = Neuron.GetState().Scales[Scale];
    Reading.Name = FName(Def.Name);
    Reading.PeriodSeconds = static_cast<float>(TimeCrystal::FNeuron::PeriodSeconds(Scale));
    Reading.Phase = static_cast<float>(S.Phase);
    Reading.Value = static_cast<float>(S.Value);
    Reading.Lock = static_cast<float>(S.Lock);
    Reading.FiresThisTick = S.Fires;
    Reading.bResolved = S.bResolved;
    Reading.bUniversal = Def.bUniversal;
    return Reading;
}

TArray<FString> UTimeCrystalNeuronComponent::GetRolesForStep(int32 Step) const
{
    TArray<FString> Roles;
    if (TimeCrystal::IsValidStep(Step))
    {
        TimeCrystalNeuronComponentGlue::AppendRoles(TimeCrystal::LayerForStep(Step), Roles);
    }
    return Roles;
}
