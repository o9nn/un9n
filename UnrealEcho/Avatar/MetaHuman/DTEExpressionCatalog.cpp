#include "DTEExpressionCatalog.h"

#include "UObject/Package.h"

namespace
{
    /** Convenience: build a pose by weight list. */
    FDTEExpressionPose MakePose(
        EDTEExpressionID ID,
        EDTEExpressionCategory Cat,
        const TCHAR* Name,
        std::initializer_list<TPair<const TCHAR*, float>> Weights,
        float BlendIn = 0.3f,
        float BlendOut = 0.3f)
    {
        FDTEExpressionPose Pose;
        Pose.ID = ID;
        Pose.Category = Cat;
        Pose.DisplayName = Name;
        Pose.BlendInSeconds = BlendIn;
        Pose.BlendOutSeconds = BlendOut;
        for (const TPair<const TCHAR*, float>& W : Weights)
        {
            Pose.BlendShapeWeights.Add(W.Key, W.Value);
        }
        return Pose;
    }

    static UDTEExpressionCatalog* GSharedCatalog = nullptr;
}

UDTEExpressionCatalog::UDTEExpressionCatalog()
{
    BuildCatalog();
}

UDTEExpressionCatalog* UDTEExpressionCatalog::Get()
{
    if (!GSharedCatalog)
    {
        GSharedCatalog = NewObject<UDTEExpressionCatalog>(
            GetTransientPackage(),
            UDTEExpressionCatalog::StaticClass(),
            TEXT("SharedDTEExpressionCatalog"),
            RF_Transient | RF_MarkAsRootSet);
    }
    return GSharedCatalog;
}

bool UDTEExpressionCatalog::GetPose(EDTEExpressionID ID, FDTEExpressionPose& OutPose) const
{
    if (const FDTEExpressionPose* Found = Poses.Find(static_cast<uint8>(ID)))
    {
        OutPose = *Found;
        return true;
    }
    return false;
}

TArray<FDTEExpressionPose> UDTEExpressionCatalog::GetPosesInCategory(EDTEExpressionCategory Category) const
{
    TArray<FDTEExpressionPose> Out;
    for (const TPair<uint8, FDTEExpressionPose>& Pair : Poses)
    {
        if (Pair.Value.Category == Category)
        {
            Out.Add(Pair.Value);
        }
    }
    return Out;
}

TMap<FString, float> UDTEExpressionCatalog::GetMicroExpressionWeights(EDTEMicroExpressionID ID) const
{
    TMap<FString, float> Out;
    switch (ID)
    {
    case EDTEMicroExpressionID::mEXP_01_UnilateralBrow:
        Out.Add(TEXT("brow_raise_L"), 0.6f);
        break;
    case EDTEMicroExpressionID::mEXP_02_LipCornerTwitch:
        Out.Add(TEXT("mouth_smile_L"), 0.25f);
        break;
    case EDTEMicroExpressionID::mEXP_03_NoseWrinkle:
        Out.Add(TEXT("nose_scrunch"), 0.35f);
        break;
    case EDTEMicroExpressionID::mEXP_04_EyelidFlutter:
        Out.Add(TEXT("eye_close_L"), 0.5f);
        Out.Add(TEXT("eye_close_R"), 0.5f);
        break;
    case EDTEMicroExpressionID::mEXP_05_LipPurse:
        Out.Add(TEXT("lip_pucker"), 0.4f);
        break;
    case EDTEMicroExpressionID::mEXP_06_JawSlack:
        Out.Add(TEXT("mouth_open"), 0.2f);
        break;
    case EDTEMicroExpressionID::mEXP_07_EyeDart:
        // Driven procedurally by the LookAt controller - no morph target.
        break;
    default:
        break;
    }
    return Out;
}

