"""The cutscenes' red Chiller text, as subtitles for ffmpeg to draw (libass)."""


def stamp(t):
    return "%d:%02d:%05.2f" % (t // 3600, t % 3600 // 60, t % 60)


def titles(path, paragraphs):
    """paragraphs: [(when it goes, [(when this line comes, line)])], stacked up from the bottom."""
    out = ["[Script Info]", "ScriptType: v4.00+", "PlayResX: 320", "PlayResY: 240", "[V4+ Styles]",
           "Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, "
           "Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, "
           "Shadow, Alignment, MarginL, MarginR, MarginV, Encoding",
           "Style: T,Chiller,21,&H001414E6,&H0,&H00000008,&H0,-1,0,0,0,100,100,0,0,1,1.2,0,2,0,0,0,1",
           "Style: G,Chiller,21,&H40000010,&H0,&H30000008,&H0,-1,0,0,0,100,100,0,0,1,4,0,2,0,0,0,1",
           "[Events]", "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text"]
    for gone, lines in paragraphs:
        for i, (t, line) in enumerate(lines):
            y = 224 - 18 * (len(lines) - 1 - i)
            for layer, style, blur in ((0, "G", 4), (1, "T", .4)):       # a dark halo behind
                out.append("Dialogue: %d,%s,%s,%s,,0,0,0,,{\\pos(160,%d)\\blur%s\\fad(700,900)}%s" % (
                    layer, stamp(t), stamp(gone + .9), style, y, blur, line))
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
