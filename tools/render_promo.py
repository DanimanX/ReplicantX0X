#!/usr/bin/env python3
"""Render the ReplicantX0X "Blade acid techno" promo video (1920x1080, 30 fps).

Inputs are produced by the app itself:
    ./build/rx_blade demo/blade_acid.rx0x
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=demo/audio.raw \
        ./build/replicantx0x --promo demo/frames --project demo/blade_acid.rx0x --home demo/home

    python3 tools/render_promo.py demo out.mp4

Every sound in the video comes from the engine's real-time render and the
screen is the app's own 640x480 UI captured at 30 fps during the same run.
"""
import os
import subprocess
import sys
import wave

import numpy as np
from PIL import Image, ImageDraw, ImageFont

W, H, FPS = 1920, 1080, 30
BPM = 135
BAR = 240.0 / BPM
LEAD = 0.35            # pre-roll with the title card
SONG_T0 = 0.31         # run time (s) when START was pressed
CAPTURE_END = 35.53    # last captured frame timestamp (s)

FONT_SANS = os.environ.get("RX_PROMO_FONT_SANS", "/usr/share/fonts/liberation/LiberationSans-Bold.ttf")
FONT_MONO = os.environ.get("RX_PROMO_FONT_MONO", "/usr/share/fonts/liberation/LiberationMono-Bold.ttf")


def font(path, size):
    candidates = [path, os.path.join(os.path.dirname(__file__), "..", "fonts", os.path.basename(path)),
                  "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if "Sans" in path
                  else "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"]
    for p in candidates:
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


F_HUGE = font(FONT_SANS, 92)
F_TITLE = font(FONT_SANS, 60)
F_SUB = font(FONT_SANS, 38)
F_CARD = font(FONT_SANS, 34)
F_BODY = font(FONT_SANS, 27)
F_MONO = font(FONT_MONO, 25)
F_PILL = font(FONT_SANS, 22)
F_SMALL = font(FONT_SANS, 19)

C_BG = (7, 4, 8)
C_GRID = (18, 10, 14)
C_CARD = (14, 8, 12)
C_BORDER = (70, 16, 22)
C_WHITE = (245, 240, 242)
C_DIM = (130, 100, 108)
C_RED = (225, 24, 40)
C_RED_D = (90, 0, 10)
C_CYAN = (64, 220, 255)
C_ORANGE = (243, 107, 33)
C_GREEN = (57, 255, 136)
C_YELLOW = (244, 176, 37)
C_PINK = (255, 90, 120)

