#include "MetaHumanDTEAvatar.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "../../../DeepTreeEcho/Avatar/MetaHuman/MetaHumanDNABinding.h"
#include "../../../DeepTreeEcho/4ECognition/EmbodiedCognitionComponent.h"

#include "DTECrystalWingComponent.h"
#include "DTEBioluminescenceComponent.h"
#include "DTEExpressionSynthesizerComponent.h"
#include "../../Animation/MetaHuman/DTEPoseStateMachineComponent.h"

AMetaHumanDTEAvatar::AMetaHumanDTEAvatar()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    // Face mesh - the MetaHuman DNA-driven skeletal mesh
    FaceMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FaceMesh"));
    FaceMesh->SetupAttachment(GetMesh(), TEXT("head"));
    FaceMesh->SetReceivesDecals(false);
    FaceMesh->bEnableUpdateRateOptimizations = true;
    FaceMesh->SetVisibility(true);

    // DNA binding
    DNABinding = CreateDefaultSubobject<UMetaHumanDNABindingComponent>(TEXT("DNABinding"));
    DNABinding->bAutoLoadOnBeginPlay = true;

    // Expression synthesizer
    ExpressionSynth = CreateDefaultSubobject<UDTEExpressionSynthesizerComponent>(TEXT("ExpressionSynth"));

    // Crystal angel wings
    Wings = CreateDefaultSubobject<UDTECrystalWingComponent>(TEXT("Wings"));
    Wings->SetupAttachment(GetMesh(), TEXT("spine_05"));

    // Bioluminescent face markings + tech LEDs
    Bioluminescence = CreateDefaultSubobject<UDTEBioluminescenceComponent>(TEXT("Bioluminescence"));

    // Pose state machine (idle / walk / sneak / combat / wing sweep)
    PoseStateMachine = CreateDefaultSubobject<UDTEPoseStateMachineComponent>(TEXT("PoseStateMachine"));

    // 4E embodiment
    Embodiment = CreateDefaultSubobject<UEmbodiedCognitionComponent>(TEXT("Embodiment"));

    // Default character movement tuned for the dual stealth/combat vibe of the videos.
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->MaxWalkSpeed = 180.0f;        // cautious walk from videosrc reference
        Move->MaxAcceleration = 1024.0f;
        Move->BrakingDecelerationWalking = 1024.0f;
        Move->bOrientRotationToMovement = true;
        Move->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
    }
}

void AMetaHumanDTEAvatar::BeginPlay()
{
    Super::BeginPlay();

    if (DNABinding)
    {
        DNABinding->DNAFilePath = DNAFile;
        DNABinding->LoadDNA();
    }

    ApplyPersona(InitialPersona);
    SetCognitiveMood(EDTECognitiveMood::Idle);
}

void AMetaHumanDTEAvatar::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // Smooth the DNA blend shape weights toward the latest targets written
    // by the expression synthesizer.
    if (DNABinding)
    {
        DNABinding->TickBlend(DeltaSeconds, 6.0f);
    }

    // Push current smoothed weights into the face mesh morph target curves.
    if (DNABinding && FaceMesh && DNABinding->Rig.bLoaded)
    {
        for (const FDNABlendShape& BS : DNABinding->Rig.BlendShapes)
        {
            FaceMesh->SetMorphTarget(FName(*BS.Name), BS.Weight, /*bRemoveZeroWeight*/ false);
        }
    }
}

void AMetaHumanDTEAvatar::SetPersona(EDTEAvatarPersona NewPersona)
{
    if (VisualState.Persona == NewPersona)
    {
        return;
    }
    VisualState.Persona = NewPersona;
    ApplyPersona(NewPersona);
}

void AMetaHumanDTEAvatar::SetCognitiveMood(EDTECognitiveMood NewMood)
{
    VisualState.Mood = NewMood;
    ApplyMoodToSubsystems(NewMood);
}

