"""Frames + sound -> a .STR the game can play (src/fmv.c). See tools/FMV_NOTES.txt.

    python tools/make_fmv.py <frames folder> <sound.wav> fmv/<name>.str

The folder holds 0001.png, 0002.png ... at 320x240, for 15 frames a second. The sound
is 44100 Hz stereo and starts with frame 1. Also checks the result against the limits
the player is built with, and fails if it would not play.
"""
import os, struct, subprocess, sys, tempfile

PSXAVENC = os.environ.get("PSXAVENC", r"C:\Users\virtu\Documents\psxavenc\bin\psxavenc.exe")
FPS = 15
AUDIO_DELAY_MS = 100     # a frame is shown about this long after its sectors arrive
SECTOR = 2336
# src/fmv.c: FMV_CHUNKS and FMV_CODE_WORDS
MAX_CHUNKS, MAX_CODE_WORDS = 12, 16384


def check(path):
    """Every video sector's header, as the player reads it."""
    data = open(path, "rb").read()
    if len(data) % SECTOR:
        sys.exit("%s is not whole %d-byte sectors" % (path, SECTOR))
    frames, chunks, words, audio, size = set(), 0, 0, 0, None
    for at in range(0, len(data), SECTOR):
        if data[at + 2] & 4:                        # the subheader's audio bit
            audio += 1
            continue
        magic, kind, idx, count, frame, _, w, h, n, _, _, _ = struct.unpack_from("<HHHHIIHHHHHH", data, at + 8)
        if magic != 0x0160 or kind != 0x8001:
            continue
        frames.add(frame)
        chunks, words, size = max(chunks, count), max(words, n), (w, h)
    print("%s: %d frames %dx%d, %d sectors (%.2f s at 2x), %d of them sound" %
          (path, len(frames), *size, len(data) // SECTOR, len(data) / SECTOR / 150, audio))
    print("  biggest frame: %d chunks (limit %d), %d code words (limit %d)" %
          (chunks, MAX_CHUNKS, words, MAX_CODE_WORDS))
    if chunks > MAX_CHUNKS or words > MAX_CODE_WORDS:
        sys.exit("TOO BIG FOR src/fmv.c")
    if not audio:
        sys.exit("NO SOUND IN IT")


def main():
    frames, wav, out = sys.argv[1:4]
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        mid = os.path.join(tmp, "in.avi")
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", str(FPS), "-start_number", "1",
                        "-i", os.path.join(frames, "%04d.png"), "-i", wav,
                        "-af", "adelay=%d:all=1,apad" % AUDIO_DELAY_MS, "-shortest",
                        "-c:v", "rawvideo", "-pix_fmt", "bgr24", "-c:a", "pcm_s16le", "-ar", "44100", "-ac", "2",
                        mid], check=True)
        subprocess.run([PSXAVENC, "-q", "-t", "str", "-v", "v2", "-s", "320x240", "-r", str(FPS),
                        "-x", "2", "-f", "37800", "-c", "2", "-b", "4", "-F", "1", "-C", "0", mid, out], check=True)
    check(out)


main()
