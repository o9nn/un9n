// EukaryoticCell.h
// A eukaryotic cell's homeostatic state, from the EukaryoticML (EML) contract.
//
// The contract (Model/eml_contract.json) maps a cell onto computing terms: 8 organelles with 89
// numeric parameters, 5 homeostatic variables, 30 API methods, 12 enzymes, 5 pathological
// states. EukaryoticCellData.h is its plain data as generated tables. This file runs the part of
// it that the contract fully determines, and nothing more.
//
// WHAT IS IMPLEMENTED, AND WHERE IT COMES FROM
//
//   - Parameters and their ranges, defaults and thresholds          the contract, as data
//   - Alarm / pathology status of each homeostatic variable         the contract's thresholds
//   - The five pathological error states                            the contract's triggers
//   - Michaelis-Menten rate with competitive inhibition             the equation the contract
//       v = Vmax*[S] / (Km*(1 + [I]/Ki) + [S])                       gives for calculate_reaction_rate
//   - Adenylate energy charge                                        the equation the contract
//       ([ATP] + 0.5*[ADP]) / ([ATP] + [ADP] + [AMP])                 gives for calculate_energy_charge
//
// WHAT IS A CHOICE MADE HERE
//
//   - Recovery. A disturbed homeostatic variable returns to its resting value exponentially,
//     with its signal_latency_ms as the time constant. The contract names the feedback loop that
//     restores each variable but gives no recovery time, and elsewhere quotes other figures
//     (SERCA re-uptake ~300 ms against a 100 ms calcium latency; a 10 s IP3 half-life against 50 ms).
//   - A pathological state is active when ANY of its triggers holds. The contract lists
//     triggers without saying how they combine.
//   - Several inhibitors add: the inhibition factor is 1 + sum([I]/Ki). The contract's equation
//     has one inhibitor.
//   - Energy charge status: normal from 0.85, stressed from 0.70, critical below. The contract
//     says healthy cells sit at 0.85-0.95 and that below 0.7 AMPK is triggered.
//   - Energy and Stress, the two summary signals: see FState.
//
// WHAT IS NOT IMPLEMENTED
//
// The 30 API methods. The contract gives each a signature, a latency and error states, but not
// what it computes, so they are a table here (FindApiMethod) and nothing calls them. The
// signalling pathways, lifecycle events, protocols, chromatin and versioning sections are not
// represented at all; they are in the JSON.
//
// PARAMETER RANGES ARE NOT CLAMPS. Two pathology triggers sit exactly on a range bound
// (mitochondrial membrane potential > -90 mV with range [-200, -90]; lysosomal pH > 5.5 with
// range [4.0, 5.5]), so the pathological value is by definition outside the range. SetParameter
// therefore stores any finite value and IsParameterInRange reports whether it is in range.
//
// Standard C++ only: no engine types, so the standalone harness compiles this exact file.
// Tested by Tests/StandaloneEukaryoticCell.cpp.

#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "EukaryoticCellData.h"

namespace EukaryoticML
{
    namespace Data = EukaryoticMLData;

    // ---- The homeostatic variables, by name ---------------------------------------------------

    inline constexpr int32_t Calcium = 0;       // cytoplasmic free Ca2+, nM
    inline constexpr int32_t CyclicAmp = 1;     // cytoplasmic cAMP, nM
    inline constexpr int32_t Ip3 = 2;           // cytoplasmic IP3, nM
    inline constexpr int32_t AtpAdpRatio = 3;   // cellular ATP/ADP
    inline constexpr int32_t Ros = 4;           // reactive oxygen species, fraction of electron flow

    namespace Detail
    {
        constexpr bool Same(const char* A, const char* B)
        {
            return *A == *B && (*A == '\0' || Same(A + 1, B + 1));
        }
    }

    static_assert(Data::NumHomeostatic == 5, "five homeostatic variables");
    static_assert(Detail::Same(Data::Homeostatic[Calcium].Name, "cytoplasmic_free_calcium_nM"), "index 0 is calcium");
    static_assert(Detail::Same(Data::Homeostatic[CyclicAmp].Name, "cytoplasmic_cAMP_nM"), "index 1 is cAMP");
    static_assert(Detail::Same(Data::Homeostatic[Ip3].Name, "cytoplasmic_IP3_nM"), "index 2 is IP3");
    static_assert(Detail::Same(Data::Homeostatic[AtpAdpRatio].Name, "cellular_atp_adp_ratio"), "index 3 is ATP/ADP");
    static_assert(Detail::Same(Data::Homeostatic[Ros].Name, "ros_fraction"), "index 4 is ROS");

