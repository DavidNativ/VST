#!/usr/bin/env python3
"""
Implémentation de référence (Python) du moteur RandLFO / RandSynth.

Traduction fidèle, échantillon par échantillon, du code gen~ actuel :
  rlfo_engine.genexpr   -> lfo_render()
  rsynth_engine.genexpr -> synth_render()

But : servir de référence de test pour un portage C++ (même graine, mêmes
paramètres => même signal, à la précision double près).

Ce qui n'est PAS modélisé :
  - le lookahead du LFO (il ne fait que retarder la sortie de L échantillons :
    sortie(n) = moteur(n - L)) et l'affichage ;
  - la conversion vers la plage du paramètre cible (formule donnée dans lfo_slot()) ;
  - l'ordre exact d'arrivée des messages Max (notes, paramètres) à l'intérieur d'un bloc :
    ici, les événements MIDI s'appliquent au début de l'échantillon indiqué.

Usage :
  python3 rand_ref.py            -> écrit les vecteurs de référence dans ./vectors/
"""
import math
import os
import sys

TWOPI = 2 * math.pi
M31 = 2147483647


# ---------------------------------------------------------------- utilitaires gen~
def wrap(x, lo, hi):
    r = hi - lo
    return lo + ((x - lo) % r) if r != 0 else lo


def fold(x, lo, hi):
    # repli réfléchissant de gen~ (fold)
    r = hi - lo
    t = (x - lo) % (2 * r)
    if t > r:
        t = 2 * r - t
    return lo + t


def clamp(x, lo, hi):
    return lo if x < lo else (hi if x > hi else x)


def sign(x):
    return (x > 0) - (x < 0)


def mtof(m):
    return 440.0 * 2.0 ** ((m - 69.0) / 12.0)


# ---------------------------------------------------------------- fonctions communes
def lcg(s):
    s2 = (s * 16807) % M31
    return s2, s2 / M31


def seedfrom(a):
    return (math.floor(abs(a)) * 7919 + 12345) % 2147483646 + 1


def blep(t, dt):
    if dt > 0:
        if t < dt:
            x = t / dt
            return x + x - x * x - 1
        if t > 1 - dt:
            x = (t - 1) / dt
            return x * x + x + x + 1
    return 0.0


def blamp(t, dt):
    if dt > 0:
        if t < dt:
            x = t / dt - 1
            return -x * x * x / 3
        if t > 1 - dt:
            x = (t - 1) / dt + 1
            return x * x * x / 3
    return 0.0


def rwave(sh, p, dt, kb, ka):
    """0 sinus, 1 triangle, 2 rampe montante, 3 rampe descendante, 4 carré, 5 silence"""
    if sh < 0.5:
        return math.sin(TWOPI * p)
    if sh < 1.5:
        y = 4 * p if p < 0.25 else (2 - 4 * p if p < 0.75 else 4 * p - 4)
        return y + ka * 8 * dt * (blamp(wrap(p - 0.75, 0, 1), dt) - blamp(wrap(p - 0.25, 0, 1), dt))
    if sh < 2.5:
        return 2 * p - 1 - kb * blep(p, dt)
    if sh < 3.5:
        return 1 - 2 * p + kb * blep(p, dt)
    if sh < 4.5:
        y = 1.0 if p < 0.5 else -1.0
        return y + kb * (blep(p, dt) - blep(wrap(p + 0.5, 0, 1), dt))
    return 0.0


def pickshape(u, w):
    tot = sum(w)
    if tot <= 0:
        return 0
    x = u * tot
    acc = 0.0
    for i, wi in enumerate(w[:5]):
        acc += wi
        if x < acc:
            return i
    return 5


def phinv(sh, x, u):
    if sh < 0.5:
        aa = math.asin(x) / TWOPI
        p = aa if u < 0.5 else 0.5 - aa
    elif sh < 1.5:
        p = x / 4 if u < 0.5 else (2 - x) / 4
    elif sh < 2.5:
        p = (x + 1) / 2
    else:
        p = (1 - x) / 2
    return wrap(p, 0, 1)


# ---------------------------------------------------------------- un pas du moteur
# état d'une voix : 16 champs (même ordre que le Data st de gen~)
PH, INC, SH, K, V0, W0, REM, XL, XP, OPH, OINC, OSH, OK, OV0, OW0, LAST = range(16)


