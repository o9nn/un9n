#!/usr/bin/env python3
"""
EukaryoticML contract tooling.

Model/eml_contract.json is the EukaryoticML (EML) specification contract, kept exactly as
received. This script turns the parts of it that are plain data into C++ tables, and checks it.

    python3 regenerate.py            write ../EukaryoticCellData.h from the contract
    python3 regenerate.py --check    verify the manifest hash, the stated counts, and that the
                                     committed header is what the contract produces (exit 1 if not)
    python3 regenerate.py --lint     list places where the contract disagrees with itself

The manifest hash is SHA-256 over the contract's canonical JSON - sorted keys, compact
separators, non-ASCII kept as is - with the manifest_hash field itself left out.

--lint is informational and always exits 0. The contract is not edited to resolve what it
reports; where the header needs a decision (the "er" / "endoplasmic_reticulum" alias, which
table a trigger refers to), the decision is made here and written down beside the code.

Needs only this repository and the Python standard library, so CI runs --check.
"""

import argparse
import hashlib
import json
import os
import re
import sys

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
CONTRACT = os.path.join(HERE, "eml_contract.json")
HEADER = os.path.join(HERE, "..", "EukaryoticCellData.h")

# The contract names the endoplasmic reticulum "endoplasmic_reticulum" in eml_config_schema and
# "er" in api_methods, in the protocols and in pathology triggers. Same organelle.
ORGANELLE_ALIASES = {"er": "endoplasmic_reticulum"}

# Quantities the contract states twice. Pairs of (label, path, path) compared by --lint.
COPY_NUMBER_PAIRS = [
    ("Complex I", ("protein_complexes", "Complex_I", "copy_number_per_cell"),
     ("enzyme", "complex_i_nadh_dehydrogenase")),
    ("ATP synthase", ("protein_complexes", "ATP_synthase", "copy_number_per_cell"),
     ("enzyme", "atp_synthase")),
    ("ribosomes", ("protein_complexes", "ribosome_80S", "copy_number_per_cell"),
     ("parameter", "ribosome", "ribosome_count")),
    ("nuclear pores", ("protein_complexes", "nuclear_pore_complex", "copy_number_per_cell"),
     ("parameter", "nucleus", "nuclear_pore_complex_count")),
]

COUNT_FIELDS = [
    ("api_method_count", "api_methods"),
    ("organelle_count", "eml_config_schema"),
    ("enzyme_kinetics_count", "enzyme_kinetics"),
    ("molecular_species_count", "molecular_species"),
    ("protein_complex_count", "protein_complexes"),
    ("rtk_signaling_pathway_count", "rtk_signaling_pathways"),
    ("gpcr_signaling_pathway_count", "gpcr_signaling_pathways"),
    ("stress_response_pathway_count", "stress_response_pathways"),
]


def load_contract():
    with open(CONTRACT, encoding="utf-8") as f:
        return json.load(f)


def manifest_hash(contract):
    body = {k: v for k, v in contract.items() if k != "manifest_hash"}
    text = json.dumps(body, sort_keys=True, separators=(",", ":"), ensure_ascii=False)
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def numeric_parameters(organelle):
    """(name, spec) for the parameters that are a single number. Enums and sets are left out."""
    return [(name, spec) for name, spec in organelle["parameters"].items() if is_number(spec.get("value"))]


# ---- C++ emission ---------------------------------------------------------------------------

def cpp_string(text):
    # A narrow C++ string literal holding the text as UTF-8. Non-ASCII bytes are written as octal
    # escapes: a u8 literal is char8_t in C++20 and no longer converts to const char*, and an
    # octal escape (three digits at most) cannot swallow a following character the way a hex
    # escape can.
    out = []
    for byte in text.encode("utf-8"):
        if byte == 0x5C:
            out.append(chr(0x5C) * 2)
        elif byte == 0x22:
            out.append(chr(0x5C) + chr(0x22))
        elif byte < 0x20:
            raise SystemExit(f"control character in contract text: {text!r}")
        elif byte >= 0x80:
            out.append(chr(0x5C) + format(byte, "03o"))
        else:
            out.append(chr(byte))
    return chr(0x22) + "".join(out) + chr(0x22)


def cpp_number(value):
    text = repr(float(value))
    return text if ("." in text or "e" in text or "inf" in text) else text + ".0"


