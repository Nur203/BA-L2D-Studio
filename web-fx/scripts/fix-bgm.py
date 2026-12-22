import argparse
import datetime
import os
import shutil
import sys
import warnings

warnings.filterwarnings("ignore", category=DeprecationWarning)

import av
import numpy as np

AUDIO_EXTS = {".ogg", ".mp3", ".wav", ".flac", ".m4a"}


def decode_audio(src):
    inp = av.open(src)
    ist = inp.streams.audio[0]
    sr = ist.codec_context.rate
    ch = ist.codec_context.channels
    codec = ist.codec_context.name
    layout = ist.codec_context.layout.name
    chunks = []
    for f in inp.decode(audio=0):
        a = f.to_ndarray()
        if a.ndim == 1:
            a = a[None, :]
        elif a.shape[0] != ch:
            a = a.T
        if a.dtype == np.int16:
            a = a.astype(np.float32) / 32768.0
        elif a.dtype == np.int32:
            a = a.astype(np.float32) / 2147483648.0
        else:
            a = a.astype(np.float32)
        chunks.append(a)
    inp.close()
    return np.concatenate(chunks, axis=1), sr, codec, layout


def encode_opus_ogg(samples_fltp, sr, layout, out_path):
    out = av.open(out_path, mode="w", format="ogg")
    ost = out.add_stream("libopus", rate=48000)
    ost.layout = layout
    ost.bit_rate = 128000
    resampler = av.AudioResampler(format="s16", layout=layout, rate=48000)
    for offset in range(0, samples_fltp.shape[1], 2048):
        seg = np.ascontiguousarray(samples_fltp[:, offset : offset + 2048])
        af = av.AudioFrame.from_ndarray(seg, format="fltp", layout=layout)
        af.sample_rate = sr
        for rf in resampler.resample(af):
            for pkt in ost.encode(rf):
                out.mux(pkt)
    for rf in resampler.resample(None):
        for pkt in ost.encode(rf):
            out.mux(pkt)
    for pkt in ost.encode(None):
        out.mux(pkt)
    out.close()


