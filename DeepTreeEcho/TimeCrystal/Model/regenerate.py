#!/usr/bin/env python3
"""
Regenerate the Deep Tree Echo time crystal neuron model.

Runs the time-crystal-neuron skill's generator (generate_tcn_model.py) for the context
"deep tree echo agent" with structure [3,4,3,3], and writes four files:

    Model/dte_tcn.json            the model
    Model/dte_tcn.lua             the Torch nn skeleton
    Model/dte_tcn_sysn.md         the sys-n state specification
    TimeCrystalNeuronData.h       the same model as constexpr C++ tables

The generator knows "language", "financial" and "audio" contexts. For anything else it names
every component "<context>_<abbreviation>", which says nothing. DTE_ROLES below replaces that
with the Deep Tree Echo concept each component stands for. Those names are a reading of the
neuron diagram onto this architecture, chosen by hand; they are labels, not measurements.

The C++ header is written from the JSON's own contents, so the two cannot drift. Do not edit
TimeCrystalNeuronData.h by hand: change DTE_ROLES or the generator and rerun.

Usage:
    python3 regenerate.py --generator /path/to/time-crystal-neuron/scripts/generate_tcn_model.py
    python3 regenerate.py --check     # is the committed header what the committed JSON produces?

--check needs only this repository, not the skill, so CI runs it.
"""

import argparse
import importlib.util
import json
import os
import sys

sys.dont_write_bytecode = True      # do not leave a __pycache__ beside the skill's generator

CONTEXT = "deep tree echo agent"
STRUCTURE = [3, 4, 3, 3]

# (temporal scale, component abbreviation) -> Deep Tree Echo role.
DTE_ROLES = {
    "ultra_fast": {          # 8 ms
        "Ax": "reservoir_state_propagation",
        "Pr-Ch(3)": "sensory_sample_channel",
    },
    "fast": {                # 26 ms
        "Io-Ch": "input_gate",
        "Li": "reservoir_leak",
        "Ax": "echo_propagation",
    },
    "medium_fast": {         # 52 ms
        "Me": "membrane_boundary",
        "Ac": "proprioceptive_antenna",
        "Li": "body_schema_surface",
    },
    "medium": {              # 0.11 s
        "AIS[3]": "action_initiation",
        "An-n": "local_pattern_detection",
        "En-re-Mi": "interoceptive_energy_budget",
    },
    "medium_slow": {         # 0.16 s
        "Ch-Co": "nested_shell_recursion",
        "Ac": "sensorimotor_contingency",
        "Se-n": "afferent_perception",
    },
    "slow": {                # 0.25 s
        "Ca": "working_memory_buffer",
        "Mu-p": "cross_reservoir_coupling",
        "Fi-lo": "prediction_error_feedback",
    },
    "very_slow": {           # 0.33 s
        "Rh": "stream_phase_rhythm",
        "Ep": "salience_polarization",
        "Io": "neurochemical_modulation",
    },
    "ultra_slow": {          # 0.5 s
        "Bu": "action_commitment",
        "Au": "homeostatic_regulation",
        "Gl-S": "triadic_synchronization",
    },
    "slowest": {             # 1 s
        "Me-Rh": "cognitive_step_clock",
        "Fi-lo": "reflective_feedback",
        "Ui-p": "global_context",
    },
}


def dte_role(context, scale, abbrev):
    """Stand-in for the generator's generate_context_mapping."""
    try:
        return DTE_ROLES[scale][abbrev]
    except KeyError:
        raise SystemExit(
            f"No Deep Tree Echo role for component {abbrev!r} at scale {scale!r}. "
            f"Add one to DTE_ROLES in {os.path.basename(__file__)}."
        )


