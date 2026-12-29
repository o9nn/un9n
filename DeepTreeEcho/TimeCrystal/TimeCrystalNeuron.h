// TimeCrystalNeuron.h
// The time crystal neuron as a clock for the Deep Tree Echo cognitive cycle.
//
// The model (TimeCrystalNeuronData.h, generated) is nine oscillators with periods from 8 ms to
// 1 s, arranged as Neuron [3,4,3,3]: 3 domains x 4 layers, each layer spanning 3 neighbouring
// time scales. This file decides what that structure means for Deep Tree Echo and runs it.
//
// THE MAPPING
//
//   3 domains  <->  3 consciousness streams      dendrite = Perceiving (input)
//                                                soma     = Reflecting (integration)
//                                                axon     = Acting     (output)
//   4 layers   <->  the 4 steps each stream owns in the 12-step cycle
//                   (Perceiving 1,4,7,10 / Acting 2,5,8,11 / Reflecting 3,6,9,12)
//
// So the 12 layers and the 12 cognitive steps correspond one to one, and each step runs on the
// three time scales of its layer. Nothing here picks those scales: they fall out of the
// generator's layout. Perceiving lands on the fastest scales (8 ms - 0.25 s) and Reflecting on
// the slowest (0.16 s - 1 s). Acting runs on fast scales, joined at its first step by the 1 s
// rhythm. The layout wraps, so Reflecting's last step also picks up the 8 ms oscillator.
//
// One cognitive step lasts one period of the slowest oscillator (1 s) by default, which matches
// the existing 12 s CycleDuration in UCognitiveCycleManager and UEchobeatsStreamEngine. The
// oscillators all return to phase zero together every 1716 s (the LCM of the nine periods),
// which is exactly 143 cognitive cycles.
//
// WHAT IS A DESIGN CHOICE AND WHAT IS NOT
//
// The periods, layers and cycle length come from the generated model. The stream <-> domain
// pairing, the 1 s step, and the entrainment rule below are choices made here. None of it has
// been fitted to data.
//
// ENTRAINMENT
//
// Each oscillator carries a time offset from the lattice. Perturb() kicks one; between kicks the
// offset relaxes toward the offset of the next slower oscillator, and the slowest relaxes toward
// the clock. Coupling runs one way, slow to fast: a kick to a slow oscillator travels down the
// hierarchy, each faster oscillator following a little later and a little less, while a kick to
// a fast one disturbs nothing slower. LatticeLock reports how well the hierarchy is holding
// together, 1 when undisturbed.
//
// SAMPLING
//
// Phases are computed from an integer nanosecond clock, so they do not drift and the recurrence
// is exact. A frame is still far longer than the fast periods (a 60 Hz tick is two periods of
// the 8 ms oscillator), so an instantaneous reading of a fast oscillator is aliasing noise.
// Every per-scale reading therefore says whether the last tick could resolve it (bResolved), and
// the aggregates (stream activation, universal gate) count an unresolved oscillator at its
// long-run mean of 0.5. Fires - period boundaries crossed during the tick - is exact at any
// frame rate and is the right thing to drive sub-stepping from.
//
// Standard C++ only: no engine types, so the standalone harness compiles this exact file.
// Tested by Tests/StandaloneTimeCrystalNeuron.cpp.

#pragma once

#include <cmath>
#include <cstdint>

#include "TimeCrystalNeuronData.h"

namespace TimeCrystal
{
    inline constexpr int32_t NumScales = TimeCrystalData::NumScales;
    inline constexpr int32_t NumStreams = 3;
    inline constexpr int32_t StepsPerCycle = 12;
    inline constexpr int32_t NumTriads = 4;

    enum class EStream : uint8_t { Perceiving = 0, Acting = 1, Reflecting = 2 };
    enum class EDomain : uint8_t { Dendrite = 0, Soma = 1, Axon = 2 };

    // ---- Compile-time checks on the generated model ------------------------------------------

