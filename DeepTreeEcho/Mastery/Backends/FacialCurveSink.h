// FacialCurveSink.h
// The one interface every blendshape-style face rig is driven through.
//
// MetaHuman control curves, ARKit's 52 blendshapes and a bespoke rig's morph targets are all the
// same KIND of thing - named scalars in [0,1] - and differ only in vocabulary. The vocabulary is
// what goes wrong (a near-miss name is a silent no-op), and it is chosen by the character
// template's declared EFacialRigStandard, not by the sink's C++ type. So one sink interface, many
// vocabularies, and the dispatch in Character/CharacterRigDispatch.h picks which one is spoken.
//
// Live2D is deliberately NOT a curve sink: its parameters are signed, ranged per-parameter and
// shared with the body, which is a different contract (IMelodyRigSink).

#pragma once

#include "CoreMinimal.h"

class IFacialCurveSink
{
public:
    virtual ~IFacialCurveSink() = default;

    /** True if the rig exposes this curve / blendshape. */
    virtual bool HasCurve(const FString& CurveName) const = 0;

    /** Set a curve value, normally [0,1]. Only called after HasCurve() returns true. */
    virtual void SetCurve(const FString& CurveName, float Value) = 0;
};