def new_state():
    return [0.0] * 16


def engine_step(st, r, P, timing, kb, ka, SRX):
    """Un échantillon. `timing(r) -> (r, nlen, ninc)` = partie propre au device.
    Retourne (y, r, mk)."""
    mk = 0
    if st[REM] <= 0:
        vs = st[LAST]
        r, nlen, ninc = timing(r)
        r, u2 = lcg(r)
        nsh = pickshape(u2, [P['wsin'], P['wtri'], P['wsaw'], P['wramp'], P['wsqr'], P['wsil']])
        r, u4 = lcg(r)
        alo = clamp(min(P['amplo'], P['amphi']) * 0.01, 0, 1)
        ahi = clamp(max(P['amplo'], P['amphi']) * 0.01, 0, 1)
        A = alo + (ahi - alo) * u4
        r, u5 = lcg(r)
        r, u6 = lcg(r)
        r, u7 = lcg(r)
        pr = 0.5 + 0.5 * clamp(P['pull'] * 0.01, 0, 1)
        sv = sign(vs)
        nph = u5
        nw0 = 0.0
        nK = A
        nv0 = vs
        if nsh > 4.5:
            nw0, nK, nv0 = 0.0, 0.0, 0.0
        elif P['startmode'] < 0.5:
            nw0 = rwave(nsh, nph, 0, 0, 0)
            sw = sign(nw0)
            if sv != 0 and sw != 0:
                flip = (sw != sv) if u6 < pr else (sw == sv)
                if flip:
                    nph = wrap(nph + 0.5, 0, 1)
                    nw0 = rwave(nsh, nph, 0, 0, 0)
        elif nsh > 3.5:
            nw0 = rwave(nsh, nph, 0, 0, 0)
            tg = 1 if u6 < 0.5 else -1
            if sv != 0:
                tg = -sv if u6 < pr else sv
            nK = (vs - tg * A) * nw0 * 0.5
        else:
            Ae = clamp(max(A, abs(vs)), 0.0001, 1)
            sg = -1 if (nsh < 1.5 and u7 >= 0.5) else 1
            xx = clamp(vs / (sg * Ae), -0.9999, 0.9999)
            nph = phinv(nsh, xx, u6)
            nw0 = rwave(nsh, nph, 0, 0, 0)
            nK = sg * Ae
        st[OPH], st[OINC], st[OSH], st[OK], st[OV0], st[OW0] = st[PH], st[INC], st[SH], st[K], st[V0], st[W0]
        st[PH], st[INC], st[SH], st[K], st[V0], st[W0] = nph, ninc, nsh, nK, nv0, nw0
        st[REM] = nlen
        xl = math.floor(clamp(P['smoo'], 0, 50) * 0.01 * nlen)
        if nsh > 4.5:
            xl = max(xl, min(math.floor(nlen * 0.5), math.floor(0.003 * SRX)))
        xl = max(xl, min(math.floor(nlen * 0.5), math.floor(ka * 8)))
        st[XL] = xl
        st[XP] = 0
        mk = 1
    yn = fold(st[V0] + st[K] * (rwave(st[SH], st[PH], st[INC], kb, ka) - st[W0]), -1, 1)
    y = yn
    if st[XP] < st[XL]:
        yo = fold(st[OV0] + st[OK] * (rwave(st[OSH], st[OPH], st[OINC], kb, ka) - st[OW0]), -1, 1)
        gg = 0.5 - 0.5 * math.cos(math.pi * st[XP] / st[XL])
        y = yo + (yn - yo) * gg
        st[OPH] = wrap(st[OPH] + st[OINC], 0, 1)
        st[XP] += 1
    st[PH] = wrap(st[PH] + st[INC], 0, 1)
    st[REM] -= 1
    st[LAST] = y
    return y, r, mk


# ---------------------------------------------------------------- RandLFO
LFO_DEFAULTS = dict(durlo=250, durhi=2000, durdist=0, sync=0, grid=3, tempo=120, frqmode=0,
                    frqlo=0.2, frqhi=4, cyclo=0.5, cychi=2, amplo=30, amphi=100,
                    wsin=100, wtri=100, wsaw=100, wramp=100, wsqr=0, wsil=0,
                    startmode=0, pull=30, smoo=20, seed=1, seedlock=1)