def analyze_and_fix(src, backup_dir=None, dry_run=False):
    audio, sr, codec, layout = decode_audio(src)
    n = audio.shape[1]
    dur = n / sr
    peak = np.max(np.abs(audio), axis=0)
    thr60 = 10 ** (-60.0 / 20.0)
    nz = np.where(peak > thr60)[0]
    name = os.path.basename(src)
    if len(nz) == 0:
        print(f"[fix-bgm] {name}: SKIP (silent/empty)")
        return "EMPTY"

    lead_s = float(nz[0] / sr)
    tail_sil_s = float((n - 1 - nz[-1]) / sr)
    b0, b1 = int(n * 0.2), int(n * 0.8)
    body_rms_db = float(20 * np.log10(np.sqrt(np.mean(audio[:, b0:b1] ** 2)) + 1e-12))

    step = max(1, int(sr * 0.2))
    w_start = max(0, n - int(sr * 12.0))
    rms_list = []
    for p in range(w_start, n, step):
        seg = audio[:, p : min(n, p + step)]
        db = float(20 * np.log10(np.sqrt(np.mean(seg ** 2)) + 1e-12))
        rms_list.append((p / sr, db))
    end_db = rms_list[-1][1] if rms_list else -120.0

    drop_thr = max(body_rms_db - 6.0, -24.0)
    last_full_t = dur
    for t_w, db_w in reversed(rms_list):
        if db_w >= drop_thr:
            last_full_t = min(dur, t_w + 0.2)
            break
    fade_tail_s = max(0.0, dur - last_full_t)

    has_lead = lead_s >= 0.08
    has_fade = (fade_tail_s >= 1.2) and (end_db < -35.0)
    has_tail_sil = (not has_fade) and (tail_sil_s >= 0.15)

    if has_lead and has_fade:
        cat = "LEAD+FADE"
    elif has_fade:
        cat = "FADE_ONLY"
    elif has_lead:
        cat = "LEAD_ONLY"
    elif has_tail_sil:
        cat = "TAIL_SIL_ONLY"
    else:
        cat = "CLEAN"

    if cat == "CLEAN":
        print(f"[fix-bgm] {name}: CLEAN (skip, dur={dur:.2f}s, lead={lead_s:.3f}s, end={end_db:.1f}dB)")
        return "CLEAN"

    if dry_run:
        print(
            f"[fix-bgm] {name}: DRY-RUN ({cat}) dur={dur:.2f}s | "
            f"lead={lead_s:.3f}s | fade={fade_tail_s:.2f}s (end={end_db:.1f}dB) | tailSil={tail_sil_s:.3f}s"
        )
        return cat

    if backup_dir:
        os.makedirs(backup_dir, exist_ok=True)
        shutil.copy2(src, os.path.join(backup_dir, name))

    margin = int(sr * 0.010)
    lead_removed_s = 0.0
    if has_lead:
        start_sample = max(0, int(nz[0]) - margin)
        lead_removed_s = start_sample / sr
        trimmed = audio[:, start_sample:]
    else:
        trimmed = audio

    t_peak = np.max(np.abs(trimmed), axis=0)
    thr65 = 10 ** (-65.0 / 20.0)
    t_nz = np.where(t_peak > thr65)[0]
    audible_end = min(trimmed.shape[1], int(t_nz[-1]) + margin) if len(t_nz) else trimmed.shape[1]
    trimmed = trimmed[:, :audible_end]

    tail_wrapped_s = 0.0
    if has_fade:
        tn = trimmed.shape[1]
        tdur = tn / sr
        b0, b1 = int(tn * 0.2), int(tn * 0.8)
        t_body_db = float(20 * np.log10(np.sqrt(np.mean(trimmed[:, b0:b1] ** 2)) + 1e-12))
        w_start = max(0, tn - int(sr * 12.0))
        t_rms = []
        for p in range(w_start, tn, step):
            seg = trimmed[:, p : min(tn, p + step)]
            db = float(20 * np.log10(np.sqrt(np.mean(seg ** 2)) + 1e-12))
            t_rms.append((p / sr, db))
        t_drop = max(t_body_db - 6.0, -24.0)
        t_last_full = tdur
        for t_w, db_w in reversed(t_rms):
            if db_w >= t_drop:
                t_last_full = min(tdur, t_w + 0.2)
                break
        fade_len = max(0.0, tdur - t_last_full)
        max_tail = min(8.0, tdur * 0.25)
        if fade_len > max_tail:
            t_last_full = tdur - max_tail
            fade_len = max_tail
        cut_sample = int(round(t_last_full * sr))
        if fade_len >= 0.5 and cut_sample > int(sr * 5.0):
            body = trimmed[:, :cut_sample].copy()
            tail = trimmed[:, cut_sample:].copy()
            tlen = tail.shape[1]
            fade_n = min(int(sr * 0.030), tlen)
            if fade_n > 0:
                ramp = 0.5 * (1.0 + np.cos(np.linspace(0.0, np.pi, fade_n, dtype=np.float32)))
                tail[:, -fade_n:] *= ramp[None, :]
            body[:, :tlen] += tail
            mx = float(np.max(np.abs(body)))
            if mx > 0.98:
                body *= (0.98 / mx)
            tail_wrapped_s = tlen / sr
            out_audio = body
        else:
            out_audio = trimmed
    else:
        out_audio = trimmed

    out_audio = np.ascontiguousarray(out_audio)
    tmp = src + ".tmp.ogg"
    encode_opus_ogg(out_audio, sr, layout, tmp)

    # Verify output decodes cleanly before atomic replace
    ver = av.open(tmp)
    _ = ver.streams.audio[0].codec_context.rate
    ver.close()
    os.replace(tmp, src)

    print(
        f"[fix-bgm] {name}: EDITED ({cat}) {dur:.2f}s -> {out_audio.shape[1]/sr:.2f}s | "
        f"lead=-{lead_removed_s:.3f}s | tailWrap={tail_wrapped_s:.2f}s"
    )
    return "EDITED"


def main():
    parser = argparse.ArgumentParser(
        description="Auto-trim leading silence & overlap-add fade-out tail for seamless BGM looping."
    )
    parser.add_argument(
        "target",
        nargs="?",
        default=os.path.join("public", "bgm"),
        help="BGM file or directory (default: public/bgm)",
    )
    parser.add_argument("--dry-run", action="store_true", help="Analyze only without modifying files")
    parser.add_argument("--no-backup", action="store_true", help="Skip creating backup in _backups/")
    args = parser.parse_args()

    if not os.path.exists(args.target):
        print(f"[fix-bgm] SKIP (path not found: {args.target})")
        return 0

    if os.path.isfile(args.target):
        files = [args.target]
    else:
        files = sorted(
            os.path.join(args.target, fn)
            for fn in os.listdir(args.target)
            if os.path.splitext(fn)[1].lower() in AUDIO_EXTS
            and os.path.isfile(os.path.join(args.target, fn))
        )

    if not files:
        print(f"[fix-bgm] SKIP (no audio files in {args.target})")
        return 0

    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_dir = None if (args.no_backup or args.dry_run) else os.path.join("_backups", f"bgm_{stamp}")

    for path in files:
        analyze_and_fix(path, backup_dir=backup_dir, dry_run=args.dry_run)
    return 0


if __name__ == "__main__":
    sys.exit(main())
