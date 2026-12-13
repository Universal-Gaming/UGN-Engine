# UGN Engine website and editor wiki

- Editor home and public downloads: https://universal-gaming.github.io/UGN-Engine/
- Wiki tab on the main site: https://universal-gaming.github.io/UGN-Engine/#wiki
- Direct article reader (fallback / indexing): https://universal-gaming.github.io/UGN-Engine/docs/

The site is static HTML, CSS, and JavaScript. The website workflow publishes `website/` when changes reach `main`. No framework or third-party runtime is required. The existing Windows preview publication job is idempotent and leaves an already published release alone.

## Main site

`index.html` promotes the desktop editor with the approved UGN logo, four real supplied screenshots, a keyboard-accessible screenshot gallery, and a direct Windows preview download. `styles.css` and `enhancements.css` contain the cosmic theme; `site.js` handles navigation and the screenshot gallery. The gallery remains a sequence of linked figures without JavaScript. The main Wiki tab opens a lazy-loaded same-origin article reader inside the homepage shell, retaining the main navigation and a hash route such as `#wiki/projects`. A visible mobile Wiki button provides the same entry point. Articles can also be opened directly for indexing and no-JavaScript reading; users only need the main site address.

All five files in `assets/` are byte-for-byte copies of the approved uploads. Do not replace screenshots with generated interfaces. The supplied creation-summary image with a personal local path was deliberately not published.

`getting-started.html` is a compact entry page leading into the wiki. Its older incoming section links remain available.

## Editing the wiki

1. Edit the relevant HTML fragment in `docs-source/`. Use `h2` headings without attributes; the generator adds stable anchors and an on-page contents list. Do not put an `h1` or full-page wrapper in a fragment.
2. Update the topic manifest in `tools/build_docs.py` when adding or renaming a page. Keep links relative to the `docs/` directory.
3. Run:

```sh
python3 website/tools/build_docs.py
python3 website/tools/build_docs.py --check
python3 website/tools/check_site.py
node --check website/docs/wiki.js
```

4. Commit both source fragments and generated `docs/*.html`, `docs/search-index.json`, and `sitemap.xml`. CI verifies that the committed output matches the source before publishing.

The generator uses only Python's standard library. It supplies common navigation, semantic page headings, responsive topics/sidebar layout, version context, print controls, previous/next links, canonical metadata, and a local search index. `docs/wiki.js` implements search and mobile navigation; `docs/wiki.css` handles desktop, mobile, and print layouts. The text and topic links remain readable without JavaScript. Search queries stay in the browser.

The three files in `docs/examples/` are source-reviewed graph examples for the documented preview. Their README and graph guide explicitly state that they have not been executed in a UGN editor during documentation work. Do not describe these examples as runtime-tested until a real test records that result.

## Documentation scope

The wiki is versioned for `0.1.0-preview.4`, source `5e996dcbf3e473ec03b5c33dee3399847326ce88`. Download, built-in starter, and export guidance match that published package. Detailed native menu, format, and shortcut lessons retain their cited source-review scope. The supplied screenshots show the earlier editor interface; the project-template screenshot predates the two new starters.

Use the version-pinned source when upstream learning pages describe a different interface. Current UGN native graph controls differ from several upstream guides, and older lessons refer to C#. Preview 4 includes matching Windows x64 debug and release export templates, plus Cosmic Collector (2D) and Orbital Course (3D) in New project. Four native wizard tests passed 303 assertions; both starters passed automated gameplay, debug/release export, standalone startup, and rendered-output checks. These checks do not establish complete interactive feature or physical GPU compatibility.

Update `reference.html` in `docs-source/` and the generator's release/revision constants as part of documenting a new preview. Record what was actually tested on hardware separately from source review.

## Public Windows release integration

`releases.js` checks the most recent public releases from `Universal-Gaming/UGN-Engine`, preferring a stable release with a matching Windows editor asset, otherwise a labeled preview. It only accepts assets whose URLs match this repository and the selected release tag. Source archives, export templates, symbols, console-only binaries, and other platforms are excluded.

The current published ZIP is:

`UGN-Engine-0.1.0-preview.4-windows-x86_64.zip`

The public release was published on December 12, 2026. Its 133,421,957-byte editor ZIP (127.2 MiB), companion starter-games ZIP, export-template TPZ, and checksum file were verified by the [successful release workflow](https://github.com/Universal-Gaming/UGN-Engine/actions/runs/48987669617). GitHub records this SHA-256 digest for the editor ZIP:

`362d8f51e47854a7f8658b7776b0cf70c2b46535605022b3042d74954ba56240`

The direct HTML download link works without JavaScript and remains available if the release API is unavailable or rate limited. It also remains when a limited collection response has no matching newer package. The dynamic panel, hero download, version label, release-notes link, and checksum link update together when another valid release is found. An API failure must not erase the known published download.

## Deployment checks

`tools/check_site.py` checks local links, fragments, asset paths, duplicate IDs, image alt attributes, page headings, and source-reference paths. Run it against the complete checkout, since source references are validated against repository paths.

The screenshot gallery and wiki interactions should also receive browser checks at desktop and mobile widths: keyboard tabs, search opening/results/close, mobile topics navigation, direct download fallback, and printing. A headless editor build is not a browser check of this website.

Keep canonical and sharing URLs absolute, and maintain required license and upstream attribution in the footer and the package.

## Android editor preview

The homepage has a separate Android arm64 editor preview panel. It only becomes a direct APK download when `releases.js` finds a published `ugn-android-v*` prerelease in this repository with a nonempty `UGN-Engine-*-android-arm64-editor-debug.apk` asset at the matching release URL. If no such asset exists or the GitHub API is unavailable, the panel links to the build workflow instead of making a broken download promise. It never links to temporary GitHub Actions artifacts as if they were public releases.

The `.github/workflows/ugn-android-preview.yml` workflow compiles the Android editor with the UGN package name and approved UGN logo, verifies its debug signature and Android manifest, emits a checksum, and publishes its own experimental Android prerelease. This does not validate runtime behavior on an Android device or enable direct on-device game export.
