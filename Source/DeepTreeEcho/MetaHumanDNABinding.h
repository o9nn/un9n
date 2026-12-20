#pragma once

/**
 * MetaHuman DNA Binding - Deep Tree Echo Avatar
 *
 * Bridges MetaHuman DNA files with Deep Tree Echo's 4E embodied cognition system.
 * Loads DNA definitions and translates them into body schema state, blend shape
 * capability space, and sensorimotor action primitives for the cognitive core.
 *
 * Pipeline:
 *   DNA File (.dna, binary)
 *     -> BinaryStreamReader (MetaHuman-DNA-Calibration)
 *     -> FMetaHumanDNARig (this file)
 *     -> FBodySchema (DeepTreeEcho/4ECognition)
 *     -> UEmbodiedCognitionComponent (runtime)
 */

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MetaHumanDNABinding.generated.h"

/** Which generation of MetaHuman rig this DNA uses */
UENUM(BlueprintType)
enum class EMetaHumanRigVersion : uint8
{
    Unknown     UMETA(DisplayName = "Unknown"),
    DHI         UMETA(DisplayName = "DHI (Classic / Pre-2023)"),
    MH4         UMETA(DisplayName = "MH.4 (MHC 2023+)")
};

/** Joint categories relevant for embodied cognition mapping */
UENUM(BlueprintType)
enum class EDNAJointCategory : uint8
{
    Facial          UMETA(DisplayName = "Facial"),
    HeadNeck        UMETA(DisplayName = "Head/Neck"),
    Spine           UMETA(DisplayName = "Spine"),
    Arm             UMETA(DisplayName = "Arm"),
    Hand            UMETA(DisplayName = "Hand"),
    Leg             UMETA(DisplayName = "Leg"),
    Foot            UMETA(DisplayName = "Foot"),
    Other           UMETA(DisplayName = "Other")
};

/** A single DNA joint resolved to runtime data */
USTRUCT(BlueprintType)
struct FDNAJoint
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    int32 Index = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    int32 ParentIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    EDNAJointCategory Category = EDNAJointCategory::Other;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    FVector NeutralTranslation = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    FRotator NeutralRotation = FRotator::ZeroRotator;

    /** Protected: do not remove/rename (used for head-body connection) */
    UPROPERTY(BlueprintReadOnly, Category = "DNA|Joint")
    bool bProtected = false;
};

/** A single blend shape target */
USTRUCT(BlueprintType)
struct FDNABlendShape
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "DNA|BlendShape")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|BlendShape")
    int32 ChannelIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|BlendShape")
    int32 MeshIndex = INDEX_NONE;

    /** Current weight 0..1 as driven by cognitive state */
    UPROPERTY(BlueprintReadWrite, Category = "DNA|BlendShape")
    float Weight = 0.0f;

    /** Target weight the state machine is blending toward */
    UPROPERTY(BlueprintReadWrite, Category = "DNA|BlendShape")
    float TargetWeight = 0.0f;
};

/** Mesh descriptor */
USTRUCT(BlueprintType)
struct FDNAMesh
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Mesh")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Mesh")
    int32 Index = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Mesh")
    int32 VertexCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "DNA|Mesh")
    int32 LOD = 0;
};

/**
 * Resolved MetaHuman DNA rig - the runtime projection of a .dna file.
 * This is the structure Deep Tree Echo components read from.
 */
USTRUCT(BlueprintType)
struct FMetaHumanDNARig
{
    GENERATED_BODY()

    /** Source DNA file path (relative to project) */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    FString SourcePath;

    /** Database name reported by the DNA (e.g. "DHI" or "MH.4") */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    FString DatabaseName;

    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    EMetaHumanRigVersion Version = EMetaHumanRigVersion::Unknown;

    /** All joints, parent-first order */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    TArray<FDNAJoint> Joints;

    /** All blend shape channels */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    TArray<FDNABlendShape> BlendShapes;

    /** All meshes across all LODs */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    TArray<FDNAMesh> Meshes;

    /** Number of LODs available */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    int32 LODCount = 0;

    /** True after a successful Load() */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    bool bLoaded = false;

    /** Name -> index lookup for joints (populated by Load) */
    TMap<FString, int32> JointIndexByName;

    /** Name -> index lookup for blend shapes */
    TMap<FString, int32> BlendShapeIndexByName;

    /** Rebuild the name->index maps */
    void BuildLookupTables();

    /** Resolve a joint index by name, INDEX_NONE if not found */
    int32 FindJoint(const FString& Name) const;

    /** Resolve a blend shape index by name, INDEX_NONE if not found */
    int32 FindBlendShape(const FString& Name) const;
};

/**
 * Component that loads a MetaHuman DNA file and exposes it to the cognitive
 * core and avatar actor. Attach to an actor; set DNAFilePath; call LoadDNA().
 */
UCLASS(ClassGroup = (DeepTreeEcho), meta = (BlueprintSpawnableComponent))
class UMetaHumanDNABindingComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UMetaHumanDNABindingComponent();

    /** Project-relative or absolute path to the .dna file */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DNA")
    FString DNAFilePath = TEXT("MetaHuman-DNA-Calibration/data/dna_files/Ada.dna");

    /** If true, LoadDNA() is called in BeginPlay */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DNA")
    bool bAutoLoadOnBeginPlay = true;

    /** The resolved rig (populated after LoadDNA) */
    UPROPERTY(BlueprintReadOnly, Category = "DNA")
    FMetaHumanDNARig Rig;

    /** Load the DNA file into Rig. Returns true on success. */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    bool LoadDNA();

    /** Clear the loaded rig. */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    void ClearRig();

    /** Set a blend shape target weight by name. */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    bool SetBlendShapeTarget(const FString& Name, float TargetWeight);

    /** Batch-apply blend shape targets from an id -> weight map. */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    int32 ApplyBlendShapeTargets(const TMap<FString, float>& Targets);

    /** Smooth-blend current weights toward targets. Call every tick. */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    void TickBlend(float DeltaSeconds, float BlendRatePerSecond = 4.0f);

    /** Get current (interpolated) weight for a blend shape, 0 if not found. */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    float GetBlendShapeWeight(const FString& Name) const;

    /** True iff the named joint exists and is in the protected list (neck_01, neck_02, FACIAL_C_FacialRoot). */
    UFUNCTION(BlueprintCallable, Category = "DNA")
    bool IsJointProtected(const FString& Name) const;

protected:
    virtual void BeginPlay() override;

private:
    /** Parse the DNA file header to detect the rig version. */
    EMetaHumanRigVersion DetectRigVersion(const FString& DatabaseName) const;

    /** Classify a joint by its name (facial, head/neck, spine, limb, ...). */
    EDNAJointCategory ClassifyJoint(const FString& JointName) const;
};
