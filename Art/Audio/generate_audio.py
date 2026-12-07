"""Author and render Moonlit Village's original score and effects. Requires numpy.

No samples, downloaded recordings, copyrighted melodies, or runtime synthesis.
The checked-in PCM WAVs are the shipped assets; normal builds need no Python.
"""
from pathlib import Path
import hashlib
import json
import math
import wave
import numpy as np

RATE = 22050
OUT = Path(__file__).resolve().parents[2] / 'SimpleGame/Assets/Audio'
OUT.mkdir(parents=True, exist_ok=True)
rng = np.random.default_rng(20261207)
manifest = {'authoring': 'Original programmed composition and additive synthesis',
            'sample_rate': RATE, 'license': 'Project-original audio; no external samples', 'assets': {}}


def tone(note, seconds, instrument):
    t = np.arange(round(seconds * RATE)) / RATE
    f = 440 * 2 ** ((note - 69) / 12)
    attack = np.minimum(1, t / .016)
    release = np.minimum(1, (seconds - t) / .12)
    if instrument == 'harp':
        y = sum(a * np.sin(2 * np.pi * f * h * t) * np.exp(-t * d)
                for h, a, d in [(1, .70, 1.7), (2, .22, 2.8), (3, .09, 4.5), (4, .04, 6)])
    elif instrument == 'bell':
        y = sum(a * np.sin(2 * np.pi * f * h * t) * np.exp(-t * d)
                for h, a, d in [(1, .65, 1.1), (2.01, .18, 2.2), (2.76, .08, 3), (3.99, .04, 4)])
    elif instrument == 'flute':
        vibrato = .003 * np.sin(2 * np.pi * 4.3 * t)
        y = .72 * np.sin(2 * np.pi * f * t + vibrato * 12) + .13 * np.sin(4 * np.pi * f * t)
        attack = np.minimum(1, t / .16)
        release = np.minimum(1, (seconds - t) / .30)
    elif instrument == 'strings':
        y = sum(a * np.sin(2 * np.pi * f * detune * t + .015 * np.sin(2 * np.pi * 2.2 * t))
                for detune, a in [(1, .38), (.998, .25), (1.002, .25), (2, .07)])
        attack = np.minimum(1, t / .8)
        release = np.minimum(1, (seconds - t) / 1.1)
    else:
        y = .8 * np.sin(2 * np.pi * f * t) + .10 * np.sin(4 * np.pi * f * t)
        attack = np.minimum(1, t / .06)
        release = np.minimum(1, (seconds - t) / .20)
    return y * attack * np.maximum(0, release)


def write(name, data, *, loop=False, description=''):
    data = np.asarray(data, dtype=np.float64)
    # Retain headroom for simultaneous effects; no hard clipping or limiter pumping.
    peak = float(np.max(np.abs(data)))
    if peak > .72:
        data *= .72 / peak
    pcm = np.round(data * 32767).astype('<i2')
    with wave.open(str(OUT / (name + '.wav')), 'wb') as w:
        w.setnchannels(1 if data.ndim == 1 else data.shape[1])
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())
    manifest['assets'][name] = dict(seconds=round(len(data) / RATE, 3), loop=loop,
                                  description=description, peak=round(float(np.max(np.abs(data))), 4),
                                  sha256=hashlib.sha256((OUT / (name + '.wav')).read_bytes()).hexdigest())


def music(name, bpm, chords, motif, mood):
    beat = 60 / bpm
    length = round(64 * beat * RATE)
    track = np.zeros((length, 2))

    def add(note, at, duration, instrument, gain, pan=0):
        y = tone(note, duration * beat, instrument) * gain
        indices = (np.arange(len(y)) + round(at * beat * RATE)) % length
        track[indices, 0] += y * math.sqrt((1 - pan) / 2)
        track[indices, 1] += y * math.sqrt((1 + pan) / 2)

    for bar in range(16):
        chord = chords[bar % len(chords)]
        for i, n in enumerate(chord):
            add(n + 12, bar * 4, 5.3, 'strings', .030 if mood != 'boss' else .043, (i - 1) * .35)
        add(chord[0] - 12, bar * 4, 3.4, 'bass', .095)
        for j in range(8):
            n = chord[[0, 1, 2, 1, 0, 2, 1, 2][j]] + 24
            add(n, bar * 4 + j * .5, 1.8, 'harp', .075 if mood != 'forest' else .05, (-1 if j % 2 else 1) * .35)
        melody = motif[bar % len(motif)]
        for offset, note, duration in melody:
            add(note, bar * 4 + offset, duration, 'flute' if mood in ('village', 'ending') else 'bell',
                .105 if mood != 'boss' else .09, .10)
        if mood == 'boss':
            for offset in (0, 1.5, 2, 3):
                t = np.arange(round(.4 * RATE)) / RATE
                drum = np.sin(2 * np.pi * (58 * t + 1.8 * (1 - np.exp(-t * 18)))) * np.exp(-t * 14) * .16
                idx = (np.arange(len(t)) + round((bar * 4 + offset) * beat * RATE)) % length
                track[idx, 0] += drum
                track[idx, 1] += drum
    # Circular, stereo reflections include preceding loop's tail: no silent seam.
    dry = track.copy()
    for delay, gain in ((.173, .15), (.317, .10), (.563, .07), (.887, .04)):
        track += np.roll(dry[:, ::-1], round(delay * RATE), axis=0) * gain
    track -= track.mean(axis=0)
    write(name, track, loop=True, description=f'{mood}; {bpm} BPM; 16 bars; harp, bells, flute, warm strings')


