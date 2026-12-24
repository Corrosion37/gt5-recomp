#!/usr/bin/env python3
"""GT5/src/aa/gt5_smaa_spirv.h from GT5/src/aa/smaa_vk.hlsl and third_party/smaa/SMAA.hlsl: SMAA's three compute passes
as SPIR-V words, for the Vulkan renderer (gt5_smaa_vk.cpp). Run after a change of either; needs dxc and spirv-val from the
Vulkan SDK (VULKAN_SDK, or --sdk). --check: compile and compare only (1 when the header is not what the sources make).

    python GT5/scripts/smaa_spirv.py [--sdk C:/VulkanSDK/1.4.363.0] [--smaa <folder of SMAA.hlsl>] [--check]
"""
import argparse
import hashlib
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
AA = os.path.join(GT5, "src", "aa")
OUT = os.path.join(AA, "gt5_smaa_spirv.h")
PASSES = ("edges", "weights", "blend")
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def source_hash(smaa):
    h = hashlib.sha256()
    for p in (os.path.join(AA, "smaa_vk.hlsl"), os.path.join(smaa, "SMAA.hlsl")):
        with open(p, "rb") as f:
            h.update(f.read().replace(b"\r\n", b"\n"))
    return h.hexdigest()[:16]                   # enough to tell; share_scan.py takes a longer run of hex for a key


def compile_pass(sdk, smaa, name, out, own):
    exe = ".exe" if os.name == "nt" else ""
    subprocess.run([os.path.join(sdk, "Bin", "dxc" + exe), "-nologo", "-spirv", "-fspv-target-env=vulkan1.0", "-O3",
                    "-T", "cs_6_0", "-E", "smaa_%s_cs" % name, "-I", smaa, "-Fo", out] + (["-D", "SMAA_OWN_FILTER=1"] if own else []) +
                   [os.path.join(AA, "smaa_vk.hlsl")],
                   check=True, creationflags=NO_WINDOW)
    subprocess.run([os.path.join(sdk, "Bin", "spirv-val" + exe), "--target-env", "vulkan1.0", out],
                   check=True, creationflags=NO_WINDOW)
    with open(out, "rb") as f:
        b = f.read()
    return [int.from_bytes(b[i:i + 4], "little") for i in range(0, len(b), 4)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdk", default=os.environ.get("VULKAN_SDK", ""))
    ap.add_argument("--smaa", default=os.path.join(GT5, "third_party", "smaa"))
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--own-filter", metavar="FOLDER", help="for a test: a header there that filters by hand")
    a = ap.parse_args()
    if not a.sdk:
        sys.exit("no Vulkan SDK: set VULKAN_SDK or give --sdk")
    text = ["/* SMAA's three compute passes as SPIR-V, written by GT5/scripts/smaa_spirv.py from smaa_vk.hlsl and",
            " * third_party/smaa/SMAA.hlsl (MIT, its LICENSE.txt). Not edited by hand. Sources: %s */" % source_hash(a.smaa),
            "#pragma once"]
    with tempfile.TemporaryDirectory() as tmp:
        for name in PASSES:
            words = compile_pass(a.sdk, a.smaa, name, os.path.join(tmp, name + ".spv"), a.own_filter)
            text.append("static const unsigned int k_smaa_%s_spv[%d] = {" % (name, len(words)))
            text += ["".join("0x%x," % w for w in words[i:i + 16]) for i in range(0, len(words), 16)]
            text.append("};")
            print("%s: %d words" % (name, len(words)))
    text = "\n".join(text) + "\n"
    out = os.path.join(a.own_filter, "gt5_smaa_spirv.h") if a.own_filter else OUT
    if a.check:
        with open(OUT, encoding="ascii") as f:
            same = f.read() == text
        print("up to date" if same else "gt5_smaa_spirv.h is not what the sources make: run smaa_spirv.py")
        return 0 if same else 1
    with open(out, "w", encoding="ascii", newline="\n") as f:
        f.write(text)
    print("wrote " + out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