void AMetaHumanDTEAvatar::SetWingDeployment(float Value)
{
    VisualState.WingDeployment = FMath::Clamp(Value, 0.0f, 1.0f);
    if (Wings)
    {
        Wings->SetDeployment(VisualState.WingDeployment);
    }
}

void AMetaHumanDTEAvatar::TriggerWingSweep()
{
    if (Wings)
    {
        Wings->TriggerSweep();
    }
    if (PoseStateMachine)
    {
        PoseStateMachine->RequestPose(EDTEPoseState::WingSweep, 0.1f);
    }
}

FDTEAvatarVisualState AMetaHumanDTEAvatar::GetVisualState() const
{
    return VisualState;
}

void AMetaHumanDTEAvatar::ApplyPersona(EDTEAvatarPersona Persona)
{
    // Persona dictates aura color and bioluminescence baseline; the actual
    // material / groom asset swap happens in the character Blueprint via
    // OnPersonaChanged event.
    switch (Persona)
    {
    case EDTEAvatarPersona::PhotorealisticCyberpunk:
        VisualState.AuraColor = FLinearColor(0.33f, 0.80f, 1.00f); // cyan
        VisualState.BioluminescenceLevel = 0.45f;
        break;
    case EDTEAvatarPersona::AnimeCombat:
        VisualState.AuraColor = FLinearColor(1.00f, 0.20f, 0.65f); // magenta
        VisualState.BioluminescenceLevel = 0.70f;
        break;
    case EDTEAvatarPersona::PunkVariant:
        VisualState.AuraColor = FLinearColor(1.00f, 0.45f, 0.00f); // amber
        VisualState.BioluminescenceLevel = 0.55f;
        break;
    }

    if (Bioluminescence)
    {
        Bioluminescence->SetBaseLevel(VisualState.BioluminescenceLevel);
        Bioluminescence->SetTintColor(VisualState.AuraColor);
    }
    if (Wings)
    {
        Wings->SetTintColor(VisualState.AuraColor);
    }
}

void AMetaHumanDTEAvatar::ApplyMoodToSubsystems(EDTECognitiveMood Mood)
{
    if (ExpressionSynth)
    {
        ExpressionSynth->OnCognitiveMoodChanged(Mood);
    }

    if (PoseStateMachine)
    {
        switch (Mood)
        {
        case EDTECognitiveMood::Idle:         PoseStateMachine->RequestPose(EDTEPoseState::Idle);        break;
        case EDTECognitiveMood::Perceiving:   PoseStateMachine->RequestPose(EDTEPoseState::CautiousWalk); break;
        case EDTECognitiveMood::Reflecting:   PoseStateMachine->RequestPose(EDTEPoseState::Contemplate); break;
        case EDTECognitiveMood::Engaging:     PoseStateMachine->RequestPose(EDTEPoseState::Idle);        break;
        case EDTECognitiveMood::Discovering:  PoseStateMachine->RequestPose(EDTEPoseState::CautiousWalk); break;
        case EDTECognitiveMood::CombatReady:  PoseStateMachine->RequestPose(EDTEPoseState::CombatReady); break;
        case EDTECognitiveMood::Sneaking:     PoseStateMachine->RequestPose(EDTEPoseState::StealthSneak); break;
        }
    }

    if (Bioluminescence)
    {
        // Combat / discovery brighten the markings; sneaking dims them.
        float Modifier = 1.0f;
        switch (Mood)
        {
        case EDTECognitiveMood::Sneaking:    Modifier = 0.3f; break;
        case EDTECognitiveMood::CombatReady: Modifier = 1.6f; break;
        case EDTECognitiveMood::Discovering: Modifier = 1.3f; break;
        case EDTECognitiveMood::Reflecting:  Modifier = 0.7f; break;
        default:                             Modifier = 1.0f; break;
        }
        Bioluminescence->SetIntensityMultiplier(Modifier);
    }
}