minor = [(45, 48, 52), (41, 45, 48), (48, 52, 55), (43, 47, 50)]
village = [(48, 52, 55), (43, 47, 50), (45, 48, 52), (41, 45, 48)]
title_motif = [[(0, 76, 1.5), (2, 79, 1), (3, 83, 1)], [(0, 81, 2), (2.5, 76, 1.5)],
               [(0, 79, 1), (1.5, 76, 1), (3, 74, 1)], [(0, 71, 2), (2, 76, 2)]]
village_motif = [[(0, 76, 1), (1, 79, 1), (2.5, 81, 1.5)], [(0, 79, 1.5), (2, 74, 2)],
                 [(0, 76, 1), (1.5, 72, 1), (3, 71, 1)], [(0, 69, 2), (2, 72, 2)]]
forest_motif = [[(0, 76, 2), (3, 83, 1)], [(1, 81, 1.5)], [(0, 79, 2), (2.5, 74, 1.5)], [(0, 71, 3)]]
boss_motif = [[(0, 69, .7), (1, 76, .7), (2, 72, .7), (3, 71, .7)],
              [(0, 65, 1.2), (2, 72, .7), (3, 76, .7)],
              [(0, 72, .7), (1, 79, .7), (2, 76, .7), (3, 74, .7)],
              [(0, 71, 1.3), (2, 74, .7), (3, 68, .7)]]
music('title', 76, minor, title_motif, 'title')
music('village', 84, village, village_motif, 'village')
music('forest', 68, minor, forest_motif, 'forest')
music('boss', 120, minor, boss_motif, 'boss')
music('ending', 72, village, village_motif[::-1], 'ending')


def chime(name, notes, spacing=.09, duration=.65, instrument='bell'):
    result = np.zeros(round((len(notes) * spacing + duration) * RATE))
    for i, n in enumerate(notes):
        y = tone(n, duration, instrument) * .25
        start = round(i * spacing * RATE)
        result[start:start + len(y)] += y
    write(name, result, description='Original synthesized game feedback')


chime('click', [84], duration=.13, instrument='harp')
chime('open', [72, 79], duration=.3)
chime('close', [79, 72], duration=.22)
chime('coin', [88, 93], spacing=.06, duration=.35)
chime('quest', [72, 76, 79, 84], spacing=.14, duration=1.5)
chime('pickup', [79, 86], duration=.38)
chime('potion', [64, 69, 76, 81], spacing=.07, duration=.55, instrument='harp')
chime('rune', [76, 83], spacing=.08, duration=.65)
chime('bell', [64, 76], spacing=.015, duration=2.5)
chime('deny', [55, 54], spacing=.1, duration=.18, instrument='harp')
chime('death', [64, 60, 57, 52], spacing=.18, duration=.9, instrument='harp')
for name, length, amplitude in [('swing', .20, .24), ('hit', .16, .35), ('hurt', .27, .30), ('step', .075, .12)]:
    t = np.arange(round(length * RATE)) / RATE
    noise = rng.normal(0, 1, len(t))
    noise = np.convolve(noise, np.ones(9) / 9, mode='same')
    if name == 'swing':
        y = noise * np.sin(np.pi * t / length) ** 2
    else:
        y = (noise * .6 + np.sin(2 * np.pi * (100 if name == 'step' else 145) * t) * .3) * np.exp(-t * (60 if name == 'step' else 24))
    y *= np.minimum(1, t / .003) * np.minimum(1, (length - t) / .012)
    write(name, y * amplitude, description='Original filtered-noise/tonal Foley synthesis')
(OUT / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
print(f'Rendered {len(manifest["assets"])} original PCM WAV assets to {OUT}')