EDTEMicroExpressionID UDTEExpressionCatalog::SuggestTransitionMicro(
    EDTEExpressionID From, EDTEExpressionID To) const
{
    // Rules follow Part 5 of Analysis/expression_catalog.md "Dynamic Expression Blending".
    if (From == EDTEExpressionID::WONDER_03_Contemplative && To == EDTEExpressionID::WONDER_04_Discovery)
    {
        return EDTEMicroExpressionID::mEXP_01_UnilateralBrow;
    }
    if (From == EDTEExpressionID::Neutral && To == EDTEExpressionID::JOY_06_PlayfulGrin)
    {
        return EDTEMicroExpressionID::mEXP_02_LipCornerTwitch;
    }
    if (To == EDTEExpressionID::JOY_02_Laughing)
    {
        return EDTEMicroExpressionID::mEXP_03_NoseWrinkle;
    }
    if (From == EDTEExpressionID::JOY_04_DelightedSurprise)
    {
        return EDTEMicroExpressionID::mEXP_04_EyelidFlutter;
    }
    if (To == EDTEExpressionID::SPEAK_01_OpenVowel || To == EDTEExpressionID::SPEAK_03_Exclamation)
    {
        return EDTEMicroExpressionID::mEXP_05_LipPurse;
    }
    if (To == EDTEExpressionID::WONDER_01_Awe || To == EDTEExpressionID::WONDER_04_Discovery)
    {
        return EDTEMicroExpressionID::mEXP_06_JawSlack;
    }
    return EDTEMicroExpressionID::None;
}

TMap<FString, float> UDTEExpressionCatalog::BlendPoses(
    const TMap<FString, float>& A,
    const TMap<FString, float>& B,
    float Alpha)
{
    const float T = FMath::Clamp(Alpha, 0.0f, 1.0f);
    TMap<FString, float> Out;
    Out.Reserve(A.Num() + B.Num());
    for (const TPair<FString, float>& Pair : A)
    {
        Out.Add(Pair.Key, Pair.Value * (1.0f - T));
    }
    for (const TPair<FString, float>& Pair : B)
    {
        float* Existing = Out.Find(Pair.Key);
        const float Added = Pair.Value * T;
        if (Existing) { *Existing += Added; } else { Out.Add(Pair.Key, Added); }
    }
    for (TPair<FString, float>& Pair : Out)
    {
        Pair.Value = FMath::Clamp(Pair.Value, 0.0f, 1.0f);
    }
    return Out;
}

