#!/usr/bin/env python3
"""Generate ngspice golden data for the GuitarPot analog model.

The parameter mapping is implemented here independently of the C++ code, from
the design spec (sections 3.1 - 3.4). For each configuration it simulates the
virtual circuit and the recording circuit with ngspice and writes
V(W)_virtual / V(W)_recording as `hz,mag_db,phase_deg`.
"""
import cmath
import math
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "..", "..", "tests", "golden")

POTS = [250e3, 500e3, 1e6]
CAPS = [0.1e-6, 0.068e-6, 0.047e-6, 0.033e-6, 0.022e-6, 0.015e-6, 0.01e-6]
INPUT_Z = [500e3, 1e6, 2.2e6]
TAN_D = [0.025, 0.007, 0.0005, 0.010]       # Ceramic, Polyester, Polypropylene, PaperInOil
DEV_RANGE = [0.20, 0.10, 0.05, 0.10]
PICKUPS = [(2.4, 6000.0, 110e-12), (2.4, 6000.0, 110e-12), (2.6, 6400.0, 110e-12)]  # front, middle, rear
POSITION_PICKUPS = {1: [2], 2: [2, 1], 3: [1], 4: [1, 0], 5: [0]}

USER_DEFAULTS = dict(volume=10, tone1=10, tone2=10, cap1Dev=0, cap2Dev=0,
                     tbCap=1e-9, tbRes=150e3, cableLen=3.0,
                     position=3, toneWiring=0, volPot=0, tonePot=0,
                     volTaper=0, toneTaper=0, cap1Value=2, cap2Value=2,
                     cap1Type=0, cap2Type=0, tbType=0)
REC_DEFAULTS = dict(recVolPot=0, recTonePot=0, recToneCap=2, recCableLen=3.0,
                    recInputZ=1, recInputZCustom=1e6)
DEFAULTS = {**USER_DEFAULTS, **REC_DEFAULTS}
INT_KEYS = {k for k, v in DEFAULTS.items() if isinstance(v, int)}


def tau(x10, audio):
    x = x10 / 10.0
    return (81.0 ** x - 1.0) / 80.0 if audio else x


def cap(nominal, ctype, dev):
    c = nominal * (1.0 + dev * DEV_RANGE[ctype])
    return c, TAN_D[ctype] / (2 * math.pi * 1000.0 * c)


def active_tones(position, wiring):
    # Passive volume/tone box: one master tone whatever pickup was recorded.
    # NOTE: golden CSVs generated before this change used the per-position
    # tone table; regenerate them with ngspice to pick up the new topology.
    return True, False


def rin(p):
    return p["recInputZCustom"] if p["recInputZ"] == 3 else INPUT_Z[p["recInputZ"]]


def circuit(volume, tone1, tone2, cap1, cap2, p, vpot, tpot, vtaper_a, ttaper_a,
            position, wiring, tb, tbC, tbR, cable):
    """Return the netlist body (without source-independent header)."""
    L = []
    pk = POSITION_PICKUPS[position]
    for i, idx in enumerate(pk):
        Lh, R, Cp = PICKUPS[idx]
        L += [f"V{i} s{i} 0 DC 0 AC 1",
              f"Rp{i} s{i} m{i} {R!r}",
              f"Lp{i} m{i} P {Lh!r}",
              f"Cp{i} P 0 {Cp!r}"]
    t1, t2 = active_tones(position, wiring)
    for n, (on, knob, (c, esr)) in enumerate(((t1, tone1, cap1), (t2, tone2, cap2)), 1):
        if on:
            rt = POTS[tpot] * tau(knob, ttaper_a) + 1.0
            L += [f"Rt{n} P t{n}a {rt!r}", f"Re{n} t{n}a t{n}b {esr!r}", f"Ct{n} t{n}b 0 {c!r}"]
    tv = tau(volume, vtaper_a)
    L += [f"Rtop P W {POTS[vpot] * (1 - tv) + 1.0!r}",
          f"Rbot W 0 {POTS[vpot] * tv + 1.0!r}"]
    if tb == 1:
        L += [f"Ctb P W {tbC!r}"]
    elif tb == 2:
        L += [f"Ctb P W {tbC!r}", f"Rtb P W {tbR!r}"]
    elif tb == 3:
        L += [f"Ctb P tbm {tbC!r}", f"Rtb tbm W {tbR!r}"]
    L += [f"Ccab W 0 {cable * 100e-12!r}", f"Rin W 0 {rin(p)!r}"]
    return L


