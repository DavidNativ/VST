#!/usr/bin/env python3
"""Démos audio avant/après (48 kHz, PCM 16 bits) pour les scénarios A, B et C :
demos/<X>_entree.wav, <X>_v01.wav, <X>_v02.wav, <X>_v02_oud.wav.
Les sorties v0.2 sont retardées de l'anticipation (5 ms) : c'est la latence annoncée à l'hôte."""
import os, shutil, subprocess
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
EXE = os.path.join(ROOT, "build", "offline_test"); OUT = os.path.join(ROOT, "demos")
os.makedirs(OUT, exist_ok=True)
for sc in "ABC":
    for tag, args in [("v01", ["--engine", "v01"]), ("v02", []), ("v02_oud", ["--set", "oudColour=1"])]:
        d = f"/tmp/demo_{sc}_{tag}"
        subprocess.run([EXE, "--scenario", sc, "--sr", "48000", "--pcm16", "--out", d] + args, check=True, stdout=subprocess.DEVNULL)
        shutil.copy(os.path.join(d, "out.wav"), os.path.join(OUT, f"{sc}_{tag}.wav"))
    shutil.copy(os.path.join(d, "in.wav"), os.path.join(OUT, f"{sc}_entree.wav"))
print("démos écrites dans", OUT)
