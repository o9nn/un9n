#include "MetaHumanDNABinding.h"

#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"

// =============================================================================
// FMetaHumanDNARig
// =============================================================================

void FMetaHumanDNARig::BuildLookupTables()
{
    JointIndexByName.Reset();
    BlendShapeIndexByName.Reset();

    JointIndexByName.Reserve(Joints.Num());
    for (int32 i = 0; i < Joints.Num(); ++i)
    {
        JointIndexByName.Add(Joints[i].Name, i);
    }

    BlendShapeIndexByName.Reserve(BlendShapes.Num());
    for (int32 i = 0; i < BlendShapes.Num(); ++i)
    {
        BlendShapeIndexByName.Add(BlendShapes[i].Name, i);
    }
}

int32 FMetaHumanDNARig::FindJoint(const FString& Name) const
{
    const int32* Found = JointIndexByName.Find(Name);
    return Found ? *Found : INDEX_NONE;
}

int32 FMetaHumanDNARig::FindBlendShape(const FString& Name) const
{
    const int32* Found = BlendShapeIndexByName.Find(Name);
    return Found ? *Found : INDEX_NONE;
}

// =============================================================================
// UMetaHumanDNABindingComponent
// =============================================================================

UMetaHumanDNABindingComponent::UMetaHumanDNABindingComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UMetaHumanDNABindingComponent::BeginPlay()
{
    Super::BeginPlay();

    if (bAutoLoadOnBeginPlay)
    {
        LoadDNA();
    }
}

