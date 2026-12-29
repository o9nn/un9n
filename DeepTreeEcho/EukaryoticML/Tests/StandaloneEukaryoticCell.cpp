// StandaloneEukaryoticCell.cpp
// Does the cell model do what the EukaryoticML contract says, and only that?
//
// Compiles the real EukaryoticCell.h and the generated EukaryoticCellData.h - no mirrored logic.
//
//   [1] the data        - the generated tables are the contract's: counts, defaults, layout
//   [2] thresholds      - alarm and pathology status on the right side of rest, strictly beyond
//   [3] recovery        - a disturbed variable returns to rest on its own latency, at any frame rate
//   [4] pathologies     - each state fires on each of its triggers, and on nothing else
//   [5] the equations   - Michaelis-Menten with competitive inhibition; adenylate energy charge
//   [6] the API table   - latencies are the contract's; nothing claims to implement a method
//   [7] bad input       - NaN, infinity, negative time and bad indices change nothing
//
// Build & run:
//   g++ -std=c++17 -O2 -o cell StandaloneEukaryoticCell.cpp && ./cell

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../EukaryoticCell.h"

namespace
{
int TestsFailed = 0;
void Check(bool bCond, const std::string& Label)
{
    std::printf("  [%s] %s\n", bCond ? "PASS" : "FAIL", Label.c_str());
    if (!bCond) ++TestsFailed;
}

bool Near(double A, double B, double Tolerance = 1e-9) { return std::fabs(A - B) <= Tolerance; }

using namespace EukaryoticML;

bool Active(const FCell& Cell, const char* PathologyId)
{
    const int32_t Index = FindPathology(PathologyId);
    return Index >= 0 && Cell.GetState().bPathologyActive[Index];
}
}