    enum class EStatus : uint8_t { Normal = 0, Alarm = 1, Pathology = 2 };
    enum class EEnergyStatus : uint8_t { Normal = 0, Stressed = 1, Critical = 2, Invalid = 3 };

    // ---- Lookups (-1 when not found) ----------------------------------------------------------

    /** Accepts "er" for the endoplasmic reticulum, as the contract's API and triggers do. */
    inline int32_t FindOrganelle(const char* Id)
    {
        if (Id == nullptr) return -1;
        if (std::strcmp(Id, "er") == 0) Id = "endoplasmic_reticulum";
        for (int32_t i = 0; i < Data::NumOrganelles; ++i)
        {
            if (std::strcmp(Data::Organelles[i].Id, Id) == 0) return i;
        }
        return -1;
    }

    inline int32_t FindParameter(const char* OrganelleId, const char* Name)
    {
        const int32_t Organelle = FindOrganelle(OrganelleId);
        if (Organelle < 0 || Name == nullptr) return -1;
        const Data::FOrganelleDef& O = Data::Organelles[Organelle];
        for (int32_t i = O.FirstParameter; i < O.FirstParameter + O.NumParameters; ++i)
        {
            if (std::strcmp(Data::Parameters[i].Name, Name) == 0) return i;
        }
        return -1;
    }

    inline int32_t FindHomeostatic(const char* Name)
    {
        for (int32_t i = 0; Name != nullptr && i < Data::NumHomeostatic; ++i)
        {
            if (std::strcmp(Data::Homeostatic[i].Name, Name) == 0) return i;
        }
        return -1;
    }

    inline int32_t FindEnzyme(const char* Id)
    {
        for (int32_t i = 0; Id != nullptr && i < Data::NumEnzymes; ++i)
        {
            if (std::strcmp(Data::Enzymes[i].Id, Id) == 0) return i;
        }
        return -1;
    }

    inline int32_t FindApiMethod(const char* Module, const char* Method)
    {
        for (int32_t i = 0; Module != nullptr && Method != nullptr && i < Data::NumApiMethods; ++i)
        {
            if (std::strcmp(Data::ApiMethods[i].Module, Module) == 0 &&
                std::strcmp(Data::ApiMethods[i].Method, Method) == 0) return i;
        }
        return -1;
    }

    inline int32_t FindPathology(const char* Id)
    {
        for (int32_t i = 0; Id != nullptr && i < Data::NumPathologies; ++i)
        {
            if (std::strcmp(Data::Pathologies[i].Id, Id) == 0) return i;
        }
        return -1;
    }

    /** By the trigger's text exactly as the contract writes it, e.g. "cathepsin_deficiency". */
    inline int32_t FindTrigger(const char* Text)
    {
        for (int32_t i = 0; Text != nullptr && i < Data::NumTriggers; ++i)
        {
            if (std::strcmp(Data::Triggers[i].Text, Text) == 0) return i;
        }
        return -1;
    }

    // ---- The contract's two equations ---------------------------------------------------------

    struct FReactionRate
    {
        /** In the units of the enzyme's Vmax: umol/min/mg. */
        double Rate = 0.0;
        /** 1 + sum([I]/Ki). 1 with no inhibitor present. */
        double InhibitionFactor = 1.0;
        /** Rate / Vmax, 0..1. */
        double SaturationFraction = 0.0;
        /** False for an unknown enzyme or a negative or non-finite concentration. */
        bool bValid = false;
    };

    /**
     * v = Vmax*[S] / (Km*(1 + sum([I]/Ki)) + [S]).
     * InhibitorUM, if given, holds one concentration per competitive inhibitor of the enzyme, in
     * the order of Data::Inhibitors from the enzyme's FirstInhibitor. Null means none present.
     */
    inline FReactionRate ReactionRate(int32_t Enzyme, double SubstrateUM, const double* InhibitorUM = nullptr)
    {
        FReactionRate Result;
        if (Enzyme < 0 || Enzyme >= Data::NumEnzymes) return Result;
        if (!std::isfinite(SubstrateUM) || SubstrateUM < 0.0) return Result;

        const Data::FEnzymeDef& E = Data::Enzymes[Enzyme];
        double Factor = 1.0;
        for (int32_t i = 0; InhibitorUM != nullptr && i < E.NumInhibitors; ++i)
        {
            if (!std::isfinite(InhibitorUM[i]) || InhibitorUM[i] < 0.0) return Result;
            Factor += InhibitorUM[i] / Data::Inhibitors[E.FirstInhibitor + i].KiUM;
        }

        const double Denominator = E.KmUM * Factor + SubstrateUM;
        Result.InhibitionFactor = Factor;
        Result.SaturationFraction = SubstrateUM / Denominator;
        Result.Rate = E.VmaxUmolPerMinPerMg * Result.SaturationFraction;
        Result.bValid = true;
        return Result;
    }

