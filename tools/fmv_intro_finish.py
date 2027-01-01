"""The opening FMV from its saved scenes to fmv/intro.str.

  python tools/fmv_intro_finish.py [--render [a-b]] [--sound] [--picture] [--str]
  (no arguments: all of it. Python is not on PATH here: see tools/FMV_NOTES.txt)

--render   Blender, five parts at once: build/fmv/intro/raw/####.png
--picture  glow, fades and the text over them: build/fmv/intro/final/####.png
--sound    music + storm + voices: build/fmv/intro.wav
--str      tools/make_fmv.py, and an .mp4 to look at
Changing text or sound needs no --render. Times: tools/fmv_intro_timing.py."""
import os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
sys.path.insert(0, "tools")
import fmv_intro_timing as T

BLENDER = os.environ.get("BLENDER", r"C:\Program Files\Blender Foundation\Blender 5.1\blender.exe")
DIR = "build/fmv/intro"
RAW, FINAL, WAV = DIR + "/raw", DIR + "/final", "build/fmv/intro.wav"
MUSIC = "music/alex-morgan-dark-suspense-thriller.wav"      # Reception's: disc track 3
FIRST, CUT, LAST = T.frame(T.SEAL_IN), T.frame(T.SEAL_OUT), T.frame(T.END)
PARTS = 5
# The voices as a 90s disc had them: no deep bass, pushed a little too hard, then stored
# at 11 kHz in few bits. Rougher: fewer bits, more mix, a lower rate.
LOFI = ("highpass=f=130,volume=7dB,asoftclip=type=tanh,volume=-4.5dB,aresample=11025,"
        "acrusher=bits=7:mode=log:aa=1:mix=.6,aresample=44100")


def ff(*a):
    subprocess.run(["ffmpeg", "-v", "error", "-y", *map(str, a)], check=True)


def render(span):
    os.makedirs(RAW, exist_ok=True)
    a, b = span
    jobs = []
    for k in range(PARTS):                          # taking turns: equal work
        code = ("import bpy\n"
                "for f in range(%d,%d,%d):\n"
                "    sc=bpy.data.scenes['Seal' if f<%d else 'Mansion'];bpy.context.window.scene=sc\n"
                "    sc.frame_set(f);sc.render.filepath=r'%s/%%04d.png'%%f\n"
                "    bpy.ops.render.render(write_still=True,scene=sc.name)\n"
                % (a + k, b + 1, PARTS, CUT, os.path.abspath(RAW)))
        jobs.append(subprocess.Popen([BLENDER, "-b", "blender models/FMV/Intro.blend",
                                      "--python-exit-code", "1", "--python-expr", code],
                                     stdout=subprocess.DEVNULL))
    if any([j.wait() for j in jobs]):
        sys.exit("a render failed")
    print("rendered %d-%d" % (a, b))