    namespace Detail
    {
        constexpr int64_t Gcd(int64_t A, int64_t B) { return B == 0 ? A : Gcd(B, A % B); }
        constexpr int64_t Lcm(int64_t A, int64_t B) { return A / Gcd(A, B) * B; }
        constexpr int64_t LcmOfPeriodsMs(int32_t Index = 0)
        {
            return Index == NumScales ? 1
                 : Lcm(TimeCrystalData::Scales[Index].PeriodMs, LcmOfPeriodsMs(Index + 1));
        }
    }

    static_assert(TimeCrystalData::NumDomains == NumStreams, "one domain per consciousness stream");
    static_assert(TimeCrystalData::NumLayers == StepsPerCycle, "one layer per cognitive step");
    static_assert(TimeCrystalData::LayersPerDomain * NumStreams == StepsPerCycle, "four steps per stream");
    static_assert(Detail::LcmOfPeriodsMs() == TimeCrystalData::CycleLengthMs, "cycle length is the LCM of the periods");

    // ---- Step <-> stream <-> layer -----------------------------------------------------------
    // Steps are 1..12 throughout, as in the rest of the cognitive cycle code.

    constexpr bool IsValidStep(int32_t Step) { return Step >= 1 && Step <= StepsPerCycle; }

    /** The stream that owns a step: 1,4,7,10 Perceiving; 2,5,8,11 Acting; 3,6,9,12 Reflecting. */
    constexpr EStream StreamForStep(int32_t Step) { return static_cast<EStream>((Step - 1) % NumStreams); }

    /** Which of its stream's four steps this is, 0..3. */
    constexpr int32_t BeatForStep(int32_t Step) { return (Step - 1) / NumStreams; }

    constexpr EDomain DomainForStream(EStream Stream)
    {
        return Stream == EStream::Perceiving ? EDomain::Dendrite
             : Stream == EStream::Reflecting ? EDomain::Soma
             : EDomain::Axon;
    }

    /** Index into TimeCrystalData::Layers for a stream at one of its four beats. */
    constexpr int32_t LayerIndex(EStream Stream, int32_t Beat)
    {
        return static_cast<int32_t>(DomainForStream(Stream)) * TimeCrystalData::LayersPerDomain + Beat;
    }

    constexpr int32_t LayerIndexForStep(int32_t Step) { return LayerIndex(StreamForStep(Step), BeatForStep(Step)); }

    inline const TimeCrystalData::FLayerDef& LayerForStep(int32_t Step)
    {
        return TimeCrystalData::Layers[LayerIndexForStep(Step)];
    }

    /** Triad 1..4 containing a step: {1,5,9}, {2,6,10}, {3,7,11}, {4,8,12}. */
    constexpr int32_t TriadForStep(int32_t Step) { return (Step - 1) % NumTriads + 1; }

    /** The Member-th (0..2) step of a triad. Each triad holds one step from every stream. */
    constexpr int32_t TriadStep(int32_t Triad, int32_t Member) { return Triad + NumTriads * Member; }

    /**
     * The beat a stream is on while the cycle is at Step: its most recent own step. A stream that
     * has not yet had a step this cycle is still on its last beat from the cycle before.
     */
    constexpr int32_t BeatOfStreamAtStep(EStream Stream, int32_t Step)
    {
        const int32_t FirstStep = static_cast<int32_t>(Stream) + 1;
        return Step >= FirstStep ? (Step - FirstStep) / NumStreams : TimeCrystalData::LayersPerDomain - 1;
    }

    // ---- Runtime -----------------------------------------------------------------------------

    struct FConfig
    {
        /** Length of one cognitive step. The default is the period of the slowest oscillator. */
        double StepDurationSeconds = 1.0;

        /**
         * How fast an oscillator closes the gap to the next slower one, per period of its own.
         * At 0.25 a disturbance shrinks by 1/e in four periods. 0 disables entrainment.
         */
        double EntrainmentRate = 0.25;
    };