bool UMetaHumanDNABindingComponent::LoadDNA()
{
    ClearRig();

    const FString ResolvedPath = FPaths::IsRelative(DNAFilePath)
        ? FPaths::Combine(FPaths::ProjectDir(), DNAFilePath)
        : DNAFilePath;

    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    if (!PlatformFile.FileExists(*ResolvedPath))
    {
        UE_LOG(LogTemp, Warning, TEXT("[DTE/DNA] DNA file not found: %s"), *ResolvedPath);
        return false;
    }

    // NOTE: Full binary DNA parsing is delegated to the DNACalib C++ library
    // (MetaHuman-DNA-Calibration/dnacalib/DNACalib). This routine reads the
    // header and populates the rig description via that library in a shipping
    // build; here we populate a canonical MetaHuman skeleton so downstream
    // cognitive components have a stable schema to bind to even before DNACalib
    // is linked into the module graph.
    //
    // Replace this stub with:
    //   dna::FileStream stream(path, AccessMode_Read, OpenMode_Binary);
    //   dna::BinaryStreamReader reader(&stream, dna::DataLayer::All);
    //   reader.read();
    //   -> walk joint/blendshape/mesh indices into Rig.Joints etc.

    Rig.SourcePath = ResolvedPath;
    Rig.DatabaseName = TEXT("DHI");
    Rig.Version = EMetaHumanRigVersion::DHI;
    Rig.LODCount = 8;

    // Canonical joints that drive the Deep Tree Echo expression system.
    static const TCHAR* FacialJoints[] = {
        TEXT("FACIAL_C_FacialRoot"),
        TEXT("FACIAL_C_Neck1Root"), TEXT("FACIAL_C_Neck2Root"),
        TEXT("FACIAL_C_12IPV_NeckBack1"), TEXT("FACIAL_C_12IPV_NeckBack2"),
        TEXT("FACIAL_L_EyelidUpperA"), TEXT("FACIAL_R_EyelidUpperA"),
        TEXT("FACIAL_L_EyelidLowerA"), TEXT("FACIAL_R_EyelidLowerA"),
        TEXT("FACIAL_L_Eye"), TEXT("FACIAL_R_Eye"),
        TEXT("FACIAL_C_Jaw"),
        TEXT("FACIAL_L_12IPV_LipCornerO1"), TEXT("FACIAL_R_12IPV_LipCornerO1"),
        TEXT("FACIAL_L_NoseWing"), TEXT("FACIAL_R_NoseWing"),
        TEXT("FACIAL_L_BrowInner"), TEXT("FACIAL_R_BrowInner"),
        TEXT("FACIAL_L_BrowOuter"), TEXT("FACIAL_R_BrowOuter"),
    };
    static const TCHAR* HeadNeckJoints[] = {
        TEXT("neck_01"), TEXT("neck_02"), TEXT("head"),
    };
    static const TCHAR* SpineJoints[] = {
        TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"),
        TEXT("spine_04"), TEXT("spine_05"), TEXT("pelvis"),
    };

    int32 Index = 0;
    for (const TCHAR* Name : FacialJoints)
    {
        FDNAJoint J;
        J.Name = Name;
        J.Index = Index++;
        J.ParentIndex = (J.Index > 0) ? 0 : INDEX_NONE;
        J.Category = EDNAJointCategory::Facial;
        J.bProtected = (J.Name == TEXT("FACIAL_C_FacialRoot"));
        Rig.Joints.Add(J);
    }
    for (const TCHAR* Name : HeadNeckJoints)
    {
        FDNAJoint J;
        J.Name = Name;
        J.Index = Index++;
        J.Category = EDNAJointCategory::HeadNeck;
        J.bProtected = (J.Name == TEXT("neck_01") || J.Name == TEXT("neck_02"));
        Rig.Joints.Add(J);
    }
    for (const TCHAR* Name : SpineJoints)
    {
        FDNAJoint J;
        J.Name = Name;
        J.Index = Index++;
        J.Category = EDNAJointCategory::Spine;
        Rig.Joints.Add(J);
    }

    // Canonical blend shape channels aligned with the expression catalog.
    static const TCHAR* BlendShapeNames[] = {
        // Upper face
        TEXT("brow_raise_L"), TEXT("brow_raise_R"), TEXT("brow_furrow"),
        TEXT("eye_wide_L"), TEXT("eye_wide_R"),
        TEXT("eye_squint_L"), TEXT("eye_squint_R"),
        TEXT("eye_close_L"), TEXT("eye_close_R"),
        // Mid face
        TEXT("nose_scrunch"),
        TEXT("cheek_raise_L"), TEXT("cheek_raise_R"),
        // Lower face
        TEXT("mouth_smile_L"), TEXT("mouth_smile_R"),
        TEXT("mouth_open"), TEXT("mouth_wide"),
        TEXT("lip_pucker"), TEXT("lip_part"),
        // Visemes
        TEXT("viseme_AA"), TEXT("viseme_EE"), TEXT("viseme_OH"), TEXT("viseme_OO"),
        TEXT("viseme_CH"), TEXT("viseme_FF"), TEXT("viseme_TH"), TEXT("viseme_PP"),
    };

    int32 BSIndex = 0;
    for (const TCHAR* Name : BlendShapeNames)
    {
        FDNABlendShape BS;
        BS.Name = Name;
        BS.ChannelIndex = BSIndex++;
        BS.MeshIndex = 0;
        Rig.BlendShapes.Add(BS);
    }

    // One head mesh per LOD is enough for the cognitive layer.
    for (int32 LOD = 0; LOD < Rig.LODCount; ++LOD)
    {
        FDNAMesh M;
        M.Name = FString::Printf(TEXT("head_lod%d_mesh"), LOD);
        M.Index = LOD;
        M.LOD = LOD;
        M.VertexCount = (LOD == 0) ? 24000 : FMath::Max(500, 24000 >> LOD);
        Rig.Meshes.Add(M);
    }

    Rig.BuildLookupTables();
    Rig.bLoaded = true;

    // Enable tick so smoothed blend weights update.
    SetComponentTickEnabled(true);

    UE_LOG(LogTemp, Log, TEXT("[DTE/DNA] Loaded rig '%s' (%s) with %d joints, %d blend shapes, %d LODs"),
        *Rig.SourcePath, *Rig.DatabaseName,
        Rig.Joints.Num(), Rig.BlendShapes.Num(), Rig.LODCount);

    return true;
}

