// EukaryoticCellComponent.h
// Puts the EukaryoticML cell on an actor: five homeostatic variables that recover toward rest,
// alarm and pathology detection, and two summary signals (Energy, Stress) for whatever wants an
// interoceptive reading of the body.
//
// THIS COMPONENT IS DELIBERATELY THIN. Every decision - thresholds, recovery, when a pathological
// state is active, the two rate equations - lives in EukaryoticML::FCell
// (DeepTreeEcho/EukaryoticML/EukaryoticCell.h) and is tested standalone in
// DeepTreeEcho/EukaryoticML/Tests/StandaloneEukaryoticCell.cpp. This file converts types and
// raises events. It is syntax-checked against StandaloneShim/ and run in the headless host
// (.claude/skills/run-deep-tree-echo-unreal), but has NOT been through a real UBT/UHT build.
//
// NOTHING FEEDS IT. The component holds the cell's state and lets it recover; it does not
// decide what disturbs the cell. Call Disturb / SetHomeostat / SetParameter / RaiseCondition
// from whatever models exertion, damage or load. UEmbodiedCognitionComponent, the natural
// consumer of Energy and Stress, is in the root DeepTreeEcho/ tree that UnrealBuildTool does not
// compile, so this component cannot reference it; wire the two in Blueprint.
//
// The contract's 30 API methods are not implemented. GetApiLatencySeconds reports their timing.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EukaryoticCell.h"
#include "EukaryoticCellComponent.generated.h"

UENUM(BlueprintType)
enum class EEukaryoticCellStatus : uint8
{
    Normal      UMETA(DisplayName = "Normal"),
    Alarm       UMETA(DisplayName = "Alarm"),
    Pathology   UMETA(DisplayName = "Pathology")
};

/** The five variables the cell holds near a resting value. */
UENUM(BlueprintType)
enum class EEukaryoticHomeostat : uint8
{
    Calcium     UMETA(DisplayName = "Cytoplasmic free calcium (nM)"),
    CyclicAmp   UMETA(DisplayName = "Cytoplasmic cAMP (nM)"),
    Ip3         UMETA(DisplayName = "Cytoplasmic IP3 (nM)"),
    AtpAdpRatio UMETA(DisplayName = "ATP/ADP ratio"),
    Ros         UMETA(DisplayName = "ROS (fraction of electron flow)")
};

UENUM(BlueprintType)
enum class EEukaryoticEnergyStatus : uint8
{
    Normal      UMETA(DisplayName = "Normal (0.85 and above)"),
    Stressed    UMETA(DisplayName = "Stressed (0.70 to 0.85)"),
    Critical    UMETA(DisplayName = "Critical (below 0.70)"),
    Invalid     UMETA(DisplayName = "Invalid input")
};

USTRUCT(BlueprintType)
struct FEukaryoticHomeostatReading
{
    GENERATED_BODY()

    /** The contract's name, e.g. cytoplasmic_free_calcium_nM. */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    FName Name;

    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    FString Unit;

    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float Value = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float Resting = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float AlarmThreshold = 0.0f;

    /** False for IP3, which the contract gives no pathology threshold. */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    bool bHasPathologyThreshold = false;

    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float PathologyThreshold = 0.0f;

    /** 0 at rest, 1 at the pathology (or alarm) threshold. */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float Excursion = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    EEukaryoticCellStatus Status = EEukaryoticCellStatus::Normal;
};

USTRUCT(BlueprintType)
struct FEukaryoticReactionRate
{
    GENERATED_BODY()

    /** In the units of the enzyme's Vmax: umol/min/mg. */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float Rate = 0.0f;

    /** 1 + sum([I]/Ki). */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float InhibitionFactor = 1.0f;

    /** Rate / Vmax. */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    float SaturationFraction = 0.0f;

    /** False for an unknown enzyme or inhibitor, or a negative concentration. */
    UPROPERTY(BlueprintReadOnly, Category = "EukaryoticML")
    bool bValid = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEukaryoticCellStatusChanged, EEukaryoticCellStatus, NewStatus);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEukaryoticPathologyChanged, FName, PathologyId, bool, bActive);

