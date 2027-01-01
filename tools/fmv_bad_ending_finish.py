"""The bad ending FMV, from its saved Blender file to fmv/badend.str.

  python tools/fmv_bad_ending_finish.py [--render [a-b]] [--fx [a-b]] [--sound] [--str]
  (no arguments: all of it. Python is not on PATH here: see tools/FMV_NOTES.txt)

--render  Blender, five at once: Anzu and the clouds, build/fmv/badend/{Clouds,Sky,Space}/
--fx      tools/fmv_bad_ending_fx.py, five at once: the finished pictures, no text
--sound   everything heard: build/fmv/badend.wav
--str     the text, tools/make_fmv.py, and an .mp4 to look at
Times: tools/fmv_bad_ending_timing.py. After changing those or the scene script, run
tools/fmv_bad_ending_scene.py in Blender before this."""
import os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
sys.path.insert(0, "tools")
import fmv_bad_ending_timing as T
from fmv_titles import titles

BLENDER = os.environ.get("BLENDER", r"C:\Program Files\Blender Foundation\Blender 5.1\blender.exe")
BPY = os.path.join(os.path.dirname(BLENDER), "5.1", "python", "bin", "python.exe")
DIR = "build/fmv/badend"
FX, FINAL, WAV = DIR + "/fx", DIR + "/final", "build/fmv/badend.wav"
PARTS = 5


def ff(*a):
    subprocess.run(["ffmpeg", "-v", "error", "-y", *map(str, a)], check=True)


def together(jobs):
    jobs = [subprocess.Popen(j, stdout=subprocess.DEVNULL) for j in jobs]
    if any([j.wait() for j in jobs]):
        sys.exit("one of the parts failed")


def render(a, b, blend="Bad Ending", folder=DIR):
    jobs = []
    for k in range(PARTS):
        code = ("import bpy\n"
                "fs=[(s.name,f) for s in bpy.data.scenes for f in range(s.frame_start,s.frame_end+1) if %d<=f<=%d]\n"
                "for n,f in fs[%d::%d]:\n"
                "    sc=bpy.data.scenes[n];bpy.context.window.scene=sc;sc.frame_set(f)\n"
                "    sc.render.filepath=r'%s/%%s/%%04d.png'%%(n,f)\n"
                "    bpy.ops.render.render(write_still=True,scene=n)\n" % (a, b, k, PARTS, os.path.abspath(folder)))
        jobs.append([BLENDER, "-b", "blender models/FMV/%s.blend" % blend, "--python-exit-code", "1",
                     "--python-expr", code])
    together(jobs)
    print("rendered")


def effects(a, b, script="tools/fmv_bad_ending_fx.py", folder=FX):
    together([[BPY, script, "%d-%d:%d" % (a + k, b, PARTS), folder] for k in range(PARTS)])
    print("effects: %d-%d" % (a, b))


# ---- What is heard: (file, when, how loud, from, for how long, fade in, fade out)
GAME, BANG = "sounds/", "fmv/sounds/fire and explosions/"
LOUD, DEBRIS = BANG + "dragon-studio-loud-explosion-425457.mp3", BANG + "dragon-studio-explosion-with-debris-494320.mp3"
LONG, MEDIUM = BANG + "freesound_community-explosion-47821.mp3", BANG + "freesound_community-medium-explosion-40472.mp3"
EPIC, FIRE = BANG + "universfield-epic-cinematic-explosion-454857.mp3", BANG + "soundreality-blazing-fire-394355.mp3"


DRONE = "build/fmv/drone.wav"


