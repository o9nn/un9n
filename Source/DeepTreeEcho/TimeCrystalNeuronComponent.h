// TimeCrystalNeuronComponent.h
// Puts the time crystal neuron on an actor: nine nested oscillators (8 ms - 1 s) that clock the
// 12-step cognitive cycle and say, for each of the three streams, which time scales it is
// running on right now.
//
// THIS COMPONENT IS DELIBERATELY THIN. Every decision - the step <-> layer mapping, the integer
// clock, entrainment, what counts as resolvable at the current frame rate - lives in
// TimeCrystal::FNeuron (DeepTreeEcho/TimeCrystal/TimeCrystalNeuron.h) and is tested standalone in
// DeepTreeEcho/TimeCrystal/Tests/StandaloneTimeCrystalNeuron.cpp. This file converts types and
// raises events. It is syntax-checked against StandaloneShim/ but has NOT been through a real
// UBT/UHT build.
//
// TWO WAYS TO CLOCK IT
//   - Self-clocked (default): it advances by the frame's DeltaTime and owns the step.
//   - Following: clear bSelfClocked, then call SyncToCognitiveStep() from whatever owns the cycle
//     and AdvanceTime() for the time in between. UCognitiveCycleManager and UEchobeatsStreamEngine
//     are NOT in this module - their .cpp files live in the root DeepTreeEcho/ tree, which
//     UnrealBuildTool does not compile - so this component cannot reference them. Bind their
//     OnStepChanged to SyncToCognitiveStep in Blueprint instead.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimeCrystalNeuron.h"
#include "TimeCrystalNeuronComponent.generated.h"

/** The three consciousness streams, in the cognitive cycle's order. */
UENUM(BlueprintType)
enum class ETimeCrystalStream : uint8
{
    Perceiving  UMETA(DisplayName = "Perceiving (dendrite)"),
    Acting      UMETA(DisplayName = "Acting (axon)"),
    Reflecting  UMETA(DisplayName = "Reflecting (soma)")
};

/** One of the nine oscillators. */
USTRUCT(BlueprintType)
struct FTimeCrystalScaleReading
{
    GENERATED_BODY()

    /** ultra_fast .. slowest. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    FName Name;

    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    float PeriodSeconds = 0.0f;

    /** Position in the period, 0..1. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    float Phase = 0.0f;

    /** cos(2*pi*Phase): +1 at a period boundary. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    float Value = 1.0f;

    /** Agreement with the next slower oscillator, 0..1. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    float Lock = 1.0f;

    /** Period boundaries crossed last tick. Exact at any frame rate: drive sub-steps from this. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    int32 FiresThisTick = 0;

    /** False when the frame was longer than half the period, so Phase and Value are aliased. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    bool bResolved = true;

    /** True for the 0.5 s and 1 s oscillators (sys-n universal sets). */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    bool bUniversal = false;
};

/** Where one stream is in its four-step round, and the time scales it is on. */
USTRUCT(BlueprintType)
struct FTimeCrystalStreamReading
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    ETimeCrystalStream Stream = ETimeCrystalStream::Perceiving;

    /** The stream's most recent own step, 1..12. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    int32 Step = 1;

    /** Mean of the layer's three oscillators, 0..1. Unresolved oscillators count 0.5. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    float Activation = 0.5f;

    /** Indices (0..8) of the three oscillators in the stream's current layer. */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    TArray<int32> Scales;

    /** Deep Tree Echo roles of the components in that layer, e.g. "input_gate". */
    UPROPERTY(BlueprintReadOnly, Category = "TimeCrystal")
    TArray<FString> Roles;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTimeCrystalStepChanged, int32, Step, ETimeCrystalStream, Stream);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTimeCrystalRecurrence, int32, CrystalCycle);