def resolve_trigger(text, organelles, parameter_index, homeostatic_names):
    """
    A trigger such as "lysosome.luminal_pH > 5.5" as (kind, index, op, threshold).

    kind 1 = organelle parameter, 2 = homeostatic variable, 0 = not evaluable from cell state
    (a named condition such as "cathepsin_deficiency", or a quantity the contract defines no
    parameter for, such as unrepaired_dsb_count). Kind 0 triggers can still be raised by a caller.

    Resolution order for an unqualified name: a homeostatic variable (exactly, or with the
    contract's "cellular_" prefix), then an organelle parameter if exactly one has that name.
    The homeostatic table comes first because those are the values that move at run time.
    """
    match = re.fullmatch(r"(?:(\w+)\.)?(\w+)\s*([<>])\s*(-?\d+(?:\.\d+)?)", text)
    if not match:
        return (0, 0, "?", 0.0)
    qualifier, name, op, threshold = match.groups()
    threshold = float(threshold)
    if qualifier:
        organelle = ORGANELLE_ALIASES.get(qualifier, qualifier)
        if (organelle, name) in parameter_index:
            return (1, parameter_index[(organelle, name)], op, threshold)
        return (0, 0, "?", 0.0)
    for candidate in (name, "cellular_" + name):
        if candidate in homeostatic_names:
            return (2, homeostatic_names.index(candidate), op, threshold)
    owners = [key for key in parameter_index if key[1] == name]
    if len(owners) == 1:
        return (1, parameter_index[owners[0]], op, threshold)
    return (0, 0, "?", 0.0)


