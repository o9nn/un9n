#include "DTECrystalWingComponent.h"

UDTECrystalWingComponent::UDTECrystalWingComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UDTECrystalWingComponent::SetDeployment(float Target)
{
    TargetDeployment = FMath::Clamp(Target, 0.0f, 1.0f);
}

void UDTECrystalWingComponent::SetTintColor(const FLinearColor& Color)
{
    State.Tint = Color;
}

void UDTECrystalWingComponent::TriggerSweep()
{
    if (bSweepActive) { return; }
    bSweepActive = true;
    SweepElapsed = 0.0f;
    SetDeployment(1.0f);
    EnterPhase(EDTEWingPhase::Windup);
}

void UDTECrystalWingComponent::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    AdvanceState(DeltaTime);
}

void UDTECrystalWingComponent::AdvanceState(float DeltaSeconds)
{
    // Smoothly reach deployment target (used for idle fold/unfold outside a sweep).
    State.Deployment = FMath::FInterpTo(State.Deployment, TargetDeployment, DeltaSeconds, 4.0f);

    if (!bSweepActive)
    {
        // Idle: just drift embers; everything else off.
        if (State.Deployment > 0.01f)
        {
            if (State.Phase != EDTEWingPhase::Idle)
            {
                EnterPhase(EDTEWingPhase::Idle);
            }
        }
        else if (State.Phase != EDTEWingPhase::Folded)
        {
            EnterPhase(EDTEWingPhase::Folded);
        }

        State.RibbonIntensity = FMath::FInterpTo(State.RibbonIntensity, 0.0f, DeltaSeconds, 4.0f);
        State.ShardShedRate   = FMath::FInterpTo(State.ShardShedRate,   0.0f, DeltaSeconds, 4.0f);
        State.ShockwaveAlpha  = FMath::FInterpTo(State.ShockwaveAlpha,  0.0f, DeltaSeconds, 6.0f);
        State.ImpactFlash     = FMath::FInterpTo(State.ImpactFlash,     0.0f, DeltaSeconds, 10.0f);
        State.HeatDistortion  = FMath::FInterpTo(State.HeatDistortion,  0.0f, DeltaSeconds, 2.0f);
        return;
    }

    SweepElapsed += DeltaSeconds;
    const float T = (SweepDuration > 0.0f) ? (SweepElapsed / SweepDuration) : 1.0f;

    // Phase transitions follow the breakdown sheet timeline (normalized to SweepDuration).
    EDTEWingPhase Expected = EDTEWingPhase::Windup;
    if (T >= 1.0f)        Expected = EDTEWingPhase::FadeOut;
    else if (T >= 0.75f)  Expected = EDTEWingPhase::Impact;
    else if (T >= 0.44f)  Expected = EDTEWingPhase::FullArc;
    else if (T >= 0.19f)  Expected = EDTEWingPhase::ArcStart;
    else                  Expected = EDTEWingPhase::Windup;

    if (Expected != State.Phase)
    {
        EnterPhase(Expected);
    }

    UpdateDrivenVisualState(DeltaSeconds);

    if (T >= 1.0f)
    {
        bSweepActive = false;
        SweepElapsed = 0.0f;
    }
}

void UDTECrystalWingComponent::EnterPhase(EDTEWingPhase NewPhase)
{
    if (NewPhase == State.Phase) { return; }
    State.Phase = NewPhase;
    OnPhaseChanged.Broadcast(NewPhase);
}

void UDTECrystalWingComponent::UpdateDrivenVisualState(float DeltaSeconds)
{
    switch (State.Phase)
    {
    case EDTEWingPhase::Windup:
        State.RibbonIntensity = FMath::FInterpTo(State.RibbonIntensity, 0.25f, DeltaSeconds, 10.0f);
        State.ShardShedRate   = FMath::FInterpTo(State.ShardShedRate,   10.0f, DeltaSeconds, 8.0f);
        State.HeatDistortion  = FMath::FInterpTo(State.HeatDistortion,  0.15f, DeltaSeconds, 4.0f);
        break;

    case EDTEWingPhase::ArcStart:
        State.RibbonIntensity = FMath::FInterpTo(State.RibbonIntensity, 0.75f, DeltaSeconds, 12.0f);
        State.ShardShedRate   = FMath::FInterpTo(State.ShardShedRate,   120.0f, DeltaSeconds, 10.0f);
        State.HeatDistortion  = FMath::FInterpTo(State.HeatDistortion,  0.4f,  DeltaSeconds, 5.0f);
        break;

    case EDTEWingPhase::FullArc:
        State.RibbonIntensity = 1.0f;
        State.ShardShedRate   = 240.0f;
        State.ShockwaveAlpha  = FMath::FInterpTo(State.ShockwaveAlpha, 1.0f, DeltaSeconds, 12.0f);
        State.HeatDistortion  = 0.7f;
        break;

    case EDTEWingPhase::Impact:
        State.ImpactFlash     = 1.0f;
        State.ShardShedRate   = 320.0f;
        State.ShockwaveAlpha  = FMath::FInterpTo(State.ShockwaveAlpha, 0.0f, DeltaSeconds, 4.0f);
        State.HeatDistortion  = FMath::FInterpTo(State.HeatDistortion, 0.5f, DeltaSeconds, 4.0f);
        break;

    case EDTEWingPhase::FadeOut:
        State.RibbonIntensity = FMath::FInterpTo(State.RibbonIntensity, 0.0f, DeltaSeconds, 3.0f);
        State.ShardShedRate   = FMath::FInterpTo(State.ShardShedRate,   IdleEmberRate, DeltaSeconds, 3.0f);
        State.ImpactFlash     = FMath::FInterpTo(State.ImpactFlash,     0.0f, DeltaSeconds, 8.0f);
        State.HeatDistortion  = FMath::FInterpTo(State.HeatDistortion,  0.0f, DeltaSeconds, 2.0f);
        break;

    default:
        break;
    }
}
