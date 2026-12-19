#pragma once

/**
 * DTE Expression Synthesizer
 *
 * Converts a high-level cognitive mood or specific expression ID into
 * blend shape target weights on the DNA binding component.
 *
 * Mood -> primary pose selection (joy / wonder / contemplative / combat)
 * Target pose -> catalog lookup -> blend shape map
 * Transition -> suggest + fire microexpression
 */

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DTEExpressionCatalog.h"
#include "MetaHumanDTEAvatar.h"
#include "DTEExpressionSynthesizerComponent.generated.h"

class UMetaHumanDNABindingComponent;

UCLASS(ClassGroup = (DeepTreeEcho), meta = (BlueprintSpawnableComponent))
class UDTEExpressionSynthesizerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UDTEExpressionSynthesizerComponent();

    /** Lifetime of a fired microexpression (seconds). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Expression")
    float MicroExpressionDuration = 0.35f;

    /** Baseline intensity for all generated poses (0..1). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DTE|Expression")
    float BaseIntensity = 1.0f;

    /** The currently active primary expression. */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    EDTEExpressionID CurrentExpression = EDTEExpressionID::Neutral;

    /** Explicit expression request (overrides mood-driven selection). */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    void SetExpression(EDTEExpressionID NewExpression);

    /** Fire a short, additive microexpression. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    void FireMicroExpression(EDTEMicroExpressionID Micro);

    /** Called by the avatar when the cognitive mood changes. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    void OnCognitiveMoodChanged(EDTECognitiveMood Mood);

protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    /** Resolve dependent DNA binding on this actor. */
    UMetaHumanDNABindingComponent* FindDNABinding() const;

    /** Mood -> primary expression ID lookup. */
    static EDTEExpressionID MoodToExpression(EDTECognitiveMood Mood);

    /** Push a pose's weights (scaled by intensity) into the DNA binding. */
    void PushPoseToDNA(const FDTEExpressionPose& Pose);

    /** Remaining time for the active microexpression overlay. */
    float MicroExpressionTimer = 0.0f;

    /** Weights contributed by the active micro overlay (for TickComponent fade). */
    TMap<FString, float> MicroExpressionWeights;
};
