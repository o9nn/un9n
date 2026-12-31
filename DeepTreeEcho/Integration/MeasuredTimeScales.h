// MeasuredTimeScales.h
// Deep Tree Echo mapped onto the time crystal neuron's nine temporal scales (Nanobrain Fig 6.14).
//
// Companion to DeepTreeEcho/TimeCrystal/, which adds a NEW nine-oscillator clock from the generated
// model. This file adds no clock: it records which EXISTING processes run at each scale, and how
// each period is known. (Keep the file names distinct: both directories are on the module's
// include path, so two headers with one name would shadow each other.)
//
//
//   Measured - a test runs the real code and times it.
//   Declared - the constant is read from the source, but the code is not run (it does not build
//              without Unreal). The test only checks that the constant still says this.
//
// A process belongs to a scale only if its period is within half an octave (a factor of 1.41) of
// it. Anything else has Scale = -1: it is real, but the nine scales do not cover it.
//
// The component names (AIS[3], Se-n, ...) are analogies chosen by function. Only the periods are
// tested; nothing here claims that the code is biologically equivalent.
//
// Tests: Tests/StandaloneMeasuredTimeScales.cpp (mastery processes, declared constants, structure)
//        Tests/EngineClockPeriods.cpp          (engine components, via Scripts/verify-engine-clocks.sh)

#pragma once

#include "CoreMinimal.h"

namespace MeasuredTimeScales
{
    constexpr int32 NumScales = 9;

    struct FScale { const TCHAR* Name; float Period; };

    inline const FScale* Scales()
    {
        static const FScale S[NumScales] =
        {
            { TEXT("ultra_fast"),  0.008f }, { TEXT("fast"),        0.026f }, { TEXT("medium_fast"), 0.052f },
            { TEXT("medium"),      0.11f  }, { TEXT("medium_slow"), 0.16f  }, { TEXT("slow"),        0.25f  },
            { TEXT("very_slow"),   0.33f  }, { TEXT("ultra_slow"),  0.5f   }, { TEXT("slowest"),     1.0f   },
        };
        return S;
    }

    /** Which third of the neuron: dendrite = input, soma = integration, axon = output. */
    enum class EDomain : uint8 { Dendrite, Soma, Axon };

    enum class EKind : uint8
    {
        Periodic,   // a strict clock: only these have a common recurrence
        Random,     // random events; Period is the mean gap between them
        Response    // happens when something triggers it; Period is its characteristic duration
    };

    enum class EEvidence : uint8 { Measured, Declared };

    struct FProcess
    {
        const TCHAR* Id;
        float Period;            // seconds, at neutral pose and default configuration
        int32 Scale;             // index into Scales(), or -1 when outside all nine
        const TCHAR* Component;  // neuron component, empty when Scale is -1
        EDomain Domain;
        EKind Kind;
        EEvidence Evidence;
        const TCHAR* Source;     // path under the repository root
        const TCHAR* Constant;   // Declared only: the exact source text that sets the period
    };