    inline EEnergyStatus ClassifyEnergyCharge(double EnergyCharge)
    {
        if (!std::isfinite(EnergyCharge) || EnergyCharge < 0.0 || EnergyCharge > 1.0) return EEnergyStatus::Invalid;
        if (EnergyCharge >= 0.85) return EEnergyStatus::Normal;
        if (EnergyCharge >= 0.70) return EEnergyStatus::Stressed;
        return EEnergyStatus::Critical;
    }

    /**
     * ([ATP] + 0.5*[ADP]) / ([ATP] + [ADP] + [AMP]), any one unit for all three.
     * Returns 0 with OutStatus Invalid for a negative, non-finite or all-zero input.
     */
    inline double EnergyCharge(double Atp, double Adp, double Amp, EEnergyStatus* OutStatus = nullptr)
    {
        const double Total = Atp + Adp + Amp;
        const bool bValid = std::isfinite(Total) && Atp >= 0.0 && Adp >= 0.0 && Amp >= 0.0 && Total > 0.0;
        const double Charge = bValid ? (Atp + 0.5 * Adp) / Total : 0.0;
        if (OutStatus != nullptr) *OutStatus = bValid ? ClassifyEnergyCharge(Charge) : EEnergyStatus::Invalid;
        return Charge;
    }

    // ---- Runtime ------------------------------------------------------------------------------

    struct FConfig
    {
        /**
         * Scales how fast homeostatic variables recover. At 1 the time constant is the variable's
         * signal latency; 2 is twice as fast; 0 turns recovery off.
         */
        double RecoveryRate = 1.0;
    };

    struct FHomeostaticState
    {
        double Value = 0.0;
        /**
         * How far the value has moved from rest toward its pathology threshold (or its alarm
         * threshold, for a variable with no pathology threshold): 0 at rest, 1 at the threshold
         * or beyond. Movement away from the threshold counts as 0.
         */
        double Excursion = 0.0;
        EStatus Status = EStatus::Normal;
    };

    struct FState
    {
        double ElapsedSeconds = 0.0;

        FHomeostaticState Homeostatic[Data::NumHomeostatic];

        bool bPathologyActive[Data::NumPathologies] = {};
        int32_t NumActivePathologies = 0;

        /** 1 - the ATP/ADP excursion: 1 at the resting ratio, 0 at the pathology threshold. */
        double Energy = 1.0;
        /** The largest excursion among the five variables: 0 at rest, 1 once any reaches its threshold. */
        double Stress = 0.0;
        /** Pathology if any pathological state is active, else the worst homeostatic status. */
        EStatus Worst = EStatus::Normal;
    };

    class FCell
    {
    public:
        explicit FCell(const FConfig& InConfig = FConfig()) { SetConfig(InConfig); Reset(); }

        void SetConfig(const FConfig& InConfig)
        {
            Config = InConfig;
            if (!(Config.RecoveryRate >= 0.0) || !std::isfinite(Config.RecoveryRate)) Config.RecoveryRate = 0.0;
        }

        const FConfig& GetConfig() const { return Config; }
        const FState& GetState() const { return State; }

        /** Every parameter at the contract's default, every variable at rest, no condition raised. */
        void Reset()
        {
            for (int32_t i = 0; i < Data::NumParameters; ++i) Parameters[i] = Data::Parameters[i].Value;
            for (int32_t i = 0; i < Data::NumHomeostatic; ++i) Homeostatic[i] = Data::Homeostatic[i].Resting;
            for (int32_t i = 0; i < Data::NumTriggers; ++i) bRaised[i] = false;
            State.ElapsedSeconds = 0.0;
            Refresh();
        }

        /** Let the homeostatic variables recover. Negative or non-finite deltas are ignored. */
        const FState& Tick(double DeltaSeconds)
        {
            if (!(DeltaSeconds > 0.0) || !std::isfinite(DeltaSeconds)) DeltaSeconds = 0.0;
            if (DeltaSeconds > 0.0 && Config.RecoveryRate > 0.0)
            {
                for (int32_t i = 0; i < Data::NumHomeostatic; ++i)
                {
                    const Data::FHomeostaticDef& D = Data::Homeostatic[i];
                    const double Keep = std::exp(-DeltaSeconds * Config.RecoveryRate / (D.LatencyMs * 1e-3));
                    Homeostatic[i] = D.Resting + (Homeostatic[i] - D.Resting) * Keep;
                }
            }
            State.ElapsedSeconds += DeltaSeconds;
            Refresh();
            return State;
        }

        // ---- Homeostatic variables ----

