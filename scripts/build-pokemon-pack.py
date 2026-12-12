#!/usr/bin/env python3
# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10.0.0", "certifi"]
# ///
"""Build an external animated pokemon.pixypack from PokeAPI Gen 5 animated sprites."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import shutil
import ssl
import struct
import subprocess
import tempfile
import urllib.request
from pathlib import Path
from PIL import Image, ImageSequence

REPO_URL = "https://github.com/PokeAPI/sprites.git"
SPARSE_PATH = "sprites/pokemon/versions/generation-v/black-white/animated"
SPECIES_URL = "https://pokeapi.co/api/v2/pokemon-species?limit=2000"
DEFAULT_SPECIES_FILE = Path(__file__).resolve().with_name("pokemon-species.json")


def fetch_species_map(cache_dir: Path, species_file: Path | None) -> dict[int, str]:
    source_file = species_file if species_file and species_file.is_file() else None
    if source_file is None and DEFAULT_SPECIES_FILE.is_file():
        source_file = DEFAULT_SPECIES_FILE
    if source_file is not None:
        raw = json.loads(source_file.read_text(encoding="utf-8"))
        if isinstance(raw, dict) and "results" not in raw:
            return {int(k): str(v) for k, v in raw.items()}
        data = raw
    else:
        cache_file = cache_dir / "species.json"
        if cache_file.is_file():
            data = json.loads(cache_file.read_text(encoding="utf-8"))
        else:
            req = urllib.request.Request(SPECIES_URL, headers={"User-Agent": "pixy-pack-builder/1.0"})
            cafile = os.environ.get("SSL_CERT_FILE")
            if not cafile:
                try:
                    import certifi

                    cafile = certifi.where()
                except ImportError:
                    cafile = None
            ctx = ssl.create_default_context(cafile=cafile) if cafile else ssl.create_default_context()
            with urllib.request.urlopen(req, timeout=30, context=ctx) as resp:
                data = json.loads(resp.read().decode("utf-8"))
            cache_dir.mkdir(parents=True, exist_ok=True)
            cache_file.write_text(json.dumps(data), encoding="utf-8")

    mapping: dict[int, str] = {}
    for item in data.get("results", []):
        url = item["url"].rstrip("/")
        dex = int(url.rsplit("/", 1)[-1])
        mapping[dex] = item["name"]
    return mapping


def ensure_sprites_repo(cache_dir: Path) -> Path:
    repo_dir = cache_dir / "pokeapi-sprites"
    target = repo_dir / SPARSE_PATH
    if target.is_dir() and any(target.glob("*.gif")):
        return target
    cache_dir.mkdir(parents=True, exist_ok=True)
    if repo_dir.exists():
        shutil.rmtree(repo_dir)
    subprocess.run(
        ["git", "clone", "--depth", "1", "--filter=blob:none", "--sparse", REPO_URL, str(repo_dir)],
        check=True,
    )
    subprocess.run(["git", "-C", str(repo_dir), "sparse-checkout", "set", SPARSE_PATH], check=True)
    return target


def extract_frames(gif_path: Path) -> list[tuple[Image.Image, int]]:
    raw: list[tuple[Image.Image, int]] = []
    with Image.open(gif_path) as im:
        for frame in ImageSequence.Iterator(im):
            delay = int(frame.info.get("duration", 60) or 60)
            if delay < 20:
                delay = 60
            rgba = frame.convert("RGBA")
            raw.append((rgba, delay))

    if not raw:
        return []

    deduped: list[tuple[Image.Image, int]] = []
    prev_bytes: bytes | None = None
    for img, delay in raw:
        cur = img.tobytes()
        if prev_bytes is not None and cur == prev_bytes:
            last_img, last_delay = deduped[-1]
            deduped[-1] = (last_img, min(65535, last_delay + delay))
        else:
            deduped.append((img, delay))
            prev_bytes = cur
    return deduped


def thin_frames(
    frames: list[tuple[Image.Image, int]], max_frames: int, min_delay_ms: int
) -> list[tuple[Image.Image, int]]:
    if len(frames) <= 1:
        return frames
    total_ms = sum(d for _, d in frames)
    if total_ms <= 0:
        return frames[:max_frames]

    if len(frames) <= max_frames and all(d >= min_delay_ms for _, d in frames):
        return frames

    target_count = min(max_frames, max(2, total_ms // min_delay_ms))
    if target_count >= len(frames):
        return [(img, max(min_delay_ms, d)) for img, d in frames]

    step = total_ms / target_count
    sampled: list[tuple[Image.Image, int]] = []
    cumulative: list[int] = []
    acc = 0
    for _, d in frames:
        acc += d
        cumulative.append(acc)

    slot_ms = max(min_delay_ms, int(round(step)))
    prev_idx = -1
    for i in range(target_count):
        t = i * step
        idx = 0
        while idx + 1 < len(cumulative) and cumulative[idx] <= t:
            idx += 1
        if idx == prev_idx and sampled:
            img, d = sampled[-1]
            sampled[-1] = (img, min(65535, d + slot_ms))
        else:
            sampled.append((frames[idx][0], slot_ms))
            prev_idx = idx
    return sampled


def convert_gif_to_pixyspr(
    gif_path: Path, size: int, max_frames: int, min_delay_ms: int
) -> bytes | None:
    frames = extract_frames(gif_path)
    if not frames:
        return None
    frames = thin_frames(frames, max_frames, min_delay_ms)

    # Union opaque bounding box across every frame so sprites never jitter.
    min_x, min_y = 10**9, 10**9
    max_x, max_y = -1, -1
    for img, _ in frames:
        alpha = img.getchannel("A")
        mask = alpha.point(lambda a: 255 if a >= 128 else 0)
        bbox = mask.getbbox()
        if bbox:
            min_x = min(min_x, bbox[0])
            min_y = min(min_y, bbox[1])
            max_x = max(max_x, bbox[2])
            max_y = max(max_y, bbox[3])

    if max_x <= min_x or max_y <= min_y:
        return None

    bw = max_x - min_x
    bh = max_y - min_y
    max_dim = max(bw, bh)
    if max_dim > size:
        scale = size / max_dim
        dst_w = max(1, min(size, int(round(bw * scale))))
        dst_h = max(1, min(size, int(round(bh * scale))))
    elif max_dim <= size // 2:
        dst_w = bw * 2
        dst_h = bh * 2
    else:
        dst_w = bw
        dst_h = bh

    off_x = (size - dst_w) // 2
    off_y = max(0, size - dst_h - 1) if dst_h < size else 0

    normalized: list[Image.Image] = []
    delays: list[int] = []
    for img, delay in frames:
        cropped = img.crop((min_x, min_y, max_x, max_y))
        if (dst_w, dst_h) != (bw, bh):
            cropped = cropped.resize((dst_w, dst_h), Image.Resampling.NEAREST)
        canvas = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        canvas.paste(cropped, (off_x, off_y))
        normalized.append(canvas)
        delays.append(max(16, min(65535, delay)))

    # Collect unique opaque colors; quantize only if a sprite exceeds 255 colors.
    color_set: set[tuple[int, int, int]] = set()
    raw_frames = [canvas.tobytes() for canvas in normalized]
    for raw in raw_frames:
        for i in range(0, len(raw), 4):
            if raw[i + 3] >= 128:
                color_set.add((raw[i], raw[i + 1], raw[i + 2]))

    if not color_set:
        return None

    if len(color_set) <= 255:
        palette_list = sorted(color_set)
        color_to_idx = {rgb: i + 1 for i, rgb in enumerate(palette_list)}
        pixel_planes = bytearray()
        for raw in raw_frames:
            for i in range(0, len(raw), 4):
                pixel_planes.append(
                    color_to_idx[(raw[i], raw[i + 1], raw[i + 2])] if raw[i + 3] >= 128 else 0
                )
    else:
        strip = Image.new("RGB", (size * len(normalized), size), (0, 0, 0))
        for i, canvas in enumerate(normalized):
            strip.paste(canvas.convert("RGB"), (i * size, 0))
        quant = strip.quantize(colors=255, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
        raw_pal = quant.getpalette()[: 255 * 3]
        palette_list = [(raw_pal[i], raw_pal[i + 1], raw_pal[i + 2]) for i in range(0, len(raw_pal), 3)]
        pixel_planes = bytearray()
        for i, raw in enumerate(raw_frames):
            qbytes = quant.crop((i * size, 0, (i + 1) * size, size)).tobytes()
            for p, qidx in enumerate(qbytes):
                pixel_planes.append((qidx + 1) if raw[p * 4 + 3] >= 128 else 0)

    out = bytearray()
    out += struct.pack(">8sHHHH", b"PIXYSPR1", size, size, len(normalized), len(palette_list))
    for r, g, b in palette_list:
        out += bytes((r, g, b))
    for delay in delays:
        out += struct.pack(">H", delay)
    out += pixel_planes
    return bytes(out)


def worker(task: tuple[Path, Path, int, int, int]) -> bool:
    gif_path, out_path, size, max_frames, min_delay_ms = task
    blob = convert_gif_to_pixyspr(gif_path, size, max_frames, min_delay_ms)
    if not blob:
        return False
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(blob)
    return True


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path, help="destination .pixypack file")
    parser.add_argument("--pixy", default="build/pixy", help="path to pixy binary")
    parser.add_argument(
        "--cache-dir",
        type=Path,
        default=Path(os.environ.get("XDG_CACHE_HOME", Path.home() / ".cache")) / "pixy-pokemon-build",
        help="cache directory for PokeAPI sprites clone",
    )
    parser.add_argument(
        "--sprites-dir",
        type=Path,
        default=None,
        help="local gen5 animated GIF directory (skips git clone when provided)",
    )
    parser.add_argument(
        "--species-file",
        type=Path,
        default=None,
        help="local species JSON map (defaults to scripts/pokemon-species.json)",
    )
    parser.add_argument("--size", type=int, default=64, help="uniform pixel canvas size (default 64)")
    parser.add_argument("--max-frames", type=int, default=20, help="max animation frames per sprite")
    parser.add_argument("--min-delay-ms", type=int, default=55, help="minimum frame delay in ms")
    parser.add_argument("--limit", type=int, default=0, help="optional species cap for testing")
    parser.add_argument("--workers", type=int, default=os.cpu_count() or 4, help="parallel workers")
    args = parser.parse_args()

    species = fetch_species_map(args.cache_dir, args.species_file)
    sprites_dir = args.sprites_dir if args.sprites_dir else ensure_sprites_repo(args.cache_dir)
    shiny_dir = sprites_dir / "shiny"

    with tempfile.TemporaryDirectory(prefix="pixy-pokemon-") as staging:
        stage_root = Path(staging)
        tasks: list[tuple[Path, Path, int, int, int]] = []
        dex_ids = sorted(species.keys())
        if args.limit > 0:
            dex_ids = dex_ids[: args.limit]
        for dex in dex_ids:
            slug = species[dex]
            reg_gif = sprites_dir / f"{dex}.gif"
            if reg_gif.is_file():
                tasks.append(
                    (reg_gif, stage_root / "regular" / slug, args.size, args.max_frames, args.min_delay_ms)
                )
            sh_gif = shiny_dir / f"{dex}.gif"
            if sh_gif.is_file():
                tasks.append(
                    (sh_gif, stage_root / "shiny" / slug, args.size, args.max_frames, args.min_delay_ms)
                )

        print(f"Converting {len(tasks)} animated GIFs to {args.size}x{args.size} PIXYSPR1...")
        ok_count = 0
        with concurrent.futures.ProcessPoolExecutor(max_workers=args.workers) as pool:
            for ok in pool.map(worker, tasks, chunksize=8):
                if ok:
                    ok_count += 1
        print(f"Converted {ok_count}/{len(tasks)} sprites.")

        args.output.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(
            [
                args.pixy,
                "pack",
                "build",
                str(stage_root),
                "--output",
                str(args.output),
                "--source",
                "PokeAPI/sprites (gen5 animated)",
                "--license",
                "BSD-3-Clause; sprite images © Nintendo/Creatures Inc./GAME FREAK Inc.",
                "--attribution",
                "PokeAPI/sprites, Smogon Sprite Project",
            ],
            check=True,
        )
        subprocess.run([args.pixy, "pack", "check", str(args.output)], check=True)
        size_mb = args.output.stat().st_size / (1024 * 1024)
        print(f"Built {args.output} ({size_mb:.2f} MiB)")


if __name__ == "__main__":
    main()