    struct FScaleState
    {
        /** Position in the oscillator's period, [0,1). */
        double Phase = 0.0;
        /** cos(2*pi*Phase): +1 at a period boundary, -1 half way. */
        double Value = 1.0;
        /** Time offset from the lattice, seconds. Zero when undisturbed. */
        double OffsetSeconds = 0.0;
        /** Agreement with the next slower oscillator (the clock, for the slowest), 0..1. */
        double Lock = 1.0;
        /** Period boundaries crossed during the last Tick. Exact at any frame rate. */
        int32_t Fires = 0;
        /** False when the last Tick was longer than half this period, so Phase/Value alias. */
        bool bResolved = true;
    };

    struct FStreamState
    {
        /** Which of its four steps the stream is on, 0..3. */
        int32_t Beat = TimeCrystalData::LayersPerDomain - 1;
        /** Index into TimeCrystalData::Layers. */
        int32_t Layer = 0;
        /** Mean of the layer's three oscillators, each mapped to 0..1. Unresolved ones count 0.5. */
        double Activation = 0.5;
    };

    struct FState
    {
        double ElapsedSeconds = 0.0;

        /** Completed 12-step cycles. */
        int64_t CognitiveCycle = 0;
        /** Current step, 1..12. */
        int32_t Step = 1;
        /** Position within the step, [0,1). */
        double StepPhase = 0.0;
        /** The stream that owns the current step. */
        EStream ActiveStream = EStream::Perceiving;
        /** Triad containing the current step, 1..4. */
        int32_t Triad = 1;

        /** Completed 1716 s recurrences. */
        int64_t CrystalCycle = 0;
        /** Position within the recurrence, [0,1). */
        double CrystalPhase = 0.0;

        FScaleState Scales[NumScales];
        FStreamState Streams[NumStreams];

        /** Mean of the universal (>= 0.5 s) oscillators mapped to 0..1. Peaks at step boundaries. */
        double UniversalGate = 1.0;
        /** Mean Lock over all nine oscillators. 1 when the hierarchy is undisturbed. */
        double LatticeLock = 1.0;
    };

    class FNeuron
    {
    public:
        explicit FNeuron(const FConfig& InConfig = FConfig()) { SetConfig(InConfig); }

        void SetConfig(const FConfig& InConfig)
        {
            Config = InConfig;
            if (!(Config.StepDurationSeconds > 0.0)) Config.StepDurationSeconds = 1.0;
            if (!(Config.EntrainmentRate >= 0.0)) Config.EntrainmentRate = 0.0;
            StepNs = SecondsToNs(Config.StepDurationSeconds);
            if (StepNs < 1) StepNs = 1;
            Refresh();
        }

        const FConfig& GetConfig() const { return Config; }
        const FState& GetState() const { return State; }

        /** Back to time zero with every oscillator on the lattice. */
        void Reset()
        {
            ElapsedNs = 0;
            CarryNs = 0.0;
            LastDeltaSeconds = 0.0;
            for (int32_t i = 0; i < NumScales; ++i)
            {
                Offset[i] = 0.0;
                State.Scales[i].Fires = 0;
            }
            Refresh();
        }

        /** Advance the clock. Negative or non-finite deltas are ignored. */
        const FState& Tick(double DeltaSeconds)
        {
            if (!(DeltaSeconds > 0.0) || !std::isfinite(DeltaSeconds)) DeltaSeconds = 0.0;

            int64_t Before[NumScales];
            for (int32_t i = 0; i < NumScales; ++i) Before[i] = PeriodsElapsed(i);

            // Sub-nanosecond remainders are carried, so a 1/60 s tick does not drift.
            const double Ns = DeltaSeconds * 1e9 + CarryNs;
            const double Whole = std::floor(Ns);
            CarryNs = Ns - Whole;
            ElapsedNs += static_cast<int64_t>(Whole);

            Entrain(DeltaSeconds);
            LastDeltaSeconds = DeltaSeconds;

            for (int32_t i = 0; i < NumScales; ++i)
            {
                const int64_t Crossed = PeriodsElapsed(i) - Before[i];
                State.Scales[i].Fires = Crossed > 0 ? static_cast<int32_t>(Crossed) : 0;
            }
            Refresh();
            return State;
        }