        /** Set a variable. These are concentrations, ratios and fractions: negative becomes 0. */
        void SetHomeostatic(int32_t Index, double Value)
        {
            if (Index < 0 || Index >= Data::NumHomeostatic || !std::isfinite(Value)) return;
            Homeostatic[Index] = Value < 0.0 ? 0.0 : Value;
            Refresh();
        }

        /** Move a variable by Delta from where it is now. */
        void Disturb(int32_t Index, double Delta)
        {
            if (Index < 0 || Index >= Data::NumHomeostatic) return;
            SetHomeostatic(Index, Homeostatic[Index] + Delta);
        }

        // ---- Organelle parameters ----

        double GetParameter(int32_t Index) const
        {
            return (Index >= 0 && Index < Data::NumParameters) ? Parameters[Index] : 0.0;
        }

        /** Store any finite value; ranges are reported, not enforced (see the header comment). */
        void SetParameter(int32_t Index, double Value)
        {
            if (Index < 0 || Index >= Data::NumParameters || !std::isfinite(Value)) return;
            Parameters[Index] = Value;
            Refresh();
        }

        bool IsParameterInRange(int32_t Index) const
        {
            if (Index < 0 || Index >= Data::NumParameters) return false;
            return Parameters[Index] >= Data::Parameters[Index].Min && Parameters[Index] <= Data::Parameters[Index].Max;
        }

        // ---- Pathological states ----

        /**
         * Raise or clear a trigger the contract names but gives no parameter for, such as
         * "cathepsin_deficiency". Returns false for a trigger that is evaluated from cell state.
         */
        bool SetExternalTrigger(int32_t Trigger, bool bActive)
        {
            if (Trigger < 0 || Trigger >= Data::NumTriggers) return false;
            if (Data::Triggers[Trigger].Kind != Data::TriggerExternal) return false;
            bRaised[Trigger] = bActive;
            Refresh();
            return true;
        }

        bool IsTriggerActive(int32_t Trigger) const
        {
            if (Trigger < 0 || Trigger >= Data::NumTriggers) return false;
            const Data::FTriggerDef& T = Data::Triggers[Trigger];
            if (T.Kind == Data::TriggerExternal) return bRaised[Trigger];
            const double Value = T.Kind == Data::TriggerParameter ? Parameters[T.Index] : Homeostatic[T.Index];
            return T.Op == '<' ? Value < T.Threshold : Value > T.Threshold;
        }

    private:
        /** Not "Value < 0 ? 0": that would let -0.0 through, and 0 / (negative span) is -0.0. */
        static double Clamp01(double Value) { return Value > 0.0 ? (Value > 1.0 ? 1.0 : Value) : 0.0; }

        void Refresh()
        {
            EStatus Worst = EStatus::Normal;
            double Stress = 0.0;
            for (int32_t i = 0; i < Data::NumHomeostatic; ++i)
            {
                const Data::FHomeostaticDef& D = Data::Homeostatic[i];
                FHomeostaticState& S = State.Homeostatic[i];
                S.Value = Homeostatic[i];

                // The thresholds lie on one side of rest: above it for calcium, below it for ATP/ADP.
                const double Side = D.Alarm >= D.Resting ? 1.0 : -1.0;
                const bool bPastAlarm = Side * (S.Value - D.Alarm) > 0.0;
                const bool bPastPathology = D.bHasPathology && Side * (S.Value - D.Pathology) > 0.0;
                S.Status = bPastPathology ? EStatus::Pathology : (bPastAlarm ? EStatus::Alarm : EStatus::Normal);

                const double Limit = D.bHasPathology ? D.Pathology : D.Alarm;
                S.Excursion = Clamp01((S.Value - D.Resting) / (Limit - D.Resting));

                if (S.Status > Worst) Worst = S.Status;
                if (S.Excursion > Stress) Stress = S.Excursion;
            }

            State.NumActivePathologies = 0;
            for (int32_t p = 0; p < Data::NumPathologies; ++p)
            {
                const Data::FPathologyDef& P = Data::Pathologies[p];
                bool bActive = false;
                for (int32_t t = P.FirstTrigger; t < P.FirstTrigger + P.NumTriggers; ++t)
                {
                    bActive = bActive || IsTriggerActive(t);
                }
                State.bPathologyActive[p] = bActive;
                if (bActive) ++State.NumActivePathologies;
            }
            if (State.NumActivePathologies > 0) Worst = EStatus::Pathology;

            State.Energy = 1.0 - State.Homeostatic[AtpAdpRatio].Excursion;
            State.Stress = Stress;
            State.Worst = Worst;
        }

        FConfig Config;
        FState State;
        double Parameters[Data::NumParameters] = {};
        double Homeostatic[Data::NumHomeostatic] = {};
        bool bRaised[Data::NumTriggers] = {};
    };
}