int main()
{
    std::printf("=== Eukaryotic cell (EML contract %s) ===\n", Data::EmlVersion);

    // ---------------------------------------------------------------------------------------
    std::printf("\n[1] The generated data\n");
    {
        Check(Data::NumOrganelles == 8 && Data::NumParameters == 89 && Data::NumHomeostatic == 5 &&
              Data::NumApiMethods == 30 && Data::NumTimescales == 8 && Data::NumEnzymes == 12 &&
              Data::NumPathologies == 5 && Data::NumTriggers == 11,
              "8 organelles, 89 numeric parameters, 5 homeostatic variables, 30 API methods, 12 enzymes, 5 pathologies");

        Check(std::strlen(Data::ManifestHash) == 64 && std::strcmp(Data::ContractId, "eukaryotic-ml-spec") == 0,
              "carries the contract id and its 64-character manifest hash");

        bool bTiled = true, bInRange = true;
        int32_t Next = 0;
        for (int32_t o = 0; o < Data::NumOrganelles; ++o)
        {
            const Data::FOrganelleDef& O = Data::Organelles[o];
            bTiled = bTiled && O.FirstParameter == Next && O.NumParameters > 0;
            for (int32_t i = O.FirstParameter; i < O.FirstParameter + O.NumParameters; ++i)
            {
                const Data::FParameterDef& P = Data::Parameters[i];
                bTiled = bTiled && P.Organelle == o;
                bInRange = bInRange && P.Min <= P.Max && P.Value >= P.Min && P.Value <= P.Max;
            }
            Next += O.NumParameters;
        }
        Check(bTiled && Next == Data::NumParameters, "the organelles tile the parameter table");
        Check(bInRange, "every default lies inside its range");

        Check(FindOrganelle("er") == FindOrganelle("endoplasmic_reticulum") && FindOrganelle("er") >= 0 &&
              FindOrganelle("cytoplasm") == -1,
              "\"er\" resolves to the endoplasmic reticulum; \"cytoplasm\" is not an organelle");

        const int32_t Potential = FindParameter("mitochondria", "membrane_potential_mV");
        Check(Potential >= 0 && Data::Parameters[Potential].Value == -155.0 &&
              Data::Parameters[Potential].ThresholdKind == Data::ThresholdPathology &&
              Data::Parameters[Potential].Threshold == -90.0 && FindParameter("nucleus", "membrane_potential_mV") == -1,
              "mitochondrial membrane potential: -155 mV, pathology at -90 mV; lookups are per organelle");

        Check(FindHomeostatic("ros_fraction") == Ros && FindHomeostatic("cytoplasmic_free_calcium_nM") == Calcium &&
              Data::Homeostatic[Calcium].Resting == 100.0 && Data::Homeostatic[Calcium].Alarm == 500.0 &&
              Data::Homeostatic[Calcium].Pathology == 1000.0 && !Data::Homeostatic[Ip3].bHasPathology,
              "calcium rests at 100 nM, alarm 500, pathology 1000; IP3 has no pathology threshold");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[2] Thresholds\n");
    {
        FCell Cell;
        const FState& S = Cell.GetState();
        bool bRest = S.Worst == EStatus::Normal && S.NumActivePathologies == 0 && S.Energy == 1.0 && S.Stress == 0.0;
        for (int32_t i = 0; i < Data::NumHomeostatic; ++i)
        {
            bRest = bRest && S.Homeostatic[i].Value == Data::Homeostatic[i].Resting &&
                    S.Homeostatic[i].Status == EStatus::Normal && S.Homeostatic[i].Excursion == 0.0;
        }
        Check(bRest, "at rest: everything normal, energy 1, stress 0, no pathological state");

        // ATP/ADP's thresholds are below rest, so its excursion divides by a negative span.
        Check(!std::signbit(S.Homeostatic[AtpAdpRatio].Excursion) && !std::signbit(S.Stress),
              "an excursion of zero is +0, never -0");

        Cell.SetHomeostatic(Calcium, 500.0);
        const bool bAtAlarm = S.Homeostatic[Calcium].Status == EStatus::Normal;
        Cell.SetHomeostatic(Calcium, 500.5);
        const bool bPastAlarm = S.Homeostatic[Calcium].Status == EStatus::Alarm;
        Cell.SetHomeostatic(Calcium, 1000.0);
        const bool bAtPathology = S.Homeostatic[Calcium].Status == EStatus::Alarm && S.Homeostatic[Calcium].Excursion == 1.0;
        Cell.SetHomeostatic(Calcium, 1000.5);
        Check(bAtAlarm && bPastAlarm && bAtPathology && S.Homeostatic[Calcium].Status == EStatus::Pathology,
              "calcium: normal at exactly 500 nM, alarm beyond it, pathology only beyond 1000 nM");

        Cell.Reset();
        Cell.SetHomeostatic(Calcium, 20.0);
        Check(S.Homeostatic[Calcium].Status == EStatus::Normal && S.Homeostatic[Calcium].Excursion == 0.0 && S.Stress == 0.0,
              "calcium below rest is not an excursion: its thresholds are above rest");

        // ATP/ADP is the one whose thresholds are BELOW rest (rest 5, alarm 2, pathology 1).
        Cell.Reset();
        Cell.SetHomeostatic(AtpAdpRatio, 9.0);
        const bool bSurplus = S.Homeostatic[AtpAdpRatio].Status == EStatus::Normal && S.Energy == 1.0;
        Cell.SetHomeostatic(AtpAdpRatio, 3.0);
        const bool bHalf = S.Homeostatic[AtpAdpRatio].Status == EStatus::Normal && Near(S.Energy, 0.5) && Near(S.Stress, 0.5);
        Cell.SetHomeostatic(AtpAdpRatio, 1.5);
        const bool bAlarm = S.Homeostatic[AtpAdpRatio].Status == EStatus::Alarm && Near(S.Energy, 0.125);
        Cell.SetHomeostatic(AtpAdpRatio, 0.8);
        std::printf("      ATP/ADP 9 / 3 / 1.5 / 0.8 -> energy 1 / 0.5 / 0.125 / %.0f\n", S.Energy);
        Check(bSurplus && bHalf && bAlarm && S.Homeostatic[AtpAdpRatio].Status == EStatus::Pathology && S.Energy == 0.0,
              "ATP/ADP: a surplus is normal, 1.5 is an alarm, 0.8 is pathology; energy falls from 1 to 0");

        Cell.Reset();
        Cell.SetHomeostatic(Ip3, 6000.0);
        Check(S.Homeostatic[Ip3].Status == EStatus::Alarm && S.Homeostatic[Ip3].Excursion == 1.0 && S.Worst == EStatus::Alarm,
              "IP3 can only reach alarm: the contract gives it no pathology threshold");

        Cell.Reset();
        Cell.SetHomeostatic(Ros, 0.03);
        Cell.SetHomeostatic(CyclicAmp, 1400.0);
        Check(Near(S.Homeostatic[Ros].Excursion, 0.5) && Near(S.Homeostatic[CyclicAmp].Excursion, 0.25) && Near(S.Stress, 0.5),
              "stress is the largest excursion, not the sum");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[3] Recovery\n");
    {
        FCell Cell;
        Cell.SetHomeostatic(Calcium, 600.0);
        Cell.Tick(0.1);     // calcium's latency is 100 ms
        const double AfterOneLatency = Cell.GetState().Homeostatic[Calcium].Value;
        std::printf("      calcium 600 nM -> %.2f nM after one 100 ms latency (rest 100)\n", AfterOneLatency);
        Check(Near(AfterOneLatency, 100.0 + 500.0 / std::exp(1.0), 1e-9),
              "after one latency the gap to rest has shrunk by 1/e");

        FCell Fine;
        Fine.SetHomeostatic(Calcium, 600.0);
        for (int32_t i = 0; i < 100; ++i) Fine.Tick(0.001);
        Check(Near(Fine.GetState().Homeostatic[Calcium].Value, AfterOneLatency, 1e-9) &&
              Near(Fine.GetState().ElapsedSeconds, 0.1, 1e-12),
              "100 ticks of 1 ms land where one tick of 100 ms does");

        // Each variable recovers on its own latency: 1 s is 10 calcium latencies but 1/60 of ROS's.
        FCell Both;
        Both.SetHomeostatic(Calcium, 600.0);
        Both.SetHomeostatic(Ros, 0.04);
        Both.Tick(1.0);
        std::printf("      after 1 s: calcium %.3f nM (rest 100), ROS %.5f (rest 0.01)\n",
                    Both.GetState().Homeostatic[Calcium].Value, Both.GetState().Homeostatic[Ros].Value);
        Check(Near(Both.GetState().Homeostatic[Calcium].Value, 100.0, 0.05) &&
              Near(Both.GetState().Homeostatic[Ros].Value, 0.01 + 0.03 * std::exp(-1.0 / 60.0), 1e-12) &&
              Both.GetState().Homeostatic[Ros].Status == EStatus::Alarm,
              "calcium is back within a second; ROS, with a 60 s latency, is still in alarm");

        Both.Tick(600.0);
        Check(Both.GetState().Worst == EStatus::Normal && Both.GetState().Stress < 1e-3, "ten minutes later everything is normal again");

        FConfig Off;
        Off.RecoveryRate = 0.0;
        FCell Stuck(Off);
        Stuck.SetHomeostatic(Calcium, 600.0);
        Stuck.Tick(100.0);
        FConfig Fast;
        Fast.RecoveryRate = 2.0;
        FCell Quick(Fast);
        Quick.SetHomeostatic(Calcium, 600.0);
        Quick.Tick(0.05);
        Check(Stuck.GetState().Homeostatic[Calcium].Value == 600.0 &&
              Near(Quick.GetState().Homeostatic[Calcium].Value, AfterOneLatency, 1e-9),
              "RecoveryRate 0 holds a disturbance; 2 recovers in half the time");

        Cell.Reset();
        Cell.Disturb(AtpAdpRatio, -4.5);
        Cell.Disturb(AtpAdpRatio, -4.5);
        Check(Cell.GetState().Homeostatic[AtpAdpRatio].Value == 0.0, "a variable cannot be driven below zero");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[4] Pathological states\n");
    {
        FCell Cell;
        const int32_t Potential = FindParameter("mitochondria", "membrane_potential_mV");

        // mitochondrial_dysfunction has three triggers; each one alone must fire it.
        Cell.SetParameter(Potential, -90.0);
        const bool bAtBound = !Active(Cell, "mitochondrial_dysfunction") && Cell.IsParameterInRange(Potential);
        Cell.SetParameter(Potential, -85.0);
        const bool bByPotential = Active(Cell, "mitochondrial_dysfunction") && !Cell.IsParameterInRange(Potential) &&
                                  Cell.GetState().Worst == EStatus::Pathology && Cell.GetState().NumActivePathologies == 1;
        Cell.Reset();
        Cell.SetHomeostatic(AtpAdpRatio, 0.9);
        const bool bByEnergy = Active(Cell, "mitochondrial_dysfunction");
        Cell.Reset();
        Cell.SetHomeostatic(Ros, 0.06);
        const bool bByRos = Active(Cell, "mitochondrial_dysfunction");
        Check(bAtBound && bByPotential && bByEnergy && bByRos,
              "mitochondrial dysfunction fires on depolarization past -90 mV, on ATP/ADP below 1, or on ROS above 0.05");
        Check(Cell.GetParameter(Potential) == -155.0, "Reset puts the parameter back at the contract's default");

        // The pathological membrane potential and lysosomal pH lie outside their declared ranges,
        // so a range that clamped would make those two states unreachable.
        Cell.Reset();
        const int32_t LysosomePh = FindParameter("lysosome", "luminal_pH");
        Cell.SetParameter(LysosomePh, 5.5);
        const bool bPhAtBound = !Active(Cell, "lysosomal_storage_disease");
        Cell.SetParameter(LysosomePh, 5.6);
        Check(bPhAtBound && Active(Cell, "lysosomal_storage_disease") && !Cell.IsParameterInRange(LysosomePh),
              "lysosomal pH 5.6 is stored though out of range, and fires lysosomal storage disease");

        Cell.Reset();
        Cell.SetParameter(FindParameter("er", "protein_folding_capacity_fraction"), 0.4);
        Cell.SetParameter(FindParameter("nucleus", "nuclear_envelope_integrity"), 0.4);
        Check(Active(Cell, "er_stress_chronic_upr") && Active(Cell, "dna_damage_checkpoint_failure") &&
              !Active(Cell, "mitochondrial_dysfunction") && Cell.GetState().NumActivePathologies == 2,
              "ER folding capacity 0.4 and nuclear envelope integrity 0.4 each fire their own state only");

        // Five triggers name no parameter. They stay off until a caller raises them.
        Cell.Reset();
        const int32_t Cathepsin = FindTrigger("cathepsin_deficiency");
        const int32_t Evaluated = FindTrigger("ros_fraction > 0.05");
        const bool bOffByDefault = !Active(Cell, "cytoskeletal_disintegration") && !Active(Cell, "lysosomal_storage_disease");
        const bool bRaised = Cell.SetExternalTrigger(Cathepsin, true) && Active(Cell, "lysosomal_storage_disease");
        const bool bRefused = !Cell.SetExternalTrigger(Evaluated, true) && !Active(Cell, "mitochondrial_dysfunction");
        Cell.SetExternalTrigger(FindTrigger("actin_severing_pathological"), true);
        const bool bCytoskeleton = Active(Cell, "cytoskeletal_disintegration");
        Cell.SetExternalTrigger(Cathepsin, false);
        Check(bOffByDefault && bRaised && bRefused && bCytoskeleton && !Active(Cell, "lysosomal_storage_disease"),
              "a named condition can be raised and cleared by the caller; a computed trigger cannot be forced");

        int32_t External = 0;
        for (int32_t t = 0; t < Data::NumTriggers; ++t) External += Data::Triggers[t].Kind == Data::TriggerExternal ? 1 : 0;
        Check(External == 5, "5 of the 11 triggers are named conditions; 6 are computed from cell state");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[5] The contract's equations\n");
    {
        const int32_t Hexokinase = FindEnzyme("hexokinase_1");      // Km 100 uM, Vmax 200, G6P Ki 100 uM
        const Data::FEnzymeDef& E = Data::Enzymes[Hexokinase];

        const FReactionRate AtKm = ReactionRate(Hexokinase, E.KmUM);
        Check(AtKm.bValid && Near(AtKm.Rate, E.VmaxUmolPerMinPerMg / 2.0) && Near(AtKm.SaturationFraction, 0.5) && AtKm.InhibitionFactor == 1.0,
              "substrate at Km gives half of Vmax");

        const double G6P[1] = { 100.0 };
        const FReactionRate Inhibited = ReactionRate(Hexokinase, E.KmUM, G6P);
        std::printf("      hexokinase at [S] = Km: %.2f uninhibited, %.2f with G6P at its Ki (Vmax %.0f)\n",
                    AtKm.Rate, Inhibited.Rate, E.VmaxUmolPerMinPerMg);
        Check(Inhibited.bValid && Near(Inhibited.InhibitionFactor, 2.0) && Near(Inhibited.Rate, E.VmaxUmolPerMinPerMg / 3.0),
              "inhibitor at its Ki doubles the apparent Km: the rate at [S] = Km falls to Vmax/3");

        const FReactionRate Saturated = ReactionRate(Hexokinase, 1e9, G6P);
        Check(Near(Saturated.Rate, E.VmaxUmolPerMinPerMg, 1e-3) && ReactionRate(Hexokinase, 0.0).Rate == 0.0,
              "competitive inhibition is overcome by substrate: Vmax is still reached; no substrate, no rate");

        const int32_t Pfk = FindEnzyme("phosphofructokinase_1");    // two competitive inhibitors: ATP 500, citrate 100
        const double Two[2] = { 500.0, 100.0 };
        Check(Data::Enzymes[Pfk].NumInhibitors == 2 && Near(ReactionRate(Pfk, 50.0, Two).InhibitionFactor, 3.0),
              "two inhibitors each at their Ki give an inhibition factor of 3");

        const double Negative[1] = { -1.0 };
        Check(!ReactionRate(-1, 10.0).bValid && !ReactionRate(Data::NumEnzymes, 10.0).bValid &&
              !ReactionRate(Hexokinase, -1.0).bValid && !ReactionRate(Hexokinase, std::nan("")).bValid &&
              !ReactionRate(Hexokinase, 10.0, Negative).bValid,
              "an unknown enzyme or a negative or NaN concentration is reported invalid, not computed");

        EEnergyStatus Status = EEnergyStatus::Invalid;
        const bool bPure = EnergyCharge(1.0, 0.0, 0.0) == 1.0 && EnergyCharge(0.0, 1.0, 0.0) == 0.5 && EnergyCharge(0.0, 0.0, 1.0) == 0.0;
        const double Cytoplasm = EnergyCharge(3.0, 0.3, 0.0, &Status);   // the contract's cytoplasmic ATP and ADP, mM
        std::printf("      energy charge at the contract's cytoplasmic ATP 3 mM / ADP 0.3 mM: %.4f\n", Cytoplasm);
        Check(bPure && Near(Cytoplasm, 3.15 / 3.3) && Status == EEnergyStatus::Normal,
              "energy charge is 1 for pure ATP, 0.5 for pure ADP, 0 for pure AMP");

        Check(ClassifyEnergyCharge(0.85) == EEnergyStatus::Normal && ClassifyEnergyCharge(0.849) == EEnergyStatus::Stressed &&
              ClassifyEnergyCharge(0.70) == EEnergyStatus::Stressed && ClassifyEnergyCharge(0.699) == EEnergyStatus::Critical,
              "normal from 0.85, stressed from 0.70, critical below");

        EEnergyStatus Bad = EEnergyStatus::Normal;
        const double Zero = EnergyCharge(0.0, 0.0, 0.0, &Bad);
        EEnergyStatus Neg = EEnergyStatus::Normal;
        EnergyCharge(1.0, -0.5, 0.0, &Neg);
        Check(Zero == 0.0 && Bad == EEnergyStatus::Invalid && Neg == EEnergyStatus::Invalid,
              "all-zero or negative concentrations are invalid, not a division by zero");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[6] The API table\n");
    {
        const int32_t Activate = FindApiMethod("nucleus", "activate_gene");
        const int32_t Release = FindApiMethod("er", "release_calcium");
        Check(Activate >= 0 && Data::ApiMethods[Activate].LatencyMs == 300000.0 && Data::ApiMethods[Activate].NumErrorStates == 3 &&
              Release >= 0 && Data::ApiMethods[Release].LatencyMs == 100.0,
              "nucleus.activate_gene takes 5 minutes; er.release_calcium takes 100 ms");

        bool bPositive = true;
        for (int32_t i = 0; i < Data::NumApiMethods; ++i) bPositive = bPositive && Data::ApiMethods[i].LatencyMs > 0.0;
        Check(bPositive && FindApiMethod("nucleus", "release_calcium") == -1 && FindApiMethod("endoplasmic_reticulum", "release_calcium") == -1,
              "every method has a latency; lookups need the module exactly as the contract's API names it");

        bool bOrdered = true;
        for (int32_t i = 0; i < Data::NumTimescales; ++i)
        {
            const Data::FTimescaleDef& T = Data::Timescales[i];
            bOrdered = bOrdered && T.MinMs <= T.TypicalMs && T.TypicalMs <= T.MaxMs;
        }
        Check(bOrdered, "every timescale's typical value lies inside its range");
    }

    // ---------------------------------------------------------------------------------------
    std::printf("\n[7] Bad input\n");
    {
        FCell Cell;
        Cell.SetHomeostatic(Calcium, std::nan(""));
        Cell.SetHomeostatic(Calcium, INFINITY);
        Cell.SetHomeostatic(-1, 5.0);
        Cell.SetHomeostatic(Data::NumHomeostatic, 5.0);
        Cell.Disturb(99, 1.0);
        Cell.SetParameter(-1, 1.0);
        Cell.SetParameter(Data::NumParameters, 1.0);
        Cell.SetParameter(0, std::nan(""));
        Cell.Tick(-1.0);
        Cell.Tick(std::nan(""));
        Cell.Tick(INFINITY);
        const FState& S = Cell.GetState();
        Check(S.Homeostatic[Calcium].Value == 100.0 && S.ElapsedSeconds == 0.0 && S.Worst == EStatus::Normal &&
              Cell.GetParameter(0) == Data::Parameters[0].Value && Cell.GetParameter(-1) == 0.0 &&
              !Cell.IsParameterInRange(-1) && !Cell.IsTriggerActive(-1) && !Cell.SetExternalTrigger(99, true),
              "NaN, infinity, negative time and out-of-range indices leave the cell untouched");

        FConfig Bad;
        Bad.RecoveryRate = -3.0;
        FCell Guarded(Bad);
        Guarded.SetHomeostatic(Calcium, 600.0);
        Guarded.Tick(1.0);
        Check(Guarded.GetConfig().RecoveryRate == 0.0 && Guarded.GetState().Homeostatic[Calcium].Value == 600.0,
              "a negative recovery rate is treated as no recovery, not as runaway growth");

        Check(FindOrganelle(nullptr) == -1 && FindParameter(nullptr, "x") == -1 && FindParameter("nucleus", nullptr) == -1 &&
              FindHomeostatic(nullptr) == -1 && FindEnzyme(nullptr) == -1 && FindApiMethod(nullptr, nullptr) == -1 &&
              FindPathology(nullptr) == -1 && FindTrigger(nullptr) == -1,
              "lookups return -1 for a null name");
    }

    std::printf("\n%s\n", TestsFailed == 0 ? "=== EukaryoticCell=success ===" : "=== FAILURES PRESENT ===");
    return TestsFailed;
}
