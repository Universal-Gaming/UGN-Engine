"use strict";

(() => {
  const repository = "https://github.com/Universal-Gaming/UGN-Engine";
  const releasesUrl = `${repository}/releases`;
  const apiUrl = "https://api.github.com/repos/Universal-Gaming/UGN-Engine/releases?per_page=20";

  // Only link to assets published in this repository, for the selected release.
  function repositoryUrl(value, expectedPath) {
    try {
      const url = new URL(value);
      if (url.origin !== "https://github.com" || url.username || url.password || url.search || url.hash) return null;
      return decodeURIComponent(url.pathname) === expectedPath ? url.href : null;
    } catch {
      return null;
    }
  }

  function windowsAsset(release) {
    if (!Array.isArray(release.assets) || typeof release.tag_name !== "string" || !release.tag_name.trim()) return null;
    return release.assets
      .filter((asset) => {
        if (!asset || typeof asset.name !== "string" || asset.state !== "uploaded") return false;
        const name = asset.name.toLowerCase();
        return /^ugn[-_. ]engine[-_. ]/.test(name)
          && /(?:^|[-_. ])(?:windows|win|win64)(?:[-_. ]|$)/.test(name)
          && /(?:^|[-_. ])(?:x64|x86_64|amd64|win64)(?:[-_. ]|$)/.test(name)
          && !/(?:^|[-_. ])(?:export|templates?|symbols?|debug|pdb|source|console|checksums?|sha256|sha512|linux|macos|osx|arm64|aarch64)(?:[-_. ]|$)/.test(name)
          && /\.(?:zip|exe|msi)$/.test(name)
          && !/[\\/]/.test(asset.name)
          && Number.isSafeInteger(asset.size) && asset.size > 0;
      })
      .map((asset) => ({
        ...asset,
        url: repositoryUrl(asset.browser_download_url,
          `/Universal-Gaming/UGN-Engine/releases/download/${release.tag_name}/${asset.name}`),
      }))
      .filter((asset) => asset.url)
      .sort((a, b) => Number(b.name.toLowerCase().endsWith(".zip")) - Number(a.name.toLowerCase().endsWith(".zip")))[0] || null;
  }

  function selectRelease(releases) {
    return releases
      .filter((release) => release && release.draft === false && typeof release.prerelease === "boolean")
      .map((release) => ({ release, asset: windowsAsset(release) }))
      .filter((entry) => entry.asset)
      .sort((a, b) => Number(a.release.prerelease) - Number(b.release.prerelease)
        || (Date.parse(b.release.published_at) || 0) - (Date.parse(a.release.published_at) || 0))[0] || null;
  }

  async function updateReleasePanel() {
    const ids = ["status", "title", "subtitle", "message", "button", "version", "updated"];
    const elements = Object.fromEntries(ids.map((id) => [id, document.getElementById(`release-${id}`)]));
    if (ids.some((id) => !elements[id])) return;

    const panel = elements.button.closest(".release-panel");
    const notes = document.getElementById("release-notes");
    elements.status.setAttribute("role", "status");
    elements.status.setAttribute("aria-live", "polite");
    elements.status.setAttribute("aria-atomic", "true");

    function render(state, content) {
      panel?.setAttribute("data-release-state", state);
      for (const id of ids) elements[id].textContent = content[id];
      elements.button.href = content.url || releasesUrl;
      elements.button.removeAttribute("download");
      if (notes) notes.href = content.notesUrl || releasesUrl;
    }

    render("checking", {
      status: "CHECKING RELEASES", title: "Windows x64 editor", subtitle: "UGN Engine releases",
      message: "Checking GitHub for a published Windows x64 editor download.",
      button: "View releases", version: "Checking availability", updated: "Checking GitHub Releases…",
    });
    panel?.setAttribute("aria-busy", "true");

    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 8000);
    try {
      const response = await fetch(apiUrl, {
        headers: { Accept: "application/vnd.github+json" },
        credentials: "omit", referrerPolicy: "no-referrer", signal: controller.signal,
      });
      if (!response.ok) throw new Error("Release information is unavailable");
      const releases = await response.json();
      if (!Array.isArray(releases)) throw new Error("Unexpected release information");
      const selected = selectRelease(releases);

      if (!selected) {
        render("unavailable", {
          status: "NO DOWNLOAD YET", title: "Windows preview", subtitle: "UGN Windows editor availability",
          message: "No matching UGN Windows x64 editor download is published yet. Check Releases for project updates.",
          button: "View releases", version: "No download published", updated: "Checked GitHub Releases just now",
        });
        return;
      }

      const { release, asset } = selected;
      const published = new Date(Date.parse(release.published_at));
      const date = Number.isNaN(published.getTime()) ? "" : `Published ${published.toLocaleDateString(undefined, {
        year: "numeric", month: "short", day: "numeric",
      })} · `;
      const size = `${(asset.size / (1024 * 1024)).toFixed(1)} MB`;
      const extension = asset.name.split(".").pop().toUpperCase();
      render(release.prerelease ? "preview" : "available", {
        status: release.prerelease ? "PREVIEW AVAILABLE" : "RELEASE AVAILABLE",
        title: release.prerelease ? "Windows preview" : "Windows editor",
        subtitle: "Windows x64 · Published on GitHub",
        message: release.prerelease
          ? "This is a preview build and may be incomplete. Read the release notes for installation steps and known limitations."
          : "A Windows x64 editor release is available. Read the release notes for installation steps and known limitations.",
        button: `Download Windows ${extension}`, version: release.tag_name.slice(0, 80),
        updated: `${date}${size}`, url: asset.url,
        notesUrl: repositoryUrl(release.html_url, `/Universal-Gaming/UGN-Engine/releases/tag/${release.tag_name}`),
      });
    } catch {
      render("unknown", {
        status: "CHECK RELEASES", title: "Windows x64 editor", subtitle: "Release status unavailable",
        message: "The release check could not finish. Open GitHub Releases to check download availability directly.",
        button: "Check releases on GitHub", version: "Availability not confirmed", updated: "Automatic check unavailable",
      });
    } finally {
      clearTimeout(timeout);
      panel?.setAttribute("aria-busy", "false");
    }
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", updateReleasePanel, { once: true });
  } else {
    updateReleasePanel();
  }
})();
