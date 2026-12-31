// StandaloneMeasuredTimeScales.cpp
// Does each process in MeasuredTimeScales.h really run at the period the table gives it?
//
// Mastery processes are timed by running the real driver and binding. Processes whose code does
// not build standalone are Declared, and only their source constant is checked. The engine clocks
// (cognitive cycle, Sys6, OpenCog) are timed in EngineClockPeriods.cpp.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "../MeasuredTimeScales.h"
#include "../../Mastery/Providers/MasteryEmbodimentDriver.h"
#include "../../Mastery/MasteryEmbodimentBinding.cpp"

namespace
{
int TestsFailed = 0;
void Check(bool bCond, const std::string& Label)
{
    std::printf("  [%s] %s\n", bCond ? "PASS" : "FAIL", Label.c_str());
    if (!bCond) ++TestsFailed;
}

using namespace MeasuredTimeScales;

/** Processes timed by EngineClockPeriods.cpp instead of here. */
const std::set<std::string> EngineTimed = { "cognitive_step", "stream_handoff", "cognitive_cycle", "sys6_step", "sys6_cycle" };
std::set<std::string> TimedHere;

void Timed(const char* Id, float Measured, float Tolerance)
{
    TimedHere.insert(Id);
    const FProcess* P = Find(Id);
    char Buf[160];
    std::snprintf(Buf, sizeof(Buf), "%-26s table %.3f s, measured %.3f s", Id, P ? P->Period : -1.0f, Measured);
    Check(P != nullptr && P->Evidence == EEvidence::Measured && std::fabs(Measured / P->Period - 1.0f) <= Tolerance, Buf);
}

/** Mean time between upward zero crossings of a zero-mean signal. */
template <typename F> float OscillationPeriod(F&& Sample, float Seconds, float Dt)
{
    float Prev = Sample(), First = -1.0f, Last = 0.0f; int Count = 0;
    for (float T = Dt; T < Seconds; T += Dt)
    {
        const float V = Sample();
        if (Prev < 0.0f && V >= 0.0f) { if (First < 0.0f) First = T; else ++Count; Last = T; }
        Prev = V;
    }
    return Count > 0 ? (Last - First) / Count : -1.0f;
}

std::string RepoFile(const char* Path)
{
    std::string Here = __FILE__;
    const std::string Tail = "DeepTreeEcho/Integration/Tests/StandaloneMeasuredTimeScales.cpp";
    const size_t At = Here.rfind(Tail);
    std::ifstream In((At == std::string::npos ? std::string("../../../") : Here.substr(0, At)) + Path);
    return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
}
} // namespace