def lfo_timing(P, SRX):
    """Partie propre au LFO : durée en ms (Sync possible), fréquence en Hz ou en cycles."""
    def timing(r):
        r, u1 = lcg(r)
        dlo = max(1, min(P['durlo'], P['durhi']))
        dhi = max(dlo, max(P['durlo'], P['durhi']))
        dms = dlo * (dhi / dlo) ** u1
        if P['durdist'] > 0.5:
            dm = math.sqrt(dlo * dhi)
            dms = clamp(-dm * math.log(1 - 0.999 * u1), dlo, dhi)
        if P['sync'] > 0.5:
            gms = 2 ** (P['grid'] - 3) * 60000 / max(20, P['tempo'])
            dms = max(1, math.floor(dms / gms + 0.5)) * gms
        nlen = max(1, math.floor(dms * 0.001 * SRX))
        r, u3 = lcg(r)
        if P['frqmode'] < 0.5:
            flo = max(0.001, min(P['frqlo'], P['frqhi']))
            fhi = max(flo, max(P['frqlo'], P['frqhi']))
            nf = flo * (fhi / flo) ** u3
        else:
            clo = max(0.01, min(P['cyclo'], P['cychi']))
            chi = max(clo, max(P['cyclo'], P['cychi']))
            nf = clo * (chi / clo) ** u3 / (dms * 0.001)
        return r, nlen, min(0.45, nf / SRX)
    return timing


def lfo_render(n, sr=48000, **params):
    """Courbe brute du moteur LFO (avant Avance et slots), n échantillons, après un reset."""
    P = dict(LFO_DEFAULTS, **params)
    SRX = sr
    timing = lfo_timing(P, SRX)
    st = new_state()
    r = seedfrom(P['seed'])
    out = [0.0] * n
    marks = [0] * n
    for i in range(n):
        out[i], r, marks[i] = engine_step(st, r, P, timing, 1, 1, SRX)
    return out, marks


def lfo_slot(y, depth, offset, pmin, pmax):
    """Valeur envoyée à un paramètre cible (depth/offset en %, depth dans [-100, 100])."""
    m = clamp(offset * 0.01 + depth * 0.01 * 0.5 * y, 0, 1)
    return pmin + (pmax - pmin) * m


# ---------------------------------------------------------------- modulation interne (portage VST, engine/RandMod.h)
# cibles : (nom du paramètre, lo, hi, courbure) ; même ordre que l'enum ModTarget du C++ (0 = aucune)
MOD_TARGETS = [None,
               ('dpitch', 24, 108, 1), ('spread', 0, 24, 1), ('durlo', 0.25, 256, 1 / 3), ('durhi', 0.25, 256, 1 / 3),
               ('amplo', 0, 100, 1), ('amphi', 0, 100, 1),
               ('wsin', 0, 100, 1), ('wtri', 0, 100, 1), ('wsaw', 0, 100, 1), ('wramp', 0, 100, 1),
               ('wsqr', 0, 100, 1), ('wsil', 0, 100, 1),
               ('pull', 0, 100, 1), ('smoo', 0, 50, 1),
               ('vol', 0, 100, 1), ('width', 0, 100, 1), ('clean', 0, 100, 1), ('detune', 0, 100, 1)]
MOD_CONTINUOUS = {'dpitch', 'vol', 'width', 'clean', 'detune'}


def mod_to_norm(lo, hi, skew, v):
    p = clamp((v - lo) / (hi - lo), 0.0, 1.0)
    return p if skew == 1 else p ** skew


def mod_from_norm(lo, hi, skew, n):
    p = n if skew == 1 else n ** (1.0 / skew)
    return lo + (hi - lo) * p


def apply_mod(Q, slots, y, ysm):
    """n = norm(potard) + somme(offset + prof * 0,5 * y - 0,5), borné à [0, 1] ; y lissé pour les cibles continues."""
    acc, has = {}, []
    for (t, depth, offset) in slots:
        if t <= 0 or depth == 0:
            continue
        name = MOD_TARGETS[t][0]
        yy = ysm if name in MOD_CONTINUOUS else y
        acc[t] = acc.get(t, 0.0) + (offset * 0.01 + depth * 0.01 * 0.5 * yy - 0.5)
        if t not in has:
            has.append(t)
    for t in sorted(has):
        name, lo, hi, skew = MOD_TARGETS[t]
        n = clamp(mod_to_norm(lo, hi, skew, Q[name]) + acc[t], 0.0, 1.0)
        Q[name] = mod_from_norm(lo, hi, skew, n)