        /**
         * Shift one oscillator by a fraction of its own period (clamped to half a turn either way).
         * Positive advances it. Faster oscillators follow, with a lag; slower ones are not affected.
         */
        void Perturb(int32_t Scale, double Turns)
        {
            if (Scale < 0 || Scale >= NumScales || !std::isfinite(Turns)) return;
            Offset[Scale] += ClampTurns(Turns) * PeriodSeconds(Scale);
            Refresh();
        }

        /** Perturb the three oscillators of the layer a stream is currently on. */
        void PerturbStream(EStream Stream, double Turns)
        {
            if (!std::isfinite(Turns)) return;
            const TimeCrystalData::FLayerDef& Layer =
                TimeCrystalData::Layers[State.Streams[static_cast<int32_t>(Stream)].Layer];
            for (int32_t s = 0; s < TimeCrystalData::ScalesPerLayer; ++s)
            {
                Offset[Layer.Scales[s]] += ClampTurns(Turns) * PeriodSeconds(Layer.Scales[s]);
            }
            Refresh();
        }

        /**
         * Move the clock FORWARD to the next moment the cycle is at Step with the given phase, so
         * an external cycle manager can own the step and this follows it. Returns the seconds
         * skipped: 0 if already there, always less than one 12-step cycle. Oscillator phases move
         * with the clock; offsets from Perturb() are kept.
         */
        double SyncToStep(int32_t Step, double StepPhase = 0.0)
        {
            if (!IsValidStep(Step)) return 0.0;
            if (!(StepPhase >= 0.0)) StepPhase = 0.0;
            if (StepPhase > 1.0) StepPhase = 1.0;

            const int64_t CycleNs = StepNs * StepsPerCycle;
            int64_t PhaseNs = static_cast<int64_t>(StepPhase * static_cast<double>(StepNs));
            if (PhaseNs >= StepNs) PhaseNs = StepNs - 1;
            const int64_t Target = (Step - 1) * StepNs + PhaseNs;
            const int64_t Current = ElapsedNs % CycleNs;
            const int64_t Jump = (Target - Current + CycleNs) % CycleNs;

            ElapsedNs += Jump;
            CarryNs = 0.0;
            Refresh();
            return static_cast<double>(Jump) * 1e-9;
        }

        static double PeriodSeconds(int32_t Scale) { return TimeCrystalData::Scales[Scale].PeriodMs * 1e-3; }

    private:
        static constexpr double TwoPi = 6.283185307179586476925286766559;

        static int64_t SecondsToNs(double Seconds) { return static_cast<int64_t>(std::llround(Seconds * 1e9)); }
        static int64_t PeriodNs(int32_t Scale) { return static_cast<int64_t>(TimeCrystalData::Scales[Scale].PeriodMs) * 1000000; }
        static double ClampTurns(double Turns) { return Turns < -0.5 ? -0.5 : (Turns > 0.5 ? 0.5 : Turns); }
        static double Unit(double Cosine) { return 0.5 * (1.0 + Cosine); }

        /** Position of an oscillator in periods, split so the integer clock keeps it exact. */
        void Position(int32_t Scale, int64_t& OutWhole, double& OutFraction) const
        {
            const int64_t P = PeriodNs(Scale);
            const double Turns = static_cast<double>(ElapsedNs % P) / static_cast<double>(P)
                               + Offset[Scale] / PeriodSeconds(Scale);
            const double Floor = std::floor(Turns);
            OutWhole = ElapsedNs / P + static_cast<int64_t>(Floor);
            OutFraction = Turns - Floor;
            if (OutFraction >= 1.0) OutFraction = 0.0;    // guards the last-ulp case
        }

