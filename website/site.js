"use strict";

document.documentElement.classList.add("js");

const menuToggle = document.querySelector(".menu-toggle");
const navigation = document.querySelector(".site-nav");

if (menuToggle && navigation) {
  const desktop = window.matchMedia("(min-width: 801px)");
  const isOpen = () => menuToggle.getAttribute("aria-expanded") === "true";
  const setMenu = (open, restoreFocus = false) => {
    const expanded = Boolean(open && !desktop.matches);
    menuToggle.setAttribute("aria-expanded", String(expanded));
    menuToggle.setAttribute("aria-label", expanded ? "Close navigation" : "Open navigation");
    navigation.dataset.open = String(expanded);
    navigation.inert = !desktop.matches && !expanded;
    if (restoreFocus && !desktop.matches) menuToggle.focus();
  };

  menuToggle.addEventListener("click", () => setMenu(!isOpen()));
  navigation.addEventListener("click", (event) => {
    const link = event.target.closest("a");
    if (!link || !isOpen() || event.button > 0 || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey || link.target === "_blank") return;

    const url = new URL(link.href, window.location.href);
    let destination = null;
    if (url.origin === window.location.origin && url.pathname === window.location.pathname && url.hash) {
      try {
        destination = document.getElementById(decodeURIComponent(url.hash.slice(1)));
      } catch {
        // Leave malformed or external fragments to the browser's normal navigation.
      }
    }

    setMenu(false, !destination && navigation.contains(document.activeElement));
    if (destination) {
      // Keep keyboard focus out of the collapsed navigation without changing link behavior.
      const temporaryTabIndex = !destination.hasAttribute("tabindex");
      if (temporaryTabIndex) destination.setAttribute("tabindex", "-1");
      destination.focus({ preventScroll: true });
      if (temporaryTabIndex) {
        destination.addEventListener("blur", () => destination.removeAttribute("tabindex"), { once: true });
      }
    }
  });

  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape" && isOpen()) {
      event.preventDefault();
      setMenu(false, true);
    }
  });

  const closeOutside = (event) => {
    if (isOpen() && !navigation.contains(event.target) && !menuToggle.contains(event.target)) {
      setMenu(false);
    }
  };
  document.addEventListener("click", closeOutside);
  document.addEventListener("focusin", closeOutside);
  desktop.addEventListener("change", () => setMenu(false, navigation.contains(document.activeElement)));
  setMenu(false, navigation.contains(document.activeElement));
}

// Highlight only section links on this page; preserve aria-current="page" on page links.
const sectionLinks = [];
for (const link of document.querySelectorAll(".site-nav a[href], .guide-nav a[href]")) {
  const url = new URL(link.href, window.location.href);
  if (url.origin !== window.location.origin || url.pathname !== window.location.pathname || !url.hash) continue;
  try {
    const section = document.getElementById(decodeURIComponent(url.hash.slice(1)));
    if (section) sectionLinks.push({ link, section });
  } catch {
    // An invalid fragment must not prevent the remaining navigation from working.
  }
}

if (sectionLinks.length) {
  const header = document.querySelector(".site-header");
  let scheduled = false;
  const updateSection = () => {
    scheduled = false;
    const threshold = (header ? header.getBoundingClientRect().height : 0) + 32;
    let current = null;
    let nearestTop = -Infinity;
    for (const { section } of sectionLinks) {
      if (!section.getClientRects().length) continue;
      const top = section.getBoundingClientRect().top;
      if (top <= threshold && top > nearestTop) {
        current = section;
        nearestTop = top;
      }
    }
    for (const { link, section } of sectionLinks) {
      if (link.getAttribute("aria-current") === "page") continue;
      if (section === current) link.setAttribute("aria-current", "location");
      else link.removeAttribute("aria-current");
    }
  };
  const scheduleSectionUpdate = () => {
    if (!scheduled) {
      scheduled = true;
      window.requestAnimationFrame(updateSection);
    }
  };
  window.addEventListener("scroll", scheduleSectionUpdate, { passive: true });
  window.addEventListener("resize", scheduleSectionUpdate);
  window.addEventListener("hashchange", scheduleSectionUpdate);
  scheduleSectionUpdate();
}

for (const button of document.querySelectorAll("[data-copy-target]")) {
  const target = document.getElementById(button.dataset.copyTarget);
  const group = button.closest(".code-block") || button.parentElement;
  const status = group && group.querySelector(".copy-status");
  if (!target) continue;
  if (status) {
    status.setAttribute("role", "status");
    status.setAttribute("aria-live", "polite");
    status.setAttribute("aria-atomic", "true");
  }
  button.addEventListener("click", async () => {
    button.disabled = true;
    if (status) status.textContent = "";
    try {
      if (!navigator.clipboard || !navigator.clipboard.writeText) throw new Error("Clipboard unavailable");
      await navigator.clipboard.writeText(target.textContent.trim());
      if (status) status.textContent = "Command copied.";
    } catch {
      if (status) status.textContent = "Could not copy automatically. Select the command and copy it manually.";
    } finally {
      button.disabled = false;
    }
  });
}

const year = document.getElementById("year");
if (year) year.textContent = String(new Date().getFullYear());

