// StandaloneTimeCrystalNeuron.cpp
// Does the time crystal neuron keep the cognitive cycle's time correctly?
//
// Compiles the real TimeCrystalNeuron.h and the generated TimeCrystalNeuronData.h - no mirrored
// logic - and checks:
//
//   [1] the model      - the generated tables are the [3,4,3,3] model, with a real role on every
//                        component and no generator placeholder left in
//   [2] the mapping    - 12 layers <-> 12 steps one to one; streams, triads; perception lands on
//                        faster scales than reflection
//   [3] the clock      - steps advance and wrap; a 1/60 s tick does not drift; Fires is exact
//   [4] the recurrence - every oscillator returns to zero at 1716 s and at no earlier millisecond
//   [5] entrainment    - a kick lowers LatticeLock and it recovers; coupling runs slow -> fast only
//   [6] sampling       - an oscillator the frame cannot resolve counts at its mean, not as noise
//   [7] external sync  - SyncToStep moves forward to the requested step and never backwards
//
// Build & run:
//   g++ -std=c++17 -O2 -o tcn StandaloneTimeCrystalNeuron.cpp && ./tcn

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../TimeCrystalNeuron.h"

namespace
{
int TestsFailed = 0;
void Check(bool bCond, const std::string& Label)
{
    std::printf("  [%s] %s\n", bCond ? "PASS" : "FAIL", Label.c_str());
    if (!bCond) ++TestsFailed;
}

bool Near(double A, double B, double Tolerance = 1e-9) { return std::fabs(A - B) <= Tolerance; }

using namespace TimeCrystal;
namespace Data = TimeCrystalData;

double MeanPeriodMs(const Data::FLayerDef& Layer)
{
    double Sum = 0.0;
    for (int32_t s = 0; s < Data::ScalesPerLayer; ++s) Sum += Data::Scales[Layer.Scales[s]].PeriodMs;
    return Sum / Data::ScalesPerLayer;
}

bool AllPhasesZero(const FState& S)
{
    for (int32_t i = 0; i < NumScales; ++i)
    {
        if (S.Scales[i].Phase != 0.0) return false;
    }
    return true;
}
}