# ---------------------------------------------------------------- RandSynth
SYNTH_DEFAULTS = dict(durlo=1, durhi=8, durdist=0, intper=0, spread=0, harm=0, amplo=30, amphi=100,
                      wsin=100, wtri=100, wsaw=100, wramp=100, wsqr=0, wsil=0, startmode=1, pull=30,
                      smoo=10, atk=5, rel=200, vol=50, seed=1, seedlock=1, drone=0, dpitch=48,
                      dvoices=2, detune=12, width=50, clean=50)

# filtre demi-bande de décimation (47 coefficients, identiques au code gen~)
HB = [0.0] * 47
for _k, _c in {0: -0.0001977008, 2: 0.0005764334, 4: -0.0013514572, 6: 0.0027283621,
               8: -0.0049870509, 10: 0.0084982427, 12: -0.0137870949, 14: 0.0217118427,
               16: -0.0339787322, 18: 0.0549439078, 20: -0.1006567014, 22: 0.3164571530,
               23: 0.5}.items():
    HB[_k] = _c
    HB[46 - _k] = _c


def synth_render(n, sr=48000, notes=(), lfo=None, slots=(), pervoice=False, **params):
    """Rendu stéréo (L, R) de RandSynth.
    notes : liste de (échantillon, hauteur, vélocité) ; vélocité 0 = note-off.
    Allocation des voix : modèle de l'objet Max [poly 4 1] (voix libre de plus petit
    numéro, sinon vol de la plus ancienne).
    lfo : réglages du LFO interne (dict, valeurs de LFO_DEFAULTS sinon) ; slots : liste de (cible, prof, offset) ;
    pervoice : une instance de LFO par voix (sinon un LFO global)."""
    P = dict(SYNTH_DEFAULTS, **params)
    L = dict(LFO_DEFAULTS, **(lfo or {}))
    slots = list(slots)
    mod = any(t > 0 and d != 0 for (t, d, o) in slots)
    vol_pv = mod and any(t == 15 and d != 0 for (t, d, o) in slots)
    lfo_t = lfo_timing(L, sr)
    stG, rG = new_state(), seedfrom(L['seed'])
    stV = [new_state() for _ in range(4)]
    rV = [seedfrom(L['seed'] + 7919.0 * (v + 1)) for v in range(4)]
    lfo_rng = seedfrom(L['seed'] + 104729.0)
    ys = [0.0] * 4
    Pv = [dict(P) for _ in range(4)]
    asm = 1.0 - math.exp(-1.0 / (0.002 * sr))
    notes = sorted(notes)
    # entrées par voix, comme les Param gen~ p1..p4 / g1..g4 / t1..t4
    vp = [60.0] * 4
    vg = [0.0] * 4
    vt = [0.0] * 4
    busy = [None] * 4   # hauteur tenue par la voix
    age = [0] * 4
    clock = 0

    st = [new_state() for _ in range(4)]
    vx = [[0.0] * 5 for _ in range(4)]   # env, ltr, r, vel, f0 précédente
    gr = seedfrom(P['seed'])
    los = 1
    fir = [[0.0] * 64, [0.0] * 64]
    fpos = 0
    dc = [0.0, 0.0, 0.0, 0.0]   # xL, yL, xR, yR
    outL = [0.0] * n
    outR = [0.0] * n
    ni = 0

    for i in range(n):
        # ---- MIDI (modèle de [poly 4 1] + compteurs de déclenchement)
        while ni < len(notes) and notes[ni][0] <= i:
            _, pitch, vel = notes[ni]
            ni += 1
            if vel > 0:
                free = [v for v in range(4) if busy[v] is None]
                v = free[0] if free else min(range(4), key=lambda q: age[q])
                clock += 1
                age[v] = clock
                busy[v] = pitch
                vp[v], vg[v] = pitch, vel
                vt[v] += 1
            else:
                for v in range(4):
                    if busy[v] == pitch:
                        busy[v] = None
                        vg[v] = 0
                        break

        yG = 0.0
        if not pervoice:
            yG, rG, _ = engine_step(stG, rG, L, lfo_t, 1, 1, sr)
        OS = 2 if P['clean'] >= 75 else 1
        SRX = sr * OS
        if OS != los:
            rt = OS / los
            for k in range(4):
                st[k][INC] /= rt
                st[k][OINC] /= rt
                st[k][REM] = math.floor(st[k][REM] * rt)
                st[k][XL] = math.floor(st[k][XL] * rt)
                st[k][XP] = math.floor(st[k][XP] * rt)
        mix = [[0.0, 0.0], [0.0, 0.0]]   # [sous-échantillon][canal]
        nd = clamp(math.floor(P['dvoices'] + 0.5), 1, 4)
        ainc = 1 / max(1, P['atk'] * 0.001 * sr)
        rinc = 1 / max(1, P['rel'] * 0.001 * sr)

        for it in range(4 * OS):
            vi = it % 4
            sb = it // 4
            pv, gv, tv = vp[vi], vg[vi], vt[vi]
            if P['drone'] > 0.5 and vi < nd:
                cpos = (vi / (nd - 1) * 2 - 1) if nd > 1 else 0
                pv = P['dpitch'] + P['detune'] * 0.01 * cpos
                gv = 100
                tv = -1000
            envv, ltr, r, vel = vx[vi][0], vx[vi][1], vx[vi][2], vx[vi][3]
            note_on_now = False
            if sb == 0 and tv != ltr:
                note_on_now = True
                ltr = tv
                if gv > 0:
                    vel = gv / 127
                vx[vi][4] = 0
                if P['seedlock'] > 0.5:
                    r = seedfrom(P['seed'] * 131 + math.floor(pv) + vi * 977 * (1 if tv < -999 else 0))
                else:
                    gr, ug = lcg(gr)
                    r = math.floor(ug * 2147483645) + 1
                if envv < 0.001:
                    st[vi] = new_state()
                st[vi][REM] = 0
                st[vi][XL] = 0
                st[vi][XP] = 0
            if sb == 0:
                envv = min(1, envv + ainc) if gv > 0 else max(0, envv - rinc)
            # ---- modulation interne (portage VST)
            if mod and sb == 0:
                y = yG
                if pervoice:
                    if note_on_now:
                        if L['seedlock'] > 0.5:
                            rV[vi] = seedfrom(L['seed'] + 7919.0 * (vi + 1))
                        else:
                            lfo_rng, ul = lcg(lfo_rng)
                            rV[vi] = math.floor(ul * 2147483645) + 1
                        stV[vi] = new_state()
                        ys[vi] = 0.0
                    if envv > 0:
                        y, rV[vi], _ = engine_step(stV[vi], rV[vi], L, lfo_t, 1, 1, sr)
                    else:
                        y = 0.0
                ys[vi] += asm * (y - ys[vi])
                Pv[vi] = dict(P)
                apply_mod(Pv[vi], slots, y, ys[vi])
            Q = Pv[vi] if mod else P
            if mod:
                if P['drone'] > 0.5 and vi < nd:
                    cpos = (vi / (nd - 1) * 2 - 1) if nd > 1 else 0
                    pv = Q['dpitch'] + Q['detune'] * 0.01 * cpos
                else:
                    pv = vp[vi] + (Q['dpitch'] - P['dpitch'])
            kb = clamp(Q['clean'] / 50, 0, 1)
            ka = clamp((Q['clean'] - 50) / 25, 0, 1)
            if envv > 0:
                f0 = mtof(pv)
                pf = vx[vi][4]
                if sb == 0 and pf > 0 and pf != f0:
                    kf = f0 / pf
                    st[vi][INC] = min(0.45, st[vi][INC] * kf)
                    st[vi][OINC] = min(0.45, st[vi][OINC] * kf)
                vx[vi][4] = f0
                pan = (-1, 1, -0.33, 0.33)[vi] * clamp(Q['width'] * 0.01, 0, 1)
                gl, gR = math.sqrt(1 - pan), math.sqrt(1 + pan)

                def timing(rr, f0=f0, SRX=SRX, Q=Q):
                    rr, u1 = lcg(rr)
                    dlo = max(0.05, min(Q['durlo'], Q['durhi']))
                    dhi = max(dlo, max(Q['durlo'], Q['durhi']))
                    per = dlo * (dhi / dlo) ** u1
                    if Q['durdist'] > 0.5:
                        dm = math.sqrt(dlo * dhi)
                        per = clamp(-dm * math.log(1 - 0.999 * u1), dlo, dhi)
                    if Q['intper'] > 0.5:
                        per = max(1, math.floor(per + 0.5))
                    nlen = max(1, math.floor(per * SRX / f0))
                    rr, u3 = lcg(rr)
                    ratio = 2 ** (Q['spread'] * (2 * u3 - 1) / 12)
                    if Q['harm'] > 0.5:
                        ratio = max(1, math.floor(ratio + 0.5)) if ratio >= 1 else 1 / max(1, math.floor(1 / ratio + 0.5))
                    return rr, nlen, min(0.45, f0 * ratio / SRX)

                y, r, _ = engine_step(st[vi], r, Q, timing, kb, ka, SRX)
                vsig = y * envv * vel
                if vol_pv:
                    vsig *= Q['vol'] * 0.02
                mix[sb][0] += vsig * gl
                mix[sb][1] += vsig * gR
            vx[vi][0], vx[vi][1], vx[vi][2], vx[vi][3] = envv, ltr, r, vel

        # ---- décimation x2 ou sortie directe
        if OS > 1:
            for sb in (0, 1):
                fpos = (fpos + 1) % 64
                fir[0][fpos] = mix[sb][0]
                fir[1][fpos] = mix[sb][1]
        fl = sum(HB[k] * fir[0][(fpos - k) % 64] for k in range(47))
        fr = sum(HB[k] * fir[1][(fpos - k) % 64] for k in range(47))
        ml, mr = (fl, fr) if OS > 1 else (mix[0][0], mix[0][1])
        ol = ml - dc[0] + 0.995 * dc[1]
        orr = mr - dc[2] + 0.995 * dc[3]
        dc = [ml, ol, mr, orr]
        if vol_pv:
            outL[i], outR[i] = math.tanh(ol), math.tanh(orr)
        else:
            outL[i] = math.tanh(ol * P['vol'] * 0.02)
            outR[i] = math.tanh(orr * P['vol'] * 0.02)
        los = OS
    return outL, outR