def load_generator(path):
    spec = importlib.util.spec_from_file_location("generate_tcn_model", path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module      # dataclasses resolves the module by name
    spec.loader.exec_module(module)
    return module


def cpp_string(text):
    if not text.isascii():
        raise SystemExit(f"Non-ASCII text in model: {text!r}")
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def emit_header(model):
    """C++ tables for a model given as the dict that dte_tcn.json holds."""
    # Scales in order of period. Every scale the generator knows appears in a [3,4,3,3] model.
    periods = {}
    for domain in model["domains"]:
        for layer in domain["layers"]:
            for comp in layer["components"]:
                periods[comp["temporal_scale"]] = int(round(comp["period"] * 1000))
    scale_names = sorted(periods, key=periods.get)
    scale_index = {name: i for i, name in enumerate(scale_names)}
    periods_ms = [periods[name] for name in scale_names]
    cycle_ms = int(round(model["cycle_length"] * 1000))
    domains, layers_per_domain, scales_per_layer, _ = model["structure"]
    domain_names = [domain["name"] for domain in model["domains"]]

    components = []   # flat, in layer order
    layers = []       # (domain, layer, [scales], first component, count)
    for d, domain in enumerate(model["domains"]):
        for l, layer in enumerate(domain["layers"]):
            scales = []
            for comp in layer["components"]:
                index = scale_index[comp["temporal_scale"]]
                if index not in scales:
                    scales.append(index)
            if len(scales) != scales_per_layer:
                raise SystemExit(f"{domain['name']}/{layer['name']} spans {len(scales)} scales, "
                                 f"expected {scales_per_layer}")
            layers.append((d, l, scales, len(components), len(layer["components"])))
            for comp in layer["components"]:
                components.append((comp["abbreviation"], comp["category"], comp["context_mapping"],
                                   scale_index[comp["temporal_scale"]]))
    if len(components) > 255:
        raise SystemExit("component table no longer fits the uint8 indices in FLayerDef")

    out = []
    w = out.append
    w("// TimeCrystalNeuronData.h")
    w("// GENERATED by Model/regenerate.py from the time-crystal-neuron generator. Do not edit:")
    w("// change the role table in regenerate.py (or the generator) and rerun it.")
    w("//")
    w(f"// Model: context \"{model['context']}\", structure Neuron "
      f"[{','.join(str(n) for n in model['structure'])}]. The same data as Model/dte_tcn.json.")
    w("// Standard C++ only, so it compiles in the engine module and in the standalone harness alike.")
    w("")
    w("#pragma once")
    w("")
    w("#include <cstdint>")
    w("")
    w("namespace TimeCrystalData")
    w("{")
    w(f"    inline constexpr int32_t NumScales = {len(scale_names)};")
    w(f"    inline constexpr int32_t NumDomains = {domains};")
    w(f"    inline constexpr int32_t LayersPerDomain = {layers_per_domain};")
    w(f"    inline constexpr int32_t ScalesPerLayer = {scales_per_layer};")
    w(f"    inline constexpr int32_t NumLayers = {len(layers)};")
    w(f"    inline constexpr int32_t NumComponents = {len(components)};")
    w("")
    w("    /** Time for every oscillator to return to phase zero together: the LCM of the periods. */")
    w(f"    inline constexpr int64_t CycleLengthMs = {cycle_ms};")
    w("")
    w("    /** Oscillators at or above this period are sys-n universal sets; faster ones are particular. */")
    w("    inline constexpr int32_t UniversalPeriodMs = 500;")
    w("")
    w("    struct FScaleDef")
    w("    {")
    w("        const char* Name;")
    w("        int32_t PeriodMs;")
    w("        bool bUniversal;")
    w("    };")
    w("")
    w("    inline constexpr FScaleDef Scales[NumScales] = {")
    for name, ms in zip(scale_names, periods_ms):
        w(f"        {{ {cpp_string(name)}, {ms}, {'true' if ms >= 500 else 'false'} }},")
    w("    };")
    w("")
    w("    inline constexpr const char* DomainNames[NumDomains] = { "
      + ", ".join(cpp_string(name) for name in domain_names) + " };")
    w("")
    w("    struct FComponentDef")
    w("    {")
    w("        const char* Abbreviation;   // as in the generalized neuron diagram")
    w("        const char* Category;       // anatomic, feedback, rhythm, morphological, mechanical, junction")
    w("        const char* Role;           // the Deep Tree Echo concept it stands for")
    w("        uint8_t Scale;              // index into Scales")
    w("    };")
    w("")
    w("    struct FLayerDef")
    w("    {")
    w("        uint8_t Domain;                     // index into DomainNames")
    w("        uint8_t Layer;                      // 0-based within the domain")
    w("        uint8_t Scales[ScalesPerLayer];     // indices into Scales")
    w("        uint8_t FirstComponent;             // index into Components")
    w("        uint8_t NumComponents;")
    w("    };")
    w("")
    w("    inline constexpr FComponentDef Components[NumComponents] = {")
    for (d, l, scales, first, count) in layers:
        w(f"        // {domain_names[d]} layer {l + 1}")
        for abbrev, category, role, scale in components[first:first + count]:
            w(f"        {{ {cpp_string(abbrev)}, {cpp_string(category)}, {cpp_string(role)}, {scale} }},")
    w("    };")
    w("")
    w("    inline constexpr FLayerDef Layers[NumLayers] = {")
    for (d, l, scales, first, count) in layers:
        w(f"        {{ {d}, {l}, {{ {', '.join(str(s) for s in scales)} }}, {first}, {count} }},")
    w("    };")
    w("")
    w(f"    inline constexpr int32_t NumUniversalSets = {len(model['universal_sets'])};")
    w("    inline constexpr const char* UniversalSets[NumUniversalSets] = { "
      + ", ".join(cpp_string(s) for s in model["universal_sets"]) + " };")
    w("")
    w(f"    inline constexpr int32_t NumParticularSets = {len(model['particular_sets'])};")
    w("    inline constexpr const char* ParticularSets[NumParticularSets] = {")
    w("        " + ", ".join(cpp_string(s) for s in model["particular_sets"]))
    w("    };")
    w("}")
    w("")
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--generator",
                      help="Path to the time-crystal-neuron skill's scripts/generate_tcn_model.py")
    mode.add_argument("--check", action="store_true",
                      help="Verify TimeCrystalNeuronData.h is what dte_tcn.json produces; write nothing")
    args = parser.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    json_path = os.path.join(here, "dte_tcn.json")
    header_path = os.path.join(here, "..", "TimeCrystalNeuronData.h")

    if args.check:
        with open(json_path, encoding="utf-8") as f:
            expected = emit_header(json.load(f))
        with open(header_path, encoding="utf-8") as f:
            actual = f.read()
        if actual != expected:
            print("FAIL TimeCrystalNeuronData.h does not match Model/dte_tcn.json.")
            print("     One of them was edited by hand. Rerun regenerate.py --generator <path>.")
            return 1
        print("OK   TimeCrystalNeuronData.h matches Model/dte_tcn.json")
        return 0

    gen = load_generator(args.generator)
    gen.generate_context_mapping = dte_role
    model = gen.build_model(CONTEXT, STRUCTURE)
    model_dict = model.to_dict()

    outputs = {
        json_path: json.dumps(model_dict, indent=2) + "\n",
        os.path.join(here, "dte_tcn.lua"): gen.generate_nn_architecture(model) + "\n",
        os.path.join(here, "dte_tcn_sysn.md"): gen.generate_sys_n_spec(model) + "\n",
        header_path: emit_header(model_dict),
    }
    for path, text in outputs.items():
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)
        print("wrote", os.path.relpath(path, os.path.join(here, "..", "..", "..")))

    print(f"cycle length {model.cycle_length:.3f} s, "
          f"{len(model.universal_sets)} universal sets, {len(model.particular_sets)} particular sets")
    return 0


if __name__ == "__main__":
    sys.exit(main())
