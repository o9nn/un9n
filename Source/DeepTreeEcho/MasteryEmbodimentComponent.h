// MasteryEmbodimentComponent.h
// Runs the mastery embodiment pipeline every tick:
//
//     providers on this actor --snapshot--> adapters --aggregate--> binding --> pose
//                                                                          \--> body driver --> body frame
//
// THIS COMPONENT IS DELIBERATELY THIN. It finds providers, takes their snapshots and hands them to
// FMasteryEmbodimentDriver (DeepTreeEcho/Mastery/Providers/MasteryEmbodimentDriver.h), which makes
// every decision - polling cadence, how a cached signal ages, external readings, smoothing - and
// is tested standalone in DeepTreeEcho/Mastery/Tests/StandaloneMasteryEmbodimentDriver.cpp. This
// file is syntax-checked against StandaloneShim/ but has NOT been through a real UBT/UHT build.
//
// PROVIDERS
//   - UGamingMasterySystem: found on the owner automatically (or assigned), snapshotted each poll.
//   - UGameSkillTrainingSystem and UReinforcementLearningBridge are NOT in this module - their
//     .cpp files live in DeepTreeEcho/GameTraining/, which UnrealBuildTool does not compile - so
//     this component cannot reference them. Feed them, or any other producer, through
//     SetExternalReading() with the adapters in MasteryProviderAdapters.h.
//
// OUTPUT
//   GetPose() / GetBodyFrame() for native code, ApplyToRig() to route both through the character
//   template's declared rigs, and BlueprintPure getters for the headline numbers.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Providers/MasteryEmbodimentDriver.h"
#include "Character/CharacterRigDispatch.h"
#include "MasteryEmbodimentComponent.generated.h"

class UGamingMasterySystem;

/** Which persona's display style the binding uses. */
UENUM(BlueprintType)
enum class EMasteryPersonaPreset : uint8
{
    Default UMETA(DisplayName = "Default"),
    Melody  UMETA(DisplayName = "Melody"),
    Aion    UMETA(DisplayName = "Aion"),
    Toga    UMETA(DisplayName = "Toga")
};

UCLASS(ClassGroup=(DeepTreeEcho), meta=(BlueprintSpawnableComponent))
class DEEPTREEECHO_API UMasteryEmbodimentComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UMasteryEmbodimentComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ---- Configuration ----------------------------------------------------------------------

    /** Persona whose display style turns the measured signal into a pose. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mastery|Embodiment")
    EMasteryPersonaPreset Persona = EMasteryPersonaPreset::Melody;

    /** Seconds between provider polls. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mastery|Embodiment", meta = (ClampMin = "0.0"))
    float ProviderPollInterval = 0.25f;

    /** Pose smoothing half-life in seconds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mastery|Embodiment", meta = (ClampMin = "0.0"))
    float SmoothingHalfLife = 0.25f;

    /** Look for a UGamingMasterySystem on the owner at BeginPlay if none is assigned. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mastery|Providers")
    bool bAutoFindProviders = true;

    /** Provider of skill, Dreyfus phase and flow. Optional: with none, the pose stays unmeasured. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mastery|Providers")
    UGamingMasterySystem* GamingMastery = nullptr;

    // ---- Blueprint surface ------------------------------------------------------------------

    /** Change persona at runtime. */
    UFUNCTION(BlueprintCallable, Category = "Mastery|Embodiment")
    void SetPersonaPreset(EMasteryPersonaPreset NewPersona);

    /** Something happened the body should answer: positive presses in, negative pulls back. */
    UFUNCTION(BlueprintCallable, Category = "Mastery|Embodiment")
    void ReactToCue(float Magnitude);

    /** How much the system trusts its own reading, 0..1. Zero means nothing has been measured. */
    UFUNCTION(BlueprintPure, Category = "Mastery|Embodiment")
    float GetSignalTrust() const;

    /** How far the pose is allowed to depart from neutral, after trust gating. */
    UFUNCTION(BlueprintPure, Category = "Mastery|Embodiment")
    float GetExpressionIntensity() const;

    /** The strongest "she is good at this" cue: 1 = no wasted motion. */
    UFUNCTION(BlueprintPure, Category = "Mastery|Embodiment")
    float GetMotionEconomy() const;

    /** Providers that contributed to the current reading. */
    UFUNCTION(BlueprintPure, Category = "Mastery|Providers")
    int32 GetContributingProviders() const;

    /** Largest disagreement between providers measuring the same channel, and which channel. */
    UFUNCTION(BlueprintPure, Category = "Mastery|Providers")
    float GetProviderDisagreement(FString& OutChannel) const;

    // ---- Native surface ---------------------------------------------------------------------

    /**
     * A reading from a producer this module cannot see (UGameSkillTrainingSystem, the RL bridge,
     * anything else). Build it with the adapters in MasteryProviderAdapters.h. Each Source keeps
     * only its latest reading, which ages from the moment it arrives.
     */
    void SetExternalReading(const FString& Source, const FMasterySignal& Signal);
    void ClearExternalReading(const FString& Source);

    const FMasteryEmbodimentPose& GetPose() const { return Driver.GetPose(); }
    const FBodyMotionFrame& GetBodyFrame() const { return Driver.GetBodyFrame(); }
    const FMasterySignal& GetSignal() const { return Driver.GetSignal(); }

    /** Route this frame's pose and body motion through the template's declared rigs. */
    FEmbodimentDispatchResult ApplyToRig(const FCharacterTemplate& Template,
                                         IMelodyRigSink* Live2DSink,
                                         IFacialCurveSink* CurveSink,
                                         IBodySkeletonSink* SkeletonSink) const;

private:
    void ApplyConfig();

    FMasteryEmbodimentDriver Driver;
};