int main()
{
    std::printf("=== Time crystal neuron ===\n");

    // ---------------------------------------------------------------------------------------
    std::printf("\n[1] The generated model\n");
    {
        Check(Data::NumScales == 9 && Data::NumDomains == 3 && Data::LayersPerDomain == 4 &&
              Data::ScalesPerLayer == 3 && Data::NumLayers == 12,
              "structure is Neuron [3,4,3,3] over nine time scales");

        const int32_t ExpectedMs[9] = { 8, 26, 52, 110, 160, 250, 330, 500, 1000 };
        bool bPeriods = true;
        for (int32_t i = 0; i < 9; ++i) bPeriods = bPeriods && Data::Scales[i].PeriodMs == ExpectedMs[i];
        Check(bPeriods, "periods are 8, 26, 52, 110, 160, 250, 330, 500, 1000 ms");

        Check(Data::CycleLengthMs == 1716000, "cycle length is 1716 s");
        Check(Data::NumUniversalSets == 6 && Data::NumParticularSets == 17,
              "6 universal sets and 17 particular sets, as the generator reported");

        bool bUniversal = true;
        for (int32_t i = 0; i < 9; ++i)
        {
            bUniversal = bUniversal && Data::Scales[i].bUniversal == (Data::Scales[i].PeriodMs >= Data::UniversalPeriodMs);
        }
        Check(bUniversal && Data::Scales[7].bUniversal && !Data::Scales[6].bUniversal,
              "only the 0.5 s and 1 s oscillators are universal");

        // Layers are contiguous, in domain order, and each spans three neighbouring scales.
        bool bLayout = true;
        int32_t Next = 0;
        for (int32_t l = 0; l < Data::NumLayers; ++l)
        {
            const Data::FLayerDef& L = Data::Layers[l];
            bLayout = bLayout && L.Domain == l / Data::LayersPerDomain && L.Layer == l % Data::LayersPerDomain;
            bLayout = bLayout && L.FirstComponent == Next && L.NumComponents > 0;
            bLayout = bLayout && L.Scales[1] == (L.Scales[0] + 1) % 9 && L.Scales[2] == (L.Scales[0] + 2) % 9;
            for (int32_t c = 0; c < L.NumComponents; ++c)
            {
                const uint8_t Scale = Data::Components[L.FirstComponent + c].Scale;
                bLayout = bLayout && (Scale == L.Scales[0] || Scale == L.Scales[1] || Scale == L.Scales[2]);
            }
            Next += L.NumComponents;
        }
        Check(bLayout && Next == Data::NumComponents,
              "12 layers tile the component table; each spans three neighbouring scales");

        bool bRoles = true;
        for (int32_t c = 0; c < Data::NumComponents; ++c)
        {
            const char* Role = Data::Components[c].Role;
            bRoles = bRoles && Role != nullptr && Role[0] != '\0' &&
                     std::strstr(Role, "deep tree echo agent") == nullptr && std::strchr(Role, ' ') == nullptr;
        }
        Check(bRoles, "every component has a Deep Tree Echo role, none the generator's placeholder");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[2] Steps, streams, layers, triads\n");
    {
        bool bStreams = true;
        for (int32_t Step : { 1, 4, 7, 10 }) bStreams = bStreams && StreamForStep(Step) == EStream::Perceiving;
        for (int32_t Step : { 2, 5, 8, 11 }) bStreams = bStreams && StreamForStep(Step) == EStream::Acting;
        for (int32_t Step : { 3, 6, 9, 12 }) bStreams = bStreams && StreamForStep(Step) == EStream::Reflecting;
        Check(bStreams, "Perceiving owns 1,4,7,10; Acting 2,5,8,11; Reflecting 3,6,9,12");

        bool bDomains = true;
        int32_t Uses[Data::NumLayers] = {};
        for (int32_t Step = 1; Step <= StepsPerCycle; ++Step)
        {
            const Data::FLayerDef& L = LayerForStep(Step);
            bDomains = bDomains && L.Domain == static_cast<uint8_t>(DomainForStream(StreamForStep(Step)));
            bDomains = bDomains && L.Layer == BeatForStep(Step);
            ++Uses[LayerIndexForStep(Step)];
        }
        bool bOneToOne = true;
        for (int32_t l = 0; l < Data::NumLayers; ++l) bOneToOne = bOneToOne && Uses[l] == 1;
        Check(bDomains && bOneToOne, "each step has its own layer: dendrite/axon/soma for Perceiving/Acting/Reflecting");

        bool bTriads = true;
        for (int32_t Triad = 1; Triad <= NumTriads; ++Triad)
        {
            int32_t Seen[NumStreams] = {};
            for (int32_t m = 0; m < 3; ++m)
            {
                const int32_t Step = TriadStep(Triad, m);
                bTriads = bTriads && IsValidStep(Step) && TriadForStep(Step) == Triad;
                ++Seen[static_cast<int32_t>(StreamForStep(Step))];
            }
            bTriads = bTriads && Seen[0] == 1 && Seen[1] == 1 && Seen[2] == 1;
        }
        Check(bTriads && TriadStep(1, 0) == 1 && TriadStep(1, 1) == 5 && TriadStep(1, 2) == 9 && TriadStep(4, 2) == 12,
              "triads are {1,5,9} {2,6,10} {3,7,11} {4,8,12}, one step from every stream in each");

        // Not chosen anywhere - it falls out of the generator's layout. If a regenerated model
        // loses it, the header's description of the mapping is no longer true.
        double Perceive = 0.0, Reflect = 0.0, SlowestPerceive = 0.0, FastestReflect = 1e9;
        for (int32_t Beat = 0; Beat < 4; ++Beat)
        {
            const double P = MeanPeriodMs(Data::Layers[LayerIndex(EStream::Perceiving, Beat)]);
            const double R = MeanPeriodMs(Data::Layers[LayerIndex(EStream::Reflecting, Beat)]);
            Perceive += P / 4.0;
            Reflect += R / 4.0;
            SlowestPerceive = P > SlowestPerceive ? P : SlowestPerceive;
            FastestReflect = R < FastestReflect ? R : FastestReflect;
        }
        std::printf("      mean layer period: perceiving %.0f ms, reflecting %.0f ms\n", Perceive, Reflect);
        Check(SlowestPerceive < FastestReflect, "every perceiving layer is faster than every reflecting layer");

        Check(BeatOfStreamAtStep(EStream::Perceiving, 1) == 0 && BeatOfStreamAtStep(EStream::Acting, 1) == 3 &&
              BeatOfStreamAtStep(EStream::Reflecting, 2) == 3 && BeatOfStreamAtStep(EStream::Reflecting, 3) == 0 &&
              BeatOfStreamAtStep(EStream::Perceiving, 12) == 3 && BeatOfStreamAtStep(EStream::Acting, 12) == 3,
              "a stream holds its beat until its next own step, carrying its last beat across the wrap");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[3] The clock\n");
    {
        FNeuron N;
        bool bWalk = N.GetState().Step == 1 && N.GetState().CognitiveCycle == 0;
        for (int32_t Expected = 2; Expected <= 12; ++Expected)
        {
            N.Tick(1.0);
            bWalk = bWalk && N.GetState().Step == Expected && N.GetState().ActiveStream == StreamForStep(Expected);
        }
        N.Tick(1.0);
        Check(bWalk && N.GetState().Step == 1 && N.GetState().CognitiveCycle == 1,
              "one-second ticks walk steps 1..12 and wrap into cognitive cycle 1");

        // 1/60 s is not representable, in seconds or in nanoseconds: each tick is 16666666.67 ns.
        // Truncating that every tick would lose 24 microseconds in ten minutes; the remainder is
        // carried instead. (The ticks themselves sum to a hair under 600 s, so "exactly on the
        // boundary" is not available here - that is checked with 1/64 s below.)
        FNeuron Frames;
        for (int32_t i = 0; i < 60 * 600; ++i) Frames.Tick(1.0 / 60.0);
        const double ErrorNs = (Frames.GetState().ElapsedSeconds - 600.0) * 1e9;
        std::printf("      after 36000 ticks of 1/60 s the clock is off by %.1f ns\n", ErrorNs);
        Check(std::fabs(ErrorNs) <= 2.0, "ten minutes at 60 Hz stays within 2 ns: sub-nanosecond remainders are carried");

        // 1/64 s is exact, so here the boundary must be hit dead on and every firing counted.
        FNeuron Exact;
        int64_t Fires[NumScales] = {};
        for (int32_t i = 0; i < 64 * 600; ++i)
        {
            const FState& S = Exact.Tick(1.0 / 64.0);
            for (int32_t k = 0; k < NumScales; ++k) Fires[k] += S.Scales[k].Fires;
        }
        const FState& After = Exact.GetState();
        Check(After.ElapsedSeconds == 600.0 && After.CognitiveCycle == 50 && After.Step == 1 && After.StepPhase == 0.0,
              "ten minutes at 64 Hz ends exactly on step 1 of cognitive cycle 50");

        bool bFires = true;
        for (int32_t k = 0; k < NumScales; ++k) bFires = bFires && Fires[k] == 600000 / Data::Scales[k].PeriodMs;
        std::printf("      fires in 600 s: 8 ms %lld, 330 ms %lld, 1 s %lld\n",
                    (long long)Fires[0], (long long)Fires[6], (long long)Fires[8]);
        Check(bFires, "Fires counts every period boundary, even for the 8 ms oscillator a frame cannot resolve");

        FNeuron Bad;
        Bad.Tick(-1.0);
        Bad.Tick(std::nan(""));
        Bad.Tick(INFINITY);
        Check(Bad.GetState().ElapsedSeconds == 0.0, "negative, NaN and infinite deltas do not move the clock");

        // Half-second steps: the 12-step cycle takes 6 s.
        FConfig Fast;
        Fast.StepDurationSeconds = 0.5;
        FNeuron Half(Fast);
        Half.Tick(6.0);
        Check(Half.GetState().Step == 1 && Half.GetState().CognitiveCycle == 1, "step duration is configurable");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[4] The recurrence\n");
    {
        // No millisecond before 1716 s is a multiple of all nine periods.
        int64_t FirstCommon = 0;
        for (int64_t Ms = 1; Ms <= Data::CycleLengthMs && FirstCommon == 0; ++Ms)
        {
            bool bAll = true;
            for (int32_t k = 0; k < NumScales && bAll; ++k) bAll = (Ms % Data::Scales[k].PeriodMs) == 0;
            if (bAll) FirstCommon = Ms;
        }
        Check(FirstCommon == Data::CycleLengthMs, "1716 s is the first time all nine periods divide");

        FNeuron N;
        Check(AllPhasesZero(N.GetState()) && N.GetState().LatticeLock == 1.0, "starts with every oscillator at phase zero");

        N.Tick(858.0);
        Check(!AllPhasesZero(N.GetState()) && Near(N.GetState().Scales[4].Phase, 0.5) && Near(N.GetState().CrystalPhase, 0.5),
              "half way through, the oscillators are apart (the 160 ms one is at phase 0.5)");

        for (int32_t i = 0; i < 858; ++i) N.Tick(1.0);
        const FState& S = N.GetState();
        Check(AllPhasesZero(S) && S.CrystalCycle == 1 && S.CrystalPhase == 0.0,
              "at 1716 s every oscillator is back at exactly phase zero");
        Check(S.CognitiveCycle == 143 && S.Step == 1 && S.StepPhase == 0.0,
              "the recurrence is exactly 143 cognitive cycles");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[5] Entrainment\n");
    {
        FNeuron N;
        N.Tick(0.25);

        // Kick a fast oscillator: nothing slower moves.
        N.Perturb(1, 0.25);
        bool bSlowerUntouched = true;
        for (int32_t k = 2; k < NumScales; ++k) bSlowerUntouched = bSlowerUntouched && N.GetState().Scales[k].OffsetSeconds == 0.0;
        const double DippedFast = N.GetState().LatticeLock;
        for (int32_t i = 0; i < 120; ++i) N.Tick(1.0 / 60.0);
        for (int32_t k = 2; k < NumScales; ++k) bSlowerUntouched = bSlowerUntouched && N.GetState().Scales[k].OffsetSeconds == 0.0;
        std::printf("      26 ms kick: lock %.4f -> %.6f after 2 s\n", DippedFast, N.GetState().LatticeLock);
        Check(DippedFast < 0.99 && N.GetState().LatticeLock > 0.999999, "a kick to a fast oscillator dips the lock and it recovers");
        Check(bSlowerUntouched, "and never disturbs a slower oscillator");

        // Kick the slowest: the faster ones follow it down the hierarchy, each a little later.
        N.Reset();
        N.Perturb(8, 0.25);
        const double DippedSlow = N.GetState().LatticeLock;
        for (int32_t i = 0; i < 30; ++i) N.Tick(1.0 / 60.0);
        bool bCascade = N.GetState().Scales[0].OffsetSeconds > 0.0;
        for (int32_t k = 0; k < 8; ++k)
        {
            bCascade = bCascade && N.GetState().Scales[k].OffsetSeconds < N.GetState().Scales[k + 1].OffsetSeconds;
        }
        Check(DippedSlow < 1.0 && bCascade, "half a second after a kick to the 1 s oscillator, every faster one has started to follow, slowest first");

        double FastestPeak = 0.0, PeakTime = 0.0;
        for (int32_t i = 0; i < 60 * 20; ++i)
        {
            const FState& S = N.Tick(1.0 / 60.0);
            if (S.Scales[0].OffsetSeconds > FastestPeak) { FastestPeak = S.Scales[0].OffsetSeconds; PeakTime = S.ElapsedSeconds; }
        }
        std::printf("      1 s kick of 0.25 s: lock %.4f; the 8 ms oscillator peaks %.3f s off (%.0f of its periods) at t = %.1f s\n",
                    DippedSlow, FastestPeak, FastestPeak / FNeuron::PeriodSeconds(0), PeakTime);
        Check(FastestPeak > 0.05 && FastestPeak < 0.25 && PeakTime > 1.0,
              "the shift reaches the fastest oscillator late and smaller than the kick, but well over its own period");

        for (int32_t i = 0; i < 60 * 60; ++i) N.Tick(1.0 / 60.0);
        Check(N.GetState().LatticeLock > 0.999999 && std::fabs(N.GetState().Scales[8].OffsetSeconds) < 1e-6,
              "and the whole hierarchy is back on the lattice a minute later");

        // Settling must not depend on frame rate in any way that matters, and must not blow up on
        // a long frame (the exponential update is unconditionally stable).
        bool bStable = true;
        for (double Dt : { 1.0 / 240.0, 1.0 / 30.0, 0.5, 5.0 })
        {
            FNeuron M;
            M.Perturb(8, 0.5);
            M.Perturb(0, -0.5);
            for (double T = 0.0; T < 90.0; T += Dt)
            {
                M.Tick(Dt);
                for (int32_t k = 0; k < NumScales; ++k)
                {
                    bStable = bStable && std::isfinite(M.GetState().Scales[k].OffsetSeconds) &&
                              std::fabs(M.GetState().Scales[k].OffsetSeconds) <= 0.5 + 1e-9;
                }
            }
            bStable = bStable && M.GetState().LatticeLock > 0.99999;
        }
        Check(bStable, "settles at 240 Hz, 30 Hz and with 0.5 s and 5 s frames, never overshooting the kick");

        FConfig Off;
        Off.EntrainmentRate = 0.0;
        FNeuron Free(Off);
        Free.Perturb(8, 0.25);
        for (int32_t i = 0; i < 600; ++i) Free.Tick(1.0 / 60.0);
        Check(Near(Free.GetState().Scales[8].OffsetSeconds, 0.25) && Free.GetState().Scales[7].OffsetSeconds == 0.0,
              "with entrainment off a kick stays put and nothing follows it");

        FNeuron Clamp;
        Clamp.Perturb(8, 7.0);
        Clamp.Perturb(99, 0.25);
        Clamp.Perturb(-1, 0.25);
        Clamp.Perturb(3, std::nan(""));
        Check(Near(Clamp.GetState().Scales[8].OffsetSeconds, 0.5) && Clamp.GetState().Scales[3].OffsetSeconds == 0.0,
              "kicks are clamped to half a turn; bad scale indices and NaN are ignored");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[6] Sampling\n");
    {
        FNeuron N;
        N.Tick(1.0 / 60.0);     // step 1: Perceiving is on dendrite layer 1 = 8, 26, 52 ms
        const FState& S = N.GetState();
        Check(!S.Scales[0].bResolved && !S.Scales[1].bResolved && S.Scales[2].bResolved,
              "at 60 Hz the 8 ms and 26 ms oscillators are unresolved, the 52 ms one is resolved");

        const double Expected = (0.5 + 0.5 + 0.5 * (1.0 + S.Scales[2].Value)) / 3.0;
        Check(S.Streams[0].Layer == 0 && Near(S.Streams[0].Activation, Expected),
              "stream activation counts the unresolved oscillators at their mean of 0.5");

        // Over a whole cycle of frames the activation of every stream stays inside [0,1].
        bool bBounded = true;
        for (int32_t i = 0; i < 60 * 12; ++i)
        {
            const FState& T = N.Tick(1.0 / 60.0);
            for (int32_t k = 0; k < NumStreams; ++k) bBounded = bBounded && T.Streams[k].Activation >= 0.0 && T.Streams[k].Activation <= 1.0;
            bBounded = bBounded && T.UniversalGate >= 0.0 && T.UniversalGate <= 1.0;
        }
        Check(bBounded, "activations and the universal gate stay in [0,1]");

        FNeuron Gate;
        const double AtBoundary = Gate.GetState().UniversalGate;
        Gate.Tick(0.25);
        const double AtQuarter = Gate.GetState().UniversalGate;
        Gate.Tick(0.25);
        const double AtHalf = Gate.GetState().UniversalGate;
        std::printf("      universal gate at step phase 0 / 0.25 / 0.5: %.2f / %.2f / %.2f\n", AtBoundary, AtQuarter, AtHalf);
        Check(Near(AtBoundary, 1.0) && Near(AtQuarter, 0.25) && Near(AtHalf, 0.5),
              "the universal gate is fully open at a step boundary");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[7] Following an external cycle\n");
    {
        FNeuron N;
        N.Tick(2.25);                                   // step 3, phase 0.25
        const double Jump = N.SyncToStep(9);
        Check(N.GetState().Step == 9 && N.GetState().StepPhase == 0.0 && Near(Jump, 5.75),
              "SyncToStep(9) from step 3 moves forward 5.75 s to the start of step 9");

        Check(N.SyncToStep(9) == 0.0 && N.GetState().Step == 9, "syncing to where it already is moves nothing");

        const double Before = N.GetState().ElapsedSeconds;
        const double Wrap = N.SyncToStep(2, 0.5);
        Check(N.GetState().Step == 2 && Near(N.GetState().StepPhase, 0.5) && Wrap > 0.0 && Wrap < 12.0 &&
              N.GetState().ElapsedSeconds > Before && N.GetState().CognitiveCycle == 1,
              "an earlier step is reached by going forward through the wrap, never backwards");

        Check(N.SyncToStep(0) == 0.0 && N.SyncToStep(13) == 0.0 && N.GetState().Step == 2, "invalid steps are ignored");

        N.Perturb(8, 0.25);
        N.SyncToStep(5);
        Check(Near(N.GetState().Scales[8].OffsetSeconds, 0.25), "a sync keeps the offsets a perturbation left");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== TimeCrystalNeuron=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
