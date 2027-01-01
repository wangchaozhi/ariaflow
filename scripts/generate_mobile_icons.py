#!/usr/bin/env python3
"""Generate Android mipmap, iOS AppIcon, and Browser Extension icon PNGs from AriaFlow master icons."""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MOBILE_SRC = ROOT / "resources" / "icons" / "appicon-mobile.png"
DESKTOP_SRC = ROOT / "resources" / "icons" / "appicon.png"

ANDROID_SIZES = {
    "mipmap-mdpi": 48,
    "mipmap-hdpi": 72,
    "mipmap-xhdpi": 96,
    "mipmap-xxhdpi": 144,
    "mipmap-xxxhdpi": 192,
}

IOS_SIZES = {
    "AppIcon20x20@2x.png": 40,
    "AppIcon20x20@3x.png": 60,
    "AppIcon29x29@2x.png": 58,
    "AppIcon29x29@3x.png": 87,
    "AppIcon40x40@2x.png": 80,
    "AppIcon40x40@3x.png": 120,
    "AppIcon60x60@2x.png": 120,
    "AppIcon60x60@3x.png": 180,
    "AppIcon76x76.png": 76,
    "AppIcon76x76@2x.png": 152,
    "AppIcon83.5x83.5@2x.png": 167,
    "AppIcon1024x1024.png": 1024,
}

EXT_SIZES = {
    "icon16.png": 16,
    "icon48.png": 48,
    "icon128.png": 128,
}


def resize_png(src: Path, dst: Path, size: int) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    if shutil.which("sips"):
        subprocess.run(
            ["sips", "-z", str(size), str(size), str(src), "--out", str(dst)],
            check=True,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        return
    try:
        from PIL import Image  # type: ignore[import-not-found]
    except ImportError as exc:
        raise RuntimeError("Need macOS 'sips' or Python Pillow to resize icons") from exc
    with Image.open(src) as img:
        resized = img.convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
        resized.save(dst, format="PNG")


def main() -> None:
    src_mobile = MOBILE_SRC if MOBILE_SRC.exists() else DESKTOP_SRC
    src_desktop = DESKTOP_SRC if DESKTOP_SRC.exists() else MOBILE_SRC
    if not src_mobile.exists():
        print(f"ERROR: Missing source icon at {src_mobile}", file=sys.stderr)
        sys.exit(1)

    android_res = ROOT / "resources" / "android" / "res"
    for density, size in ANDROID_SIZES.items():
        dst = android_res / density / "ic_launcher.png"
        dst_round = android_res / density / "ic_launcher_round.png"
        resize_png(src_mobile, dst, size)
        shutil.copy2(dst, dst_round)

    ios_dir = ROOT / "resources" / "ios"
    for name, size in IOS_SIZES.items():
        resize_png(src_mobile, ios_dir / name, size)

    ext_icons_dir = ROOT / "browser-extension" / "icons"
    for name, size in EXT_SIZES.items():
        resize_png(src_desktop, ext_icons_dir / name, size)

    print(
        f"Generated {len(ANDROID_SIZES) * 2} Android icons, "
        f"{len(IOS_SIZES)} iOS icons, and {len(EXT_SIZES)} browser-extension icons."
    )


if __name__ == "__main__":
    main()
