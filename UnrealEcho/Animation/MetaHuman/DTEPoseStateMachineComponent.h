#pragma once

/**
 * DTE Pose State Machine
 *
 * Mirrors the pose set shown in the uploaded reference reels:
 *   - dte_multi_pose_reel.mp4        -> Idle / Contemplate / HeroStance
 *   - dte_player_cautious_walk.mp4   -> CautiousWalk
 *   - dte_stealth_sneak_to_cover.mp4 -> StealthSneak -> CoverCrouch
 *
 * Plus the combat set driven by the wing/VFX breakdown sheets:
 *   - CombatReady  (balanced stance, wings deployed)
 *   - WingSweep    (full 0.8s attack arc)
 *
 * Design: this is a *request*-based state machine. Game code requests a
 * target pose; the state machine blends toward it with the configured
 * transition time. The actual pose assets live in an Animation Blueprint;
 * this component publishes the desired state to the ABP via a replicated
 * variable (EDTEPoseState CurrentPose).
 */

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DTEPoseStateMachineComponent.generated.h"

UENUM(BlueprintType)
enum class EDTEPoseState : uint8
{
    Idle            UMETA(DisplayName = "Idle"),
    HeroStance      UMETA(DisplayName = "Hero Stance"),
    Contemplate     UMETA(DisplayName = "Contemplate (hand to chin)"),
    CautiousWalk    UMETA(DisplayName = "Cautious Walk"),
    StealthSneak    UMETA(DisplayName = "Stealth Sneak"),
    CoverCrouch     UMETA(DisplayName = "Cover Crouch"),
    CombatReady     UMETA(DisplayName = "Combat Ready"),
    WingSweep       UMETA(DisplayName = "Wing Sweep (0.8s)")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoseChanged, EDTEPoseState, Previous, EDTEPoseState, Current);

UCLASS(ClassGroup = (DeepTreeEcho), meta = (BlueprintSpawnableComponent))
class UDTEPoseStateMachineComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UDTEPoseStateMachineComponent();

    /** Default transition time between poses (seconds). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Pose|Config")
    float DefaultBlendTime = 0.3f;

    /** Current pose. The Animation Blueprint reads this to pick a state. */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Pose")
    EDTEPoseState CurrentPose = EDTEPoseState::Idle;

    /** Pose we are blending toward. Equal to CurrentPose when settled. */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Pose")
    EDTEPoseState RequestedPose = EDTEPoseState::Idle;

    /** 0..1 - progress of the current blend. */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Pose")
    float BlendAlpha = 1.0f;

    /** Fired when CurrentPose actually changes (after blend start). */
    UPROPERTY(BlueprintAssignable, Category = "DTE|Pose|Events")
    FOnPoseChanged OnPoseChanged;

    /** Request a new pose. BlendOverride <= 0 uses DefaultBlendTime. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Pose")
    void RequestPose(EDTEPoseState NewPose, float BlendOverride = -1.0f);

    /** True when BlendAlpha has reached 1 and CurrentPose == RequestedPose. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Pose")
    bool IsSettled() const { return BlendAlpha >= 1.0f && CurrentPose == RequestedPose; }

    /** Table-driven speed hint for the character movement component.
     *  Returns max walk speed appropriate for the current pose. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Pose")
    float GetSuggestedMaxWalkSpeed() const;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    float CurrentBlendTime = 0.3f;
    float BlendElapsed = 0.0f;
};