def netlist(u, r, recording, outfile):
    p = {**DEFAULTS, **u, **r}
    if recording:
        # volume 10, tones 10, Vintage, no treble bleed, Ceramic dev 0
        c = cap(CAPS[p["recToneCap"]], 0, 0.0)
        body = circuit(10, 10, 10, c, c, p, p["recVolPot"], p["recTonePot"], True, True,
                       p["position"], 0, 0, 0, 0, p["recCableLen"])
    else:
        c1 = cap(CAPS[p["cap1Value"]], p["cap1Type"], p["cap1Dev"])
        c2 = cap(CAPS[p["cap2Value"]], p["cap2Type"], p["cap2Dev"])
        body = circuit(p["volume"], p["tone1"], p["tone2"], c1, c2, p,
                       p["volPot"], p["tonePot"], p["volTaper"] == 0, p["toneTaper"] == 0,
                       p["position"], p["toneWiring"], p["tbType"], p["tbCap"], p["tbRes"],
                       p["cableLen"])
    return "\n".join(["pot lab", *body, ".ac dec 20 20 20k", ".control", "run",
                      f"wrdata {outfile} v(W)", ".endc", ".end", ""])


def simulate(u, r, recording, tmp):
    out = os.path.join(tmp, "out.txt")
    cir = os.path.join(tmp, "c.cir")
    with open(cir, "w") as f:
        f.write(netlist(u, r, recording, out))
    subprocess.run(["ngspice", "-b", cir], check=True, capture_output=True)
    rows = []
    for line in open(out):
        v = line.split()
        rows.append((float(v[0]), complex(float(v[1]), float(v[2]))))
    return rows


def write_case(name, params, tmp):
    u = {k: v for k, v in params.items() if k in USER_DEFAULTS}
    r = {k: v for k, v in params.items() if k in REC_DEFAULTS}
    virt = simulate(u, r, False, tmp)
    rec = simulate(u, r, True, tmp)
    assert len(virt) == 61 and len(rec) == 61, (len(virt), len(rec))
    with open(os.path.join(OUT_DIR, name + ".csv"), "w") as f:
        f.write("# " + " ".join(f"{k}={v}" for k, v in params.items()) + "\n")
        f.write("hz,mag_db,phase_deg\n")
        for (hz, a), (hz2, b) in zip(virt, rec):
            assert abs(hz - hz2) < 1e-6 * hz
            h = a / b
            f.write(f"{hz:.10g},{20 * math.log10(abs(h)):.10g},"
                    f"{math.degrees(cmath.phase(h)):.10g}\n")


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for old in os.listdir(OUT_DIR):
        if old.endswith(".csv"):
            os.remove(os.path.join(OUT_DIR, old))
    cases = {}
    for pos in range(1, 6):
        for w in (0, 1):
            for tb in range(4):
                cases[f"pos{pos}_w{w}_tb{tb}"] = dict(
                    position=pos, toneWiring=w, tbType=tb, volume=5, tone1=3, tone2=7)
    cases["extra_full_open"] = dict(volume=10, tone1=0, tone2=0)
    cases["extra_vol2"] = dict(volume=2)
    cases["extra_cable10"] = dict(cableLen=10)
    cases["extra_pots500k"] = dict(volPot=1, tonePot=1)
    cases["extra_taperB"] = dict(volTaper=1, toneTaper=1, volume=4)
    cases["extra_inputz2"] = dict(recInputZ=2, volume=4, tone2=3)
    cases["extra_inputzcustom"] = dict(recInputZ=3, recInputZCustom=3300000, volume=6, tone2=5)
    cases["extra_recparts"] = dict(recVolPot=2, recTonePot=1, recToneCap=4, recCableLen=7,
                                   volume=7, tone2=4)
    cases["extra_recparts2"] = dict(recVolPot=1, recTonePot=2, recToneCap=0, recCableLen=1,
                                    position=5, tone1=2)
    cases["extra_captypes"] = dict(position=4, cap1Type=3, cap2Type=1, cap1Value=0, cap2Value=5,
                                   cap1Dev=0.7, cap2Dev=-0.5, tone1=4, tone2=6)
    cases["extra_captypes2"] = dict(cap2Type=2, cap2Dev=1, cap2Value=6, tone2=2)
    cases["extra_tbvalues"] = dict(tbType=2, tbCap=2.2e-9, tbRes=330000, volume=3)
    cases["extra_tbseries"] = dict(position=1, toneWiring=1, tbType=3, tbCap=4.7e-10,
                                   tbRes=100000, volume=6, tone2=5)
    cases["extra_1mpots"] = dict(volPot=2, tonePot=2, volume=5, tone2=4)
    with tempfile.TemporaryDirectory() as tmp:
        for name, params in cases.items():
            write_case(name, params, tmp)
    print(f"wrote {len(cases)} files to {os.path.normpath(OUT_DIR)}")


if __name__ == "__main__":
    sys.exit(main())
