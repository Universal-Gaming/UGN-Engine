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

  function starterAsset(release) {
    return release.assets
      .filter((asset) => asset && asset.state === "uploaded"
        && typeof asset.name === "string"
        && /^UGN-Starter-Games-[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+-windows-x86_64\.zip$/.test(asset.name)
        && Number.isSafeInteger(asset.size) && asset.size > 0)
      .map((asset) => repositoryUrl(asset.browser_download_url,
        `/Universal-Gaming/UGN-Engine/releases/download/${release.tag_name}/${asset.name}`))
      .find(Boolean) || null;
  }

  async function updateReleasePanel() {
    const ids = ["status", "title", "subtitle", "message", "button", "version", "updated"];
    const elements = Object.fromEntries(ids.map((id) => [id, document.getElementById(`release-${id}`)]));
    if (ids.some((id) => !elements[id])) return;

    const panel = elements.button.closest(".release-panel");
    const notes = document.getElementById("release-notes");
    const checksum = document.getElementById("release-checksum");
    const starterLinks = document.querySelectorAll("[data-starter-download]");
    const downloadLinks = document.querySelectorAll("[data-preview-download]");
    const notesLinks = document.querySelectorAll("[data-release-notes]");
    // Keep the verified published package usable before, during, and after an API failure.
    const fallback = {
      ...Object.fromEntries(ids.map((id) => [id, elements[id].textContent])),
      url: elements.button.href,
      notesUrl: notes?.href,
      checksumUrl: checksum?.href,
      starterUrl: starterLinks[0]?.href,
    };
    const fallbackState = panel?.dataset.releaseState || "preview";
    elements.status.setAttribute("role", "status");
    elements.status.setAttribute("aria-live", "polite");
    elements.status.setAttribute("aria-atomic", "true");

    function render(state, content) {
      panel?.setAttribute("data-release-state", state);
      for (const id of ids) elements[id].textContent = content[id];
      elements.button.textContent = content.button.replace(/\s*↓\s*$/, "").trim();
      const arrow = document.createElement("span");
      arrow.setAttribute("aria-hidden", "true");
      arrow.textContent = "↓";
      elements.button.append(arrow);
      elements.button.href = content.url || releasesUrl;
      elements.button.removeAttribute("download");
      if (notes) notes.href = content.notesUrl || releasesUrl;
      for (const link of downloadLinks) link.href = elements.button.href;
      for (const link of starterLinks) {
        link.hidden = !content.starterUrl;
        if (content.starterUrl) link.href = content.starterUrl;
      }
      for (const link of notesLinks) {
        link.href = content.notesUrl || releasesUrl;
        if (link.hasAttribute("data-release-label")) link.textContent = content.version;
      }
      if (checksum) {
        checksum.hidden = !content.checksumUrl;
        checksum.href = content.checksumUrl || releasesUrl;
      }
    }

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
        // A collection response may omit older releases. The pinned download remains valid.
        render(fallbackState, fallback);
        return;
      }

      const { release, asset } = selected;
      const checksumAsset = release.assets.find((candidate) => candidate
        && candidate.name === "SHA256SUMS.txt" && candidate.state === "uploaded"
        && Number.isSafeInteger(candidate.size) && candidate.size > 0);
      const checksumUrl = checksumAsset && repositoryUrl(checksumAsset.browser_download_url,
        `/Universal-Gaming/UGN-Engine/releases/download/${release.tag_name}/SHA256SUMS.txt`);
      const published = new Date(Date.parse(release.published_at));
      const date = Number.isNaN(published.getTime()) ? "" : `Published ${published.toLocaleDateString(undefined, {
        year: "numeric", month: "short", day: "numeric",
      })} · `;
      const size = `${(asset.size / (1024 * 1024)).toFixed(1)} MiB`;
      const extension = asset.name.split(".").pop().toUpperCase();
      const version = release.tag_name.slice(0, 80).replace(/^ugn-v/, "").replace(/-preview\.(\d+)$/, " Preview $1");
      render(release.prerelease ? "preview" : "available", {
        status: release.prerelease ? "PREVIEW AVAILABLE" : "RELEASE AVAILABLE",
        title: release.prerelease ? "Windows preview" : "Windows editor",
        subtitle: "Windows x64 · Published editor package",
        message: release.prerelease
          ? "The Windows editor preview is available. Read the release notes for installation details and the current testing scope."
          : "A Windows x64 editor release is available. Read the release notes for installation steps and known limitations.",
        button: `Download Windows ${extension} ↓`, version,
        updated: `${date}${size}`, url: asset.url,
        notesUrl: repositoryUrl(release.html_url, `/Universal-Gaming/UGN-Engine/releases/tag/${release.tag_name}`),
        checksumUrl,
        starterUrl: starterAsset(release),
      });
    } catch {
      render(fallbackState, fallback);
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