UCLASS(ClassGroup=(DeepTreeEcho), meta=(BlueprintSpawnableComponent))
class DEEPTREEECHO_API UTimeCrystalNeuronComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTimeCrystalNeuronComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ---- Configuration ----------------------------------------------------------------------

    /** Seconds per cognitive step. 1.0 is the slowest oscillator's period and a 12 s cycle. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeCrystal", meta = (ClampMin = "0.001"))
    float StepDuration = 1.0f;

    /** How fast a disturbed oscillator rejoins the next slower one, per period of its own. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeCrystal", meta = (ClampMin = "0.0"))
    float EntrainmentRate = 0.25f;

    /** Advance from the frame's DeltaTime. Clear it to drive the clock with AdvanceTime(). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TimeCrystal")
    bool bSelfClocked = true;

    // ---- Events -----------------------------------------------------------------------------

    /** The cycle reached a new step. On a frame long enough to skip steps, only the last fires. */
    UPROPERTY(BlueprintAssignable, Category = "TimeCrystal|Events")
    FOnTimeCrystalStepChanged OnStepChanged;

    /** Every oscillator is back at phase zero together (every 1716 s = 143 cognitive cycles). */
    UPROPERTY(BlueprintAssignable, Category = "TimeCrystal|Events")
    FOnTimeCrystalRecurrence OnRecurrence;

    // ---- Driving it -------------------------------------------------------------------------

    /** Advance the clock by hand. Use with bSelfClocked off. */
    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    void AdvanceTime(float DeltaSeconds);

    /**
     * Move forward to the next moment the cycle is at Step (1..12), so an external cycle manager
     * can own the step. Returns the seconds skipped; never moves backwards.
     */
    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    float SyncToCognitiveStep(int32 Step, float StepPhase = 0.0f);

    /** Shift one oscillator (0..8) by a fraction of its period, at most half a turn. */
    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    void Perturb(int32 Scale, float Turns);

    /** Shift the three oscillators of the layer a stream is currently on. */
    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    void PerturbStream(ETimeCrystalStream Stream, float Turns);

    /** Back to time zero, every oscillator on the lattice. */
    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    void ResetCrystal();

    /**
     * Change the step length. Elapsed time is kept and re-read at the new length, so the current
     * step can jump; call SyncToCognitiveStep() afterwards if the step must be preserved.
     */
    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    void SetStepDuration(float Seconds);

    UFUNCTION(BlueprintCallable, Category = "TimeCrystal")
    void SetEntrainmentRate(float Rate);

    // ---- Reading it -------------------------------------------------------------------------

    /** Current step, 1..12. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    int32 GetCognitiveStep() const;

    /** Position within the current step, 0..1. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    float GetStepPhase() const;

    /** The stream that owns the current step. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    ETimeCrystalStream GetActiveStream() const;

    /** Triad (1..4) containing the current step, and its three steps. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    int32 GetTriad(TArray<int32>& OutSteps) const;

    /** Completed 12-step cycles. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    int32 GetCognitiveCycle() const;

    /** Position within the 1716 s recurrence, 0..1. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    float GetCrystalPhase() const;

    /** 1 when no oscillator has been disturbed; lower while a perturbation is settling. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    float GetLatticeLock() const;

    /** The slow (0.5 s, 1 s) oscillators as a 0..1 gate, fully open at a step boundary. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    float GetUniversalGate() const;

    /** One stream's activation, 0..1. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    float GetStreamActivation(ETimeCrystalStream Stream) const;

    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    FTimeCrystalStreamReading GetStreamReading(ETimeCrystalStream Stream) const;

    /** Scale is 0 (8 ms) .. 8 (1 s). Out of range returns a default reading. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    FTimeCrystalScaleReading GetScaleReading(int32 Scale) const;

    /** Roles of the components in the layer that a step (1..12) runs on. */
    UFUNCTION(BlueprintPure, Category = "TimeCrystal")
    TArray<FString> GetRolesForStep(int32 Step) const;

    // ---- Native surface ---------------------------------------------------------------------

    const TimeCrystal::FState& GetState() const { return Neuron.GetState(); }

private:
    void ApplyConfig();
    void BroadcastChanges(int32 StepBefore, int64 CognitiveCycleBefore, int64 CrystalCycleBefore);

    TimeCrystal::FNeuron Neuron;
};
