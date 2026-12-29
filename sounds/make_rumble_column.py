#!/usr/bin/env python3
"""rumble_column.wav: "rumble column.mp3" cut to loop WITHOUT A SEAM when re-keyed
from C (src/anzu_boss2.c) every LOOP_FRAMES.

    ffmpeg -i "rumble column.mp3" -af "highpass=f=50,highpass=f=50" -ac 1 -ar 11025 -c:a pcm_s16le in.wav
    py make_rumble_column.py in.wav rumble_column.wav
    py gain_wav.py rumble_column.wav --gain N ; py wav_to_vag.py rumble_column.wav --rate 11025

THE HIGH-PASS IS WHAT MAKES IT AUDIBLE: the clip is mostly under 40 Hz, which a TV's
speakers do not play and which used up all the level there was.

The loop's end is crossfaded into its start, and the start is then repeated past the end:
a re-key a few frames late still lands on the sound it is replacing."""
import sys, wave, array, math
RATE, LOOP_FRAMES = 11025, 96                   # B2_RUMBLE_LOOP
L = round(LOOP_FRAMES * RATE / 59.94)
X, OVER = 1900, 1100
w = wave.open(sys.argv[1]); assert (w.getframerate(), w.getnchannels()) == (RATE, 1)
s = array.array('h', w.readframes(w.getnframes()))
assert len(s) >= L + X, (len(s), L + X)
o = [s[i] for i in range(L)]
for i in range(X):
    a = math.pi / 2 * i / X
    o[i] = s[i] * math.sin(a) + s[L + i] * math.cos(a)
o += o[:OVER]
v = wave.open(sys.argv[2], 'wb'); v.setparams((1, 2, RATE, 0, 'NONE', ''))
v.writeframes(array.array('h', [max(-32768, min(32767, round(q))) for q in o]).tobytes()); v.close()
print(L, "samples a loop,", len(o), "in all")
