# UGN Engine website

Live site: https://universal-gaming.github.io/UGN-Engine/

This directory is a static GitHub Pages site. The `UGN Engine website` workflow publishes it when a change under `website/` reaches `main`. There is no package installation or build step.

## Pages

- `index.html`: project overview, release availability, learning links, and FAQ.
- `getting-started.html`: downloads, source setup, learning resources, and help.
- `styles.css`: original cosmic design.
- `enhancements.css`: shared accessibility, navigation, FAQ, and guide layout.
- `site.js`: navigation, current-section markers, and user-initiated command copying.
- `releases.js`: public GitHub Releases availability check.

Keep relative asset links so the site works under `/UGN-Engine/`. Canonical and sharing URLs use the published HTTPS address. Include new public pages in `sitemap.xml`.

## Windows release integration

The download panel reads the 20 most recent releases from `Universal-Gaming/UGN-Engine`. It prefers a stable release with a matching asset, otherwise a clearly labeled preview. Actions artifacts are not published release downloads.

Publish a nonempty Windows x64 editor asset named, for example:

```
UGN-Engine-0.1.0-preview.1-windows-x86_64.zip
```

UGN-branded ZIP, EXE, and MSI editor packages are accepted. Source archives, export templates, symbols, console-only executables, checksums, and other platforms are excluded. Asset links must point to the matching release in this repository.

The inherited `release.yml` currently produces `orblit-...` package names. Those packages are intentionally not promoted as UGN editor downloads. The UGN editor release workflow must publish the UGN-named package before the automatic download button becomes active. Renaming an upstream binary alone does not establish a completed or verified UGN build.

When there is no matching release, the panel reports that no download is published; it does not claim a build is running. If the API is unavailable or rate limited, the panel falls back to a direct Releases link. Without JavaScript, the static Releases link remains usable.

## Content upkeep

The upstream first-project tutorial currently describes removed C# functionality. The guide directs readers to graph scripting and calls out that mismatch. Recheck upstream documentation before changing build or learning instructions. Keep Orblit and dependency attribution intact.