UCLASS(ClassGroup=(DeepTreeEcho), meta=(BlueprintSpawnableComponent))
class DEEPTREEECHO_API UEukaryoticCellComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UEukaryoticCellComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ---- Configuration ----------------------------------------------------------------------

    /** Scales recovery. 1 = each variable recovers on its own signal latency; 0 = no recovery. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "EukaryoticML", meta = (ClampMin = "0.0"))
    float RecoveryRate = 1.0f;

    // ---- Events -----------------------------------------------------------------------------

    /** The cell's worst status changed. */
    UPROPERTY(BlueprintAssignable, Category = "EukaryoticML|Events")
    FOnEukaryoticCellStatusChanged OnStatusChanged;

    /** A pathological state (e.g. mitochondrial_dysfunction) became active or cleared. */
    UPROPERTY(BlueprintAssignable, Category = "EukaryoticML|Events")
    FOnEukaryoticPathologyChanged OnPathologyChanged;

    // ---- Summary signals --------------------------------------------------------------------

    /** 1 at the resting ATP/ADP ratio, 0 at its pathology threshold. */
    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    float GetEnergy() const;

    /** The largest excursion among the five variables: 0 at rest, 1 at a threshold. */
    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    float GetStress() const;

    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    EEukaryoticCellStatus GetStatus() const;

    // ---- Homeostatic variables --------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    FEukaryoticHomeostatReading GetHomeostat(EEukaryoticHomeostat Variable) const;

    /** Set a variable outright. Negative values become 0. */
    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    void SetHomeostat(EEukaryoticHomeostat Variable, float Value);

    /** Move a variable by Delta; it then recovers toward rest. */
    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    void Disturb(EEukaryoticHomeostat Variable, float Delta);

    // ---- Organelle parameters ---------------------------------------------------------------

    /** Organelle is the contract's id ("mitochondria"; "er" is accepted). bFound is false if unknown. */
    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    float GetParameter(FName Organelle, FName Parameter, bool& bFound) const;

    /** Stores any finite value: ranges are reported by IsParameterInRange, not enforced. */
    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    bool SetParameter(FName Organelle, FName Parameter, float Value);

    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    bool IsParameterInRange(FName Organelle, FName Parameter) const;

    // ---- Pathological states ----------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    TArray<FName> GetActivePathologies() const;

    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    bool IsPathologyActive(FName PathologyId) const;

    /**
     * Raise or clear a condition the contract names without a parameter, by its exact text, e.g.
     * "cathepsin_deficiency". Returns false for unknown text or a trigger computed from state.
     */
    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    bool RaiseCondition(const FString& TriggerText, bool bActive);

    // ---- The contract's equations -----------------------------------------------------------

    /** Michaelis-Menten with competitive inhibition. Inhibitors not listed are taken as absent. */
    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    FEukaryoticReactionRate CalculateReactionRate(FName EnzymeId, float SubstrateUM,
                                                  const TMap<FName, float>& InhibitorsUM) const;

    /** ([ATP] + 0.5*[ADP]) / ([ATP] + [ADP] + [AMP]). */
    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    float CalculateEnergyCharge(float Atp, float Adp, float Amp, EEukaryoticEnergyStatus& OutStatus) const;

    /** Signal latency of one of the contract's API methods, or -1 if there is no such method. */
    UFUNCTION(BlueprintPure, Category = "EukaryoticML")
    float GetApiLatencySeconds(FName Module, FName Method) const;

    // ---- Control ----------------------------------------------------------------------------

    /** Every parameter at the contract's default, every variable at rest, no condition raised. */
    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    void ResetCell();

    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    void SetRecoveryRate(float Rate);

    /** Let the cell recover for DeltaSeconds. TickComponent calls this every frame. */
    UFUNCTION(BlueprintCallable, Category = "EukaryoticML")
    void AdvanceTime(float DeltaSeconds);

    // ---- Native surface ---------------------------------------------------------------------

    const EukaryoticML::FState& GetState() const { return Cell.GetState(); }

private:
    /** What the events compare against: the status and pathologies before a change. */
    struct FBefore
    {
        EukaryoticML::EStatus Worst = EukaryoticML::EStatus::Normal;
        bool bPathologyActive[EukaryoticMLData::NumPathologies] = {};
    };

    FBefore Snapshot() const;
    void BroadcastChanges(const FBefore& Before);
    void ApplyConfig();

    EukaryoticML::FCell Cell;
};
