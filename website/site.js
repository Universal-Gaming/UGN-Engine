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
