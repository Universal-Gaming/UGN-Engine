# UGN Engine artwork

`ugn-engine-approved.png` is the exact 1254 × 1254 RGBA artwork provided and approved for UGN Engine branding. Keep this original file unchanged.

The full image is used for the editor identity, launcher, startup splash, Windows application and console icons, default project identity, distribution artwork, macOS application and document icons, Apple and VR splash assets, Android launcher resources, website favicon, touch icon, and social sharing image. Application-specific sizes are produced without cropping or recoloring the artwork. Canvas padding preserves the aspect ratio where a platform expects a different shape. Android adaptive assets fit within the central safe area; the user's optional OS-themed icon mode can apply its own monochrome appearance.

Run `python dist/scripts/generate_ugn_branding.py` with Pillow installed to reproduce the derived assets. SVG icon wrappers embed a 512 × 512 PNG copy so the existing editor icon pipeline can render the approved artwork. Existing internal names such as `Orblit.svg` remain compatible with their callers. The `OrblitMonochrome` identifier also uses the approved full-color artwork.

`asset-manifest.json` records the master image and generated-file hashes. UGN branding controls are excluded from theme tint and saturation changes. Ordinary editor tool icons and operating-system platform icons retain their original meanings.

Upstream code and dependency attribution remain in the repository. Replacing project artwork does not remove those notices.

The macOS Icon Composer configuration uses a PNG layer, a supported raster input described in [Apple's Icon Composer guide](https://developer.apple.com/documentation/xcode/creating-your-app-icon-using-icon-composer). Platform-specific assets are prepared here; Windows, macOS, Android, and Apple-platform runtime verification are separate build and testing tasks.