# ---------------------------------------------------------------- vecteurs de référence
CASES = {
    'lfo_default': lambda: lfo_render(48000 * 4)[0],
    'lfo_phase_expo_silence': lambda: lfo_render(48000 * 4, startmode=1, durdist=1, wsil=40, wsqr=60)[0],
    'lfo_sync_cycles': lambda: lfo_render(48000 * 4, sync=1, grid=2, tempo=128, frqmode=1, smoo=0)[0],
    'synth_drone_dirty': lambda: synth_render(48000, drone=1, clean=0)[0],
    'synth_drone_clean100': lambda: synth_render(48000, drone=1, clean=100, spread=12)[0],
    'synth_notes_glitch': lambda: synth_render(48000, notes=[(0, 48, 100), (6000, 48, 0), (12000, 55, 90),
                                                              (18000, 55, 0), (24000, 60, 110), (30000, 60, 0)],
                                               durlo=0.25, durhi=4, spread=18, wsil=30, clean=0, atk=1, rel=80)[0],
    # LFO interne (portage VST) : cible 2 = Dispersion, 1 = Hauteur, 15 = Volume
    'synth_lfo_global_spread': lambda: synth_render(48000, notes=[(0, 48, 100), (12000, 55, 90), (24000, 60, 110), (36000, 60, 0)],
                                                    lfo=dict(durlo=50, durhi=400, frqlo=2, frqhi=8),
                                                    slots=[(2, 60, 50)], spread=6)[0],
    'synth_lfo_pervoice_pitch_drone': lambda: synth_render(48000, drone=1, dvoices=4, pervoice=True,
                                                           lfo=dict(durlo=30, durhi=300, frqlo=1, frqhi=6, startmode=1),
                                                           slots=[(1, 10, 50), (15, 40, 50)])[0],
}

if __name__ == '__main__':
    out_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'vectors')
    os.makedirs(out_dir, exist_ok=True)
    only = sys.argv[1:]
    for name, fn in CASES.items():
        if only and name not in only:
            continue
        data = fn()
        bad = sum(1 for v in data if v != v)
        with open(os.path.join(out_dir, name + '.txt'), 'w') as f:
            f.write('\n'.join(repr(v) for v in data))
        print(f'{name:26s} {len(data):7d} échantillons  min {min(data):+.4f}  max {max(data):+.4f}  NaN {bad}')
