"""Export one recorded R12 tour, without connecting to the board.

From the project root run python scripts/movie12.py [stream_dir] [output.mp4].
Requires viewer/NexysView.exe and ffmpeg with libx264 plus ffprobe on PATH.
"""
import argparse
from bisect import bisect_right
from itertools import groupby
import json
import math
from multiprocessing.pool import ThreadPool
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
FPS = 25
PERIOD = 1000 // FPS
TITLES = (
    "动态桌面", "CPU 指令自检", "S2 终端", "文件管理", "文本编辑", "计算器",
    "C 实验室", "排序", "斐波那契", "Hello", "火焰", "水波", "星空",
    "经典 C 程序", "设置", "图库", "REED RUN", "系统监视",
)


def timeline(folder):
    rows = json.loads((folder / "stream.json").read_bytes())
    packets = [folder / f"{i+1:04d}.pkt" for i in range(len(rows))]
    if not packets or set(packets) != set(folder.glob("*.pkt")):
        raise ValueError("Expected a nonempty stream.json and matching 0001.pkt, 0002.pkt, ...")
    times, starts = [], {}
    for i, row in enumerate(rows):
        ms, stage = float(row["ms"]), int(row["stage"])
        if not math.isfinite(ms) or (times and ms < times[-1]):
            raise ValueError(f"Nonmonotonic packet timestamp at {packets[i]}")
        if not 0 <= stage <= len(TITLES):
            raise ValueError(f"Invalid stage {stage} at {packets[i]}")
        times.append(ms)
        if stage:
            starts.setdefault(stage, ms)
    if list(starts) != list(range(1, len(TITLES)+1)):
        raise ValueError(f"Expected all 18 stages in order. Observed {list(starts)}")
    # A packet remains visible until its successor arrives. Never interpolate
    # across a page switch or display a future packet early.
    base = times[0]
    times = [t - base for t in times]
    count = math.ceil(times[-1] / PERIOD) + 1
    source = (bisect_right(times, i * PERIOD)-1 for i in range(count))
    frames = [(packets[i], sum(1 for _ in run)) for i, run in groupby(source)]
    # Keep the initial and final desktop, even when labelled stage 0.
    offsets = [0] + [math.ceil((t-base) / PERIOD)*PERIOD
                     for t in list(starts.values())[1:]] + [count*PERIOD]
    if any(b <= a for a, b in zip(offsets, offsets[1:])):
        raise ValueError("A chapter is shorter than one video frame")
    return frames, count, offsets


def render(viewer, temp, batch):
    # --assist writes next to each input. Only feed copies to keep the
    # original packet archive untouched, including any existing sidecars.
    with TemporaryDirectory(dir=temp) as work:
        folder = Path(work)
        for src, _ in batch:
            shutil.copyfile(src, folder / src.name)
        result = subprocess.run([viewer, "--assist", folder])
        if result.returncode:
            bad = next(folder.glob("*.err"), None)
            raise RuntimeError(bad.read_text(encoding="utf8") if bad else "Viewer decode failed")
        images = []
        for src, copies in batch:
            png = (folder / src.with_suffix(".ui.png").name).read_bytes()
            if png[:8] != b"\x89PNG\r\n\x1a\n" or struct.unpack(">II", png[16:24]) != (800, 600):
                raise ValueError(f"Expected 800x600 at {src}")
            images.append((png, copies))
        return images


def encode(viewer, temp, frames, offsets, workers):
    meta = temp / "chapters.txt"
    lines = [";FFMETADATA1", "title=R12 FPGA LIVE TOUR"]
    for i, title in enumerate(TITLES):
        lines.extend(("[CHAPTER]", "TIMEBASE=1/1000", f"START={offsets[i]}",
                      f"END={offsets[i+1]}", f"title={i+1:02d}  {title}"))
    meta.write_text("\n".join(lines)+"\n", encoding="utf8")
    movie = temp / "board.mp4"
    cmd = ["ffmpeg", "-nostdin", "-loglevel", "error",
           "-f", "image2pipe", "-framerate", str(FPS), "-c:v", "png", "-i", "pipe:0",
           "-f", "ffmetadata", "-i", meta, "-map", "0:v:0", "-map_chapters", "1",
           "-map_metadata", "1", "-an", "-c:v", "libx264", "-preset", "veryfast",
           "-threads", "4", "-crf", "14", "-pix_fmt", "yuv420p", "-g", "50",
           "-force_key_frames", "chapters", "-movflags", "+faststart", movie]
    # Bound memory and disk usage, and preserve capture order even if
    # several independent viewer processes finish in a different order.
    with subprocess.Popen(cmd, stdin=subprocess.PIPE) as ff:
        with ThreadPool(workers) as pool:
            for start in range(0, len(frames), workers*64):
                end = min(len(frames), start+workers*64)
                jobs = [(viewer, temp, frames[i:i+64])
                        for i in range(start, end, 64)]
                for batch in pool.starmap(render, jobs):
                    for png, copies in batch:
                        for _ in range(copies):
                            ff.stdin.write(png)
                print(f"Decoded {end}/{len(frames)} packets", flush=True)
    if ff.returncode:
        raise subprocess.CalledProcessError(ff.returncode, cmd)
    return movie


def verify(movie, count, offsets):
    info = json.loads(subprocess.check_output(
        ["ffprobe", "-loglevel", "error", "-show_streams", "-show_chapters",
         "-of", "json", movie]))
    video = [s for s in info["streams"] if s["codec_type"] == "video"]
    if len(video) != 1 or any(s["codec_type"] == "audio" for s in info["streams"]):
        raise ValueError("Expected one silent video")
    stream = video[0]
    if (stream["codec_name"], stream["width"], stream["height"], stream["avg_frame_rate"],
            int(stream["nb_frames"])) != ("h264", 800, 600, f"{FPS}/1", count):
        raise ValueError(f"Unexpected video stream {stream}")
    if len(info["chapters"]) != len(TITLES):
        raise ValueError("Missing MP4 chapters")
    for i, chapter in enumerate(info["chapters"]):
        if (chapter["tags"]["title"] != f"{i+1:02d}  {TITLES[i]}" or
                round(float(chapter["start_time"])*1000) != offsets[i] or
                round(float(chapter["end_time"])*1000) != offsets[i+1]):
            raise ValueError(f"Unexpected chapter {chapter}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stream", type=Path, nargs="?", default=ROOT/"out/r12b/tour1/stream")
    parser.add_argument("output", type=Path, nargs="?", default=ROOT/"outputs/R12-board.mp4")
    parser.add_argument("--viewer", type=Path, default=ROOT/"viewer/NexysView.exe")
    parser.add_argument("--workers", type=int, default=3, choices=range(1, 9))
    args = parser.parse_args()
    if not args.viewer.is_file() or not all(shutil.which(k) for k in ("ffmpeg", "ffprobe")):
        parser.error("Missing NexysView.exe, ffmpeg or ffprobe")
    if args.output.suffix.lower() != ".mp4":
        parser.error("Output filename must end in .mp4")
    frames, count, offsets = timeline(args.stream)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=args.output.parent.resolve()) as work:
        movie = encode(args.viewer.resolve(), Path(work), frames, offsets, args.workers)
        verify(movie, count, offsets)
        movie.replace(args.output)
    print(f"PASS {args.output}   800x600   {FPS} fps   {count} frames   "
          f"{count/FPS:.2f} s   {len(TITLES)} chapters")


if __name__ == "__main__":
    main()
