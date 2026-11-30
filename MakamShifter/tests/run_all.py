#!/usr/bin/env python3
"""Lance tous les scénarios (A-I) à 44,1 / 48 / 96 kHz, pour v0.1 et v0.2, analyse et écrit tests/REPORT.md.

  python3 tests/run_all.py [--exe build/offline_test] [--quick] [--only A,B] [--set clé=valeur ...]
                           [--tag nom] [--no-report]

Le binaire se compile avec :  g++ -O2 -std=c++17 -ISource -Itests tests/offline_test.cpp -o build/offline_test
"""
import os, sys, json, subprocess, argparse, math
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import analyze  # noqa: E402

SCEN = "ABCDEFGIJ"
SRS = [44100, 48000, 96000]
TARGET = [(55, 2.0, "≥ Sol3"), (50, 6.0, "Ré3–Fa#3"), (0, 12.0, "Mi2–Do#3")]


def target_for(midi):
    for lo, t, _ in TARGET:
        if midi >= lo:
            return t
    return 12.0


def run_one(exe, scen, sr, engine, outdir, sets, block="256"):
    cmd = [exe, "--scenario", scen, "--sr", str(sr), "--engine", engine, "--out", outdir, "--block", block]
    for s in sets:
        cmd += ["--set", s]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    return analyze.run_dir(outdir, quiet=True)


def summarize(res):
    notes = res["notes"]
    out = {"n": len(notes), "false": sum(1 for r in notes if r["false"]),
           "glide_fail": 0, "worst_glide": {}, "err_max": 0.0, "hf_note_max": -99.0}
    for lo, t, name in TARGET:
        out["worst_glide"][name] = 0.0
    for r in notes:
        if r["flags"] & 1:   # changement de réglage : pas d'attaque, mesuré à part
            continue
        name = next(n for lo, t, n in TARGET if r["midi"] >= lo)
        out["worst_glide"][name] = max(out["worst_glide"][name], r["glide_ms"])
        if r["glide_ms"] > target_for(r["midi"]):
            out["glide_fail"] += 1
        if not r["false"] and math.isfinite(r["stable_err_c"]):
            out["err_max"] = max(out["err_max"], r["stable_err_c"])
        if math.isfinite(r["hf_db"]):
            out["hf_note_max"] = max(out["hf_note_max"], r["hf_db"])
    m = res["meta"]
    out["cpu"] = float(m.get("cpu_percent", 0))
    out["early_err"] = int(m.get("early_decision_errors", 0))
    out["hf_global"] = res["hf_global_db"]
    out["latency"] = int(m.get("latency", 0))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=os.path.join(ROOT, "build", "offline_test"))
    ap.add_argument("--runs", default=os.path.join(ROOT, "build", "runs"))
    ap.add_argument("--only", default=SCEN)
    ap.add_argument("--sr", default=",".join(map(str, SRS)))
    ap.add_argument("--engines", default="v01,v02")
    ap.add_argument("--set", action="append", default=[])
    ap.add_argument("--tag", default="")
    ap.add_argument("--no-report", action="store_true")
    ap.add_argument("-j", type=int, default=2)
    a = ap.parse_args()
    os.makedirs(a.runs, exist_ok=True)
    jobs = []
    for eng in a.engines.split(","):
        for sc in a.only.split(",") if "," in a.only else list(a.only):
            for sr in map(int, a.sr.split(",")):
                tag = f"{sc}_{sr}_{eng}{('_' + a.tag) if a.tag else ''}"
                jobs.append((sc, sr, eng, os.path.join(a.runs, tag)))
    results = {}
    with ThreadPoolExecutor(a.j) as ex:
        futs = {ex.submit(run_one, a.exe, sc, sr, eng, d, a.set if eng == "v02" else []): (sc, sr, eng) for sc, sr, eng, d in jobs}
        for f, key in futs.items():
            results[key] = f.result()
    # résumé console
    print(f"{'scén.':5} {'fs':>6} {'moteur':6} {'gliss. ≥Sol3':>12} {'Ré3-Fa#3':>9} {'Mi2-Do#3':>9} {'échecs':>6} {'faux':>5} {'err.':>5} {'HF':>6} {'CPU':>5} {'erreurs préc.':>13}")
    for (sc, sr, eng), res in sorted(results.items()):
        s = summarize(res)
        g = s["worst_glide"]
        print(f"{sc:5} {sr:6} {eng:6} {g['≥ Sol3']:12.1f} {g['Ré3–Fa#3']:9.1f} {g['Mi2–Do#3']:9.1f} {s['glide_fail']:6} {s['false']:5}"
              f" {s['err_max']:5.1f} {s['hf_note_max']:+6.1f} {s['cpu']:5.2f} {s['early_err']:13}")
    json.dump({f"{k[0]}_{k[1]}_{k[2]}": v for k, v in results.items()},
              open(os.path.join(a.runs, f"all{('_' + a.tag) if a.tag else ''}.json"), "w"), indent=1)


if __name__ == "__main__":
    main()
