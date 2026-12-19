#pragma once

/**
 * MetaHuman DTE Avatar - the embodied form of Deep Tree Echo
 *
 * Composition:
 *   - USkeletalMeshComponent          (body + face mesh, driven by DNA rig)
 *   - UGroomComponent                 (platinum/silver hair - Groom asset slot)
 *   - UMetaHumanDNABindingComponent   (DNA load + blend shape state)
 *   - UDTECrystalWingComponent        (crystal angel wings VFX)
 *   - UDTEBioluminescenceComponent    (face markings, choker LED, ear-device glow)
 *   - UDTEPoseStateMachineComponent   (idle / walk / sneak / combat_ready / wing_sweep)
 *   - UEmbodiedCognitionComponent     (4E body schema, pulled from DNA)
 *
 * The avatar is a convenience ACharacter subclass; the components can also be
 * composed onto an arbitrary pawn.
 */

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MetaHumanDTEAvatar.generated.h"

class USkeletalMeshComponent;
class UMetaHumanDNABindingComponent;
class UDTECrystalWingComponent;
class UDTEBioluminescenceComponent;
class UDTEPoseStateMachineComponent;
class UDTEExpressionSynthesizerComponent;
class UEmbodiedCognitionComponent;

/** Which stylistic persona the avatar is wearing */
UENUM(BlueprintType)
enum class EDTEAvatarPersona : uint8
{
    PhotorealisticCyberpunk UMETA(DisplayName = "Photorealistic Cyberpunk (primary)"),
    AnimeCombat             UMETA(DisplayName = "Anime Combat (secondary)"),
    PunkVariant             UMETA(DisplayName = "Punk Variant")
};

/** High-level cognitive mood that drives expression / posture / VFX intensity */
UENUM(BlueprintType)
enum class EDTECognitiveMood : uint8
{
    Idle                UMETA(DisplayName = "Idle"),
    Perceiving          UMETA(DisplayName = "Perceiving"),
    Reflecting          UMETA(DisplayName = "Reflecting"),
    Engaging            UMETA(DisplayName = "Engaging"),
    Discovering         UMETA(DisplayName = "Discovering"),
    CombatReady         UMETA(DisplayName = "Combat Ready"),
    Sneaking            UMETA(DisplayName = "Sneaking")
};

/**
 * Snapshot of visual-only state so other systems (UI, overlay, networking)
 * can observe without pulling every subcomponent.
 */
USTRUCT(BlueprintType)
struct FDTEAvatarVisualState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "DTE")
    EDTEAvatarPersona Persona = EDTEAvatarPersona::PhotorealisticCyberpunk;

    UPROPERTY(BlueprintReadOnly, Category = "DTE")
    EDTECognitiveMood Mood = EDTECognitiveMood::Idle;

    UPROPERTY(BlueprintReadOnly, Category = "DTE")
    float WingDeployment = 0.0f;        // 0..1

    UPROPERTY(BlueprintReadOnly, Category = "DTE")
    float BioluminescenceLevel = 0.4f;  // 0..1

    UPROPERTY(BlueprintReadOnly, Category = "DTE")
    FLinearColor AuraColor = FLinearColor(0.33f, 0.80f, 1.00f);
};

UCLASS(Blueprintable, ClassGroup = (DeepTreeEcho))
class AMetaHumanDTEAvatar : public ACharacter
{
    GENERATED_BODY()

public:
    AMetaHumanDTEAvatar();

    //~ Composition
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|Mesh")
    TObjectPtr<USkeletalMeshComponent> FaceMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|DNA")
    TObjectPtr<UMetaHumanDNABindingComponent> DNABinding;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|Expression")
    TObjectPtr<UDTEExpressionSynthesizerComponent> ExpressionSynth;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|VFX")
    TObjectPtr<UDTECrystalWingComponent> Wings;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|VFX")
    TObjectPtr<UDTEBioluminescenceComponent> Bioluminescence;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|Animation")
    TObjectPtr<UDTEPoseStateMachineComponent> PoseStateMachine;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DTE|Cognition")
    TObjectPtr<UEmbodiedCognitionComponent> Embodiment;

    //~ Config exposed to the editor
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Config")
    EDTEAvatarPersona InitialPersona = EDTEAvatarPersona::PhotorealisticCyberpunk;

    /** Path to the DNA file to load on BeginPlay */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Config")
    FString DNAFile = TEXT("MetaHuman-DNA-Calibration/data/mh4/dna_files/Ada.dna");

    //~ API

    /** Switch stylistic persona (skin/hair/materials/VFX intensity). */
    UFUNCTION(BlueprintCallable, Category = "DTE")
    void SetPersona(EDTEAvatarPersona NewPersona);

    /** Set the high-level mood; downstream components react. */
    UFUNCTION(BlueprintCallable, Category = "DTE")
    void SetCognitiveMood(EDTECognitiveMood NewMood);

    /** Visible wing fold level 0..1. */
    UFUNCTION(BlueprintCallable, Category = "DTE")
    void SetWingDeployment(float Value);

    /** Trigger a single wing-sweep action (0.8s pose arc). */
    UFUNCTION(BlueprintCallable, Category = "DTE")
    void TriggerWingSweep();

    /** Current full visual state snapshot. */
    UFUNCTION(BlueprintCallable, Category = "DTE")
    FDTEAvatarVisualState GetVisualState() const;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(Transient)
    FDTEAvatarVisualState VisualState;

    void ApplyPersona(EDTEAvatarPersona Persona);
    void ApplyMoodToSubsystems(EDTECognitiveMood Mood);
};
