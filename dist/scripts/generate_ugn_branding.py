#!/usr/bin/env python3
"""Package the approved UGN artwork for the editor, platforms, and website.

This performs deterministic size/format conversion only. It does not redraw,
crop, recolor, or remove parts of the approved image. The original PNG remains
unchanged in branding/ugn-engine-approved.png. Run manually with Pillow.
"""

from __future__ import annotations

import base64
import hashlib
import io
import json
from pathlib import Path
import shutil

from PIL import Image


ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "branding/ugn-engine-approved.png"
NAVY = (8, 13, 27, 255)
OUTPUTS: list[str] = []


def resized(image: Image.Image, size: tuple[int, int]) -> Image.Image:
    return image.resize(size, Image.Resampling.LANCZOS)


def fit(image: Image.Image, size: tuple[int, int], margin: int = 0,
        background: tuple[int, int, int, int] = (0, 0, 0, 0)) -> Image.Image:
    """Fit the complete square image inside a canvas, without cropping."""
    side = max(1, min(size[0] - 2 * margin, size[1] - 2 * margin))
    result = Image.new("RGBA", size, background)
    result.alpha_composite(resized(image, (side, side)),
                           ((size[0] - side) // 2, (size[1] - side) // 2))
    return result


def save(relative: str, image: Image.Image, **kwargs: object) -> None:
    path = ROOT / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path, **kwargs)
    OUTPUTS.append(relative)


def svg(relative: str, logical_size: int, embedded_png: bytes) -> None:
    """Square SVG wrappers keep the full-color raster aspect ratio intact."""
    encoded = base64.b64encode(embedded_png).decode("ascii")
    content = (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{logical_size}" '
        f'height="{logical_size}" viewBox="0 0 512 512">'
        '<title>UGN Engine</title>'
        '<image x="0" y="0" width="512" height="512" '
        f'href="data:image/png;base64,{encoded}"/></svg>\n'
    )
    path = ROOT / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    OUTPUTS.append(relative)


def main() -> None:
    original = Image.open(SOURCE)
    original.load()
    if original.mode != "RGBA" or original.size != (1254, 1254):
        raise ValueError("Expected the approved 1254×1254 RGBA UGN Engine PNG")
    png_buffer = io.BytesIO()
    resized(original, (512, 512)).save(png_buffer, format="PNG", optimize=True)
    embedded_png = png_buffer.getvalue()

    for name, size in {
        "Logo": 128, "OrblitWordmark": 96, "TitleBarLogo": 24,
        "Orblit": 16, "OrblitMonochrome": 16, "OrblitFile": 64,
        "DefaultProjectIcon": 128,
    }.items():
        svg(f"engine/editor/icons/{name}.svg", size, embedded_png)

    icon = resized(original, (256, 256))
    save("engine/startup/app_icon.png", icon, optimize=True)
    for name in ("orblit.ico", "console.ico"):
        save(f"engine/platform/windows/{name}", icon, format="ICO",
             sizes=[(side, side) for side in (16, 24, 32, 48, 64, 128, 256)])

    for name in ("splash.png", "splash_editor.png"):
        save(f"engine/startup/{name}", fit(original, (800, 600), 70), optimize=True)
    save("engine/startup/launch_logo.png", fit(original, (1188, 818), 70), optimize=True)
    save("engine/editor/project_manager/launcher_art.jpg",
         fit(original, (1360, 1624), 110, NAVY).convert("RGB"),
         quality=95, optimize=True, progressive=True)

    for name in ("logo.svg", "logo_outlined.svg", "icon.svg", "icon_outlined.svg"):
        svg(f"dist/logo/{name}", 256, embedded_png)
    for name in ("logo.png", "logo_outlined.png", "icon.png", "icon_outlined.png"):
        save(f"dist/logo/{name}", resized(original, (512, 512)), optimize=True)
    svg("dist/html/logo.svg", 128, embedded_png)
    svg("dist/windows/icon_console.svg", 256, embedded_png)
    for name, size in (("project", 128), ("project_small", 32), ("project_extra_small", 16)):
        svg(f"dist/document_icons/{name}.svg", size, embedded_png)
    save("dist/macos_template.app/Contents/Resources/icon.icns",
         resized(original, (1024, 1024)), format="ICNS")
    for name in ("OrblitLG", "Project"):
        save(f"dist/macos_tools.app/Contents/Resources/{name}.icns",
             resized(original, (1024, 1024)), format="ICNS")
    save("dist/macos/OrblitLG.icon/Assets/ugn-engine.png",
         fit(original, (1024, 1024), 65), optimize=True)

    for path in sorted((ROOT / "dist/apple_embedded_xcode/orblit_apple_embedded/Images.xcassets/SplashImage.imageset").glob("splash@*x.png")):
        with Image.open(path) as existing:
            size = existing.size
        save(str(path.relative_to(ROOT)), fit(original, size), optimize=True)

    for platform in ("horizonos", "picoos"):
        save(f"engine/platform/android/java/editor/src/{platform}/assets/vr_splash.png",
             fit(original, (800, 600), 70), optimize=True)
    android_res = ROOT / "engine/platform/android/java/lib/src/main/res"
    for directory in sorted(android_res.glob("mipmap*")):
        for path in sorted(directory.glob("icon*.webp")):
            if path.name not in {"icon.webp", "icon_foreground.webp", "icon_monochrome.webp", "icon_background.webp"}:
                continue
            with Image.open(path) as existing:
                size = existing.size
            if path.name == "icon_background.webp":
                converted = Image.new("RGBA", size, NAVY)
            else:
                # Android adaptive masks keep only their central safe area.
                # Fit the entire art there instead of letting the OS crop it.
                margin = round(min(size) * (0.20 if path.name != "icon.webp" else 0.06))
                converted = fit(original, size, margin)
            save(str(path.relative_to(ROOT)), converted, format="WEBP", lossless=True)
    for name in ("splash_icon.webp", "splash_branding_image.webp"):
        path = android_res / "drawable" / name
        with Image.open(path) as existing:
            size = existing.size
        margin = round(min(size) * (0.20 if name == "splash_icon.webp" else 0.04))
        save(str(path.relative_to(ROOT)), fit(original, size, margin), format="WEBP", lossless=True)

    svg("website/favicon.svg", 64, embedded_png)
    save("website/favicon.ico", icon, format="ICO",
         sizes=[(side, side) for side in (16, 32, 48, 64, 128, 256)])
    save("website/apple-touch-icon.png", resized(original, (180, 180)), optimize=True)
    save("website/social-preview.png", fit(original, (1200, 630), 25, NAVY), optimize=True)
    shutil.copyfile(SOURCE, ROOT / "website/ugn-engine-logo.png")
    OUTPUTS.append("website/ugn-engine-logo.png")

    manifest = {
        "source": str(SOURCE.relative_to(ROOT)),
        "source_sha256": hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
        "conversion": "Full artwork; aspect preserved; no crop or recoloring. PNG/ICO/ICNS sizes and padded display canvases only.",
        "outputs": {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in OUTPUTS},
    }
    (ROOT / "branding/asset-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Packaged {len(OUTPUTS)} assets from the approved source; SHA-256 {manifest['source_sha256']}")


if __name__ == "__main__":
    main()