// The original screenshot links and figures remain usable when JavaScript is off.
for (const gallery of document.querySelectorAll("[data-screenshot-gallery]")) {
  const tablist = gallery.querySelector("[data-screenshot-tabs]");
  const tabs = Array.from(gallery.querySelectorAll("[data-screen-tab]"));
  const panels = tabs.map((tab) => document.getElementById(tab.hash.slice(1)));
  if (!tablist || tabs.length === 0 || panels.some((panel) => !panel || !gallery.contains(panel))) continue;

  tablist.setAttribute("role", "tablist");
  const activate = (index, moveFocus = false) => {
    tabs.forEach((tab, current) => {
      const selected = current === index;
      tab.setAttribute("aria-selected", String(selected));
      tab.tabIndex = selected ? 0 : -1;
      panels[current].hidden = !selected;
    });
    if (moveFocus) tabs[index].focus();
  };

  tabs.forEach((tab, index) => {
    tab.setAttribute("role", "tab");
    tab.setAttribute("aria-controls", panels[index].id);
    panels[index].setAttribute("role", "tabpanel");
    panels[index].setAttribute("aria-labelledby", tab.id);
    panels[index].tabIndex = 0;

    tab.addEventListener("click", (event) => {
      if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
      event.preventDefault();
      activate(index);
    });
    tab.addEventListener("keydown", (event) => {
      let next = index;
      if (event.key === "ArrowRight") next = (index + 1) % tabs.length;
      else if (event.key === "ArrowLeft") next = (index - 1 + tabs.length) % tabs.length;
      else if (event.key === "Home") next = 0;
      else if (event.key === "End") next = tabs.length - 1;
      else if (event.key === " ") {
        event.preventDefault();
        activate(index);
        return;
      } else return;
      event.preventDefault();
      activate(next, true);
    });
  });

  const requestedPanel = panels.findIndex((panel) => `#${panel.id}` === window.location.hash);
  activate(requestedPanel === -1 ? 0 : requestedPanel);
  gallery.dataset.enhanced = "true";
  window.addEventListener("hashchange", () => {
    const index = panels.findIndex((panel) => `#${panel.id}` === window.location.hash);
    if (index !== -1) activate(index);
  });
}


// Wiki is a lazy-loaded view inside the main website, with shareable hash routes.
(() => {
  const reader = document.getElementById("wiki");
  const frame = document.getElementById("wiki-frame");
  if (!reader || !frame) return;
  const main = document.getElementById("main");
  const sections = [...main.children].filter(element => element !== reader);
  const footer = document.querySelector(".site-footer");
  const header = document.querySelector(".site-header");
  const loading = document.getElementById("wiki-loading");
  const title = document.title;
  let loadedPath = "";
  const sizeHeader = () => document.documentElement.style.setProperty("--site-header-height", `${header.getBoundingClientRect().height}px`);
  new ResizeObserver(sizeHeader).observe(header);
  sizeHeader();
  function route() {
    const match = location.hash.match(/^#wiki(?:\/([a-z0-9-]+))?(?:\/([a-z0-9-]+))?$/);
    const active = Boolean(match);
    const leavingWiki = document.body.classList.contains("wiki-active") && !active;
    reader.hidden = !active;
    sections.forEach(section => { section.hidden = active; });
    if (footer) footer.hidden = active;
    document.body.classList.toggle("wiki-active", active);
    for (const link of document.querySelectorAll('.site-nav a[href="#wiki"], .mobile-wiki-tab')) {
      if (active) link.setAttribute("aria-current", "page");
      else link.removeAttribute("aria-current");
    }
    document.title = active ? "UGN Editor Wiki · UGN Engine" : title;
    if (!active) {
      // The anchor was hidden when the browser handled the click. Scroll after revealing it.
      if (leavingWiki) {
        const destination = document.getElementById(location.hash.slice(1));
        if (destination) requestAnimationFrame(() => destination.scrollIntoView({block: "start", behavior: "instant"}));
      }
      return;
    }
    const page = match[1] || "index";
    const anchor = match[2] ? `#${match[2]}` : "";
    const path = `${page}.html${anchor}`;
    if (path !== loadedPath) {
      loadedPath = path;
      loading.hidden = false;
      frame.src = `${frame.dataset.docsRoot}${path}`;
    }
    window.scrollTo({ top: 0, behavior: "instant" });
  }
  frame.addEventListener("load", () => {
    loading.hidden = true;
  });
  window.addEventListener("message", event => {
    if (event.origin !== location.origin || event.source !== frame.contentWindow || event.data?.type !== "ugn-wiki-route") return;
    if (!/^([a-z0-9-]+)\.html(?:#[a-z0-9-]+)?$/.test(event.data.path)) return;
    loadedPath = event.data.path;
    if (!document.body.classList.contains("wiki-active")) return;
    const [file, anchor] = loadedPath.split("#");
    const page = file.replace(/\.html$/, "");
    const hash = `#wiki${page === "index" ? "" : "/"+page}${anchor ? "/"+anchor : ""}`;
    if (location.hash !== hash) history.replaceState(null, "", hash);
  });
  window.addEventListener("hashchange", route);
  route();
})();
