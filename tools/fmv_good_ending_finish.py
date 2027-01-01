"""The good ending FMV, from its saved Blender file to fmv/goodend.str.

  python tools/fmv_good_ending_finish.py [--render [a-b]] [--fx [a-b]] [--sound] [--str]
  (no arguments: all of it. Python is not on PATH here: see tools/FMV_NOTES.txt)

--render  Blender, five at once: every scene's own pictures, build/fmv/goodend/<scene>/
--fx      tools/fmv_good_ending_fx.py, five at once: the finished pictures
--sound   everything heard: build/fmv/goodend.wav
--str     tools/make_fmv.py, and an .mp4 to look at
Times: tools/fmv_good_ending_timing.py. After changing those or the scene script, run
tools/fmv_good_ending_scene.py in Blender before this."""
import os, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fmv_bad_ending_finish as B       # its render(), effects() and mix(); also sets the folder
import fmv_good_ending_timing as T

DIR = "build/fmv/goodend"
FX, WAV = DIR + "/fx", "build/fmv/goodend.wav"
STILLNESS = "fmv/sounds/chrisdjyogi-stillness-loop-minimal-calm-background-music-457304.mp3"


def heard():
    """(file, when, how loud, from, for how long, fade in, fade out)"""
    G, M = B.GAME, T.MANSION
    beam, ball = G + "light beam.mp3", G + "fireball.mp3"
    s = [  # the sky: wind, then the same wind slowed to a drone among the stars
         ("music/wind.wav", 0, .36, 0, 16.5, 2, 4),
         (B.DRONE, T.SWAP - 1, .62, 0, T.EXPLODE - T.SWAP + 1.5, 4, 1),
         # the Tablet comes past, and round
         (G + "spirit_woosh.mp3", T.ENTER - .5, .8, 0, 4.4, 0, 1),
         (G + "twinkle1.mp3", T.CIRCLING - .2, .5, 0, .93, 0, 0),
         (G + "spirit_decend.mp3", T.WRITHE, .55, 0, 4.4, .3, 1),
         # he lights up, and is gone
         (beam, T.GLOW, .70, 0, 3.6, 0, .8), (G + "emerge.mp3", T.WHITE - 2.6, .55, 0, 11, .5, 2),
         (G + "twinkle2.mp3", T.SWAPPED - .5, .5, 0, .93, 0, 0),
         (G + "rumble.mp3", T.SWAPPED + .6, .40, 0, 2.6, .3, .8),
         (beam, T.GLOW2, .75, 0, 3.6, 0, .8),
         (G + "roar.mp3", T.SWAP2, 1.0, 0, 1.64, 0, 0),
         (G + "emerge.mp3", T.SWAP2 - 4.2, .38, 0, 8.5, 1, 2),
         # the Emergent stamps and flails
         (G + "slam.mp3", T.SWAPPED2 + .3, .55, 0, 1.2, 0, 0), (G + "slam.mp3", T.SWAPPED2 + 1.6, .6, 0, 1.2, 0, 0),
         (G + "slam.mp3", T.CATCH - .5, .6, 0, 1.2, 0, 0),
         # alight; the Tablet goes
         (ball, T.CATCH - .05, 1.0, 0, 1.07, 0, 0), (ball, T.CATCH + .7, .8, 0, 1.07, 0, 0),
         (B.FIRE, T.CATCH, .50, 3, T.EXPLODE - T.CATCH + .6, .6, .8),
         (G + "twinkle3.mp3", T.CATCH + .1, .5, 0, .93, 0, 0),
         (G + "spirit_woosh.mp3", T.CATCH - .4, .55, 0, 3, 0, 1),
         # the light gets out
         ("fmv/sounds/enlightened scream.mp3", T.SHAFTS, 1.0, 0, 18.2, 0, .5),
         (beam, T.SHAFTS + .2, .5, 0, 3.6, 0, .8), (beam, T.SHAFTS + 2.9, .5, 0, 3.6, 0, .8),
         (G + "rumble.mp3", T.SHAFTS + 1, .55, 0, 2.6, .5, .5), (G + "rumble.mp3", T.SHAFTS + 3.2, .7, 0, 2.6, .3, .3),
         (B.EPIC, T.EXPLODE - .05, .8, 0, 3, 0, 0), (B.LOUD, T.EXPLODE, .55, 0, 3, 0, 0), (B.LONG, T.EXPLODE + .1, .6, 0, 7.2, 0, 2),
         (B.DEBRIS, T.EXPLODE + .5, .40, 0, 3, 0, 0),
         (B.DRONE, T.CLEAR, .34, 0, T.FADED - T.CLEAR, 2, 2),
         # the morning
         ("music/wind.wav", M, .10, 0, 16, 3, 4), ("music/wind.wav", M + 12.5, .10, 0, 16, 4, 4), ("music/wind.wav", M + 25, .12, 0, 16, 4, 4),
         (STILLNESS, M, .85, 0, T.FADED2 + .8 - M, 0, T.FADED2 + .4 - T.FADE2),
         ("fmv/sounds/eagle.mp3", T.CRY, 1.5, 0, 1.8, 0, .2),
         # and, in the black, very quietly
         (G + "enlightened speech.mp3", T.WHISPER, .14, 0, 4.1, 0, 0)]
    return s


def video():
    gone = [f for f in range(1, T.LAST + 1) if not os.path.exists("%s/%04d.png" % (FX, f))]
    if gone:
        sys.exit("%d frames have no effects done, from %d" % (len(gone), gone[0]))
    for f in os.listdir(FX):                            # frames of a longer, older version
        if int(f[:4]) > T.LAST:
            os.remove(FX + "/" + f)
    subprocess.run([sys.executable, "tools/make_fmv.py", FX, WAV, "fmv/goodend.str"], check=True)
    B.ff("-framerate", T.FPS, "-i", FX + "/%04d.png", "-i", WAV, "-vf", "scale=960:720:flags=lanczos",
         "-pix_fmt", "yuv420p", "-crf", 16, "-c:a", "aac", "-b:a", "192k", "build/fmv/goodend_preview.mp4")


a = sys.argv[1:]


def span(flag):
    n = a[a.index(flag) + 1] if flag in a and len(a) > a.index(flag) + 1 else ""
    return map(int, n.split("-")) if n[:1].isdigit() else (1, T.LAST)


if __name__ == "__main__":
    if not a or "--render" in a:
        B.render(*span("--render"), "Good Ending", DIR)
    if not a or "--fx" in a:
        B.effects(*span("--fx"), "tools/fmv_good_ending_fx.py", FX)
    if not a or "--sound" in a:
        if not os.path.exists(B.DRONE):
            B.ff("-i", "music/wind.wav", "-af", "asetrate=22050,aresample=44100", B.DRONE)
        B.mix(heard(), T.END, WAV)
    if not a or "--str" in a:
        video()
