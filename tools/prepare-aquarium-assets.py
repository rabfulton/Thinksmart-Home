#!/usr/bin/env python3
"""Prepare compact device assets for ThinkSmart Aquarium from a Digital Fish Tank checkout.

Reads turtle.mesh and voyage_turtle.vmesh read-only, drops the oversized top
mipmap level(s) of voyage_turtle.vmesh for the 1280x800 ThinkSmart View display,
and writes the compact assets into the output directory.
"""
import argparse
from pathlib import Path
import shutil
import struct
import sys

VMSH_MAGIC = 0x48534D56


def mip_chain_bytes(dim: int) -> int:
    total = 0
    while dim > 0:
        total += dim * dim * 4
        dim //= 2
    return total


def downscale_vmesh(src: Path, dst: Path, target_width: int) -> tuple[int, int]:
    if target_width not in (512, 1024, 2048):
        raise ValueError("target_width must be 512, 1024, or 2048")
    raw = src.read_bytes()
    if len(raw) < 24:
        raise ValueError(f"{src}: truncated header")
    magic, version, nv, ni, nj, width = struct.unpack_from("<6I", raw, 0)
    if magic != VMSH_MAGIC or version != 1:
        raise ValueError(f"{src}: invalid VMSH header")
    if target_width > width:
        target_width = width

    geom_end = 24 + nj * 12 + nv * 56 + ni * 4
    albedo_len = mip_chain_bytes(width)
    mat_len = mip_chain_bytes(width // 2)
    if len(raw) != geom_end + albedo_len + mat_len:
        raise ValueError(f"{src}: unexpected file size {len(raw)}")

    albedo_off = geom_end
    mat_off = geom_end + albedo_len

    # Skip top mip level(s) that exceed target_width.
    d = width
    while d > target_width:
        albedo_off += d * d * 4
        d //= 2
    d = width // 2
    while d > target_width // 2:
        mat_off += d * d * 4
        d //= 2

    new_albedo_len = mip_chain_bytes(target_width)
    new_mat_len = mip_chain_bytes(target_width // 2)
    header = struct.pack("<6I", magic, version, nv, ni, nj, target_width)
    out = bytearray()
    out += header
    out += raw[24:geom_end]
    out += raw[albedo_off : albedo_off + new_albedo_len]
    out += raw[mat_off : mat_off + new_mat_len]

    dst.parent.mkdir(parents=True, exist_ok=True)
    tmp = dst.with_suffix(dst.suffix + ".tmp")
    tmp.write_bytes(out)
    tmp.replace(dst)
    return len(raw), len(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True, help="Path to Digital Fish Tank checkout or data/ dir")
    parser.add_argument("--output", type=Path, default=Path("build/aquarium-data"), help="Output data directory")
    parser.add_argument("--turtle-tex", type=int, default=1024, choices=(512, 1024, 2048),
                        help="Target albedo texture size for voyage_turtle.vmesh (default 1024)")
    args = parser.parse_args()

    src_data = args.source / "data" if (args.source / "data").is_dir() else args.source
    turtle_src = src_data / "turtle.mesh"
    voyage_src = src_data / "voyage_turtle.vmesh"
    if not turtle_src.is_file():
        print(f"Missing {turtle_src}", file=sys.stderr)
        return 1
    if not voyage_src.is_file():
        print(f"Missing {voyage_src}", file=sys.stderr)
        return 1

    args.output.mkdir(parents=True, exist_ok=True)
    shutil.copy2(turtle_src, args.output / "turtle.mesh")
    orig_b, new_b = downscale_vmesh(voyage_src, args.output / "voyage_turtle.vmesh", args.turtle_tex)
    print(f"Prepared aquarium assets in {args.output}:")
    print(f"  turtle.mesh:         {turtle_src.stat().st_size / 1024:.1f} KiB")
    print(f"  voyage_turtle.vmesh: {orig_b / (1024 * 1024):.1f} MiB -> {new_b / (1024 * 1024):.1f} MiB "
          f"({args.turtle_tex}x{args.turtle_tex} albedo + {args.turtle_tex // 2}x{args.turtle_tex // 2} material)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