# (bar from, bar to, tag, title, subtitle, bullets, accent)
SCENES = [
    (0, 2, "LIVE FROM THE ENGINE", "BLOOD RAVE ACID",
     "REPLICANTX0X 0.0.2 - ACID + 909/707/808 GROOVEBOX FOR LINUX HANDHELDS",
     [("2x TB-303 acid voices", "Diode ladder VCF, accent, slide, 5 distortion models"),
      ("11-voice TR-909/707/808 kits", "Analog BD/SD/toms/RS/CP + 6-bit PCM hats, crash and ride"),
      ("135 BPM // D minor", "19-bar song, 16-step patterns, 2x 16 patterns per track")],
     C_CYAN),
    (2, 4, "LIVE KIT SWITCH", "THREE DRUM KITS",
     "SELECT + L1/R1 CYCLES 909 -> 707 -> 808 ON THE DRUMS PAGE",
     [("TR-909 kit", "Tuned click kick, deep sub decay, total accent"),
      ("TR-707 kit", "Tight 707 bass, snare, toms, rim and hats"),
      ("TR-808 kit", "Long boomy 808 bass, snare, clap and rim/clave")],
     C_ORANGE),
    (4, 6, "ACID 2 ENTERS", "SQUARE COUNTER LINE",
     "SECOND 303: SQUARE WAVE, TUBE DRIVE, DELAY SEND",
     [("Two independent voices", "Each with its own patch, pattern and channel"),
      ("Ping-pong delay", "Dotted-eighth echoes with damped feedback"),
      ("Transpose and slide", "Octave jumps and legato slides on every step")],
     C_PINK),
    (6, 8, "LIVE EDIT", "303 CUTOFF SWEEP",
     "THE KNOB IS BEING TURNED IN THE CAPTURED UI, NOT IN POST",
     [("A + LEFT / RIGHT", "Coarse knob edit, 8 units per step"),
      ("Envelope + resonance", "4-pole diode ladder, env mod 88, reso 104"),
      ("RAT distortion", "Drive, tone and dry/wet mix per voice")],
     C_CYAN),
    (8, 10, "MIXER", "BOTH VOICES + 909",
     "LEVEL / PAN / DELAY SEND / MUTE FOR ALL 13 TRACKS",
     [("Per-track mixer", "ACID 1, ACID 2 and the 11 drum voices"),
      ("Master strip", "BPM, swing, delay time/feedback/level, accent, flam"),
      ("Master limiter", "Output stays under 0 dBFS")],
     C_YELLOW),
    (10, 12, "SONG MODE", "BREAKDOWN",
     "64-ROW ARRANGEMENT VIEW, PLAYING ROW HIGHLIGHTED",
     [("Arrangement", "ACID 1 / ACID 2 / DRUMS / REPEAT per row"),
      ("Breakdown pattern", "Long held notes and wide slides"),
      ("Song position", "Bar and repeat shown in the transport header")],
     C_GREEN),
    (12, 15, "THE DROP", "BLOOD RAVE",
     "909/707/808 KITS + DUAL 303 + RAT DRIVE + PING-PONG DELAY + MASTER LIMITER",
     [], C_RED),
    (15, 16, "FILL", "TOM AND SNARE FILL",
     "FLAM ON THE SNARE, TOMS ACROSS THE BAR",
     [("Flam", "Second hit 18 ms after the main one"),
      ("Accent", "Total accent shapes every hit on every kit")],
     C_ORANGE),
    (16, 18, "DROP AGAIN", "FULL BAND",
     "BOTH ACID LINES, DRUM KIT, DELAY AND LIMITER",
     [], C_RED),
    (18, 99, "REPLICANTX0X 0.0.2 // MIT", "FREE AND OPEN SOURCE",
     "GITHUB.COM/DANIMANX/REPLICANTX0X",
     [("RK3566 / H700 handhelds", "ArkOS, ROCKNIX, muOS, Knulli, AmberELEC, JELOS"),
      ("Tested on Anbernic RG34XX (Knulli)", "48 kHz ALSA audio, SDL2 UI, 44.7 MB RSS"),
      ("USB MIDI + WAV / MIDI export", "Portable C99 DSP core for a future Replicant Card")],
     C_WHITE),
]


def load_font_cached():
    pass


