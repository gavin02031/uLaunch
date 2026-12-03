#!/usr/bin/env python3
"""Convert a locally supplied, authorized video into a muted GlassNX trailer."""
import argparse
import pathlib
import re
import struct
import subprocess
import tempfile

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("video", type=pathlib.Path)
    p.add_argument("title_id", help="16 hexadecimal digits from the Switch title ID")
    p.add_argument("--output", type=pathlib.Path, default=pathlib.Path("."))
    args = p.parse_args()
    if not re.fullmatch(r"[0-9a-fA-F]{16}", args.title_id):
        p.error("title ID must be exactly 16 hex digits")
    if not args.video.is_file():
        p.error("input video does not exist")
    args.output.mkdir(parents=True, exist_ok=True)
    dest = args.output / (args.title_id.lower() + ".gnxt")
    if dest.exists():
        p.error("output already exists; rename or remove it first")
    with tempfile.TemporaryDirectory() as temp:
        frames = pathlib.Path(temp)
        subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-i", str(args.video.resolve()),
                        "-map", "0:v:0", "-an", "-vf",
                        "fps=10,scale=480:270:force_original_aspect_ratio=decrease,pad=480:270:(ow-iw)/2:(oh-ih)/2,setsar=1",
                        "-frames:v", "300", "-c:v", "mjpeg", "-pix_fmt", "yuvj420p", "-q:v", "5",
                        str(frames / "%04d.jpg")], check=True)
        files = sorted(frames.glob("*.jpg"))
        if not 1 <= len(files) <= 300 or any(not 0 < f.stat().st_size <= 128*1024 for f in files):
            p.error("video frames exceeded the preview limits")
        with dest.open("xb") as out:
            out.write(b"GNXTR1\r\n" + struct.pack("<I", len(files)))
            for f in files:
                data = f.read_bytes()
                out.write(struct.pack("<I", len(data)))
                out.write(data)
    print(f"Copy {dest} to /glassnx/trailers/ on the SD card.")
if __name__ == "__main__":
    main()