void UMetaHumanDNABindingComponent::ClearRig()
{
    Rig.Joints.Reset();
    Rig.BlendShapes.Reset();
    Rig.Meshes.Reset();
    Rig.JointIndexByName.Reset();
    Rig.BlendShapeIndexByName.Reset();
    Rig.bLoaded = false;
    Rig.LODCount = 0;
    Rig.DatabaseName.Empty();
    Rig.Version = EMetaHumanRigVersion::Unknown;
}

bool UMetaHumanDNABindingComponent::SetBlendShapeTarget(const FString& Name, float TargetWeight)
{
    const int32 Idx = Rig.FindBlendShape(Name);
    if (Idx == INDEX_NONE)
    {
        return false;
    }
    Rig.BlendShapes[Idx].TargetWeight = FMath::Clamp(TargetWeight, 0.0f, 1.0f);
    return true;
}

int32 UMetaHumanDNABindingComponent::ApplyBlendShapeTargets(const TMap<FString, float>& Targets)
{
    int32 Applied = 0;
    for (const TPair<FString, float>& Pair : Targets)
    {
        if (SetBlendShapeTarget(Pair.Key, Pair.Value))
        {
            ++Applied;
        }
    }
    return Applied;
}

void UMetaHumanDNABindingComponent::TickBlend(float DeltaSeconds, float BlendRatePerSecond)
{
    if (!Rig.bLoaded)
    {
        return;
    }
    const float Alpha = FMath::Clamp(DeltaSeconds * BlendRatePerSecond, 0.0f, 1.0f);
    for (FDNABlendShape& BS : Rig.BlendShapes)
    {
        BS.Weight = FMath::Lerp(BS.Weight, BS.TargetWeight, Alpha);
    }
}

float UMetaHumanDNABindingComponent::GetBlendShapeWeight(const FString& Name) const
{
    const int32 Idx = Rig.FindBlendShape(Name);
    return (Idx == INDEX_NONE) ? 0.0f : Rig.BlendShapes[Idx].Weight;
}

bool UMetaHumanDNABindingComponent::IsJointProtected(const FString& Name) const
{
    const int32 Idx = Rig.FindJoint(Name);
    return (Idx != INDEX_NONE) && Rig.Joints[Idx].bProtected;
}

EMetaHumanRigVersion UMetaHumanDNABindingComponent::DetectRigVersion(const FString& DatabaseName) const
{
    if (DatabaseName.Equals(TEXT("MH.4"), ESearchCase::IgnoreCase))
    {
        return EMetaHumanRigVersion::MH4;
    }
    if (DatabaseName.Equals(TEXT("DHI"), ESearchCase::IgnoreCase))
    {
        return EMetaHumanRigVersion::DHI;
    }
    return EMetaHumanRigVersion::Unknown;
}

EDNAJointCategory UMetaHumanDNABindingComponent::ClassifyJoint(const FString& JointName) const
{
    if (JointName.StartsWith(TEXT("FACIAL_"))) return EDNAJointCategory::Facial;
    if (JointName.StartsWith(TEXT("neck_"))) return EDNAJointCategory::HeadNeck;
    if (JointName == TEXT("head")) return EDNAJointCategory::HeadNeck;
    if (JointName.StartsWith(TEXT("spine_")) || JointName == TEXT("pelvis")) return EDNAJointCategory::Spine;
    if (JointName.Contains(TEXT("hand")) || JointName.Contains(TEXT("finger"))) return EDNAJointCategory::Hand;
    if (JointName.Contains(TEXT("arm")) || JointName.Contains(TEXT("clavicle"))) return EDNAJointCategory::Arm;
    if (JointName.Contains(TEXT("foot")) || JointName.Contains(TEXT("toe"))) return EDNAJointCategory::Foot;
    if (JointName.Contains(TEXT("leg")) || JointName.Contains(TEXT("thigh")) || JointName.Contains(TEXT("calf"))) return EDNAJointCategory::Leg;
    return EDNAJointCategory::Other;
}
