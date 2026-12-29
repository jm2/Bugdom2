#!/usr/bin/env python3
"""
Generate the Android, iOS and tvOS launcher art from Bugdom 2's own artwork.

Sources (repository root):
    packaging/io.jor.bugdom2.png   transparent "Bugdom 2" logo icon (512x512)
    illustration.webp              in-game scene of Skip and Sam the Snail

Outputs:
    AndroidBuild/app/src/main/res/mipmap-*/ic_launcher.png        launcher icons
    AndroidBuild/app/src/main/res/drawable*/banner.jpg            Android TV banners
    iOSBuild/Bugdom2/Assets.xcassets/AppIcon.appiconset/Icon-1024.png
    tvOSBuild/Bugdom2/Assets.xcassets/App Icon & Top Shelf Image.brandassets/...

Store icons are opaque (the App Store rejects alpha); Android launcher icons
keep their transparency. Requires Pillow.

Usage: python3 tools/MakePlatformArt.py [repo_root]
"""

import os
import sys

from PIL import Image, ImageEnhance, ImageFilter

ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), ".."))

ICON = Image.open(os.path.join(ROOT, "packaging/io.jor.bugdom2.png")).convert("RGBA")
SCENE = Image.open(os.path.join(ROOT, "illustration.webp")).convert("RGB")

ANDROID_RES = os.path.join(ROOT, "AndroidBuild/app/src/main/res")
IOS_ICONSET = os.path.join(ROOT, "iOSBuild/Bugdom2/Assets.xcassets/AppIcon.appiconset")
TVOS_BRAND = os.path.join(ROOT, "tvOSBuild/Bugdom2/Assets.xcassets/App Icon & Top Shelf Image.brandassets")


def cover(image, width, height, focus_x=0.5, focus_y=0.5):
    """Scale and crop to fill width x height, keeping the focus point in view."""
    scale = max(width / image.width, height / image.height)
    resized = image.resize((max(width, round(image.width * scale)), max(height, round(image.height * scale))), Image.LANCZOS)
    left = round((resized.width - width) * focus_x)
    top = round((resized.height - height) * focus_y)
    return resized.crop((left, top, left + width, top + height))


def backdrop(width, height, focus_x=0.5, blur=0.0, darken=1.0):
    bg = cover(SCENE, width, height, focus_x=focus_x)
    if blur > 0:
        bg = bg.filter(ImageFilter.GaussianBlur(blur))
    if darken != 1.0:
        bg = ImageEnhance.Brightness(bg).enhance(darken)
    return bg.convert("RGBA")


def paste_logo(canvas, size, cx, cy):
    logo = ICON.resize((size, size), Image.LANCZOS)
    # Soft shadow so the logo reads over the busy garden scene.
    shadow = Image.new("RGBA", logo.size, (0, 0, 0, 0))
    shadow.putalpha(logo.getchannel("A").point(lambda a: a * 0.55))
    shadow = shadow.filter(ImageFilter.GaussianBlur(max(2, size // 40)))
    offset = max(2, size // 64)
    canvas.alpha_composite(shadow, (round(cx - size / 2 + offset), round(cy - size / 2 + offset)))
    canvas.alpha_composite(logo, (round(cx - size / 2), round(cy - size / 2)))


def save_png(image, path, opaque):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    (image.convert("RGB") if opaque else image).save(path, optimize=True)
    print("wrote", os.path.relpath(path, ROOT))


def save_jpg(image, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    image.convert("RGB").save(path, quality=90, optimize=True, progressive=False)
    print("wrote", os.path.relpath(path, ROOT))


def store_icon(size):
    canvas = backdrop(size, size, focus_x=0.62, blur=size / 90, darken=0.8)
    paste_logo(canvas, round(size * 0.92), size / 2, size / 2)
    return canvas


def wide_art(width, height, logo_frac=0.9, logo_x=0.27):
    canvas = backdrop(width, height, focus_x=0.62, blur=height / 260, darken=0.9)
    paste_logo(canvas, round(height * logo_frac), width * logo_x, height / 2)
    return canvas


def icon_layers(width, height, logo_frac=0.9, logo_x=0.27):
    """tvOS parallax icon: opaque garden scene behind, transparent logo in front."""
    back = backdrop(width, height, focus_x=0.62, blur=height / 260, darken=0.9)
    front = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    paste_logo(front, round(height * logo_frac), width * logo_x, height / 2)
    return front, back


def main():
    # Android launcher icons (transparent, like the desktop icon)
    for density, size in {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}.items():
        save_png(ICON.resize((size, size), Image.LANCZOS), os.path.join(ANDROID_RES, f"mipmap-{density}/ic_launcher.png"), opaque=False)

    # Android TV launcher icons
    for density, size in {"mdpi": 80, "hdpi": 120, "xhdpi": 160, "xxhdpi": 240, "xxxhdpi": 320}.items():
        save_png(ICON.resize((size, size), Image.LANCZOS), os.path.join(ANDROID_RES, f"mipmap-television-{density}/ic_launcher.png"), opaque=False)

    # Android TV banners (16:9)
    for folder, (w, h) in {
        "drawable": (320, 180), "drawable-mdpi": (160, 90), "drawable-hdpi": (240, 135),
        "drawable-xhdpi": (320, 180), "drawable-xxhdpi": (480, 270), "drawable-xxxhdpi": (640, 360),
    }.items():
        save_jpg(wide_art(w, h, logo_frac=0.95, logo_x=0.3), os.path.join(ANDROID_RES, folder, "banner.jpg"))

    # iOS App Store / home screen icon (opaque)
    save_png(store_icon(1024), os.path.join(IOS_ICONSET, "Icon-1024.png"), opaque=True)

    # tvOS layered app icons (tvOS needs at least two layers for the parallax effect)
    for stack, (w, h) in {"App Icon": (400, 240), "App Icon - App Store": (1280, 768)}.items():
        front, back = icon_layers(w, h)
        layers = os.path.join(TVOS_BRAND, f"{stack}.imagestack")
        save_png(front, os.path.join(layers, f"Front.imagestacklayer/Content.imageset/Front-{w}x{h}.png"), opaque=False)
        save_png(back, os.path.join(layers, f"Back.imagestacklayer/Content.imageset/Icon-{w}x{h}.png"), opaque=True)

    # tvOS top shelf
    save_png(wide_art(1920, 720, logo_frac=0.85, logo_x=0.2), os.path.join(TVOS_BRAND, "Top Shelf Image.imageset/TopShelf-1920x720.png"), opaque=True)
    save_png(wide_art(2320, 720, logo_frac=0.85, logo_x=0.18), os.path.join(TVOS_BRAND, "Top Shelf Image Wide.imageset/TopShelf-2320x720.png"), opaque=True)


if __name__ == "__main__":
    main()
