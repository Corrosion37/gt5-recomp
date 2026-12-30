"""vertical.py: a video of the game as a tall one for phones, 1080 x 1920 (the launcher's Vertical video, through vertical.ps1).

  python vertical.py make <video.mp4> [--hud on|off|auto] [--out <file.mp4>]

The middle of the picture, where the player's car is, fills the width; speed and gear are in it. In a band above it: position, lap and
the times, cut out of the picture's corners where GT5 draws them (gt5_hud_layout.cpp). --hud off leaves the band out; auto asks
settings.bat whether they are where GT5 has them. The rest is the same picture, dark and out of focus.

Made with the install's FFmpeg into screenshots\\vertical; the sound is copied. The graphics card's encoder where there is one, else the
processor (GT5_REC_CODEC as for the recorder: cpu, nvenc, amf, qsv). Prints "GT5_ADD convert <percent>" for the launcher.
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile

GT5 = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 1080, 1920
MAIN_W, MAIN_H = 944, 1236          # what is taken of a picture 1080 lines high, and how high that is at full width
BAND = 158
# The band's parts in GT5's picture of 1920 x 1080: the side each hangs on, x, y, width, height; then x and width in the tall one.
PIECES = (("left", 14, 34, 532, 118, 0, 712), ("right", 1476, 34, 414, 178, 712, 368))
NO_WINDOW = 0x08000000 if os.name == "nt" else 0


class Fail(Exception):
    pass


def ffmpeg():
    own = os.environ.get("GT5_REC_FFMPEG", "")
    if own and os.path.isfile(own):
        return own
    exe = "ffmpeg.exe" if os.name == "nt" else "ffmpeg"
    for f in sorted(glob.glob(os.path.join(os.path.dirname(GT5), "ffmpeg", "*", "bin", exe))):
        return f
    f = shutil.which("ffmpeg")
    if not f:
        raise Fail("ffmpeg")
    return f


def run(args):
    return subprocess.run(args, capture_output=True, creationflags=NO_WINDOW)


def about(ff, video):
    """(width, height, seconds, pictures a second) from what FFmpeg says about the file."""
    t = run([ff, "-hide_banner", "-i", video]).stderr.decode("utf-8", "replace")
    size = re.search(r"Stream #.*Video:.* (\d{2,5})x(\d{2,5})", t)
    long = re.search(r"Duration: (\d+):(\d+):([\d.]+)", t)
    rate = re.search(r"([\d.]+) fps", t)
    if not size or not long:
        raise Fail("video")
    return int(size[1]), int(size[2]), int(long[1]) * 3600 + int(long[2]) * 60 + float(long[3]), float(rate[1]) if rate else 60.0


def picture(ff, video, w, h, seconds):
    """The game's picture in the video's (x, y, w, h): where the window is not 16:9 and what lies outside of that is black in every
    sample, the 16:9 part of it."""
    if w * 9 > h * 16:
        pw, ph = h * 16 // 9 // 2 * 2, h
    else:
        pw, ph = w, w * 9 // 16 // 2 * 2
    if pw == w and ph == h:
        return 0, 0, w, h
    x, y = (w - pw) // 2 // 2 * 2, (h - ph) // 2 // 2 * 2
    for k in (0.1, 0.35, 0.6, 0.85):
        d = run([ff, "-v", "error", "-ss", "%.2f" % (seconds * k), "-i", video, "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "gray", "-"]).stdout
        if len(d) < w * h:
            continue
        for row in range(0, h, 8):
            line = d[row * w:(row + 1) * w]
            out = line if row < y - 2 or row >= y + ph + 2 else line[:max(0, x - 2)] + line[min(w, x + pw + 2):]
            if out and max(out) > 40:
                return 0, 0, w, h
    return x, y, pw, ph


def settings():
    d = {}
    try:
        with open(os.path.join(GT5, "settings.bat"), encoding="utf-8", errors="replace") as f:
            for l in f:
                m = re.match(r'\s*set\s+"([A-Z0-9_]+)=(.*)"\s*$', l, re.I)
                if m:
                    d[m[1].upper()] = m[2]
    except OSError:
        pass
    return d


def band(hud, s):
    """Whether position, lap and times are to be cut out."""
    if hud != "auto":
        return hud == "on"
    return not (s.get("GT5_HUD_LAYOUT") or s.get("GT5_HUD_HIDDEN") == "1" or s.get("GT5_HUD_THEME") not in (None, "", "gt5", "clean"))


def graph(rect, hud, wide):
    """FFmpeg's filter graph. wide: how far GT5's pieces go out on a picture wider than 16:9 ("", "half", "1")."""
    x, y, w, h = rect
    k = h / 1080.0
    even = lambda v: max(2, int(round(v / 2.0)) * 2)
    mw = min(even(MAIN_W * k), w // 2 * 2)
    mh = min(h // 2 * 2, even(mw * MAIN_H / float(W)))
    top = (H - MAIN_H + (BAND if hud else 0)) // 2
    side = max(0.0, (w - h * 16 / 9.0) / 2) * {"1": 0.0, "half": 0.5}.get(wide, 1.0)      # from the picture's edge to where the pieces begin
    parts = PIECES if hud else ()
    out = ["[0:v]split=%d%s" % (len(parts) + 2, "".join("[i%d]" % i for i in range(len(parts) + 2)))]
    bw = even(h * 9 / 16.0)
    out.append("[i0]crop=%d:%d:%d:%d,scale=108:192:flags=area,gblur=sigma=5,scale=%d:%d:flags=bicubic,lutyuv=y=16+(val-16)*0.4,setsar=1[b]" % (bw, h // 2 * 2, x + (w - bw) // 2, y, W, H))
    out.append("[i1]crop=%d:%d:%d:%d,scale=%d:%d:flags=lanczos,setsar=1[m]" % (mw, mh, x + (w - mw) // 2, y + (h - mh) // 2, W, MAIN_H))
    out.append("[b][m]overlay=0:%d[v0]" % top)
    for i, (hang, px, py, pw, ph, tx, tw) in enumerate(parts):
        at = x + side + px * k if hang == "left" else x + w - side - (1920 - px) * k
        out.append("[i%d]crop=%d:%d:%d:%d,scale=%d:%d:flags=lanczos,setsar=1[p%d]" % (i + 2, even(pw * k), even(ph * k), int(at), int(y + py * k), tw, BAND, i))
        out.append("[v%d][p%d]overlay=%d:%d[v%d]" % (i, i, tx, top - BAND, i + 1))
    return ";".join(out) + ";[v%d]format=yuv420p[v]" % len(parts)


def encoder(ff):
    """The first encoder that works here, with its options."""
    rate = ["-b:v", "12M", "-maxrate", "16M", "-bufsize", "24M"]
    all_ = {"nvenc": ["-c:v", "h264_nvenc", "-preset", "p5"] + rate, "amf": ["-c:v", "h264_amf", "-quality", "balanced"] + rate, "qsv": ["-c:v", "h264_qsv"] + rate}
    own = os.environ.get("GT5_REC_CODEC", "").lower() or settings().get("GT5_REC_CODEC", "").lower()
    for name in [own] if own in all_ else [] if own else ["nvenc", "amf", "qsv"]:
        if run([ff, "-v", "error", "-f", "lavfi", "-i", "color=black:s=%dx%d:r=30" % (W, H), "-frames:v", "5", "-pix_fmt", "yuv420p"] + all_[name] + ["-f", "null", "-"]).returncode == 0:
            return all_[name]
    known = run([ff, "-hide_banner", "-encoders"]).stdout.decode("ascii", "replace")
    if " libx264 " in known:
        return ["-c:v", "libx264", "-preset", "veryfast", "-crf", "20"]
    if " libopenh264 " in known:
        return ["-c:v", "libopenh264", "-b:v", "12M"]
    return ["-c:v", "mpeg4", "-q:v", "3"]


def make(video, hud="auto", out=None, say=print):
    if not os.path.isfile(video):
        raise Fail("video")
    ff = ffmpeg()
    w, h, seconds, fps = about(ff, video)
    if h < 200 or w < h:
        raise Fail("video")
    s = settings()
    rect = picture(ff, video, w, h, seconds)
    if out is None:
        out = os.path.join(GT5, "screenshots", "vertical", os.path.basename(video))
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    part = out + ".part.mp4"
    args = [ff, "-hide_banner", "-loglevel", "error", "-nostats", "-progress", "pipe:1", "-y", "-i", video, "-filter_complex", graph(rect, band(hud, s), s.get("GT5_HUD_WIDE", "")),
            "-map", "[v]", "-map", "0:a?", "-c:a", "copy"] + encoder(ff) + ["-g", str(int(round(fps * 2))), "-movflags", "+faststart", part]
    say("GT5_ADD convert 0")
    errors = tempfile.TemporaryFile()                       # (a pipe nobody reads meanwhile would be full after 60 lines)
    p = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=errors, creationflags=NO_WINDOW)
    said = 0
    try:
        for raw in p.stdout:
            m = re.match(rb"out_time_us=(\d+)", raw)
            if m and seconds > 0:
                now = min(99, int(int(m[1]) / 1e4 / seconds))
                if now > said:
                    said = now
                    say("GT5_ADD convert %d" % now)
        if p.wait() != 0 or not os.path.isfile(part) or os.path.getsize(part) < 1000:
            errors.seek(max(0, errors.seek(0, 2) - 2000))
            say(errors.read().decode("utf-8", "replace").strip())
            raise Fail("made")
        os.replace(part, out)
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
        if os.path.exists(part):
            os.remove(part)
    say("GT5_ADD convert 100")
    say("vertical: " + out)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("what", choices=["make"])
    ap.add_argument("video")
    ap.add_argument("--hud", choices=["on", "off", "auto"], default="auto")
    ap.add_argument("--out")
    a = ap.parse_args()
    try:
        make(a.video, a.hud, a.out, lambda t: print(t, flush=True))
    except Fail as e:
        print("vertical: failed " + str(e), flush=True)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
