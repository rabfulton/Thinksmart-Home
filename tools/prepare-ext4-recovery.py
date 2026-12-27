#!/usr/bin/env python3
"""Build an offline recovery variant of the inspected postmarketOS 3.7.2 initramfs.

Only modifies the root check in the supplied archive. No mounting or flashing.
The caller must preserve the original and verify the target and recovery access.
"""
import argparse
import gzip
import hashlib
from pathlib import Path
import subprocess

ORIGINAL = '178a34471c9d486a1e493ab86fddc48c135744e85f4ab911a8f972f364b094c5'

# Run at mount_root_partition, after root discovery. 3.7.2 runs /hooks-extra
# before wait_root_partition, so the generic image's hook isn't a drop-in.
# Recovery fragment adapted from m0s4ik/thinksmart-view-debian v0.6,
# image/initramfs/10-thinksmart-fsck.sh. The following CHECK fragment retains
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Andrea Mattera
CHECK = rb'''
thinksmart_root_check() {
    local device="$1" probe rc
    echo "thinksmart: checking ext4 root before mount" > /dev/kmsg
    # Probe without writing. A preen pass can overwrite usable backup
    # descriptors if the primary copy is corrupt.
    probe=$(LC_ALL=C e2fsck -n -E journal_only "$device" 2>&1)
    rc=$?
    case "$probe" in
        *"Bad magic number"*) return 4 ;;
        *"trying backup blocks"*)
            [ "$rc" -eq 0 ] || return 4
            ;;
        *)
            [ "$rc" -lt 8 ] || return "$rc"
            e2fsck -p "$device"
            rc=$?
            # 4 means errors remain. Never force repairs on operational errors.
            case "$rc" in 4|5|6|7) ;; *) return "$rc" ;; esac
            ;;
    esac
    echo "<4>thinksmart: starting automatic ext4 root repair" > /dev/kmsg
    e2fsck -fy "$device"
    rc=$?
    echo "<4>thinksmart: automatic ext4 root repair exit $rc" > /dev/kmsg
    [ "$rc" -lt 4 ] || return "$rc"
    e2fsck -p "$device"
}
'''


def replace_once(data, old, new):
    if data.count(old) != 1:
        raise ValueError('Unexpected initramfs script')
    return data.replace(old, new)


def patch(script):
    script = replace_once(script, b'\ncheck_filesystem() {', CHECK + b'\ncheck_filesystem() {')
    script = replace_once(script, b'rootfsopts=""\n\n\tcheck_filesystem "$partition"',
                          b'rootfsopts=""\n\n\tcheck_filesystem "$partition" root')
    return replace_once(script, b'\t\t\te2fsck -p "$partition"', b'''\t\t\tif [ "${2:-}" = root ] && [ "$type" = ext4 ] &&
               [ "$partition" = /dev/mapper/system2 ]; then
                thinksmart_root_check "$partition"
            else
                e2fsck -p "$partition"
            fi''')


def align(n):
    return (n + 3) & ~3


def script_span(archive):
    # Preserve all other newc records byte for byte, including ownership,
    # symlinks and device nodes. Never unpack files to host paths.
    offset = 0
    while archive[offset:offset+6] == b'070701':
        size = int(archive[offset+54:offset+62], 16)
        length = int(archive[offset+94:offset+102], 16)
        name = offset + 110
        start = align(name + length)
        if archive[name:name+length] == b'init_functions.sh\0':
            return offset, start, start + size
        offset = align(start + size)
    raise ValueError('No init_functions.sh in newc archive')


def build(image):
    if hashlib.sha256(image).hexdigest() != ORIGINAL:
        raise ValueError('Unsupported or already modified initramfs')
    archive = gzip.decompress(image)
    header, start, end = script_span(archive)
    script = patch(archive[start:end])
    subprocess.run(['bash', '-n'], input=script, check=True)
    updated = (archive[:header+54] + f'{len(script):08X}'.encode() + archive[header+62:start]
               + script + bytes(-len(script) % 4) + archive[align(end):])
    return gzip.compress(updated, compresslevel=6, mtime=0)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('original', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = build(args.original.read_bytes())
    with args.output.open('xb') as f:
        f.write(result)
    print(hashlib.sha256(result).hexdigest(), args.output)
