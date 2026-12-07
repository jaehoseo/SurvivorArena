# -*- coding: utf-8 -*-
"""효과음/배경음 WAV 만들기 (에디터 밖에서: python make_sounds.py). numpy + scipy 로 직접 합성한 원본 (라이선스 걱정 없음).

결과: ArtSource/Common/Sounds/SFX/S_<이름>.wav (44.1 kHz, 16 bit, 모노)
      ArtSource/Common/Sounds/Music/M_<이름>.wav (44.1 kHz, 16 bit, 스테레오, 끝이 처음으로 이어지는 반복용)
더 좋은 소리로 바꾸고 싶으면 같은 이름의 WAV 를 넣고 import_common_art.py 를 다시 돌리면 된다 (데이터는 이름으로 가리킨다).
"""
import os

import numpy as np
from scipy import signal
from scipy.io import wavfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
OUT_SFX = os.path.join(ROOT, 'ArtSource', 'Common', 'Sounds', 'SFX')
OUT_MUSIC = os.path.join(ROOT, 'ArtSource', 'Common', 'Sounds', 'Music')
SR = 44100
RNG = np.random.default_rng(7)


# ------------------------------------------------------------------ 기본 도구

def t_axis(dur):
    return np.arange(int(SR * dur)) / SR


def noise(dur, color='white'):
    n = RNG.standard_normal(int(SR * dur))
    if color == 'pink':
        n = signal.lfilter([0.049922035, -0.095993537, 0.050612699, -0.004408786], [1, -2.494956002, 2.017265875, -0.522189400], n)
    elif color == 'brown':
        n = np.cumsum(n)
        n -= signal.savgol_filter(n, 2001 if len(n) > 2001 else (len(n) // 2) * 2 - 1, 1)
    return n / (np.max(np.abs(n)) + 1e-9)


def filt(x, kind, freq, order=4):
    nyq = SR / 2
    if isinstance(freq, (list, tuple)):
        wn = [max(10, f) / nyq for f in freq]
    else:
        wn = min(max(10, freq) / nyq, 0.99)
    sos = signal.butter(order, wn, btype=kind, output='sos')
    return signal.sosfilt(sos, x)


def sweep_filter(x, kind, f0, f1, steps=24, width=0.6):
    """중심 주파수가 f0 -> f1 로 움직이는 필터 (구간마다 필터해서 겹쳐 잇는다)"""
    out = np.zeros_like(x)
    n = len(x)
    seg = n // steps + 1
    win = np.hanning(seg * 2)
    for i in range(steps):
        f = f0 * (f1 / f0) ** (i / max(steps - 1, 1))
        a, b = max(0, i * seg - seg // 2), min(n, i * seg + seg + seg // 2)
        if kind == 'band':
            y = filt(x[a:b], 'bandpass', (f * (1 - width / 2), f * (1 + width / 2)), 2)
        else:
            y = filt(x[a:b], kind, f, 2)
        w = np.interp(np.linspace(0, 1, b - a), np.linspace(0, 1, len(win)), win)
        out[a:b] += y * w
    return out


def env(n, attack, decay, curve=4.0):
    """빠르게 오르고 지수로 내려가는 모양 (attack, decay 는 초)"""
    t = np.arange(n) / SR
    a = np.clip(t / max(attack, 1e-4), 0, 1)
    d = np.exp(-np.maximum(t - attack, 0) / max(decay, 1e-4) * curve / 4)
    return a * d


def bell_env(n):
    return np.sin(np.linspace(0, np.pi, n)) ** 2


def osc(freq, dur, wave='sine', phase=0.0):
    t = t_axis(dur)
    if np.isscalar(freq):
        ph = 2 * np.pi * freq * t + phase
    else:
        ph = 2 * np.pi * np.cumsum(freq) / SR + phase
    if wave == 'sine':
        return np.sin(ph)
    if wave == 'saw':
        return 2 * ((ph / (2 * np.pi)) % 1.0) - 1
    if wave == 'square':
        return np.sign(np.sin(ph))
    if wave == 'tri':
        return 2 * np.abs(2 * ((ph / (2 * np.pi)) % 1.0) - 1) - 1
    raise ValueError(wave)


def glide(f0, f1, dur, shape=1.0):
    k = np.linspace(0, 1, int(SR * dur)) ** shape
    return f0 * (f1 / f0) ** k


def fm_bell(freq, dur, ratio=1.4, index=3.0, decay=0.6):
    t = t_axis(dur)
    mod = np.sin(2 * np.pi * freq * ratio * t) * index * np.exp(-t / (decay * 0.5))
    return np.sin(2 * np.pi * freq * t + mod) * np.exp(-t / decay)


def pluck(freq, dur, damp=0.996):
    """카플러스-스트롱 현"""
    n = int(SR * dur)
    period = max(2, int(SR / freq))
    buf = RNG.uniform(-1, 1, period)
    out = np.zeros(n)
    for i in range(n):
        out[i] = buf[i % period]
        buf[i % period] = damp * 0.5 * (buf[i % period] + buf[(i + 1) % period])
    return out


def reverb(x, mix=0.25, size=1.0):
    combs = [(int(SR * d * size), g) for d, g in ((0.0297, 0.77), (0.0371, 0.74), (0.0411, 0.72), (0.0437, 0.70))]
    tail = int(SR * 0.6 * size)
    y = np.concatenate([x, np.zeros(tail)])
    wet = np.zeros_like(y)
    for delay, g in combs:
        b = np.zeros(delay + 1)
        b[0] = 1
        a = np.zeros(delay + 1)
        a[0] = 1
        a[-1] = -g
        wet += signal.lfilter(b, a, y)
    for delay, g in ((int(SR * 0.005), 0.7), (int(SR * 0.0017), 0.7)):
        b = np.zeros(delay + 1)
        b[0] = -g
        b[-1] = 1
        a = np.zeros(delay + 1)
        a[0] = 1
        a[-1] = -g
        wet = signal.lfilter(b, a, wet)
    wet = filt(wet, 'lowpass', 6000, 2)
    return y * (1 - mix) + wet / 4 * mix


def pad_to(x, n):
    return np.concatenate([x, np.zeros(max(0, n - len(x)))])[:n]


def mix(*parts):
    n = max(len(p) for p in parts)
    return sum(pad_to(p, n) for p in parts)


def finish(x, peak_db=-1.0, fade_ms=8, rms_db=-19.0):
    x = np.asarray(x, dtype=np.float64)
    x = x - np.mean(x)
    f = int(SR * fade_ms / 1000)
    if f and len(x) > 2 * f:
        x[:f] *= np.linspace(0, 1, f)
        x[-f:] *= np.linspace(1, 0, f)
    # 끝의 무음 자르기
    nz = np.nonzero(np.abs(x) > 1e-4)[0]
    if len(nz):
        x = x[:nz[-1] + 1]
    # 소리 크기를 맞춘다 (RMS 기준, 최대값은 peak_db 를 넘지 않게)
    rms = np.sqrt(np.mean(x ** 2)) + 1e-9
    x = x * (10 ** (rms_db / 20) / rms)
    peak = np.max(np.abs(x)) + 1e-9
    limit = 10 ** (peak_db / 20)
    if peak > limit:
        x = np.tanh(x / peak * 1.5) / np.tanh(1.5) * limit if peak > limit * 2 else x / peak * limit
    return x


def save(path, x):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = np.clip(x, -1, 1)
    wavfile.write(path, SR, (data * 32767).astype(np.int16))


# ------------------------------------------------------------------ 효과음

def whoosh(dur, f0, f1, width=0.8, gain=1.0):
    n = noise(dur, 'pink')
    y = sweep_filter(n, 'band', f0, f1, width=width)
    return y * bell_env(len(y)) ** 0.8 * gain


def thump(f0, f1, dur, decay=0.12):
    tone = osc(glide(f0, f1, dur, 0.5), dur)
    return tone * env(len(tone), 0.002, decay)


def click(dur=0.01, hp=3000):
    n = filt(noise(dur), 'highpass', hp)
    return n * env(len(n), 0.0005, dur * 0.5)


def metal_ring(freqs, dur, decay):
    t = t_axis(dur)
    return sum(np.sin(2 * np.pi * f * t + RNG.uniform(0, 6)) * np.exp(-t / (decay * (1 - i * 0.15))) for i, f in enumerate(freqs)) / len(freqs)


def sfx():
    s = {}
    s['Swing_Light'] = whoosh(0.2, 900, 3500, 0.7)
    s['Swing_Heavy'] = mix(whoosh(0.34, 300, 1400, 0.9), thump(90, 50, 0.3, 0.2) * 0.25)
    flutter = 0.6 + 0.4 * np.sin(2 * np.pi * 28 * t_axis(0.3))
    s['Throw'] = whoosh(0.3, 1500, 2600, 0.6) * flutter
    twang = pluck(140, 0.5, 0.993)
    s['Bow_Release'] = mix(filt(twang, 'lowpass', 2500) * env(len(twang), 0.001, 0.25),
                           np.concatenate([np.zeros(int(SR * 0.02)), whoosh(0.22, 2000, 4000, 0.5) * 0.6]))
    burst = filt(noise(0.25), 'lowpass', 5000) * env(int(SR * 0.25), 0.001, 0.05)
    s['Gun_Shot'] = reverb(mix(burst, thump(110, 40, 0.25, 0.1) * 0.9, click(0.008, 4000) * 0.8), 0.35, 0.8)
    t = t_axis(0.55)
    shimmer = sum(osc(glide(f, f * 2.2, 0.55, 0.7), 0.55) for f in (523, 659, 784, 1047)) / 4
    s['Magic_Cast_Light'] = reverb(shimmer * np.linspace(0.2, 1, len(t)) ** 1.5 * np.exp(-np.maximum(t - 0.45, 0) / 0.05), 0.4)
    growl = sum(osc(70 * d, 0.6, 'saw') for d in (1.0, 1.01, 0.99)) / 3
    growl = sweep_filter(growl, 'lowpass', 200, 1200) * np.linspace(0, 1, len(growl)) ** 2
    s['Magic_Cast_Dark'] = reverb(mix(growl, whoosh(0.6, 200, 900) * 0.4), 0.35)
    crackle = np.zeros(int(SR * 0.5))
    for _ in range(40):
        i = RNG.integers(0, len(crackle) - 400)
        crackle[i:i + 400] += filt(noise(400 / SR), 'highpass', 2000) * np.exp(-np.arange(400) / 60) * RNG.uniform(0.3, 1)
    rise = osc(glide(300, 900, 0.5), 0.5, 'tri') * np.linspace(0, 1, int(SR * 0.5)) ** 2 * 0.5
    s['Magic_Cast_Element'] = mix(crackle * 0.6, rise)

    s['Hit_Slash'] = mix(filt(filt(noise(0.12), 'highpass', 1800), 'lowpass', 6000) * env(int(SR * 0.12), 0.001, 0.035) * 0.6,
                         metal_ring((1850, 2950, 4300), 0.35, 0.1) * 0.45, thump(180, 80, 0.12, 0.05) * 0.7)
    s['Hit_Blunt'] = mix(thump(130, 45, 0.35, 0.18), filt(noise(0.25), 'lowpass', 1200) * env(int(SR * 0.25), 0.002, 0.07) * 0.8)
    s['Hit_Pierce'] = mix(click(0.006, 3000), filt(noise(0.12), 'lowpass', 900) * env(int(SR * 0.12), 0.002, 0.05), thump(200, 90, 0.1, 0.05) * 0.5)
    s['Hit_Bullet'] = mix(click(0.004, 5000) * 1.2, filt(noise(0.1), 'bandpass', (800, 4000)) * env(int(SR * 0.1), 0.001, 0.03), thump(150, 70, 0.1, 0.04) * 0.5)
    s['Hit_Light'] = reverb(mix(fm_bell(1320, 0.6, 1.5, 2.5, 0.25), fm_bell(1980, 0.5, 2.0, 1.5, 0.18) * 0.5,
                                filt(noise(0.15), 'highpass', 5000) * env(int(SR * 0.15), 0.001, 0.05) * 0.3), 0.3)
    s['Hit_Dark'] = reverb(mix(thump(90, 35, 0.4, 0.2), sweep_filter(noise(0.35, 'pink'), 'lowpass', 2000, 300) * env(int(SR * 0.35), 0.01, 0.12) * 0.7), 0.3)
    fire = sweep_filter(noise(0.45, 'pink'), 'band', 400, 1600, width=1.0) * env(int(SR * 0.45), 0.01, 0.2)
    s['Hit_Fire'] = filt(mix(fire, crackle[:int(SR * 0.45)] * 0.3, thump(100, 50, 0.2, 0.08) * 0.6), 'lowpass', 6000)
    shards = np.zeros(int(SR * 0.45))
    for _ in range(18):
        i = RNG.integers(0, int(SR * 0.2))
        ping = fm_bell(RNG.uniform(2500, 6000), 0.2, 2.7, 1.0, 0.05) * RNG.uniform(0.2, 0.7)
        shards[i:i + len(ping)] += ping[:len(shards) - i]
    s['Hit_Ice'] = reverb(mix(shards, click(0.01, 2000)), 0.25)
    rumble = filt(noise(0.6, 'brown'), 'lowpass', 300) * env(int(SR * 0.6), 0.01, 0.25)
    s['Hit_Earth'] = mix(rumble * 1.2, thump(80, 35, 0.4, 0.2), filt(noise(0.08), 'highpass', 1500) * env(int(SR * 0.08), 0.001, 0.02) * 0.6)
    boom = filt(noise(0.7, 'pink'), 'lowpass', 1800) * env(int(SR * 0.7), 0.002, 0.18)
    s['Explosion_Small'] = reverb(mix(boom, thump(90, 30, 0.5, 0.18)), 0.3)
    big = filt(noise(1.3, 'brown'), 'lowpass', 900) * env(int(SR * 1.3), 0.004, 0.45) + filt(noise(1.3, 'pink'), 'lowpass', 3000) * env(int(SR * 1.3), 0.002, 0.12)
    s['Explosion_Big'] = reverb(mix(big, thump(70, 25, 0.9, 0.35)), 0.35, 1.3)

    # 몬스터
    s['Monster_Swing'] = whoosh(0.3, 250, 1100, 0.9)
    twang = pluck(95, 0.5, 0.992)
    s['Monster_Bow'] = mix(filt(twang, 'lowpass', 1800) * env(len(twang), 0.001, 0.2), whoosh(0.2, 1500, 3000, 0.5) * 0.5)
    s['Monster_Orb_Shot'] = reverb(mix(osc(glide(500, 180, 0.35), 0.35, 'tri') * env(int(SR * 0.35), 0.005, 0.15), whoosh(0.35, 300, 1200) * 0.5), 0.3)
    s['Monster_Orb_Hit'] = reverb(mix(thump(220, 60, 0.3, 0.12), fm_bell(440, 0.4, 1.33, 3, 0.15) * 0.4), 0.3)
    t = t_axis(1.3)
    vib = 1 + 0.03 * np.sin(2 * np.pi * 7 * t)
    roar = sum(osc(glide(110, 70, 1.3, 0.6) * vib * d, 1.3, 'saw') for d in (1.0, 1.5, 2.02)) / 3
    roar = filt(roar, 'bandpass', (200, 1400), 2) + filt(noise(1.3, 'pink'), 'bandpass', (300, 2500), 2) * 0.5
    s['Dragon_Roar'] = reverb(roar * (np.sin(np.linspace(0, np.pi, len(t))) ** 0.6), 0.3, 1.2)
    splash = filt(noise(0.5, 'pink'), 'bandpass', (300, 3000)) * env(int(SR * 0.5), 0.005, 0.2)
    bubbles = 0.6 + 0.4 * np.sign(np.sin(2 * np.pi * 18 * t_axis(0.5)))
    s['Dragon_Shot'] = mix(splash * bubbles, thump(160, 70, 0.3, 0.1) * 0.5)
    s['Ground_Slam'] = reverb(mix(big[:int(SR * 1.0)] * 0.9, thump(60, 25, 0.8, 0.3), filt(noise(0.1), 'highpass', 1500) * env(int(SR * 0.1), 0.001, 0.03) * 0.5), 0.3, 1.2)
    s['Warning'] = mix(*[np.concatenate([np.zeros(int(SR * 0.16 * i)), (osc(660, 0.12, 'tri') + osc(990, 0.12) * 0.3) * env(int(SR * 0.12), 0.003, 0.08)])
                         for i in range(3)])

    # UI / 줍기
    def blip(freqs, step=0.06, length=0.12, wave='sine', decay=0.08):
        parts = []
        for i, f in enumerate(freqs):
            tone = osc(f, length, wave) * env(int(SR * length), 0.002, decay)
            parts.append(np.concatenate([np.zeros(int(SR * step * i)), tone]))
        return mix(*parts)
    s['Pickup_Gem'] = mix(blip((1568, 2093), 0.045, 0.12, 'sine', 0.06), blip((3136,), 0.0, 0.08, 'sine', 0.03) * 0.2)
    chomp = filt(noise(0.12), 'bandpass', (300, 1500)) * env(int(SR * 0.12), 0.003, 0.04)
    s['Pickup_Food'] = mix(chomp, np.concatenate([np.zeros(int(SR * 0.08)), blip((784, 1047), 0.06, 0.14, 'tri', 0.07) * 0.7]))
    s['Pickup_Magnet'] = reverb(osc(glide(400, 1600, 0.5, 0.8), 0.5, 'tri') * np.sin(np.linspace(0, np.pi, int(SR * 0.5))) * 0.8
                                + sweep_filter(noise(0.5, 'pink'), 'band', 500, 4000) * 0.3, 0.3)
    s['Chest_Appear'] = reverb(mix(blip((1047, 1319, 1568, 2093, 2637), 0.07, 0.4, 'sine', 0.25),
                                   filt(noise(0.7), 'highpass', 6000) * np.linspace(1, 0, int(SR * 0.7)) * 0.15), 0.45, 1.2)
    s['Chest_Open'] = reverb(mix(thump(140, 70, 0.2, 0.08) * 0.6, filt(noise(0.15), 'bandpass', (200, 1200)) * env(int(SR * 0.15), 0.005, 0.05) * 0.6,
                                 np.concatenate([np.zeros(int(SR * 0.1)), sum(fm_bell(f, 1.0, 2.0, 1.2, 0.5) for f in (523, 659, 784)) / 3])), 0.4, 1.2)
    s['Reward_Card'] = mix(sweep_filter(noise(0.14), 'band', 1500, 5000, width=0.8) * bell_env(int(SR * 0.14)), click(0.006, 2000) * 0.4)
    fanfare = [np.concatenate([np.zeros(int(SR * d)), sum(osc(f * m, dur, 'saw') for m in (1, 1.005)) / 2 * env(int(SR * dur), 0.01, dur * 0.8)])
               for d, f, dur in ((0.0, 523, 0.18), (0.12, 659, 0.18), (0.24, 784, 0.18), (0.36, 1047, 0.7))]
    chord = np.concatenate([np.zeros(int(SR * 0.36)), sum(osc(f, 0.8, 'tri') * env(int(SR * 0.8), 0.01, 0.6) for f in (523, 659, 784)) / 3])
    s['Reward_Complete'] = reverb(mix(filt(mix(*fanfare), 'lowpass', 4000) * 0.6, chord * 0.5), 0.35, 1.2)
    s['LevelUp'] = reverb(blip((784, 988, 1175, 1568), 0.08, 0.3, 'tri', 0.2), 0.35)
    return s


# ------------------------------------------------------------------ 배경음

NOTE = {n: i for i, n in enumerate(['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'])}


def hz(name, octave):
    return 440.0 * 2 ** ((NOTE[name] + 12 * (octave + 1) - 69) / 12)


def chord_notes(root, quality):
    steps = {'m': (0, 3, 7), 'M': (0, 4, 7), 'sus': (0, 5, 7)}[quality]
    base = NOTE[root]
    return [base + s for s in steps]


def note_hz(semi, octave):
    return 440.0 * 2 ** ((semi + 12 * (octave + 1) - 69) / 12)


def drum_kick(dur=0.35):
    return mix(thump(140, 42, dur, 0.16), click(0.004, 2000) * 0.3)


def drum_snare(dur=0.25):
    return mix(filt(noise(dur), 'bandpass', (1200, 7000)) * env(int(SR * dur), 0.001, 0.07) * 0.8, thump(220, 160, 0.12, 0.05) * 0.5)


def drum_hat(dur=0.06, open_=False):
    d = 0.18 if open_ else dur
    return filt(noise(d), 'highpass', 7000) * env(int(SR * d), 0.0005, 0.08 if open_ else 0.015) * 0.5


def synth_bass(freq, dur):
    y = osc(freq, dur, 'saw') * 0.6 + osc(freq / 2, dur, 'sine') * 0.6
    y = filt(y, 'lowpass', 700, 2)
    return y * env(len(y), 0.005, dur * 0.9)


def synth_pad(freqs, dur):
    y = sum(osc(f * d, dur, 'saw') for f in freqs for d in (0.997, 1.0, 1.004)) / (3 * len(freqs))
    y = filt(y, 'lowpass', 1600, 2)
    a = int(SR * 0.25)
    e = np.ones(len(y))
    e[:a] = np.linspace(0, 1, a)
    e[-a:] = np.linspace(1, 0, a)
    return y * e


def synth_pluck(freq, dur):
    y = osc(freq, dur, 'square') * 0.4 + osc(freq * 2, dur, 'sine') * 0.3
    y = filt(y, 'lowpass', 3500, 2)
    return y * env(len(y), 0.002, 0.18)


def render_song(bpm, progression, bars_per_chord, sections, root_oct=2, swing=0.0, intensity=1.0):
    """progression: [(root, quality)], sections: 반복마다 켜는 악기 목록"""
    beat = 60.0 / bpm
    kick, snare, hat, hat_open = drum_kick(), drum_snare(), drum_hat(), drum_hat(open_=True)
    bass_cache, pluck_cache = {}, {}

    def bass(f, d):
        key = (round(f, 2), round(d, 4))
        if key not in bass_cache:
            bass_cache[key] = synth_bass(f, d)
        return bass_cache[key]

    def plk(f, d):
        key = (round(f, 2), round(d, 4))
        if key not in pluck_cache:
            pluck_cache[key] = synth_pluck(f, d)
        return pluck_cache[key]
    bar = beat * 4
    total_bars = len(progression) * bars_per_chord * len(sections)
    n = int(SR * bar * total_bars)
    L = np.zeros(n + SR * 2)
    R = np.zeros(n + SR * 2)

    def place(x, start, pan=0.0, gain=1.0):
        i = int(SR * start)
        j = min(len(L), i + len(x))
        L[i:j] += x[:j - i] * gain * (1 - max(pan, 0))
        R[i:j] += x[:j - i] * gain * (1 + min(pan, 0))

    bar_index = 0
    for layers in sections:
        for root, quality in progression:
            semis = chord_notes(root, quality)
            for b in range(bars_per_chord):
                t0 = bar_index * bar
                if 'pad' in layers and b == 0:
                    place(synth_pad([note_hz(s, 4) for s in semis], bar * bars_per_chord), t0, 0.0, 0.35)
                for k in range(8):
                    tk = t0 + k * beat / 2
                    if 'bass' in layers:
                        if 'drive' in layers or k % 2 == 0:
                            place(bass(note_hz(semis[0], root_oct), beat / 2 * 0.95), tk, 0.0, 0.5)
                    if 'hat' in layers:
                        place(hat_open if k % 4 == 3 else hat, tk + (swing * beat / 2 if k % 2 else 0), 0.3, 0.3 * intensity)
                for k in range(4):
                    tk = t0 + k * beat
                    if 'kick' in layers and (k % 2 == 0 or 'drive' in layers):
                        place(kick, tk, 0.0, 0.9)
                    if 'snare' in layers and k % 2 == 1:
                        place(snare, tk, -0.1, 0.55 * intensity)
                if 'arp' in layers:
                    order = [0, 1, 2, 1, 0, 2, 1, 2]
                    for k in range(16):
                        s = semis[order[k % 8]] + (12 if k >= 8 else 0)
                        place(plk(note_hz(s, 5), beat / 4 * 0.9), t0 + k * beat / 4, 0.35 if k % 2 else -0.35, 0.22)
                if 'stab' in layers and b % 2 == 0:
                    for k in (0, 3, 6):
                        place(sum(plk(note_hz(s, 4), beat / 2) for s in semis) / 3, t0 + k * beat / 2, 0.0, 0.35)
                bar_index += 1
    # 반복: 끝 꼬리를 처음에 더한다
    tail_l, tail_r = L[n:], R[n:]
    L, R = L[:n], R[:n]
    L[:len(tail_l)] += tail_l
    R[:len(tail_r)] += tail_r
    stereo = np.stack([L, R], axis=1)
    stereo = stereo - stereo.mean(axis=0)
    # 부드러운 압축 + 정규화
    stereo = np.tanh(stereo / (np.max(np.abs(stereo)) + 1e-9) * 1.6) / np.tanh(1.6)
    return stereo * 10 ** (-1.5 / 20)


def music():
    m = {}
    calm = ['pad', 'bass', 'kick', 'hat']
    full = ['pad', 'bass', 'kick', 'snare', 'hat', 'arp']
    m['Stage'] = render_song(100, [('A', 'm'), ('F', 'M'), ('C', 'M'), ('G', 'M')], 2,
                             [calm, full, full + ['stab'], ['pad', 'bass', 'hat', 'arp']], swing=0.08)
    boss = ['pad', 'bass', 'drive', 'kick', 'snare', 'hat', 'stab']
    m['Boss'] = render_song(132, [('D', 'm'), ('A#', 'M'), ('C', 'M'), ('A', 'm')], 2, [boss, boss + ['arp']], intensity=1.2)
    final = ['pad', 'bass', 'drive', 'kick', 'snare', 'hat', 'arp', 'stab']
    m['FinalBoss'] = render_song(144, [('E', 'm'), ('F', 'M'), ('E', 'm'), ('D', 'M')], 2, [final, final], root_oct=1, intensity=1.3)
    return m


def main():
    # 자주 나는 소리(타격/휘두르기/줍기)는 조금 작게, 드물게 나는 큰 소리는 크게
    quiet = ('Hit_', 'Swing_', 'Throw', 'Pickup_Gem', 'Monster_Swing', 'Reward_Card')
    loud = ('Explosion_', 'Ground_Slam', 'Dragon_', 'Chest_', 'Reward_Complete', 'LevelUp', 'Warning')
    for name, x in sfx().items():
        level = -22.0 if name.startswith(quiet) else -16.0 if name.startswith(loud) else -19.0
        save(os.path.join(OUT_SFX, 'S_%s.wav' % name), finish(x, rms_db=level))
    for name, x in music().items():
        path = os.path.join(OUT_MUSIC, 'M_%s.wav' % name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        wavfile.write(path, SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))
    print('효과음 -> %s, 배경음 -> %s' % (OUT_SFX, OUT_MUSIC))


if __name__ == '__main__':
    main()
