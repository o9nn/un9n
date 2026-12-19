#pragma once

/**
 * Deep Tree Echo Expression Catalog
 *
 * Canonical mapping from the taxonomy in Analysis/expression_catalog.md to
 * MetaHuman DNA blend shape weights. The catalog is static data that any
 * Expression Synthesizer or Animation Blueprint can resolve against.
 *
 * Hierarchy:
 *   EDTEExpressionCategory  (Joy, Wonder, Speaking, Focus, Playful, ...)
 *     -> EDTEExpressionID   (specific pose, e.g. JOY_02_Laughing)
 *       -> FDTEExpressionPose (named blend shape weights)
 */

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "DTEExpressionCatalog.generated.h"

UENUM(BlueprintType)
enum class EDTEExpressionCategory : uint8
{
    Foundational    UMETA(DisplayName = "Foundational (neutral/breathing/blink)"),
    Joy             UMETA(DisplayName = "Joy / Happiness"),
    Wonder          UMETA(DisplayName = "Wonder / Curiosity"),
    Serenity        UMETA(DisplayName = "Serenity / Bliss"),
    Speaking        UMETA(DisplayName = "Speaking"),
    Focus           UMETA(DisplayName = "Attention / Focus"),
    Playful         UMETA(DisplayName = "Playfulness / Teasing"),
    Anime           UMETA(DisplayName = "Anime / Combat Variant"),
    Punk            UMETA(DisplayName = "Punk / Chaos Variant")
};

/**
 * Catalog IDs - mirror the IDs in Analysis/expression_catalog.md so that
 * document, video references, and runtime code share one vocabulary.
 */
UENUM(BlueprintType)
enum class EDTEExpressionID : uint8
{
    Neutral                 UMETA(DisplayName = "Neutral"),

    JOY_01_BroadSmile       UMETA(DisplayName = "JOY_01 Broad Smile"),
    JOY_02_Laughing         UMETA(DisplayName = "JOY_02 Laughing"),
    JOY_03_GentleSmile      UMETA(DisplayName = "JOY_03 Gentle Smile"),
    JOY_04_DelightedSurprise UMETA(DisplayName = "JOY_04 Delighted Surprise"),
    JOY_05_Blissful         UMETA(DisplayName = "JOY_05 Blissful"),
    JOY_06_PlayfulGrin      UMETA(DisplayName = "JOY_06 Playful Grin"),

    WONDER_01_Awe           UMETA(DisplayName = "WONDER_01 Awe"),
    WONDER_02_CuriousGaze   UMETA(DisplayName = "WONDER_02 Curious Gaze"),
    WONDER_03_Contemplative UMETA(DisplayName = "WONDER_03 Contemplative"),
    WONDER_04_Discovery     UMETA(DisplayName = "WONDER_04 Discovery"),

    SPEAK_01_OpenVowel      UMETA(DisplayName = "SPEAK_01 Open Vowel"),
    SPEAK_02_ConsonantForm  UMETA(DisplayName = "SPEAK_02 Consonant Form"),
    SPEAK_03_Exclamation    UMETA(DisplayName = "SPEAK_03 Exclamation"),
    SPEAK_04_Sustained      UMETA(DisplayName = "SPEAK_04 Sustained"),

    FOCUS_01_AlertGaze      UMETA(DisplayName = "FOCUS_01 Alert Gaze"),
    FOCUS_02_UpwardAttention UMETA(DisplayName = "FOCUS_02 Upward Attention"),
    FOCUS_03_SideGlance     UMETA(DisplayName = "FOCUS_03 Side Glance"),

    PLAY_01_PursedKiss      UMETA(DisplayName = "PLAY_01 Pursed Kiss"),
    PLAY_02_Wink            UMETA(DisplayName = "PLAY_02 Wink"),

    ANIME_01_AlertCombat    UMETA(DisplayName = "ANIME_01 Alert Combat"),
    ANIME_02_NeutralAnime   UMETA(DisplayName = "ANIME_02 Neutral Anime"),

    PUNK_ConfidentGrin      UMETA(DisplayName = "PUNK Confident Grin"),
    PUNK_Smirk              UMETA(DisplayName = "PUNK Smirk")
};

/**
 * Microexpression IDs - short, additive overlays fired at state transitions.
 */
UENUM(BlueprintType)
enum class EDTEMicroExpressionID : uint8
{
    None                    UMETA(DisplayName = "None"),
    mEXP_01_UnilateralBrow  UMETA(DisplayName = "Unilateral Brow Raise"),
    mEXP_02_LipCornerTwitch UMETA(DisplayName = "Lip Corner Twitch"),
    mEXP_03_NoseWrinkle     UMETA(DisplayName = "Nose Wrinkle"),
    mEXP_04_EyelidFlutter   UMETA(DisplayName = "Eyelid Flutter"),
    mEXP_05_LipPurse        UMETA(DisplayName = "Lip Purse"),
    mEXP_06_JawSlack        UMETA(DisplayName = "Jaw Slack"),
    mEXP_07_EyeDart         UMETA(DisplayName = "Eye Dart")
};

/**
 * A pose = a set of blend shape weights to drive on the DNA rig.
 */
USTRUCT(BlueprintType)
struct FDTEExpressionPose
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    EDTEExpressionID ID = EDTEExpressionID::Neutral;

    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    EDTEExpressionCategory Category = EDTEExpressionCategory::Foundational;

    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    FString DisplayName;

    /** blendshape name -> target weight (0..1) */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    TMap<FString, float> BlendShapeWeights;

    /** How long a cross-fade into this pose should take (seconds) */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    float BlendInSeconds = 0.3f;

    /** How long a cross-fade out should take */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    float BlendOutSeconds = 0.3f;

    /** Intensity cap applied to all weights (0..1) */
    UPROPERTY(BlueprintReadOnly, Category = "DTE|Expression")
    float Intensity = 1.0f;
};

/**
 * Static singleton for pose lookup. Call Get() to access.
 */
UCLASS(BlueprintType)
class UDTEExpressionCatalog : public UObject
{
    GENERATED_BODY()

public:
    UDTEExpressionCatalog();

    /** Access the shared, lazily-initialized catalog. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression", meta = (DisplayName = "Get Expression Catalog"))
    static UDTEExpressionCatalog* Get();

    /** Resolve a pose by ID. Returns true if found. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    bool GetPose(EDTEExpressionID ID, FDTEExpressionPose& OutPose) const;

    /** All poses in a category. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    TArray<FDTEExpressionPose> GetPosesInCategory(EDTEExpressionCategory Category) const;

    /** Resolve a microexpression to a sparse blend shape delta map. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    TMap<FString, float> GetMicroExpressionWeights(EDTEMicroExpressionID ID) const;

    /** Suggested microexpression to fire when transitioning From -> To. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    EDTEMicroExpressionID SuggestTransitionMicro(EDTEExpressionID From, EDTEExpressionID To) const;

    /** Blend two pose maps by alpha, returning merged weights. */
    UFUNCTION(BlueprintCallable, Category = "DTE|Expression")
    static TMap<FString, float> BlendPoses(
        const TMap<FString, float>& A,
        const TMap<FString, float>& B,
        float Alpha);

private:
    void BuildCatalog();

    UPROPERTY()
    TMap<uint8, FDTEExpressionPose> Poses;
};
