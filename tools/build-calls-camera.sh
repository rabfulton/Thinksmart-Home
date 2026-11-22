#!/usr/bin/env bash
# Optional CD-18781Y camera artifacts only. No device changes or flashing.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
python3 - <<'PY'
import hashlib, pathlib, urllib.request
p=pathlib.Path('upstream/calls/linux-7213855948c70fd165356526f1de1c3b6bf4d554.tar.gz')
p.parent.mkdir(parents=True,exist_ok=True)
if not p.exists():
    with urllib.request.urlopen('https://codeload.github.com/msm8953-mainline/linux/tar.gz/7213855948c70fd165356526f1de1c3b6bf4d554',timeout=120) as r,p.open('wb') as f:
        while chunk:=r.read(1024*1024): f.write(chunk)
assert hashlib.file_digest(p.open('rb'),'sha256').hexdigest()=='c2f740e916eef2023ea70df8acbb92b616b4d91186f677c9446b201558b1449b', 'Kernel archive checksum mismatch'
PY
if [ ! -d upstream/thinksmart-view-debian/.git ]; then
  git clone --no-checkout https://github.com/m0s4ik/thinksmart-view-debian upstream/thinksmart-view-debian
  git -C upstream/thinksmart-view-debian checkout --detach 0b481a39d1fd0c223efa1851bc79f3df48782450
fi
test "$(git -C upstream/thinksmart-view-debian rev-parse HEAD)" = 0b481a39d1fd0c223efa1851bc79f3df48782450
git -C upstream/thinksmart-view-debian diff --exit-code -- driver/s5kc505a kernel/config-7.1.3-msm8953
docker build -t thinksmart-camera-builder:debian13 -f tools/Dockerfile.camera tools
docker run --rm --network none --user "$(id -u):$(id -g)" --mount type=bind,src="$PWD",dst=/workspace \
  thinksmart-camera-builder:debian13 bash -ec '
    kernel=/workspace/build/calls-kernel
    upstream=/workspace/upstream/thinksmart-view-debian
    if [ ! -f "$kernel/Makefile" ]; then
      mkdir -p "$kernel"
      tar -xzf upstream/calls/linux-7213855948c70fd165356526f1de1c3b6bf4d554.tar.gz --strip-components=1 -C "$kernel"
    fi
    cp "$upstream/kernel/config-7.1.3-msm8953" "$kernel/.config"
    kmake() { make ARCH=arm64 LLVM=1 LLVM_SUFFIX=-22 -C "$kernel" "$@"; }
    kmake olddefconfig
    diff <(grep -E "CFI|LOCALVERSION|DEBUG_INFO_BTF" "$upstream/kernel/config-7.1.3-msm8953") <(grep -E "CFI|LOCALVERSION|DEBUG_INFO_BTF" "$kernel/.config")
    kmake -j4 modules_prepare
    mkdir -p build/calls-camera/driver
    cp "$upstream/driver/s5kc505a/s5kc505a.c" "$upstream/driver/s5kc505a/Makefile" build/calls-camera/driver/
    kmake -j4 KBUILD_MODPOST_WARN=1 M=/workspace/build/calls-camera/driver modules
    /sbin/modinfo -F vermagic build/calls-camera/driver/s5kc505a.ko | grep -q "^7.1.3-msm8953 SMP preempt mod_unload aarch64"
    dts=arch/arm64/boot/dts/qcom
    if ! grep -q "samsung,s5kc505a" "$kernel/$dts/apq8053-lenovo-cd-18781y.dts"; then
      kmake qcom/apq8053-lenovo-cd-18781y.dtb
      cp "$kernel/$dts/apq8053-lenovo-cd-18781y.dtb" build/calls-camera/
      patch -d "$kernel" -p1 < "$upstream/driver/s5kc505a/cd-18781y-front-camera.patch"
    fi
    rm -f "$kernel/$dts/apq8053-lenovo-cd-18781y.dtb"
    kmake qcom/apq8053-lenovo-cd-18781y.dtb
    cp "$kernel/$dts/apq8053-lenovo-cd-18781y.dtb" build/calls-camera/apq8053-lenovo-cd-18781y-camera.dtb
    cd build/calls-camera
    sha256sum --strict -c "$upstream/driver/s5kc505a/dtb.sha256"
  '
