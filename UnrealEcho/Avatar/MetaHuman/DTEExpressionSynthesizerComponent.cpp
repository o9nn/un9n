#include "DTEExpressionSynthesizerComponent.h"

#include "GameFramework/Actor.h"
#include "../../../DeepTreeEcho/Avatar/MetaHuman/MetaHumanDNABinding.h"

UDTEExpressionSynthesizerComponent::UDTEExpressionSynthesizerComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UDTEExpressionSynthesizerComponent::BeginPlay()
{
    Super::BeginPlay();
    SetExpression(EDTEExpressionID::Neutral);
}

void UDTEExpressionSynthesizerComponent::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (MicroExpressionTimer > 0.0f)
    {
        MicroExpressionTimer = FMath::Max(0.0f, MicroExpressionTimer - DeltaTime);

        // Linear fade of the micro overlay toward 0 as the timer runs out.
        if (UMetaHumanDNABindingComponent* DNA = FindDNABinding())
        {
            const float Fade = (MicroExpressionDuration > 0.0f)
                ? (MicroExpressionTimer / MicroExpressionDuration)
                : 0.0f;
            for (const TPair<FString, float>& Pair : MicroExpressionWeights)
            {
                DNA->SetBlendShapeTarget(Pair.Key, Pair.Value * Fade * BaseIntensity);
            }
            if (MicroExpressionTimer <= 0.0f)
            {
                // Snap back to the pure primary pose when the micro expires.
                FDTEExpressionPose Pose;
                if (UDTEExpressionCatalog::Get()->GetPose(CurrentExpression, Pose))
                {
                    PushPoseToDNA(Pose);
                }
                MicroExpressionWeights.Reset();
            }
        }
    }
}

void UDTEExpressionSynthesizerComponent::SetExpression(EDTEExpressionID NewExpression)
{
    const EDTEExpressionID Previous = CurrentExpression;
    CurrentExpression = NewExpression;

    FDTEExpressionPose Pose;
    if (!UDTEExpressionCatalog::Get()->GetPose(NewExpression, Pose))
    {
        return;
    }
    PushPoseToDNA(Pose);

    const EDTEMicroExpressionID Micro =
        UDTEExpressionCatalog::Get()->SuggestTransitionMicro(Previous, NewExpression);
    if (Micro != EDTEMicroExpressionID::None)
    {
        FireMicroExpression(Micro);
    }
}

void UDTEExpressionSynthesizerComponent::FireMicroExpression(EDTEMicroExpressionID Micro)
{
    MicroExpressionWeights = UDTEExpressionCatalog::Get()->GetMicroExpressionWeights(Micro);
    MicroExpressionTimer = MicroExpressionDuration;

    if (UMetaHumanDNABindingComponent* DNA = FindDNABinding())
    {
        for (const TPair<FString, float>& Pair : MicroExpressionWeights)
        {
            // Additive overlay - combine with current primary pose weight.
            const float Base = DNA->GetBlendShapeWeight(Pair.Key);
            const float Combined = FMath::Clamp(Base + Pair.Value * BaseIntensity, 0.0f, 1.0f);
            DNA->SetBlendShapeTarget(Pair.Key, Combined);
        }
    }
}

void UDTEExpressionSynthesizerComponent::OnCognitiveMoodChanged(EDTECognitiveMood Mood)
{
    SetExpression(MoodToExpression(Mood));
}

UMetaHumanDNABindingComponent* UDTEExpressionSynthesizerComponent::FindDNABinding() const
{
    if (AActor* Owner = GetOwner())
    {
        return Owner->FindComponentByClass<UMetaHumanDNABindingComponent>();
    }
    return nullptr;
}

EDTEExpressionID UDTEExpressionSynthesizerComponent::MoodToExpression(EDTECognitiveMood Mood)
{
    switch (Mood)
    {
    case EDTECognitiveMood::Idle:         return EDTEExpressionID::Neutral;
    case EDTECognitiveMood::Perceiving:   return EDTEExpressionID::FOCUS_01_AlertGaze;
    case EDTECognitiveMood::Reflecting:   return EDTEExpressionID::WONDER_03_Contemplative;
    case EDTECognitiveMood::Engaging:     return EDTEExpressionID::JOY_03_GentleSmile;
    case EDTECognitiveMood::Discovering:  return EDTEExpressionID::WONDER_04_Discovery;
    case EDTECognitiveMood::CombatReady:  return EDTEExpressionID::ANIME_01_AlertCombat;
    case EDTECognitiveMood::Sneaking:     return EDTEExpressionID::FOCUS_03_SideGlance;
    default:                              return EDTEExpressionID::Neutral;
    }
}

void UDTEExpressionSynthesizerComponent::PushPoseToDNA(const FDTEExpressionPose& Pose)
{
    UMetaHumanDNABindingComponent* DNA = FindDNABinding();
    if (!DNA)
    {
        return;
    }

    // Zero out every blend shape first so the previous pose does not leak.
    for (const FDNABlendShape& BS : DNA->Rig.BlendShapes)
    {
        DNA->SetBlendShapeTarget(BS.Name, 0.0f);
    }

    // Apply the pose scaled by BaseIntensity.
    for (const TPair<FString, float>& Pair : Pose.BlendShapeWeights)
    {
        DNA->SetBlendShapeTarget(Pair.Key, FMath::Clamp(Pair.Value * BaseIntensity * Pose.Intensity, 0.0f, 1.0f));
    }
}
