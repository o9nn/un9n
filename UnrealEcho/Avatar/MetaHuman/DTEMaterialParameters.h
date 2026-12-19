#pragma once

/**
 * DTE Material Parameter Names
 *
 * Single source of truth for the material parameter collection used by the
 * Deep Tree Echo avatar. Keep in sync with the MPC asset referenced from
 * UDTEBioluminescenceComponent::ParameterCollection and the material graphs
 * for M_DTE_Skin / M_DTE_Hair / M_DTE_Eye / M_DTE_Choker / M_DTE_Wing.
 *
 * Scalars (0..2 range unless noted):
 *   DTE_FaceMarkings     - Cyan teardrop + cheek mark emissive
 *   DTE_ChokerLED        - Collar LED emissive
 *   DTE_EarDevice        - Amber ear-device emissive
 *   DTE_HairRim          - Mint rim-glow on hair
 *   DTE_WingShimmer      - 0..1 crystal shimmer on wing membrane
 *   DTE_WingRibbonIntensity
 *   DTE_WingShardShedRate
 *   DTE_WingShockwaveAlpha
 *   DTE_WingImpactFlash
 *   DTE_WingHeatDistortion
 *   DTE_GlitchStrength   - 0..1 chaotic variant modulation
 *   DTE_BlushStrength    - 0..1 cheek blush for charm/joy states
 *
 * Vectors:
 *   DTE_EmissiveTint     - Base tint applied to all emissive channels
 *   DTE_AuraColor        - Aura particle color
 *   DTE_HairTint         - Base hair color (platinum / lavender / rainbow)
 *   DTE_EyeColor         - Iris base color
 */

#include "CoreMinimal.h"

namespace DTE::MaterialParams
{
    // Scalar parameters
    inline const FName FaceMarkings       (TEXT("DTE_FaceMarkings"));
    inline const FName ChokerLED          (TEXT("DTE_ChokerLED"));
    inline const FName EarDevice          (TEXT("DTE_EarDevice"));
    inline const FName HairRim            (TEXT("DTE_HairRim"));
    inline const FName WingShimmer        (TEXT("DTE_WingShimmer"));
    inline const FName WingRibbonIntensity(TEXT("DTE_WingRibbonIntensity"));
    inline const FName WingShardShedRate  (TEXT("DTE_WingShardShedRate"));
    inline const FName WingShockwaveAlpha (TEXT("DTE_WingShockwaveAlpha"));
    inline const FName WingImpactFlash    (TEXT("DTE_WingImpactFlash"));
    inline const FName WingHeatDistortion (TEXT("DTE_WingHeatDistortion"));
    inline const FName GlitchStrength     (TEXT("DTE_GlitchStrength"));
    inline const FName BlushStrength      (TEXT("DTE_BlushStrength"));

    // Vector parameters
    inline const FName EmissiveTint       (TEXT("DTE_EmissiveTint"));
    inline const FName AuraColor          (TEXT("DTE_AuraColor"));
    inline const FName HairTint           (TEXT("DTE_HairTint"));
    inline const FName EyeColor           (TEXT("DTE_EyeColor"));
}
