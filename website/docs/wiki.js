"use strict";
(() => {
  document.documentElement.classList.add("js");
  if (window.parent !== window) {
    document.documentElement.classList.add("embedded-wiki");
    const reportPage = () => {
      const file = location.pathname.split("/").pop() || "index.html";
      parent.postMessage({type: "ugn-wiki-route", path: file + location.hash}, location.origin);
    };
    reportPage();
    window.addEventListener("hashchange", reportPage);
    for (const link of document.querySelectorAll("a[href]")) {
      const url = new URL(link.href, location.href);
      if (url.origin !== location.origin || !url.pathname.includes("/docs/")) {
        if (!link.hasAttribute("download")) link.target = "_top";
      }
    }
  }
  const dialog = document.querySelector(".search-dialog");
  const input = document.getElementById("wiki-search");
  const results = document.getElementById("search-results");
  const status = document.getElementById("search-status");
  const opener = document.querySelector("[data-open-search]");
  const toggle = document.querySelector(".nav-toggle");
  const sidebar = document.getElementById("wiki-sidebar");
  let indexPromise, searchSequence = 0;
  const mobile = window.matchMedia("(max-width: 800px)");
  const closeNav = (focus = false) => {
    toggle.setAttribute("aria-expanded", "false");
    sidebar.dataset.open = "false";
    if (focus) toggle.focus();
  };
  toggle.addEventListener("click", () => {
    const open = toggle.getAttribute("aria-expanded") !== "true";
    toggle.setAttribute("aria-expanded", String(open));
    sidebar.dataset.open = String(open);
  });
  sidebar.addEventListener("click", event => {
    if (event.target.closest("a")) closeNav();
  });
  mobile.addEventListener("change", () => closeNav(mobile.matches && sidebar.contains(document.activeElement)));
  document.addEventListener("focusin", event => {
    if (toggle.getAttribute("aria-expanded") === "true" && !sidebar.contains(event.target) && !toggle.contains(event.target)) closeNav();
  });
  const getIndex = () => {
    if (!indexPromise) indexPromise = fetch("search-index.json", { credentials: "omit" })
      .then(response => { if (!response.ok) throw new Error("Search unavailable"); return response.json(); })
      .catch(error => { indexPromise = undefined; throw error; });
    return indexPromise;
  };
  async function search() {
    const sequence = ++searchSequence;
    const query = input.value.trim();
    results.replaceChildren();
    if (!query) { status.textContent = "Start typing to search all guides."; return; }
    status.textContent = "Searching…";
    try {
      const pages = await getIndex();
      if (sequence !== searchSequence) return;
      const terms = query.toLocaleLowerCase().split(/\s+/).filter(Boolean);
      const matches = pages.map(page => {
        const title = page.title.toLocaleLowerCase();
        const description = page.description.toLocaleLowerCase();
        const content = page.text.toLocaleLowerCase();
        if (!terms.every(term => `${title} ${description} ${content}`.includes(term))) return null;
        const score = terms.reduce((n, term) => n + (title.includes(term) ? 20 : 0) + (description.includes(term) ? 8 : 0) + (content.includes(term) ? 1 : 0), 0);
        return {page, score};
      }).filter(Boolean).sort((a,b) => b.score - a.score).slice(0, 12);
      for (const {page} of matches) {
        const li = document.createElement("li");
        const link = document.createElement("a");
        // Index is generated locally; allow only simple relative guide paths.
        if (!/^[a-z0-9-]+\.html$/.test(page.url)) continue;
        link.href = page.url;
        const group = document.createElement("span"); group.textContent = page.group;
        const title = document.createElement("strong"); title.textContent = page.title;
        const snippet = document.createElement("p");
        let text = page.description;
        const first = page.text.toLocaleLowerCase().indexOf(terms[0]);
        if (!page.description.toLocaleLowerCase().includes(terms[0]) && first >= 0) {
          const start = Math.max(0, first - 55);
          text = (start ? "…" : "") + page.text.slice(start, start + 190) + "…";
        }
        snippet.textContent = text;
        link.append(group,title,snippet); li.append(link); results.append(li);
      }
      status.textContent = matches.length ? `${matches.length} guide${matches.length === 1 ? "" : "s"} found. Use Tab to browse results.` : "No matching guides. Try a shorter phrase, a tool name, or browse all topics below.";
    } catch {
      if (sequence === searchSequence) status.textContent = "Search could not load. You can still browse every guide in the topics menu.";
    }
  }
  function openSearch() { closeNav(); dialog.showModal(); input.focus(); search(); }
  opener.addEventListener("click", openSearch);
  document.querySelector("[data-close-search]").addEventListener("click", () => dialog.close());
  dialog.addEventListener("close", () => opener.focus());
  input.addEventListener("input", search);
  input.addEventListener("keydown", event => {
    if (event.key === "ArrowDown") { event.preventDefault(); results.querySelector("a")?.focus(); }
    if (event.key === "Enter") { const first = results.querySelector("a"); if (first) { event.preventDefault(); first.click(); } }
  });
  document.addEventListener("keydown", event => {
    if ((event.ctrlKey || event.metaKey) && event.key.toLocaleLowerCase() === "k") { event.preventDefault(); if (dialog.open) dialog.close(); else openSearch(); }
    if (event.key === "Escape" && toggle.getAttribute("aria-expanded") === "true") { event.preventDefault(); closeNav(true); }
  });
  document.querySelector("[data-print]").addEventListener("click", () => window.print());
})();
