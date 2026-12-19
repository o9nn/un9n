#pragma once

/**
 * DTE Bioluminescence Component
 *
 * Drives the emissive channels on the Deep Tree Echo avatar:
 *   - Cyan teardrop face markings (M_DTE_Skin emissive mask)
 *   - Purple LED choker
 *   - Amber ear-device glow
 *   - Hair rim-glow for mint undertones
 *
 * Each channel is a MaterialParameterCollection scalar/vector that the
 * character Blueprint binds to the appropriate materials. This component
 * is deliberately agnostic of actor hierarchy; it writes to the collection.
 *
 * Also exposes an audio-reactive input: feed envelope values from the voice
 * synth and the ear device pulses on key syllables.
 */

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DTEBioluminescenceComponent.generated.h"

class UMaterialParameterCollection;

/** Which emissive channel to drive */
UENUM(BlueprintType)
enum class EDTEBioluminescenceChannel : uint8
{
    FaceMarkings    UMETA(DisplayName = "Face Markings (cyan)"),
    ChokerLED       UMETA(DisplayName = "Choker LED (purple)"),
    EarDevice       UMETA(DisplayName = "Ear Device (amber)"),
    HairRim         UMETA(DisplayName = "Hair Rim (mint)")
};

USTRUCT(BlueprintType)
struct FDTEBioluminescenceState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) float FaceMarkings = 0.4f;
    UPROPERTY(BlueprintReadOnly) float ChokerLED    = 0.4f;
    UPROPERTY(BlueprintReadOnly) float EarDevice    = 0.5f;
    UPROPERTY(BlueprintReadOnly) float HairRim      = 0.3f;
    UPROPERTY(BlueprintReadOnly) FLinearColor Tint  = FLinearColor(0.33f, 0.80f, 1.00f);
};

UCLASS(ClassGroup = (DeepTreeEcho), meta = (BlueprintSpawnableComponent))
class UDTEBioluminescenceComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UDTEBioluminescenceComponent();

    /** Optional - if provided, this component writes scalar/vector parameters here. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Biolum|Config")
    TObjectPtr<UMaterialParameterCollection> ParameterCollection;

    /** Base emissive level 0..1 before mood/pulse modulation. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Biolum|Config")
    float BaseLevel = 0.4f;

    /** Multiplier applied by current mood (combat=1.6, sneak=0.3, ...). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Biolum|Config")
    float IntensityMultiplier = 1.0f;

    /** Breathing pulse rate (Hz). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Biolum|Config")
    float PulseHz = 0.5f;

    /** Pulse depth (0 = no modulation, 1 = full on/off). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Biolum|Config")
    float PulseDepth = 0.25f;

    UPROPERTY(BlueprintReadOnly, Category = "DTE|Biolum")
    FDTEBioluminescenceState State;

    /** Set the base emissive level (0..1). */
    UFUNCTION(BlueprintCallable, Category = "DTE|Biolum")
    void SetBaseLevel(float NewBase);

    /** Set the mood multiplier. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Biolum")
    void SetIntensityMultiplier(float NewMultiplier);

    /** Set the shared tint color. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Biolum")
    void SetTintColor(const FLinearColor& NewColor);

    /** Override one channel directly for a transient effect. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Biolum")
    void OverrideChannel(EDTEBioluminescenceChannel Channel, float Value);

    /** Feed audio envelope (0..1) - the ear device pulses on syllables. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Biolum")
    void FeedAudioEnvelope(float Envelope);

protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    float Time = 0.0f;
    float AudioEnvelope = 0.0f;
    float AudioEnvelopeDecay = 0.0f;

    void WriteParameterCollection();
};