def emit_header(contract):
    organelles = contract["eml_config_schema"]
    homeostatic = contract["homeostatic_parameters"]
    methods = contract["api_methods"]
    timescales = contract["biological_timescales"]
    enzymes = contract["enzyme_kinetics"]
    pathologies = contract["pathological_error_states"]

    parameters = []          # flat, in organelle order
    organelle_rows = []
    parameter_index = {}
    for o, organelle in enumerate(organelles):
        first = len(parameters)
        for name, spec in numeric_parameters(organelle):
            if "pathology_threshold" in spec:
                kind, threshold = 1, spec["pathology_threshold"]
            elif "alarm_threshold" in spec:
                kind, threshold = 2, spec["alarm_threshold"]
            else:
                kind, threshold = 0, 0.0
            low, high = spec["range"]
            parameter_index[(organelle["organelle_id"], name)] = len(parameters)
            parameters.append((o, name, spec["unit"], spec["computational_analog"], spec["value"], low, high,
                               kind, threshold))
        organelle_rows.append((organelle["organelle_id"], organelle["display_name"],
                               organelle["computational_analog"], first, len(parameters) - first))

    homeostatic_names = [h["parameter"] for h in homeostatic]

    inhibitors = []
    enzyme_rows = []
    for enzyme in enzymes:
        first = len(inhibitors)
        for inhibitor in enzyme["inhibition"]["competitive_inhibitors"]:
            inhibitors.append((inhibitor["inhibitor_id"], inhibitor["ki_uM"]))
        kinetics = enzyme["kinetics"]
        enzyme_rows.append((enzyme["enzyme_id"], enzyme["display_name"], kinetics["km_uM"]["value"],
                            kinetics["kcat_per_s"]["value"], kinetics["vmax_umol_per_min_per_mg"]["value"],
                            first, len(inhibitors) - first))

    triggers = []
    pathology_rows = []
    for pathology in pathologies:
        first = len(triggers)
        for text in pathology["triggers"]:
            triggers.append((text,) + resolve_trigger(text, organelles, parameter_index, homeostatic_names))
        pathology_rows.append((pathology["error_id"], pathology["computational_analog"], first,
                               len(triggers) - first))

    for label, count in (("parameters", len(parameters)), ("triggers", len(triggers)),
                         ("inhibitors", len(inhibitors))):
        if count > 255:
            raise SystemExit(f"{label} table no longer fits a uint8 index")

    out = []
    w = out.append
    w("// EukaryoticCellData.h")
    w("// GENERATED by Model/regenerate.py from Model/eml_contract.json. Do not edit: rerun the script.")
    w("//")
    w(f"// EukaryoticML contract \"{contract['contract']}\", eml_version {contract['eml_version']}, "
      f"schema {contract['schema_version']}.")
    w("// Only the plain-data parts of the contract are here. Standard C++ only, so it compiles in the")
    w("// engine module and in the standalone harness alike.")
    w("")
    w("#pragma once")
    w("")
    w("#include <cstdint>")
    w("")
    w("namespace EukaryoticMLData")
    w("{")
    w(f"    inline constexpr const char* ContractId = {cpp_string(contract['contract'])};")
    w(f"    inline constexpr const char* EmlVersion = {cpp_string(contract['eml_version'])};")
    w(f"    inline constexpr const char* ManifestHash = {cpp_string(contract['manifest_hash'])};")
    w("")
    w(f"    inline constexpr int32_t NumOrganelles = {len(organelle_rows)};")
    w(f"    inline constexpr int32_t NumParameters = {len(parameters)};")
    w(f"    inline constexpr int32_t NumHomeostatic = {len(homeostatic)};")
    w(f"    inline constexpr int32_t NumApiMethods = {len(methods)};")
    w(f"    inline constexpr int32_t NumTimescales = {len(timescales)};")
    w(f"    inline constexpr int32_t NumEnzymes = {len(enzyme_rows)};")
    w(f"    inline constexpr int32_t NumInhibitors = {len(inhibitors)};")
    w(f"    inline constexpr int32_t NumPathologies = {len(pathology_rows)};")
    w(f"    inline constexpr int32_t NumTriggers = {len(triggers)};")
    w("")
    w("    struct FOrganelleDef")
    w("    {")
    w("        const char* Id;")
    w("        const char* DisplayName;")
    w("        const char* Analog;             // the contract's computational analog")
    w("        uint8_t FirstParameter;         // index into Parameters")
    w("        uint8_t NumParameters;")
    w("    };")
    w("")
    w("    inline constexpr FOrganelleDef Organelles[NumOrganelles] = {")
    for row in organelle_rows:
        w(f"        {{ {cpp_string(row[0])}, {cpp_string(row[1])}, {cpp_string(row[2])}, {row[3]}, {row[4]} }},")
    w("    };")
    w("")
    w("    /** Threshold kinds for a parameter. */")
    w("    inline constexpr uint8_t ThresholdNone = 0;")
    w("    inline constexpr uint8_t ThresholdPathology = 1;")
    w("    inline constexpr uint8_t ThresholdAlarm = 2;")
    w("")
    w("    /** A numeric organelle parameter. Enum- and set-valued parameters are not included. */")
    w("    struct FParameterDef")
    w("    {")
    w("        uint8_t Organelle;              // index into Organelles")
    w("        const char* Name;")
    w("        const char* Unit;")
    w("        const char* Analog;")
    w("        double Value;                   // the contract's default")
    w("        double Min;")
    w("        double Max;")
    w("        uint8_t ThresholdKind;")
    w("        double Threshold;               // meaningful only when ThresholdKind != ThresholdNone")
    w("    };")
    w("")
    w("    inline constexpr FParameterDef Parameters[NumParameters] = {")
    for (o, name, unit, analog, value, low, high, kind, threshold) in parameters:
        if organelle_rows[o][3] == parameter_index[(organelle_rows[o][0], name)]:
            w(f"        // {organelle_rows[o][0]}")
        w(f"        {{ {o}, {cpp_string(name)}, {cpp_string(unit)}, {cpp_string(analog)}, "
          f"{cpp_number(value)}, {cpp_number(low)}, {cpp_number(high)}, {kind}, {cpp_number(threshold)} }},")
    w("    };")
    w("")
    w("    /** A variable the cell holds near a resting value. */")
    w("    struct FHomeostaticDef")
    w("    {")
    w("        const char* Name;")
    w("        const char* Unit;")
    w("        const char* Analog;")
    w("        const char* FeedbackLoop;       // what restores it")
    w("        double Resting;")
    w("        double Min;                     // physiological range")
    w("        double Max;")
    w("        double Alarm;")
    w("        bool bHasPathology;")
    w("        double Pathology;")
    w("        double LatencyMs;")
    w("    };")
    w("")
    w("    inline constexpr FHomeostaticDef Homeostatic[NumHomeostatic] = {")
    for h in homeostatic:
        has = "pathology_threshold" in h
        w(f"        {{ {cpp_string(h['parameter'])}, {cpp_string(h['unit'])}, {cpp_string(h['computational_analog'])}, "
          f"{cpp_string(h['feedback_loop'])},")
        w(f"          {cpp_number(h['resting_value'])}, {cpp_number(h['range'][0])}, {cpp_number(h['range'][1])}, "
          f"{cpp_number(h['alarm_threshold'])}, {'true' if has else 'false'}, "
          f"{cpp_number(h['pathology_threshold'] if has else 0.0)}, {cpp_number(h['signal_latency_ms'])} }},")
    w("    };")
    w("")
    w("    /** An API method the contract declares. Signatures are in the JSON; only timing is here. */")
    w("    struct FApiMethodDef")
    w("    {")
    w("        const char* Module;")
    w("        const char* Method;")
    w("        double LatencyMs;")
    w("        uint8_t NumErrorStates;")
    w("    };")
    w("")
    w("    inline constexpr FApiMethodDef ApiMethods[NumApiMethods] = {")
    for m in methods:
        w(f"        {{ {cpp_string(m['module'])}, {cpp_string(m['method'])}, {cpp_number(m['signal_latency_ms'])}, "
          f"{len(m['error_states'])} }},")
    w("    };")
    w("")
    w("    struct FTimescaleDef")
    w("    {")
    w("        const char* SignalClass;")
    w("        double MinMs;")
    w("        double MaxMs;")
    w("        double TypicalMs;")
    w("    };")
    w("")
    w("    inline constexpr FTimescaleDef Timescales[NumTimescales] = {")
    for t in timescales:
        w(f"        {{ {cpp_string(t['signal_class'])}, {cpp_number(t['range_ms'][0])}, "
          f"{cpp_number(t['range_ms'][1])}, {cpp_number(t['typical_ms'])} }},")
    w("    };")
    w("")
    w("    struct FInhibitorDef")
    w("    {")
    w("        const char* Id;")
    w("        double KiUM;")
    w("    };")
    w("")
    w("    /** Competitive inhibitors only: the ones the contract's rate equation uses. */")
    w("    inline constexpr FInhibitorDef Inhibitors[NumInhibitors] = {")
    for name, ki in inhibitors:
        w(f"        {{ {cpp_string(name)}, {cpp_number(ki)} }},")
    w("    };")
    w("")
    w("    struct FEnzymeDef")
    w("    {")
    w("        const char* Id;")
    w("        const char* DisplayName;")
    w("        double KmUM;")
    w("        double KcatPerS;")
    w("        double VmaxUmolPerMinPerMg;")
    w("        uint8_t FirstInhibitor;         // index into Inhibitors")
    w("        uint8_t NumInhibitors;")
    w("    };")
    w("")
    w("    inline constexpr FEnzymeDef Enzymes[NumEnzymes] = {")
    for row in enzyme_rows:
        w(f"        {{ {cpp_string(row[0])}, {cpp_string(row[1])}, {cpp_number(row[2])}, {cpp_number(row[3])}, "
          f"{cpp_number(row[4])}, {row[5]}, {row[6]} }},")
    w("    };")
    w("")
    w("    /** What a pathology trigger refers to. */")
    w("    inline constexpr uint8_t TriggerExternal = 0;       // not computable from cell state")
    w("    inline constexpr uint8_t TriggerParameter = 1;      // Index is into Parameters")
    w("    inline constexpr uint8_t TriggerHomeostatic = 2;    // Index is into Homeostatic")
    w("")
    w("    struct FTriggerDef")
    w("    {")
    w("        const char* Text;               // as written in the contract")
    w("        uint8_t Kind;")
    w("        uint8_t Index;")
    w("        char Op;                        // '<' or '>'; '?' when Kind is TriggerExternal")
    w("        double Threshold;")
    w("    };")
    w("")
    w("    inline constexpr FTriggerDef Triggers[NumTriggers] = {")
    for text, kind, index, op, threshold in triggers:
        w(f"        {{ {cpp_string(text)}, {kind}, {index}, '{op}', {cpp_number(threshold)} }},")
    w("    };")
    w("")
    w("    struct FPathologyDef")
    w("    {")
    w("        const char* Id;")
    w("        const char* Analog;")
    w("        uint8_t FirstTrigger;           // index into Triggers")
    w("        uint8_t NumTriggers;")
    w("    };")
    w("")
    w("    inline constexpr FPathologyDef Pathologies[NumPathologies] = {")
    for row in pathology_rows:
        w(f"        {{ {cpp_string(row[0])}, {cpp_string(row[1])}, {row[2]}, {row[3]} }},")
    w("    };")
    w("}")
    w("")
    return "\n".join(out)


