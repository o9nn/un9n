// EngineClockPeriods.cpp
// Times the real engine components in MeasuredTimeScales.h, and OpenCogBridge's 12-level clock.
//
// Not named Standalone*.cpp because it needs the engine stand-ins in the top-level StandaloneShim/,
// not the minimal shim the other harnesses use. Run it with Scripts/verify-engine-clocks.sh.

#include <cmath>
#include <cstdio>
#include <string>

#include "Cognitive/CognitiveCycleManager.cpp"
#include "Sys6/Sys6OperadEngine.cpp"
#include "Integration/OpenCogBridge.cpp"
#include "Integration/MeasuredTimeScales.h"

static int TestsFailed = 0;
static void Check(bool bCond, const std::string& Label)
{
    std::printf("  [%s] %s\n", bCond ? "PASS" : "FAIL", Label.c_str());
    if (!bCond) ++TestsFailed;
}
static void Timed(const char* Id, double Measured)
{
    const MeasuredTimeScales::FProcess* P = MeasuredTimeScales::Find(Id);
    char Buf[160];
    std::snprintf(Buf, sizeof(Buf), "%-16s table %.3f s, measured %.3f s", Id, P ? P->Period : -1.0f, Measured);
    Check(P && std::fabs(Measured / P->Period - 1.0) < 0.01, Buf);
}

int main()
{
    std::printf("=== Engine clocks: real components at 60 fps ===\n\n");
    const float Dt = 1.0f / 60.0f;

    {
        UCognitiveCycleManager C;
        C.BeginPlay();
        const EConsciousnessStream Streams[3] = { EConsciousnessStream::Perception, EConsciousnessStream::Action, EConsciousnessStream::Simulation };
        int Steps = 0, Arrivals = 0, Cycles = 0, Prev = C.CycleState.GlobalStep;
        const double Seconds = 1200.0;
        for (int i = 0; i < (int)(Seconds * 60.0); ++i)
        {
            C.TickComponent(Dt, LEVELTICK_All, nullptr);
            const int Now = C.CycleState.GlobalStep;
            if (Now == Prev) continue;
            ++Steps;
            for (EConsciousnessStream S : Streams) { if (C.GetStreamStep(S) == 1) ++Arrivals; }
            if (Now == 1) ++Cycles;
            Prev = Now;
        }
        Timed("cognitive_step", Seconds / Steps);
        Timed("stream_handoff", Seconds / Arrivals);
        Timed("cognitive_cycle", Seconds / Cycles);
    }
    {
        USys6OperadEngine E;
        int Steps = 0, Cycles = 0, Prev = E.State.GlobalStep;
        const double Seconds = 6000.0;
        for (int i = 0; i < (int)(Seconds * 60.0); ++i)
        {
            E.TickComponent(Dt, LEVELTICK_All, nullptr);
            const int Now = E.State.GlobalStep;
            if (Now == Prev) continue;
            ++Steps;
            if (Now == 1) ++Cycles;
            Prev = Now;
        }
        Timed("sys6_step", Seconds / Steps);
        Timed("sys6_cycle", Seconds / Cycles);
    }
    {
        // Every level at its own period. Ticked at 1 ms so even the 8 ms level can be seen.
        UOpenCogBridge B;
        int Done[12] = {}; float Prev[12] = {}; bool bBounded = true;
        const double Seconds = 600.0;
        for (int k = 0; k < (int)(Seconds * 1000.0); ++k)
        {
            B.TickTimeCrystal(0.001f);
            for (int i = 0; i < 12; ++i)
            {
                const float Ph = B.GetTimeCrystalPhase(i);
                bBounded = bBounded && Ph >= 0.0f && Ph < 1.0f;
                if (Ph < Prev[i]) ++Done[i];
                Prev[i] = Ph;
            }
        }
        double Worst = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double Nominal = 0.008 * (double)(1 << i);
            const double Expected = std::floor(Seconds / Nominal);
            Worst = std::fmax(Worst, std::fabs(Done[i] - Expected) / Expected);
        }
        std::printf("      OpenCog clock: worst error in completions over 10 min, %.2f%%\n", Worst * 100.0);
        Check(Worst < 0.03, "all 12 OpenCog levels complete at their documented periods");

        // At its real 16 ms tick the fast levels alias, but no phase may leave [0,1).
        UOpenCogBridge R;
        for (int k = 0; k < 37500; ++k)
        {
            R.TickTimeCrystal(0.016f);
            for (int i = 0; i < 12; ++i) { const float Ph = R.GetTimeCrystalPhase(i); bBounded = bBounded && Ph >= 0.0f && Ph < 1.0f; }
        }
        Check(bBounded, "no phase ever leaves [0, 1), including at the component's real 16 ms tick");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== EngineClocks=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
