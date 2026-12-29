// MasteryEmbodimentBindingUnit.cpp
// Compiles the mastery embodiment binding into the DeepTreeEcho engine module.
//
// MasteryEmbodimentBinding::Evaluate / EvaluateSmoothed are DECLARED in
// DeepTreeEcho/Mastery/MasteryEmbodimentBinding.h and DEFINED in the .cpp beside it. That .cpp is
// outside Source/DeepTreeEcho/, so UnrealBuildTool never compiled it: any module code calling the
// binding - UMasteryEmbodimentComponent is the first - would have failed to link.
//
// It stays where it is (the standalone harnesses include it by relative path) and is pulled into
// this module translation unit instead. Its helpers sit inside namespace MasteryEmbodimentBinding
// so they cannot collide with other files when UBT merges translation units in a unity build.
// No other module file may include MasteryEmbodimentBinding.cpp, or its definitions would be
// emitted twice.

#include "CoreMinimal.h"
#include "MasteryEmbodimentBinding.cpp"