def main():
    demo = sys.argv[1] if len(sys.argv) > 1 else "demo"
    out = sys.argv[2] if len(sys.argv) > 2 else "ReplicantX0X-blood-rave-acid.mp4"
    frames_dir = os.path.join(demo, "frames")
    raw_path = os.path.join(demo, "audio.raw")

    # --- audio (real-time engine capture, S16LE stereo 48 kHz) ---
    raw = np.fromfile(raw_path, dtype=np.int16).astype(np.float32) / 32768.0
    raw = raw.reshape(-1, 2)
    sr = 48000
    audio_dur = len(raw) / sr
    total = LEAD + min(audio_dur, CAPTURE_END)
    frames = int(total * FPS)
    print(f"audio {audio_dur:.2f}s, video {total:.2f}s, {frames} frames")

    # pad LEAD silence in front of the audio
    pad = np.zeros((int(LEAD * sr), 2), dtype=np.float32)
    audio = np.vstack([pad, raw])
    wav_path = os.path.join(demo, "promo_audio.wav")
    with wave.open(wav_path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(sr)
        pcm = np.clip(audio * 32767.0, -32768, 32767).astype(np.int16)
        w.writeframes(pcm.tobytes())

    # --- per-frame audio features: kick (low) and air (high band) ---
    mono = audio.mean(axis=1)
    kick = np.zeros(frames)
    air = np.zeros(frames)
    hop = sr // FPS
    for f in range(frames):
        c = mono[f * hop: f * hop + 1024]
        if len(c) < 1024:
            c = np.pad(c, (0, 1024 - len(c)))
        sp = np.abs(np.fft.rfft(c * np.hanning(1024)))
        fr = np.fft.rfftfreq(1024, 1 / sr)
        kick[f] = sp[(fr >= 30) & (fr < 110)].sum()
        air[f] = sp[(fr >= 1500) & (fr < 6000)].sum() / (sp.sum() + 1e-9)
    kick /= max(1e-9, np.percentile(kick, 98))
    kick = np.clip(kick, 0, 1)
    air = np.clip((air - np.percentile(air, 10)) / max(1e-9, np.percentile(air, 95) - np.percentile(air, 10)), 0, 1)

    # --- frame timestamp lookup from frames.txt ---
    ts = {}
    tf = os.path.join(frames_dir, "frames.txt")
    if os.path.exists(tf):
        v = open(tf).read().split()
        for i in range(0, len(v), 2):
            ts[int(v[i])] = int(v[i + 1])
    frame_ids = sorted(ts)
    ts_arr = np.array([ts[i] for i in frame_ids]) / 1000.0

    def screen_at(run_time):
        # nearest captured frame to a run time
        k = int(np.searchsorted(ts_arr, run_time))
        k = max(0, min(len(frame_ids) - 1, k))
        if k > 0 and abs(ts_arr[k - 1] - run_time) < abs(ts_arr[k] - run_time):
            k -= 1
        return frame_ids[k]

    cache = {}

    def get_frame(i):
        if i not in cache:
            if len(cache) > 40:
                cache.clear()
            path = os.path.join(frames_dir, f"frame_{i:04d}.bmp")
            cache[i] = Image.open(path).convert("RGB")
        return cache[i]

    # --- static background layers ---
    bg = Image.new("RGB", (W, H), C_BG)
    d = ImageDraw.Draw(bg)
    for x in range(0, W, 48):
        d.line([(x, 0), (x, H)], fill=C_GRID)
    for y in range(0, H, 48):
        d.line([(0, y), (W, y)], fill=C_GRID)
    scan = Image.new("L", (W, H), 0)
    ds = ImageDraw.Draw(scan)
    for y in range(0, H, 4):
        ds.line([(0, y), (W, y)], fill=30)
    black = Image.new("RGB", (W, H), (0, 0, 0))
    blood = Image.new("RGB", (W, H), C_RED_D)

    SCR_W, SCR_H = 600, 450
    SX, SY = 110, 196

    cmd = ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
           "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-", "-i", wav_path,
           "-c:v", "libx264", "-preset", "medium", "-crf", "18", "-pix_fmt", "yuv420p",
           "-c:a", "aac", "-b:a", "192k", "-shortest", "-movflags", "+faststart", out]
    proc = subprocess.Popen(cmd, stdin=subprocess.PIPE)

    for f in range(frames):
        tv = f / FPS
        run_t = tv - LEAD
        bar = (run_t - SONG_T0) / BAR if run_t >= SONG_T0 else -1.0
        k = float(kick[f])
        b = max(0.0, bar)
        end = bar >= 18.0
        drop = 12 <= b < 15 or 16 <= b < 18 or bar >= 18.0

        fr = bg.copy()
        if drop and k > 0.5:
            fr = Image.blend(fr, blood, min(0.5, (k - 0.5) * 1.2))
        elif 10 <= b < 12:
            fr = Image.blend(fr, blood, 0.18 + 0.12 * ((b - 10) / 2))
        dr = ImageDraw.Draw(fr)

        # header
        dr.rectangle([0, 0, W, 86], fill=(10, 5, 9))
        dr.line([(0, 86), (W, 86)], fill=C_RED if drop else C_BORDER, width=2)
        on = (f // 15) % 2 == 0
        dr.ellipse([40, 34, 56, 50], fill=C_RED if on else (70, 10, 12))
        dr.text((68, 42), "LIVE FROM THE ENGINE", font=F_MONO, fill=C_WHITE, anchor="lm")
        for x, txt, col in ((330, "135 BPM", C_YELLOW), (478, "BLOOD RAVE ACID", C_PINK)):
            wpx = dr.textlength(txt, font=F_PILL) + 30
            dr.rectangle([x, 24, x + wpx, 60], fill=C_CARD, outline=C_BORDER)
            dr.text((x + wpx / 2, 42), txt, font=F_PILL, fill=col, anchor="mm")
        dr.text((W // 2, 30), "REPLICANTX0X  0.0.2", font=F_SUB, fill=C_CYAN, anchor="mm")
        dr.text((W // 2, 66), "ACID + 909/707/808 GROOVEBOX // TESTED ON ANBERNIC RG34XX (KNULLI)", font=F_PILL,
                fill=C_GREEN, anchor="mm")
        parts = [("ACID 1", C_CYAN, bar >= 0), ("ACID 2", C_PINK, 4 <= b < 18 or bar >= 18.0),
                 ("DRUMS", C_ORANGE, 2 <= b < 18 or bar >= 18.0)]
        px = 1440
        for name, col, act in parts:
            dr.rectangle([px, 26, px + 128, 58], fill=(32, 16, 22) if act else (14, 8, 12),
                         outline=col if act else (50, 30, 36))
            dr.text((px + 64, 42), name, font=F_PILL, fill=col if act else (80, 55, 62), anchor="mm")
            px += 140

        x = 1000 if end else int(b)
        sc = next((s for s in SCENES if s[0] <= x < s[1]), SCENES[-1])
        b0, b1, tag, title, sub, bullets, acc = sc

        if not end:
            # ---- left: the real 640x480 UI captured from the app ----
            img = get_frame(screen_at(run_t)) if run_t >= 0 else get_frame(frame_ids[0])
            img = img.resize((SCR_W, SCR_H), Image.Resampling.LANCZOS)
            glow = C_RED if drop else acc
            gw = 4 + int(8 * k) if drop else 4
            dr.rectangle([SX - 16, SY - 16, SX + SCR_W + 16, SY + SCR_H + 16], fill=(0, 0, 0),
                         outline=glow, width=gw)
            fr.paste(img, (SX, SY))
            dr.text((SX + SCR_W // 2, SY + SCR_H + 42), "THE APP'S OWN 640x480 UI, CAPTURED AT 30 FPS",
                    font=F_SMALL, fill=C_DIM, anchor="mm")
            if bar >= 0:
                dr.text((SX + SCR_W // 2, SY - 34), f"BAR {int(b) + 1:02d} / 19   BEAT {int((b % 1) * 4) + 1}",
                        font=F_PILL, fill=glow, anchor="mm")

            # ---- right: scene card ----
            cx, cy, cw = 800, 150, 1000
            tag_w = dr.textlength(tag, font=F_PILL) + 34
            dr.rectangle([cx, cy, cx + tag_w, cy + 40], fill=acc)
            dr.text((cx + tag_w / 2, cy + 20), tag, font=F_PILL, fill=(0, 0, 0), anchor="mm")
            shake = int(7 * k) if drop else 0
            dr.text((cx + shake, cy + 62), title, font=F_HUGE,
                    fill=C_WHITE if not (drop and k > 0.72) else C_RED)
            dr.text((cx, cy + 176), sub, font=F_MONO, fill=acc if acc != C_RED else C_PINK)
            y = cy + 250
            for i, (bt, bd) in enumerate(bullets):
                if bar < 0 and i > 0:
                    break
                if (b - b0) < i * 0.55 and not (bar < 0):
                    break
                dr.rectangle([cx, y, cx + cw, y + 108], fill=C_CARD, outline=C_BORDER, width=2)
                dr.rectangle([cx, y, cx + 8, y + 108], fill=acc)
                dr.text((cx + 32, y + 18), bt, font=F_CARD, fill=C_WHITE)
                dr.text((cx + 32, y + 62), bd, font=F_BODY, fill=C_DIM)
                y += 128

            # live filter gauge during the cutoff sweep (bars 7-8)
            if 6 <= b < 8:
                gx, gy, gw = cx, 830, cw
                dr.rectangle([gx, gy, gx + gw, gy + 120], fill=C_CARD, outline=C_BORDER, width=2)
                dr.text((gx + 24, gy + 14), "303 CUTOFF (AUDIO BRIGHTNESS, LIVE)", font=F_PILL, fill=C_YELLOW)
                dr.rectangle([gx + 24, gy + 56, gx + gw - 24, gy + 86], fill=(20, 10, 14), outline=C_BORDER)
                fillw = int((gw - 48) * air[f])
                dr.rectangle([gx + 24, gy + 56, gx + 24 + fillw, gy + 86], fill=C_CYAN)
                dr.rectangle([gx + 24 + fillw - 3, gy + 50, gx + 24 + fillw + 3, gy + 92], fill=C_WHITE)
                dr.text((gx + 24, gy + 94), f"{int(air[f] * 100):3d}%", font=F_PILL, fill=C_WHITE)
        else:
            # ---- end card ----
            dr.rectangle([0, 0, W, 86], fill=(10, 5, 9))
            dr.line([(0, 86), (W, 86)], fill=C_RED, width=2)
            dr.text((W // 2, 43), "REPLICANTX0X  0.0.2  //  MIT", font=F_SUB, fill=C_CYAN, anchor="mm")
            # small screen + big text
            img = get_frame(frame_ids[-1]).resize((480, 360), Image.Resampling.LANCZOS)
            fr.paste(img, (90, 240))
            dr.rectangle([74, 224, 586, 616], outline=C_RED, width=4)
            dr.text((90, 660), "19 BARS // 135 BPM // 2x 303 + 909/707/808", font=F_PILL, fill=C_DIM)
            cx = 680
            dr.text((cx, 190), "REPLICANT", font=F_TITLE, fill=C_RED)
            dr.text((cx + dr.textlength("REPLICANT", font=F_TITLE), 190), "X0X", font=F_TITLE, fill=C_WHITE)
            dr.text((cx, 280), "FREE AND OPEN SOURCE", font=F_SUB, fill=C_YELLOW)
            dr.text((cx, 352), "github.com/DanimanX/ReplicantX0X", font=F_SUB, fill=C_WHITE)
            dr.text((cx, 430), "x.com/DanimanX", font=F_SUB, fill=C_CYAN)
            y = 530
            for bt, bd in bullets:
                dr.rectangle([cx, y, 1780, y + 104], fill=C_CARD, outline=C_BORDER, width=2)
                dr.rectangle([cx, y, cx + 8, y + 104], fill=C_CYAN)
                dr.text((cx + 30, y + 16), bt, font=F_CARD, fill=C_WHITE)
                dr.text((cx + 30, y + 60), bd, font=F_BODY, fill=C_DIM)
                y += 124

        # footer
        dr.rectangle([0, H - 46, W, H], fill=(10, 5, 9))
        dr.line([(0, H - 46), (W, H - 46)], fill=C_BORDER, width=1)
        dr.text((24, H - 23), "REPLICANTX0X 0.0.2 // A PORTABLE ACID + 909/707/808 GROOVEBOX FOR LINUX HANDHELDS // MIT",
                font=F_SMALL, fill=C_DIM, anchor="lm")
        # progress bar
        pw = int((W - 48) * min(1.0, tv / total))
        dr.rectangle([24, H - 8, W - 24, H - 4], fill=(40, 20, 26))
        dr.rectangle([24, H - 8, 24 + pw, H - 4], fill=C_RED)
        # subtle scanlines
        fr.paste(Image.composite(black, fr, scan), (0, 0))

        proc.stdin.write(fr.tobytes())
        if f % 150 == 0:
            print(f"frame {f}/{frames}", flush=True)

    proc.stdin.close()
    rc = proc.wait()
    print("ffmpeg rc", rc, "->", out)
    if rc != 0:
        sys.exit(rc)


if __name__ == "__main__":
    main()
