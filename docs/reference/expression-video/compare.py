"""Compare two record.ps1 runs. Requires ffmpeg, ffprobe, Pillow and WenQuanYi Zen Hei.

python3 compare.py /tmp/film /tmp/new-film dist/hyw-2.1.0/review
"""
import argparse
import csv
import json
import subprocess as sp
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

NAMES = json.loads(Path(__file__).with_name("expressions.json").read_text(encoding="utf8"))
DIRECTIONS = ["中心", "左", "右", "上", "下", "左上", "右下", "右上", "左下"]
TARGETS = [(1390, 759), (167, 759), (2613, 759), (1390, 91), (1390, 1427),
           (167, 91), (2613, 1427), (2613, 91), (167, 1427), (1390, 759)]
FONT = sp.check_output(["fc-match", "-f", "%{file}", "WenQuanYi Zen Hei"], text=True)
DARK = "#282238"


def run(*args):
    sp.run(["ffmpeg", "-v", "error", "-nostdin", "-y", *args], check=True)


def info(path):
    return json.loads(sp.check_output(["ffprobe", "-v", "error", "-show_chapters",
                                       "-show_streams", "-of", "json", path]))


def validate(folder, i):
    clip = folder / f"clip{i}.mp4"
    stream = info(clip)["streams"][0]
    if (stream["width"], stream["height"], stream["r_frame_rate"]) != (960, 1000, "30/1"):
        raise ValueError(f"{clip} needs 960x1000 at 30 fps")
    if not 255 <= int(stream["nb_frames"]) <= 258:
        raise ValueError(f"{clip} has unexpected duration")
    with (folder / f"pts{i}.csv").open() as f:
        pts = [tuple(map(int, row)) for row in csv.reader(f)]
    if len(pts) <= 100 or pts[-1][0] < 8450:
        raise ValueError(f"{clip} incomplete cursor log")
    for j, expected in enumerate(TARGETS):
        ms, x, y = min(pts, key=lambda p: abs(p[0] - 950 - 800*j))
        if (x, y) != expected or abs(ms - 950 - 800*j) > 60:
            raise ValueError(f"{clip} unexpected mouse sample {ms, x, y} for {expected}")
    return clip


def sheets(clips, out):
    w, h = 416, 320
    matrix = Image.new("RGB", (180 + 9*w, 54 + h*len(clips)), DARK)
    draw = ImageDraw.Draw(matrix)
    font = ImageFont.truetype(FONT, 26)
    centers = Image.new("RGB", (7*w, 2*h), DARK)
    for j, direction in enumerate(DIRECTIONS):
        draw.text((180 + w*j + w//2, 27), direction, font=font, anchor="mm")
    for i, (name, clip) in enumerate(zip(NAMES, clips)):
        y = 54 + i*h
        draw.multiline_text((16, y + 110), f"{i+1:02}  {NAMES[name]}\n{name}", font=font)
        # Sample at 0.90s + n * 0.8s within the stationary portion of each move.
        raw = sp.check_output(["ffmpeg", "-v", "error", "-i", clip, "-vf",
            r"select='gte(n,27)*eq(mod(n-27,24),0)',crop=416:320:342:236,tile=9x1",
            "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"])
        row = Image.frombytes("RGB", (9*w, h), raw)
        matrix.paste(row, (180, y))
        centers.paste(row.crop((0, 0, w, h)), (i%7*w, i//7*h))
    matrix.save(out / "views-126.png")
    centers.save(out / "center-14.png")


def movie(pairs, tmp, out):
    metadata = [";FFMETADATA1"]
    files = []
    for i, ((name, label), (old, new)) in enumerate(zip(NAMES.items(), pairs)):
        print(i+1, name, flush=True)
        header = Image.new("RGB", (1920, 80), DARK)
        draw = ImageDraw.Draw(header)
        font = ImageFont.truetype(FONT, 34)
        for x, title, color in [(38, "原版   BEFORE", "#c7bbdc"), (998, "新版   AFTER", "#ffceab")]:
            draw.text((x, 40), title, font=font, fill=color, anchor="lm")
            draw.text((x+882, 40), f"{i+1:02}   {label}  /  {name}", font=font, anchor="rm")
        header.save(tmp / "head.png")
        vf = ("[0:v]crop=812:910:36:0,pad=960:1000:74:46:color=0xf8f7fb[a];"
              "[1:v]crop=812:910:36:0,pad=960:1000:74:46:color=0xf8f7fb[b];"
              "[a][b]hstack=shortest=0,tpad=stop_mode=clone:stop=3,"
              "trim=end_frame=258,pad=1920:1080:0:80[v];[v][2:v]overlay=0:0,format=yuv420p")
        part = tmp / f"{i}.mp4"
        run("-i", old, "-i", new, "-i", tmp / "head.png", "-filter_complex", vf,
            "-an", "-c:v", "libx264", "-threads", "6", "-preset", "veryfast", "-crf", "16", part)
        files.append(f"file '{part.name}'")
        metadata.extend(["[CHAPTER]", "TIMEBASE=1/1000", f"START={8600*i}",
                         f"END={8600*(i+1)}", f"title={label} - {name}"])
    (tmp / "parts.txt").write_text("\n".join(files)+"\n")
    (tmp / "chapters.txt").write_text("\n".join(metadata)+"\n", encoding="utf8")
    path = out / "comparison.mp4"
    run("-f", "concat", "-i", tmp / "parts.txt", "-i", tmp / "chapters.txt",
        "-map", "0:v", "-map_chapters", "1", "-c", "copy", "-movflags", "+faststart", path)
    result = info(path)
    if len(result["chapters"]) != len(pairs) or int(result["streams"][0]["nb_frames"]) != 258*len(pairs):
        raise ValueError("Unexpected number of chapters or frames")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("before", "after", "out"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    pairs = [(validate(args.before, i), validate(args.after, i)) for i in range(len(NAMES))]
    args.out.mkdir(exist_ok=True, parents=True)
    sheets([new for _, new in pairs], args.out)
    with tempfile.TemporaryDirectory() as tmp:
        movie(pairs, Path(tmp), args.out)