    /**
     * Nothing occupies ultra_fast. A 60 fps tick is 16.7 ms and an oscillation needs two samples
     * per period, so no per-frame process can express an 8 ms rhythm. OpenCogBridge has an 8 ms
     * level, but ticked every 16 ms it advances exactly two periods per tick and its phase never
     * visibly moves. Leaving the scale empty is the accurate answer.
     */
    inline const FProcess* Processes(int32& OutNum)
    {
        using D = EDomain; using K = EKind; using E = EEvidence;
        static const FProcess P[] =
        {
            // fast, 26 ms
            { TEXT("body_schema_sync"), 1.0f / 30.0f, 1, TEXT("Io-Ch"), D::Dendrite, K::Periodic, E::Declared,
              TEXT("DeepTreeEcho/4ECognition/DNABodySchemaBinding.h"), TEXT("float SyncRate = 30.0f;") },
            // medium_fast, 52 ms
            { TEXT("embodied_cognition_tick"), 0.05f, 2, TEXT("Me"), D::Dendrite, K::Periodic, E::Declared,
              TEXT("DeepTreeEcho/4ECognition/EmbodiedCognitionComponent.cpp"), TEXT("PrimaryComponentTick.TickInterval = 0.05f;") },
            { TEXT("blink_lid_close"), 0.07f, 2, TEXT("Ac"), D::Axon, K::Response, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            // medium, 0.11 s
            { TEXT("cognitive_step"), 0.1f, 3, TEXT("AIS[3]"), D::Soma, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Cognitive/CognitiveCycleManager.cpp"), TEXT("") },
            { TEXT("gaming_mastery_tick"), 0.1f, 3, TEXT("An-n"), D::Soma, K::Periodic, E::Declared,
              TEXT("Source/DeepTreeEcho/GamingMasterySystem.cpp"), TEXT("PrimaryComponentTick.TickInterval = 0.1f;") },
            // medium_slow, 0.16 s
            { TEXT("reaction_onset"), 0.16f, 4, TEXT("Se-n"), D::Dendrite, K::Response, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            // slow, 0.25 s
            { TEXT("provider_poll"), 0.25f, 5, TEXT("Ax-d"), D::Dendrite, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Providers/MasteryEmbodimentDriver.h"), TEXT("") },
            { TEXT("pose_smoothing_half_life"), 0.25f, 5, TEXT("Fi-lo"), D::Soma, K::Response, E::Measured,
              TEXT("DeepTreeEcho/Mastery/MasteryEmbodimentBinding.cpp"), TEXT("") },
            { TEXT("blink_duration"), 0.25f, 5, TEXT("Mu-p"), D::Axon, K::Response, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            // very_slow, 0.33 s: the three streams run 4 steps (120 degrees) apart, so this is how
            // long until the next stream reaches the step the last one was on
            { TEXT("stream_handoff"), 0.4f, 6, TEXT("Rh"), D::Soma, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Cognitive/CognitiveCycleManager.cpp"), TEXT("") },
            // ultra_slow, 0.5 s
            { TEXT("saccade_gap"), 1.0f / 2.15f, 7, TEXT("Au"), D::Axon, K::Random, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            { TEXT("goal_progress_update"), 0.5f, 7, TEXT("Gl"), D::Soma, K::Periodic, E::Declared,
              TEXT("DeepTreeEcho/Goals/HierarchicalGoalManager.h"), TEXT("float ProgressUpdateInterval = 0.5f;") },
            // slowest, 1 s
            { TEXT("neck_sway"), 1.0f / 1.13f, 8, TEXT("Me-Rh"), D::Axon, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            { TEXT("sys6_step"), 1.0f, 8, TEXT("Sy-c"), D::Soma, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Sys6/Sys6OperadEngine.cpp"), TEXT("") },
            { TEXT("cognitive_cycle"), 1.2f, 8, TEXT("Fi-lo"), D::Soma, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Cognitive/CognitiveCycleManager.cpp"), TEXT("") },

            // Slower than the neuron's slowest scale
            { TEXT("blink_gap"), 4.0f, -1, TEXT(""), D::Axon, K::Random, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            { TEXT("breath"), 60.0f / 14.0f, -1, TEXT(""), D::Axon, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Mastery/Backends/MasteryBackendBody.h"), TEXT("") },
            // DeepTreeEchoCore's 12-step cycle is ten times slower than CognitiveCycleManager's.
            { TEXT("core_cycle"), 12.0f, -1, TEXT(""), D::Soma, K::Periodic, E::Declared,
              TEXT("DeepTreeEcho/Core/DeepTreeEchoCore.h"), TEXT("float CycleDuration = 12.0f;") },
            { TEXT("sys6_cycle"), 30.0f, -1, TEXT(""), D::Soma, K::Periodic, E::Measured,
              TEXT("DeepTreeEcho/Sys6/Sys6OperadEngine.cpp"), TEXT("") },
        };
        OutNum = (int32)(sizeof(P) / sizeof(P[0]));
        return P;
    }

    inline const FProcess* Find(const FString& Id)
    {
        int32 N = 0;
        const FProcess* P = Processes(N);
        for (int32 i = 0; i < N; ++i) { if (FString(P[i].Id) == Id) return &P[i]; }
        return nullptr;
    }

    /** The scale a period belongs to: the nearest by ratio, or -1 if over half an octave away. */
    inline int32 ScaleOf(float Period)
    {
        int32 Best = -1;
        float BestRatio = 1.41421356f;
        for (int32 i = 0; i < NumScales; ++i)
        {
            const float S = Scales()[i].Period;
            const float Ratio = Period > S ? Period / S : S / Period;
            if (Ratio <= BestRatio) { BestRatio = Ratio; Best = i; }
        }
        return Best;
    }

    /** sys-n split: processes at 0.5 s and slower hold global state, faster ones do local work. */
    inline bool IsUniversal(const FProcess& P) { return P.Scale < 0 || P.Scale >= 7; }
}
