#include "DTEBioluminescenceComponent.h"

#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Engine/World.h"

static const FName PN_FaceMarkings(TEXT("DTE_FaceMarkings"));
static const FName PN_ChokerLED   (TEXT("DTE_ChokerLED"));
static const FName PN_EarDevice   (TEXT("DTE_EarDevice"));
static const FName PN_HairRim     (TEXT("DTE_HairRim"));
static const FName PN_Tint        (TEXT("DTE_EmissiveTint"));

UDTEBioluminescenceComponent::UDTEBioluminescenceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UDTEBioluminescenceComponent::BeginPlay()
{
    Super::BeginPlay();
    State.Tint = FLinearColor(0.33f, 0.80f, 1.00f);
    WriteParameterCollection();
}

void UDTEBioluminescenceComponent::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    Time += DeltaTime;

    const float Pulse = 1.0f + PulseDepth * FMath::Sin(2.0f * PI * PulseHz * Time);
    const float Level = BaseLevel * IntensityMultiplier * Pulse;

    // Audio envelope decays if we stop feeding it.
    if (AudioEnvelopeDecay > 0.0f)
    {
        AudioEnvelope = FMath::Max(0.0f, AudioEnvelope - AudioEnvelopeDecay * DeltaTime);
    }

    State.FaceMarkings = FMath::Clamp(Level,                 0.0f, 2.0f);
    State.ChokerLED    = FMath::Clamp(Level * 0.95f,         0.0f, 2.0f);
    State.EarDevice    = FMath::Clamp(Level + AudioEnvelope, 0.0f, 2.5f);
    State.HairRim      = FMath::Clamp(Level * 0.6f,          0.0f, 2.0f);

    WriteParameterCollection();
}

void UDTEBioluminescenceComponent::SetBaseLevel(float NewBase)
{
    BaseLevel = FMath::Clamp(NewBase, 0.0f, 2.0f);
}

void UDTEBioluminescenceComponent::SetIntensityMultiplier(float NewMultiplier)
{
    IntensityMultiplier = FMath::Clamp(NewMultiplier, 0.0f, 4.0f);
}

void UDTEBioluminescenceComponent::SetTintColor(const FLinearColor& NewColor)
{
    State.Tint = NewColor;
    WriteParameterCollection();
}

void UDTEBioluminescenceComponent::OverrideChannel(EDTEBioluminescenceChannel Channel, float Value)
{
    const float V = FMath::Clamp(Value, 0.0f, 2.5f);
    switch (Channel)
    {
    case EDTEBioluminescenceChannel::FaceMarkings: State.FaceMarkings = V; break;
    case EDTEBioluminescenceChannel::ChokerLED:    State.ChokerLED    = V; break;
    case EDTEBioluminescenceChannel::EarDevice:    State.EarDevice    = V; break;
    case EDTEBioluminescenceChannel::HairRim:      State.HairRim      = V; break;
    }
    WriteParameterCollection();
}

void UDTEBioluminescenceComponent::FeedAudioEnvelope(float Envelope)
{
    AudioEnvelope = FMath::Clamp(Envelope, 0.0f, 1.5f);
    AudioEnvelopeDecay = 3.0f;
}

void UDTEBioluminescenceComponent::WriteParameterCollection()
{
    if (!ParameterCollection)
    {
        return;
    }
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }
    UMaterialParameterCollectionInstance* Instance = World->GetParameterCollectionInstance(ParameterCollection);
    if (!Instance)
    {
        return;
    }
    Instance->SetScalarParameterValue(PN_FaceMarkings, State.FaceMarkings);
    Instance->SetScalarParameterValue(PN_ChokerLED,    State.ChokerLED);
    Instance->SetScalarParameterValue(PN_EarDevice,    State.EarDevice);
    Instance->SetScalarParameterValue(PN_HairRim,      State.HairRim);
    Instance->SetVectorParameterValue(PN_Tint,         State.Tint);
}
