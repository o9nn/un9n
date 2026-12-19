#include "DTEPoseStateMachineComponent.h"

UDTEPoseStateMachineComponent::UDTEPoseStateMachineComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UDTEPoseStateMachineComponent::RequestPose(EDTEPoseState NewPose, float BlendOverride)
{
    if (RequestedPose == NewPose && CurrentPose == NewPose)
    {
        return;
    }
    const EDTEPoseState Previous = CurrentPose;

    RequestedPose = NewPose;
    CurrentBlendTime = (BlendOverride > 0.0f) ? BlendOverride : DefaultBlendTime;
    CurrentBlendTime = FMath::Max(CurrentBlendTime, 0.01f);
    BlendAlpha = 0.0f;
    BlendElapsed = 0.0f;

    // Current pose updates as soon as the request is received so the ABP
    // can start cross-fading. BlendAlpha ramps 0->1 over CurrentBlendTime.
    CurrentPose = NewPose;
    OnPoseChanged.Broadcast(Previous, NewPose);
}

void UDTEPoseStateMachineComponent::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (BlendAlpha < 1.0f)
    {
        BlendElapsed += DeltaTime;
        BlendAlpha = FMath::Clamp(BlendElapsed / CurrentBlendTime, 0.0f, 1.0f);
    }
}

float UDTEPoseStateMachineComponent::GetSuggestedMaxWalkSpeed() const
{
    // Values chosen to match the mood/pace of the reference reels.
    switch (CurrentPose)
    {
    case EDTEPoseState::Idle:         return 0.0f;
    case EDTEPoseState::HeroStance:   return 0.0f;
    case EDTEPoseState::Contemplate:  return 0.0f;
    case EDTEPoseState::CautiousWalk: return 180.0f;
    case EDTEPoseState::StealthSneak: return 120.0f;
    case EDTEPoseState::CoverCrouch:  return 0.0f;
    case EDTEPoseState::CombatReady:  return 220.0f;
    case EDTEPoseState::WingSweep:    return 60.0f;
    default:                          return 180.0f;
    }
}