int main()
{
    std::printf("=== Time crystal neuron: does Deep Tree Echo run at the periods claimed? ===\n\n");
    const float Dt = 1.0f / 240.0f;   // finer than a frame, so timing error stays small
    int32 N = 0;
    const FProcess* P = Processes(N);
    FMasteryEmbodimentPose Neutral = FMasteryEmbodimentPose::Neutral();
    Neutral.ExpressionIntensity = 1.0f;

    std::printf("[1] mastery processes, timed by running them\n");
    {
        // Blink: lid close, whole blink, and the mean gap between blinks.
        MasteryBackendBody::FDriver D(5u);
        float Closing = 0.0f, Shut = 0.0f; int Blinks = 0; bool bReachedShut = false;
        const float Minutes = 60.0f;
        for (float T = 0.0f; T < Minutes * 60.0f; T += 0.004f)
        {
            const float C = D.Tick(Neutral, 0.004f).EyeClosure;
            if (D.BlinksStarted() != Blinks) { Blinks = D.BlinksStarted(); bReachedShut = false; }
            if (C > 0.0f) Shut += 0.004f;
            if (C >= 0.999f) bReachedShut = true;
            if (C > 0.0f && !bReachedShut) Closing += 0.004f;
        }
        Timed("blink_lid_close", Closing / Blinks, 0.10f);
        Timed("blink_duration", Shut / Blinks, 0.10f);
        Timed("blink_gap", Minutes * 60.0f / Blinks, 0.10f);
    }
    {
        MasteryBackendBody::FDriver D(9u);
        D.React(1.0f, Neutral);
        float T = 0.0f;
        while (D.ReactionsFired() == 0 && T < 2.0f) { D.Tick(Neutral, Dt); T += Dt; }
        Timed("reaction_onset", T, 0.05f);
    }
    {
        // A saccade is a jump, so count frames where the gaze changed.
        MasteryBackendBody::FDriver D(3u);
        float Yaw = 0.0f; int Jumps = 0; const float Seconds = 3600.0f;
        for (float T = 0.0f; T < Seconds; T += 0.004f)
        {
            const float Y = D.Tick(Neutral, 0.004f).EyeYaw;
            if (Y != Yaw) { ++Jumps; Yaw = Y; }
        }
        Timed("saccade_gap", Seconds / Jumps, 0.05f);
    }
    {
        MasteryBackendBody::FDriver D(7u);
        Timed("neck_sway", OscillationPeriod([&] { return D.Tick(Neutral, Dt).NeckPitch; }, 120.0f, Dt), 0.02f);
        // Breath is what the spine does beyond its posture spring.
        MasteryBackendBody::FDriver B(7u);
        Timed("breath", OscillationPeriod([&] { const FBodyMotionFrame& F = B.Tick(Neutral, Dt); return F.SpinePitch - F.PostureSpring; }, 300.0f, Dt), 0.02f);
    }
    {
        FMasteryEmbodimentDriver D;
        const TArray<FMasterySignal> None;
        int Polls = 0; const float Seconds = 60.0f;
        for (float T = 0.0f; T < Seconds; T += 1.0f / 60.0f)
        {
            const bool bPoll = D.ShouldPoll(1.0f / 60.0f);
            Polls += bPoll ? 1 : 0;
            D.Tick(1.0f / 60.0f, bPoll ? &None : nullptr);
        }
        Timed("provider_poll", Seconds / Polls, 0.02f);
    }
    {
        // Step the signal from unmeasured to measured; time the pose covering half the distance.
        FMasterySignal S;
        S.Competence = 1.0f; S.bCompetenceValid = true; S.EvidenceCount = 1000;
        const FMasteryPersonaProfile Persona;
        FMasteryBindingState State;
        const float From = MasteryEmbodimentBinding::EvaluateSmoothed(FMasterySignal(), Persona, State, Dt).MotionEconomy;
        const float To = MasteryEmbodimentBinding::Evaluate(S, Persona).MotionEconomy;
        float T = 0.0f, V = From;
        while (std::fabs(V - From) < 0.5f * std::fabs(To - From) && T < 5.0f)
        {
            V = MasteryEmbodimentBinding::EvaluateSmoothed(S, Persona, State, Dt).MotionEconomy;
            T += Dt;
        }
        Timed("pose_smoothing_half_life", T, 0.05f);
    }

    std::printf("\n[2] declared constants still say what the table says (code not run)\n");
    for (int32 i = 0; i < N; ++i)
    {
        if (P[i].Evidence != EEvidence::Declared) continue;
        const std::string Text = RepoFile(P[i].Source);
        Check(!Text.empty() && Text.find(P[i].Constant) != std::string::npos,
              std::string(P[i].Id) + ": \"" + P[i].Constant + "\"");
    }

    std::printf("\n[3] structure\n");
    {
        bool bScales = true, bBeyondIsSlower = true, bCovered = true;
        int PerScale[NumScales] = {}, Universal = 0, Domains[3] = {};
        std::set<std::string> Ids;
        for (int32 i = 0; i < N; ++i)
        {
            Ids.insert(P[i].Id);
            if (ScaleOf(P[i].Period) != P[i].Scale) { bScales = false; std::printf("      %s: table scale %d, nearest %d\n", P[i].Id, P[i].Scale, ScaleOf(P[i].Period)); }
            if (P[i].Scale >= 0) ++PerScale[P[i].Scale]; else if (P[i].Period < 1.0f) bBeyondIsSlower = false;
            if (P[i].Evidence == EEvidence::Measured && !TimedHere.count(P[i].Id) && !EngineTimed.count(P[i].Id)) { bCovered = false; std::printf("      %s is never timed\n", P[i].Id); }
            Universal += IsUniversal(P[i]) ? 1 : 0;
            ++Domains[(int)P[i].Domain];
        }
        for (int s = 0; s < NumScales; ++s) std::printf("      %-12s %.3f s  %d process(es)\n", Scales()[s].Name, Scales()[s].Period, PerScale[s]);
        std::printf("      universal %d, particular %d; dendrite %d, soma %d, axon %d\n", Universal, N - Universal, Domains[0], Domains[1], Domains[2]);
        Check((int32)Ids.size() == N, "ids are unique");
        Check(bScales, "every process sits on its nearest scale, or on none when over half an octave away");
        Check(bBeyondIsSlower, "everything outside the nine scales is slower than all of them");
        Check(bCovered, "every process marked Measured is timed by a test");
        bool bOthersFilled = true;
        for (int s = 1; s < NumScales; ++s) bOthersFilled = bOthersFilled && PerScale[s] > 0;
        Check(PerScale[0] == 0 && bOthersFilled, "eight of nine scales are occupied; 8 ms is empty (below what a 60 fps tick can express)");
        Check(Domains[0] > 0 && Domains[1] > 0 && Domains[2] > 0, "input, integration and output are all represented");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== MeasuredTimeScales=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