        int64_t PeriodsElapsed(int32_t Scale) const
        {
            int64_t Whole = 0;
            double Fraction = 0.0;
            Position(Scale, Whole, Fraction);
            return Whole;
        }

        /** Relax offsets slowest first, so each oscillator chases where its parent now is. */
        void Entrain(double DeltaSeconds)
        {
            if (DeltaSeconds <= 0.0 || Config.EntrainmentRate <= 0.0) return;
            double Parent = 0.0;    // the clock
            for (int32_t i = NumScales - 1; i >= 0; --i)
            {
                const double Keep = std::exp(-Config.EntrainmentRate * DeltaSeconds / PeriodSeconds(i));
                Offset[i] = Parent + (Offset[i] - Parent) * Keep;
                Parent = Offset[i];
            }
        }

        /** Recompute everything in State that is a function of the clock and the offsets. */
        void Refresh()
        {
            State.ElapsedSeconds = static_cast<double>(ElapsedNs) * 1e-9;

            const int64_t StepCount = ElapsedNs / StepNs;
            State.CognitiveCycle = StepCount / StepsPerCycle;
            State.Step = static_cast<int32_t>(StepCount % StepsPerCycle) + 1;
            State.StepPhase = static_cast<double>(ElapsedNs % StepNs) / static_cast<double>(StepNs);
            State.ActiveStream = StreamForStep(State.Step);
            State.Triad = TriadForStep(State.Step);

            const int64_t CrystalNs = TimeCrystalData::CycleLengthMs * 1000000;
            State.CrystalCycle = ElapsedNs / CrystalNs;
            State.CrystalPhase = static_cast<double>(ElapsedNs % CrystalNs) / static_cast<double>(CrystalNs);

            double LockSum = 0.0;
            double GateSum = 0.0;
            int32_t GateCount = 0;
            for (int32_t i = 0; i < NumScales; ++i)
            {
                FScaleState& S = State.Scales[i];
                int64_t Whole = 0;
                Position(i, Whole, S.Phase);
                S.Value = std::cos(TwoPi * S.Phase);
                S.OffsetSeconds = Offset[i];
                const double ParentOffset = (i + 1 < NumScales) ? Offset[i + 1] : 0.0;
                S.Lock = Unit(std::cos(TwoPi * (Offset[i] - ParentOffset) / PeriodSeconds(i)));
                S.bResolved = PeriodSeconds(i) >= 2.0 * LastDeltaSeconds;
                LockSum += S.Lock;
                if (TimeCrystalData::Scales[i].bUniversal)
                {
                    GateSum += Level(i);
                    ++GateCount;
                }
            }
            State.LatticeLock = LockSum / NumScales;
            State.UniversalGate = GateCount > 0 ? GateSum / GateCount : 0.5;

            for (int32_t k = 0; k < NumStreams; ++k)
            {
                FStreamState& T = State.Streams[k];
                T.Beat = BeatOfStreamAtStep(static_cast<EStream>(k), State.Step);
                T.Layer = LayerIndex(static_cast<EStream>(k), T.Beat);
                const TimeCrystalData::FLayerDef& Layer = TimeCrystalData::Layers[T.Layer];
                double Sum = 0.0;
                for (int32_t s = 0; s < TimeCrystalData::ScalesPerLayer; ++s) Sum += Level(Layer.Scales[s]);
                T.Activation = Sum / TimeCrystalData::ScalesPerLayer;
            }
        }

        /** An oscillator as a 0..1 level, or its mean when the last tick could not resolve it. */
        double Level(int32_t Scale) const
        {
            return State.Scales[Scale].bResolved ? Unit(State.Scales[Scale].Value) : 0.5;
        }

        FConfig Config;
        FState State;
        int64_t ElapsedNs = 0;
        int64_t StepNs = 1000000000;
        double CarryNs = 0.0;
        double LastDeltaSeconds = 0.0;
        double Offset[NumScales] = {};
    };
}
