#pragma once

/**
 * DTE Crystal Wing Component
 *
 * The angel-wing visual language from the reference VFX breakdown sheets.
 *
 * Visual elements (addressed as named Niagara / shader channels so VFX
 * authored in the editor can hook up without C++ changes):
 *   - RibbonCore / RibbonGlow     : trailing light ribbons during sweep
 *   - CrystalShards               : static + shed shard particles
 *   - SparkBurst / HitFlash       : impact
 *   - ShockwaveRing               : ground pulse at full sweep
 *   - FeatherEmbers               : passive drifting embers
 *   - HeatDistortion              : rolling heat warp
 *
 * Attack timeline keyframes (from the breakdown sheet):
 *   0.00s  Windup   -> wings pulled back, charge glow
 *   0.15s  ArcStart -> ribbons spawn, shards begin shed
 *   0.35s  FullArc  -> peak brightness, shockwave spawns
 *   0.60s  Impact   -> HitFlash, SparkBurst
 *   0.80s  FadeOut  -> embers only
 */

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "DTECrystalWingComponent.generated.h"

UENUM(BlueprintType)
enum class EDTEWingPhase : uint8
{
    Folded      UMETA(DisplayName = "Folded"),
    Idle        UMETA(DisplayName = "Idle (deployed, drifting embers)"),
    Windup      UMETA(DisplayName = "Windup"),
    ArcStart    UMETA(DisplayName = "Arc Start"),
    FullArc     UMETA(DisplayName = "Full Arc"),
    Impact      UMETA(DisplayName = "Impact"),
    FadeOut     UMETA(DisplayName = "Fade Out")
};

/** Snapshot broadcast to shaders / Niagara each tick. */
USTRUCT(BlueprintType)
struct FDTEWingState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) EDTEWingPhase Phase = EDTEWingPhase::Folded;
    UPROPERTY(BlueprintReadOnly) float Deployment = 0.0f;          // 0..1
    UPROPERTY(BlueprintReadOnly) float RibbonIntensity = 0.0f;     // 0..1
    UPROPERTY(BlueprintReadOnly) float ShardShedRate = 0.0f;       // particles/sec
    UPROPERTY(BlueprintReadOnly) float ShockwaveAlpha = 0.0f;      // 0..1 (only during FullArc)
    UPROPERTY(BlueprintReadOnly) float ImpactFlash = 0.0f;         // 0..1 spike
    UPROPERTY(BlueprintReadOnly) float HeatDistortion = 0.0f;      // 0..1
    UPROPERTY(BlueprintReadOnly) FLinearColor Tint = FLinearColor(0.86f, 0.33f, 1.0f); // violet-magenta default
};

/** Fired at each keyframe so Blueprints / Niagara can hook events. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWingPhaseChanged, EDTEWingPhase, NewPhase);

UCLASS(ClassGroup = (DeepTreeEcho), meta = (BlueprintSpawnableComponent))
class UDTECrystalWingComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UDTECrystalWingComponent();

    /** Sweep arc in degrees (160 by default per the breakdown sheet). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Wings|Config")
    float SweepArcDegrees = 160.0f;

    /** Total sweep duration (0.8s per the sheet). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Wings|Config")
    float SweepDuration = 0.8f;

    /** Baseline ember emission while idle-deployed. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Wings|Config")
    float IdleEmberRate = 12.0f;

    UPROPERTY(BlueprintAssignable, Category = "DTE|Wings|Events")
    FOnWingPhaseChanged OnPhaseChanged;

    UPROPERTY(BlueprintReadOnly, Category = "DTE|Wings")
    FDTEWingState State;

    /** 0 = folded against back, 1 = fully deployed. Smoothly interpolated. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Wings")
    void SetDeployment(float Target);

    /** Change the wing tint (persona driven). */
    UFUNCTION(BlueprintCallable, Category = "DTE|Wings")
    void SetTintColor(const FLinearColor& Color);

    /** Fire a full attack sweep (Windup -> ArcStart -> FullArc -> Impact -> FadeOut). */
    UFUNCTION(BlueprintCallable, Category = "DTE|Wings")
    void TriggerSweep();

    /** Advance the state machine. Called via TickComponent, but exposed for testing. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Wings")
    void AdvanceState(float DeltaSeconds);

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    float TargetDeployment = 0.0f;

    // Attack timeline
    bool bSweepActive = false;
    float SweepElapsed = 0.0f;

    void EnterPhase(EDTEWingPhase NewPhase);
    void UpdateDrivenVisualState(float DeltaSeconds);
};