void UDTEExpressionCatalog::BuildCatalog()
{
    using C = EDTEExpressionCategory;
    using X = EDTEExpressionID;

    auto Add = [this](const FDTEExpressionPose& Pose)
    {
        Poses.Add(static_cast<uint8>(Pose.ID), Pose);
    };

    // Foundational
    Add(MakePose(X::Neutral, C::Foundational, TEXT("Neutral"), {}));

    // Joy spectrum
    Add(MakePose(X::JOY_01_BroadSmile, C::Joy, TEXT("Broad Smile"), {
        { TEXT("mouth_smile_L"), 1.0f }, { TEXT("mouth_smile_R"), 1.0f },
        { TEXT("mouth_wide"), 0.7f },
        { TEXT("cheek_raise_L"), 0.8f }, { TEXT("cheek_raise_R"), 0.8f },
        { TEXT("eye_squint_L"), 0.4f }, { TEXT("eye_squint_R"), 0.4f },
    }, 0.25f, 0.35f));

    Add(MakePose(X::JOY_02_Laughing, C::Joy, TEXT("Laughing"), {
        { TEXT("mouth_smile_L"), 1.0f }, { TEXT("mouth_smile_R"), 1.0f },
        { TEXT("mouth_open"), 0.6f }, { TEXT("mouth_wide"), 0.8f },
        { TEXT("cheek_raise_L"), 1.0f }, { TEXT("cheek_raise_R"), 1.0f },
        { TEXT("eye_squint_L"), 0.8f }, { TEXT("eye_squint_R"), 0.8f },
        { TEXT("nose_scrunch"), 0.4f },
    }, 0.2f, 0.4f));

    Add(MakePose(X::JOY_03_GentleSmile, C::Joy, TEXT("Gentle Smile"), {
        { TEXT("mouth_smile_L"), 0.4f }, { TEXT("mouth_smile_R"), 0.4f },
        { TEXT("cheek_raise_L"), 0.25f }, { TEXT("cheek_raise_R"), 0.25f },
    }, 0.4f, 0.5f));

    Add(MakePose(X::JOY_04_DelightedSurprise, C::Joy, TEXT("Delighted Surprise"), {
        { TEXT("mouth_smile_L"), 0.7f }, { TEXT("mouth_smile_R"), 0.7f },
        { TEXT("mouth_open"), 0.5f },
        { TEXT("eye_wide_L"), 0.7f }, { TEXT("eye_wide_R"), 0.7f },
        { TEXT("brow_raise_L"), 0.8f }, { TEXT("brow_raise_R"), 0.8f },
    }, 0.15f, 0.3f));

    Add(MakePose(X::JOY_05_Blissful, C::Serenity, TEXT("Blissful"), {
        { TEXT("mouth_smile_L"), 0.5f }, { TEXT("mouth_smile_R"), 0.5f },
        { TEXT("eye_close_L"), 1.0f }, { TEXT("eye_close_R"), 1.0f },
        { TEXT("cheek_raise_L"), 0.3f }, { TEXT("cheek_raise_R"), 0.3f },
    }, 0.6f, 0.8f));

    Add(MakePose(X::JOY_06_PlayfulGrin, C::Joy, TEXT("Playful Grin"), {
        { TEXT("mouth_smile_L"), 0.8f }, { TEXT("mouth_smile_R"), 0.4f },
        { TEXT("brow_raise_L"), 0.5f },
        { TEXT("cheek_raise_L"), 0.5f },
    }, 0.2f, 0.35f));

    // Wonder spectrum
    Add(MakePose(X::WONDER_01_Awe, C::Wonder, TEXT("Awe"), {
        { TEXT("lip_part"), 0.6f }, { TEXT("mouth_open"), 0.15f },
        { TEXT("eye_wide_L"), 0.8f }, { TEXT("eye_wide_R"), 0.8f },
        { TEXT("brow_raise_L"), 0.7f }, { TEXT("brow_raise_R"), 0.7f },
    }, 0.3f, 0.4f));

    Add(MakePose(X::WONDER_02_CuriousGaze, C::Wonder, TEXT("Curious Gaze"), {
        { TEXT("brow_raise_L"), 0.4f }, { TEXT("brow_raise_R"), 0.2f },
        { TEXT("lip_part"), 0.2f },
    }, 0.35f, 0.4f));

    Add(MakePose(X::WONDER_03_Contemplative, C::Wonder, TEXT("Contemplative"), {
        { TEXT("brow_furrow"), 0.15f },
        { TEXT("lip_pucker"), 0.1f },
    }, 0.5f, 0.6f));

    Add(MakePose(X::WONDER_04_Discovery, C::Wonder, TEXT("Discovery"), {
        { TEXT("mouth_open"), 0.3f }, { TEXT("lip_part"), 0.5f },
        { TEXT("eye_wide_L"), 0.9f }, { TEXT("eye_wide_R"), 0.9f },
        { TEXT("brow_raise_L"), 0.9f }, { TEXT("brow_raise_R"), 0.9f },
    }, 0.2f, 0.35f));

    // Speaking spectrum (viseme-anchored)
    Add(MakePose(X::SPEAK_01_OpenVowel, C::Speaking, TEXT("Open Vowel"), {
        { TEXT("viseme_AA"), 0.9f }, { TEXT("mouth_open"), 0.5f },
    }, 0.08f, 0.1f));

    Add(MakePose(X::SPEAK_02_ConsonantForm, C::Speaking, TEXT("Consonant Form"), {
        { TEXT("viseme_PP"), 0.7f }, { TEXT("lip_pucker"), 0.3f },
    }, 0.08f, 0.1f));

    Add(MakePose(X::SPEAK_03_Exclamation, C::Speaking, TEXT("Exclamation"), {
        { TEXT("mouth_open"), 0.8f }, { TEXT("viseme_AA"), 0.9f },
        { TEXT("brow_raise_L"), 0.6f }, { TEXT("brow_raise_R"), 0.6f },
    }, 0.1f, 0.15f));

    Add(MakePose(X::SPEAK_04_Sustained, C::Speaking, TEXT("Sustained"), {
        { TEXT("viseme_OH"), 0.6f }, { TEXT("mouth_open"), 0.3f },
    }, 0.1f, 0.15f));

    // Focus spectrum
    Add(MakePose(X::FOCUS_01_AlertGaze, C::Focus, TEXT("Alert Gaze"), {
        { TEXT("eye_wide_L"), 0.3f }, { TEXT("eye_wide_R"), 0.3f },
    }, 0.2f, 0.3f));

    Add(MakePose(X::FOCUS_02_UpwardAttention, C::Focus, TEXT("Upward Attention"), {
        { TEXT("brow_raise_L"), 0.4f }, { TEXT("brow_raise_R"), 0.4f },
        { TEXT("eye_wide_L"), 0.2f }, { TEXT("eye_wide_R"), 0.2f },
    }, 0.25f, 0.3f));

    Add(MakePose(X::FOCUS_03_SideGlance, C::Focus, TEXT("Side Glance"), {
        { TEXT("brow_raise_L"), 0.15f },
    }, 0.2f, 0.25f));

    // Playful variants
    Add(MakePose(X::PLAY_01_PursedKiss, C::Playful, TEXT("Pursed Kiss"), {
        { TEXT("lip_pucker"), 0.9f }, { TEXT("mouth_smile_L"), 0.2f }, { TEXT("mouth_smile_R"), 0.2f },
    }, 0.25f, 0.35f));

    Add(MakePose(X::PLAY_02_Wink, C::Playful, TEXT("Wink"), {
        { TEXT("eye_close_L"), 1.0f },
        { TEXT("mouth_smile_L"), 0.6f }, { TEXT("mouth_smile_R"), 0.4f },
        { TEXT("cheek_raise_L"), 0.4f },
    }, 0.1f, 0.2f));

    // Anime stylistic variants
    Add(MakePose(X::ANIME_01_AlertCombat, C::Anime, TEXT("Anime Alert"), {
        { TEXT("eye_wide_L"), 1.0f }, { TEXT("eye_wide_R"), 1.0f },
        { TEXT("mouth_open"), 0.3f }, { TEXT("brow_furrow"), 0.3f },
    }, 0.1f, 0.2f));

    Add(MakePose(X::ANIME_02_NeutralAnime, C::Anime, TEXT("Anime Neutral"), {
        { TEXT("eye_wide_L"), 0.4f }, { TEXT("eye_wide_R"), 0.4f },
    }, 0.3f, 0.4f));

    // Punk variants
    Add(MakePose(X::PUNK_ConfidentGrin, C::Punk, TEXT("Confident Grin"), {
        { TEXT("mouth_smile_L"), 0.6f }, { TEXT("mouth_smile_R"), 0.3f },
        { TEXT("brow_raise_L"), 0.3f },
    }, 0.2f, 0.3f));

    Add(MakePose(X::PUNK_Smirk, C::Punk, TEXT("Punk Smirk"), {
        { TEXT("mouth_smile_L"), 0.7f },
        { TEXT("brow_raise_R"), 0.4f },
        { TEXT("cheek_raise_L"), 0.3f },
    }, 0.2f, 0.3f));
}
