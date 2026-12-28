#!/usr/bin/env python3
"""Install the prebuilt ARM64 ThinkSmart Aquarium binary and optional data assets."""
from pathlib import Path
import argparse
import hashlib
import io
import shlex
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ssh-wrapper", required=True, help="Path to SSH wrapper (e.g. ./tools/thinksmart-ssh)")
    parser.add_argument("--binary", type=Path, default=ROOT / "build/aquarium-arm64/thinksmart-aquarium",
                        help="Path to built ARM64 thinksmart-aquarium binary")
    parser.add_argument("--data", type=Path, default=ROOT / "build/aquarium-data",
                        help="Path to prepared aquarium data directory (turtle.mesh, voyage_turtle.vmesh)")
    args = parser.parse_args()

    if not args.binary.is_file():
        raise SystemExit(f"Missing ARM64 binary: {args.binary}. Run ./tools/build-aquarium.sh arm64 first.")

    files: dict[str, Path] = {"thinksmart-aquarium": args.binary}
    if args.data.is_dir():
        for name in ("turtle.mesh", "voyage_turtle.vmesh"):
            p = args.data / name
            if p.is_file():
                files[f"data/{name}"] = p

    payload = io.BytesIO()
    with tarfile.open(fileobj=payload, mode="w:gz") as tar:
        for name, p in files.items():
            raw = p.read_bytes()
            entry = tarfile.TarInfo(name)
            entry.size = len(raw)
            entry.mode = 0o755 if name == "thinksmart-aquarium" else 0o644
            tar.addfile(entry, io.BytesIO(raw))

    data = payload.getvalue()
    digest = hashlib.sha256(data).hexdigest()

    remote = r"""import hashlib, io, os, pathlib, shutil, subprocess, sys, tarfile
os.umask(0o022)
raw = sys.stdin.buffer.read()
assert hashlib.sha256(raw).hexdigest() == DIGEST, "Payload digest mismatch"
# Stage and validate in /tmp (tmpfs) to avoid unnecessary eMMC flash writes.
stage = pathlib.Path("/tmp/thinksmart-aquarium-stage")
if stage.exists():
    shutil.rmtree(stage)
stage.mkdir(parents=True, mode=0o755)
try:
    with tarfile.open(fileobj=io.BytesIO(raw)) as tar:
        tar.extractall(stage, filter="data")

    bin_path = stage / "thinksmart-aquarium"
    bin_path.chmod(0o755)
    ldd = subprocess.run(["ldd", str(bin_path)], capture_output=True, text=True, check=True)
    missing = [line.strip() for line in ldd.stdout.splitlines() if "not found" in line]
    if missing:
        raise SystemExit("Missing runtime libraries on device:\n" + "\n".join(missing))

    def install_if_changed(src: pathlib.Path, dst: pathlib.Path, mode: int) -> bool:
        src_bytes = src.read_bytes()
        if dst.is_file() and dst.read_bytes() == src_bytes:
            return False
        tmp = dst.with_name(dst.name + ".new")
        tmp.write_bytes(src_bytes)
        tmp.chmod(mode)
        os.replace(tmp, dst)
        return True

    target = pathlib.Path("/usr/local/share/thinksmart/aquarium")
    target.mkdir(parents=True, exist_ok=True)
    (target / "data").mkdir(parents=True, exist_ok=True)
    updated = []
    if install_if_changed(bin_path, target / "thinksmart-aquarium", 0o755):
        updated.append("thinksmart-aquarium")
    for asset in (stage / "data").glob("*") if (stage / "data").is_dir() else []:
        if install_if_changed(asset, target / "data" / asset.name, 0o644):
            updated.append(f"data/{asset.name}")
    if updated:
        print(f"Installed ThinkSmart Aquarium to {target} (updated: {', '.join(updated)})")
    else:
        print(f"ThinkSmart Aquarium in {target} is already up to date (no flash writes)")
finally:
    if stage.exists():
        shutil.rmtree(stage)
""".replace("DIGEST", repr(digest))

    proc = subprocess.run([args.ssh_wrapper, "python3 -c " + shlex.quote(remote)],
                          input=data, capture_output=True)
    if proc.returncode != 0:
        err = proc.stderr.decode(errors="replace").strip()
        raise SystemExit(f"Aquarium installation failed:\n{err}")
    print(proc.stdout.decode().strip())
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