def heard():
    beam, speech, ball = GAME + "light beam.mp3", GAME + "enlightened speech.mp3", GAME + "fireball.mp3"
    s = [("music/wind.wav", T.CLOUDS - .6, .30, 0, 15, 5, 3), ("music/wind.wav", T.CLOUDS + 11.4, .30, 0, 14, 3, 3),
         # the same wind at half speed: a low drone where there would be nothing at all
         (DRONE, .6, .42, 0, 9.5, 3, 3), (DRONE, T.SPACE - .5, .50, 0, T.BEAM - T.SPACE + 2, 2, 2),
         (beam, T.GLOW, .75, 0, 4, 0, .5)]
    s += [(speech, t, 1.0, 0, 4.1, 0, 0) for t, _ in T.LINES]
    s += [# the staff catches, and he goes up
          (ball, T.IGNITE - .05, 1.0, 0, 2, 0, 0), (FIRE, T.IGNITE, .34, 3.2, T.SPACE - T.IGNITE, .5, 1.6),
          (beam, T.RISE - .2, .55, 0, 4, 0, .5)]
    s += [(ball, T.SPREAD - .8, 1.0, 0, 2, 0, 0), (ball, T.SPREAD + 1.3, .8, 0, 2, 0, 0), (ball, T.SPREAD + 2.9, .8, 0, 2, 0, 0),
          (FIRE, T.SPREAD - .8, .55, 3, T.HIT - T.SPREAD + 2.3, 1.5, 1.5),
          (beam, T.BEAM - .5, 1.0, 0, 4, 0, .5),
          # it lands
          (EPIC, T.HIT - .03, .75, 0, 3, 0, 0), (LOUD, T.HIT, .38, 0, 3, 0, 0), (LONG, T.HIT + .1, .45, 0, 7, 0, 2),
          (FIRE, T.HIT, .55, 12, T.OUT_END - T.HIT + 1, .8, 6.5),
          # it breaks
          (GAME + "rumble.mp3", T.CRACK, .9, 0, 2.6, 0, .5), (MEDIUM, T.CRACK + .05, .7, 0, 2, 0, 0),
          (GAME + "rumble.mp3", T.CRACK + 1.9, .8, 0, 2.6, 0, .5), (GAME + "rumble.mp3", T.CRACK + 3.3, .8, 0, 2.6, 0, .5),
          (GAME + "emerge.mp3", T.CRACK + 1.0, .5, 0, 11, 0, 2)]
    small = ((0, MEDIUM, .8), (.9, DEBRIS, .30), (1.6, MEDIUM, .7), (2.3, LONG, .35), (3.0, MEDIUM, .8), (3.6, DEBRIS, .32),
             (5.6, MEDIUM, .8), (6.3, DEBRIS, .35), (7.0, LONG, .40), (7.7, MEDIUM, .8), (8.3, DEBRIS, .38), (8.9, LOUD, .28),
             (9.6, MEDIUM, .8), (10.2, DEBRIS, .38), (10.9, LONG, .42), (11.5, LOUD, .30), (12.1, DEBRIS, .38))
    s += [(f, T.BLASTS + at, v, 0, 7, 0, 0) for at, f, v in small]
    s += [(EPIC, T.CORE, .8, 0, 3, 0, 0), (LOUD, T.CORE, .48, 0, 3, 0, 0), (LONG, T.CORE + .1, .6, 0, 7.2, 0, 1),
          (FIRE, T.CORE, .45, 14, T.WHITEOUT - T.CORE, 1, 1),
          (EPIC, T.WHITEOUT, .8, 0, 3, 0, 0), (LOUD, T.WHITEOUT, .55, 0, 3, 0, 0), (LONG, T.WHITEOUT, .6, 0, 7.2, 0, 2)]
    return s


def sound():
    ff("-i", "music/wind.wav", "-af", "asetrate=22050,aresample=44100", DRONE)
    mix(heard() + [("fmv/sounds/Epic Evil Cinematic Trailer.mp3", T.HIT, .80, 0, T.END - T.HIT, 0, .5)], T.END, WAV)


def mix(rows, end, wav):
    """heard()'s rows, all together, into one .wav `end` seconds long."""
    ins, g, names = [], [], []
    for i, (f, at, v, a, n, fin, fout) in enumerate(rows):
        ins += ["-ss", a, "-t", "%.3f" % n, "-i", f]
        c = "[%d]aresample=44100,aformat=sample_fmts=fltp:channel_layouts=stereo,volume=%.3f" % (i, v)
        if fin:
            c += ",afade=t=in:d=%.2f" % fin
        if fout:
            c += ",afade=t=out:st=%.3f:d=%.2f" % (max(0, n - fout), fout)
        g.append(c + ",adelay=%d:all=1[a%d]" % (round(at * 1000), i))
        names.append("[a%d]" % i)
    g.append("%samix=%d:normalize=0:duration=longest,apad=whole_dur=%.3f,atrim=0:%.3f,volume=.9,"
             "alimiter=limit=.92:level=0:attack=3:release=120[o]" % ("".join(names), len(rows), end, end))
    ff(*ins, "-filter_complex", ";".join(g), "-map", "[o]", "-ar", 44100, "-ac", 2, "-c:a", "pcm_s16le", wav)
    print("sound:", wav)


def video():
    gone = [f for f in range(1, T.LAST + 1) if not os.path.exists("%s/%04d.png" % (FX, f))]
    if gone:
        sys.exit("%d frames have no effects done, from %d" % (len(gone), gone[0]))
    titles(DIR + "/text.ass", [(T.LINES_GONE, list(T.LINES))])
    shutil.rmtree(FINAL, ignore_errors=True)
    os.makedirs(FINAL)
    ff("-framerate", T.FPS, "-start_number", 1, "-i", FX + "/%04d.png", "-frames:v", T.LAST,
       "-vf", "ass=%s/text.ass,format=rgb24" % DIR, "-start_number", 1, FINAL + "/%04d.png")
    subprocess.run([sys.executable, "tools/make_fmv.py", FINAL, WAV, "fmv/badend.str"], check=True)
    ff("-framerate", T.FPS, "-i", FINAL + "/%04d.png", "-i", WAV, "-vf", "scale=960:720:flags=lanczos",
       "-pix_fmt", "yuv420p", "-crf", 16, "-c:a", "aac", "-b:a", "192k", "build/fmv/badend_preview.mp4")


a = sys.argv[1:]


def span(flag):
    """The frames asked for after it, or all of them."""
    n = a[a.index(flag) + 1] if flag in a and len(a) > a.index(flag) + 1 else ""
    return map(int, n.split("-")) if n[:1].isdigit() else (1, T.LAST)


if __name__ == "__main__":
    if not a or "--render" in a:
        render(*span("--render"))
    if not a or "--fx" in a:
        effects(*span("--fx"))
    if not a or "--sound" in a:
        sound()
    if not a or "--str" in a:
        video()