# ---- Checks ---------------------------------------------------------------------------------

def check(contract):
    failures = 0

    def report(ok, message):
        nonlocal failures
        print(("OK   " if ok else "FAIL ") + message)
        failures += 0 if ok else 1

    report(manifest_hash(contract) == contract["manifest_hash"], "manifest_hash matches the contract's contents")

    wrong = [f"{field} says {contract[field]}, found {len(contract[key])}"
             for field, key in COUNT_FIELDS if contract[field] != len(contract[key])]
    report(not wrong, "stated counts match the tables" + ("" if not wrong else ": " + "; ".join(wrong)))

    out_of_range = [f"{o['organelle_id']}.{name}" for o in contract["eml_config_schema"]
                    for name, spec in numeric_parameters(o)
                    if not spec["range"][0] <= spec["value"] <= spec["range"][1]]
    report(not out_of_range, "every parameter default lies in its range"
           + ("" if not out_of_range else ": " + ", ".join(out_of_range)))

    try:
        with open(HEADER, encoding="utf-8") as f:
            current = f.read()
    except FileNotFoundError:
        current = None
    report(current == emit_header(contract), "EukaryoticCellData.h is what the contract generates")
    return 1 if failures else 0


def lint(contract):
    findings = []
    organelle_ids = [o["organelle_id"] for o in contract["eml_config_schema"]]
    modules = sorted({m["module"] for m in contract["api_methods"]})

    unknown_modules = [m for m in modules if m not in organelle_ids]
    unknown_organelles = [o for o in organelle_ids if o not in modules]
    findings.append(f"API modules that are not organelle ids: {', '.join(unknown_modules)}. "
                    f"Organelles with no API module of that name: {', '.join(unknown_organelles)}. "
                    "(\"er\" and \"endoplasmic_reticulum\" are the same organelle; enzyme_kinetics and "
                    "signaling are not organelles.)")

    strangers = sorted({p for protocol in contract["intercommunication_protocols"]
                        for p in protocol["participants"] if p not in modules})
    if strangers:
        findings.append(f"Protocol participants that are neither a module nor an organelle: {', '.join(strangers)}.")

    def lookup(path):
        if path[0] == "enzyme":
            enzyme = next(e for e in contract["enzyme_kinetics"] if e["enzyme_id"] == path[1])
            return enzyme["localization"]["copy_number_per_cell"]
        if path[0] == "parameter":
            organelle = next(o for o in contract["eml_config_schema"] if o["organelle_id"] == path[1])
            return organelle["parameters"][path[2]]["value"]
        node = contract
        for key in path:
            node = node[key]
        return node

    for label, a, b in COPY_NUMBER_PAIRS:
        va, vb = lookup(a), lookup(b)
        if va != vb:
            findings.append(f"{label} per cell: {va:,} under {'.'.join(a[:2])}, {vb:,} under {'.'.join(b[:2])}.")

    for name, complex_ in contract["protein_complexes"].items():
        listed = sum(complex_["subunit_composition"].values())
        if listed > complex_["total_subunits"]:
            findings.append(f"{name}: the listed subunits add up to {listed}, more than total_subunits "
                            f"{complex_['total_subunits']}.")

    stress_method = next(m for m in contract["api_methods"] if m["method"] == "trigger_stress_response")
    declared = re.search(r"\[(.*)\]", stress_method["parameters"]["stress_type"]).group(1).split("|")
    actual_types = [s["stress_type"] for s in contract["stress_response_pathways"]]
    actual_ids = [s["stress_id"] for s in contract["stress_response_pathways"]]
    unmatched = [d for d in declared if d not in actual_types and d not in actual_ids]
    if unmatched:
        findings.append("trigger_stress_response accepts stress_type " + "|".join(declared)
                        + ", but the stress pathways are typed " + "|".join(actual_types)
                        + " with ids " + "|".join(actual_ids) + ". Unmatched: " + ", ".join(unmatched) + ".")

    fatal = [s["stress_id"] for s in contract["stress_response_pathways"]
             if s["terminal_outcome"] == "adaptation"
             and any("apoptosis" in out or "senescence" in out for out in s["protective_outputs"])]
    if fatal:
        findings.append("terminal_outcome is \"adaptation\" although the pathway's own outputs include "
                        "senescence or apoptosis: " + ", ".join(fatal) + ".")

    for enzyme in contract["enzyme_kinetics"]:
        allosteric = {i["inhibitor_id"]: i["ki_uM"] for i in enzyme["allosteric_regulation"]["inhibitors"]}
        for inhibitor in enzyme["inhibition"]["competitive_inhibitors"]:
            other = allosteric.get(inhibitor["inhibitor_id"])
            if other is not None and other != inhibitor["ki_uM"]:
                findings.append(f"{enzyme['enzyme_id']}: {inhibitor['inhibitor_id']} is listed as an allosteric "
                                f"inhibitor with Ki {other} uM and as a competitive one with Ki "
                                f"{inhibitor['ki_uM']} uM.")

    species = contract["molecular_species"]
    atp = species["ATP"]["cellular_concentrations"]["cytoplasm"]["value"]
    adp = species["ADP"]["cellular_concentrations"]["cytoplasm"]["value"]
    resting = next(h for h in contract["homeostatic_parameters"]
                   if h["parameter"] == "cellular_atp_adp_ratio")["resting_value"]
    if abs(atp / adp - resting) > 1e-9:
        findings.append(f"Cytoplasmic ATP {atp} mM over ADP {adp} mM is a ratio of {atp / adp:g}, but "
                        f"cellular_atp_adp_ratio rests at {resting:g}.")

    parameter_index = {}
    for organelle in contract["eml_config_schema"]:
        for name, _ in numeric_parameters(organelle):
            parameter_index[(organelle["organelle_id"], name)] = len(parameter_index)
    homeostatic_names = [h["parameter"] for h in contract["homeostatic_parameters"]]
    external = [text for p in contract["pathological_error_states"] for text in p["triggers"]
                if resolve_trigger(text, contract["eml_config_schema"], parameter_index, homeostatic_names)[0] == 0]
    findings.append("Pathology triggers that name no parameter in the contract, so cannot be evaluated from "
                    "cell state: " + ", ".join(external) + ".")

    flat = [(o["organelle_id"], name, spec) for o in contract["eml_config_schema"]
            for name, spec in numeric_parameters(o)]
    unreachable = []
    for p in contract["pathological_error_states"]:
        for text in p["triggers"]:
            kind, index, op, threshold = resolve_trigger(text, contract["eml_config_schema"], parameter_index,
                                                         homeostatic_names)
            if kind != 1:
                continue
            organelle, name, spec = flat[index]
            low, high = spec["range"]
            if (op == ">" and high <= threshold) or (op == "<" and low >= threshold):
                unreachable.append(f"{organelle}.{name} (range [{low:g}, {high:g}], trigger \"{text}\")")
    if unreachable:
        findings.append("Pathology triggers that no value inside the parameter's declared range can satisfy, "
                        "so the pathological value is by definition out of range: " + "; ".join(unreachable) + ".")

    skipped = [f"{o['organelle_id']}.{name}" for o in contract["eml_config_schema"]
               for name, spec in o["parameters"].items() if not is_number(spec.get("value"))]
    findings.append("Parameters that are not a single number, left out of the generated tables: "
                    + ", ".join(skipped) + ".")

    print(f"{len(findings)} findings in {os.path.basename(CONTRACT)}:")
    for i, finding in enumerate(findings, 1):
        print(f" {i:2}. {finding}")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="verify hash, counts, ranges and the header")
    mode.add_argument("--lint", action="store_true", help="list internal inconsistencies in the contract")
    args = parser.parse_args()

    contract = load_contract()
    if args.check:
        return check(contract)
    if args.lint:
        return lint(contract)

    with open(HEADER, "w", encoding="utf-8") as f:
        f.write(emit_header(contract))
    print("wrote", os.path.relpath(HEADER, os.path.join(HERE, "..", "..", "..")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