def stamp(t):
    return "%d:%02d:%05.2f" % (t // 3600, t % 3600 // 60, t % 60)


def titles():
    """The text, a line at a time as it is spoken, stacked up from the bottom."""
    out = ["[Script Info]", "ScriptType: v4.00+", "PlayResX: 320", "PlayResY: 240", "[V4+ Styles]",
           "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
           "Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, "
           "Shadow, Alignment, MarginL, MarginR, MarginV, Encoding",
           "Style: T,Chiller,21,&H001414E6,&H0,&H00000008,&H0,-1,0,0,0,100,100,0,0,1,1.2,0,2,0,0,0,1",
           "Style: G,Chiller,21,&H40000010,&H0,&H30000008,&H0,-1,0,0,0,100,100,0,0,1,4,0,2,0,0,0,1",
           "[Events]", "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text"]
    for _, at, gone, lines in T.VOICES:
        for i, (t, line) in enumerate(lines):
            y = 224 - 18 * (len(lines) - 1 - i)
            for layer, style, blur in ((0, "G", 4), (1, "T", .4)):       # a dark halo behind
                out.append("Dialogue: %d,%s,%s,%s,,0,0,0,,{\\pos(160,%d)\\blur%s\\fad(700,900)}%s" % (
                    layer, stamp(at + t), stamp(gone + .9), style, y, blur, line))
    with open(DIR + "/text.ass", "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


def picture():
    titles()
    shutil.rmtree(FINAL, ignore_errors=True)
    os.makedirs(FINAL)
    gone = [f for f in range(FIRST, LAST + 1) if not os.path.exists("%s/%04d.png" % (RAW, f))]
    if gone:
        sys.exit("%d frames not rendered, from %d" % (len(gone), gone[0]))
    lead = (FIRST - 1) / T.FPS
    ff("-f", "lavfi", "-i", "color=black:s=320x240:r=%d:d=%.4f" % (T.FPS, lead),
       "-framerate", T.FPS, "-start_number", FIRST, "-i", RAW + "/%04d.png", "-filter_complex",
       "[0]format=gbrp[k];[1]format=gbrp,setsar=1,split[p][q];"
       "[q]lutrgb=r='max(val-105,0)*1.5':g='max(val-105,0)*1.5':b='max(val-130,0)*1.3',gblur=sigma=5[g];"
       "[p][g]blend=all_mode=addition:all_opacity=.45[w];[k][w]concat=n=2:v=1,"
       "fade=t=in:st=%.3f:d=2.2,fade=t=out:st=%.3f:d=%.3f,format=rgb24,ass=%s/text.ass,format=rgb24"
       % (T.SEAL_IN, T.FADE, T.END - T.FADE - .25, DIR), "-start_number", 1, FINAL + "/%04d.png")
    print("picture: %d frames" % len(os.listdir(FINAL)))


def sound():
    storm = "fmv/sounds/thunderstorm.mp3"
    ins = ["-i", MUSIC, "-i", storm, "-ss", T.STORM_FROM, "-i", storm]
    for _, a, n in T.CRACKS:
        ins += ["-ss", a, "-t", n, "-i", storm]
    for v in T.VOICES:
        ins += ["-i", "fmv/voiceovers/" + v[0]]
    eagle = 3 + len(T.CRACKS) + len(T.VOICES)
    ins += ["-i", "fmv/sounds/eagle.mp3"]
    f = "aresample=44100,aformat=sample_fmts=fltp:channel_layouts=stereo"
    g = ["[0]%s,atrim=0:%.3f,volume=.50,afade=t=in:d=1.5[m]" % (f, T.END),
         "[1]%s,atrim=0:%.3f,volume=.50,afade=t=out:st=%.3f:d=2[s1]" % (f, T.STORM_AGAIN + 2, T.STORM_AGAIN),
         "[2]%s,volume=.50,afade=t=in:d=2,adelay=%d:all=1[s2]" % (f, T.STORM_AGAIN * 1000)]
    beds = ["[m]", "[s1]", "[s2]"]
    for i, (at, _, n) in enumerate(T.CRACKS):
        g.append("[%d]%s,volume=.75,afade=t=in:d=0.05,afade=t=out:st=%.2f:d=1.5,adelay=%d:all=1[c%d]"
                 % (3 + i, f, n - 1.5, at * 1000, i))
        beds.append("[c%d]" % i)
    for i, v in enumerate(T.VOICES):
        g.append("[%d]%s,%s,adelay=%d:all=1[v%d]" % (3 + len(T.CRACKS) + i, f, LOFI, v[1] * 1000, i))
    g.append("[%d]%s,volume=2.0,adelay=%d:all=1[e]" % (eagle, f, T.EAGLE * 1000))
    beds.append("[e]")
    g += ["%samix=%d:normalize=0:duration=longest[bed]" % ("".join(beds), len(beds)),
          "%samix=%d:normalize=0:duration=longest,apad=whole_dur=%.3f,asplit[v][duck]"
          % ("".join("[v%d]" % i for i in range(len(T.VOICES))), len(T.VOICES), T.END),
          # the bed gives way while there is a voice
          "[bed][duck]sidechaincompress=threshold=.03:ratio=3:attack=40:release=600[low]",
          "[low][v]amix=2:normalize=0,atrim=0:%.3f,afade=t=out:st=%.3f:d=%.3f,alimiter=limit=.92:level=0[o]"
          % (T.END, T.FADE - .6, T.END - T.FADE + .5)]
    ff(*ins, "-filter_complex", ";".join(g), "-map", "[o]", "-ar", 44100, "-ac", 2, "-c:a", "pcm_s16le", WAV)
    print("sound:", WAV)


def video():
    subprocess.run([sys.executable, "tools/make_fmv.py", FINAL, WAV, "fmv/intro.str"], check=True)
    ff("-framerate", T.FPS, "-i", FINAL + "/%04d.png", "-i", WAV, "-vf", "scale=960:720:flags=lanczos",
       "-pix_fmt", "yuv420p", "-crf", 16, "-c:a", "aac", "-b:a", "192k", "build/fmv/intro_preview.mp4")


a = sys.argv[1:]
if not a or "--render" in a:
    n = a[a.index("--render") + 1] if "--render" in a and len(a) > a.index("--render") + 1 else ""
    render(tuple(map(int, n.split("-"))) if "-" in n and not n.startswith("--") else (FIRST, LAST))
if not a or "--sound" in a:
    sound()
if not a or "--picture" in a:
    picture()
if not a or "--str" in a:
    video()
