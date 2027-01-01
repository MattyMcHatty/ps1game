"""The opening FMV's one timeline, in seconds. The picture (fmv_intro_scene.py) and the
text and sound (fmv_intro_finish.py) both read it, so they cannot drift apart."""
FPS = 15
SEAL_IN, SEAL_FULL = 17.0, 20.5         # it fades up out of the dark
SEAL_PASS = 30.0                        # the camera goes through it
SEAL_OUT = 31.5                         # cut to the mansion
LAND = SEAL_OUT + 43.5                  # the camera settles outside the gate
EAGLE = SEAL_OUT + 30.4                 # it cries, and opens its wings
FADE, END = 78.2, 80.6                  # the last fade to black, and the last frame

# (voice file, when it starts, when its text goes, [(seconds into it, line)])
VOICES = (
    ("When darkness falls.mp3", 1.5, 15.0, (
        (0.0, "WHEN DARKNESS FALLS,"), (2.6, "THE DEMONS COME OUT TO DANCE"),
        (6.1, "EVIL BEYOND COMPREHENSION"), (9.6, "THAT FEEDS ON THE ILLS OF MEN"))),
    ("Centuries ago.mp3", 17.0, 30.4, (
        (0.0, "CENTURIES AGO THE ORDER OF NINURTA"), (4.5, "PLEDGED TO FIGHT THE DEMONS"),
        (6.8, "AND PROTECT THE HUMAN WORLD"), (9.7, "ONLY ONE MEMBER OF THEIR ORDER REMAINS"))),
    ("All Roads lead here.mp3", LAND + 1.2 - 8.6, FADE, (
        (0.0, "ALL ROADS LEAD HERE"), (3.4, "FOR THE EVIL CANNOT BE ALLOWED"),
        (5.0, "TO BE SATIATED"))),
)

# The storm is a minute long: it runs from 0, and again from its 20th second at 58.
# CRACKS are its loudest claps laid over the top: (when, from, length).
STORM_AGAIN, STORM_FROM = 58.0, 20.0
CRACKS = ((30.45, 34.45, 5.0), (LAND + .45, 10.45, 4.5))
# When the sky flashes, and how hard: just ahead of each clap in the storm.
FLASHES = ((17.5, .5), (25.8, 1.0), (30.4, 1.3), (34.5, 1.0), (42.9, .7), (48.9, .8),
           (55.5, 1.0), (63.9, .9), (72.4, .7), (LAND + .4, 1.2))


def frame(t):
    return int(round(t * FPS)) + 1
