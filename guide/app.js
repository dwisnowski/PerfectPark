(function () {
  const STORAGE_KEY = "perfectpark-guide-os";

  function detectOs() {
    const platform = (navigator.userAgentData && navigator.userAgentData.platform) || navigator.platform || "";
    const ua = navigator.userAgent || "";
    if (/Win/i.test(platform) || /Windows/i.test(ua)) return "windows";
    if (/Mac/i.test(platform) || /Mac OS/i.test(ua)) return "mac";
    return "windows";
  }

  function getStoredOs() {
    try {
      const value = localStorage.getItem(STORAGE_KEY);
      if (value === "windows" || value === "mac") return value;
    } catch (error) {
      // ignore storage failures
    }
    return detectOs();
  }

  function setStoredOs(os) {
    try {
      localStorage.setItem(STORAGE_KEY, os);
    } catch (error) {
      // ignore storage failures
    }
  }

  function applyOs(os) {
    document.documentElement.dataset.os = os;
    document.querySelectorAll(".os-switch button").forEach((button) => {
      button.setAttribute("aria-pressed", String(button.dataset.os === os));
    });
    document.querySelectorAll(".os-block").forEach((block) => {
      const show = block.dataset.os === os;
      block.hidden = !show;
    });
  }

  function setupOsSwitch() {
    const initial = getStoredOs();
    applyOs(initial);
    document.querySelectorAll(".os-switch button").forEach((button) => {
      button.addEventListener("click", () => {
        const os = button.dataset.os;
        setStoredOs(os);
        applyOs(os);
      });
    });
  }

  function setupCopyButtons() {
    document.querySelectorAll("[data-copy-target]").forEach((button) => {
      button.addEventListener("click", async () => {
        const selector = button.getAttribute("data-copy-target");
        const target = selector ? document.querySelector(selector) : null;
        if (!target) return;
        const text = target.textContent || "";
        try {
          await navigator.clipboard.writeText(text.trim());
          button.dataset.copied = "true";
          button.textContent = "Copied";
          setTimeout(() => {
            button.dataset.copied = "false";
            button.textContent = "Copy";
          }, 1600);
        } catch (error) {
          button.textContent = "Select text";
        }
      });
    });
  }

  function setupSectionObserver() {
    const links = Array.from(document.querySelectorAll(".side-nav a"));
    const sections = links
      .map((link) => document.querySelector(link.getAttribute("href")))
      .filter(Boolean);

    if (!("IntersectionObserver" in window) || sections.length === 0) return;

    const observer = new IntersectionObserver(
      (entries) => {
        const visible = entries
          .filter((entry) => entry.isIntersecting)
          .sort((a, b) => b.intersectionRatio - a.intersectionRatio)[0];
        if (!visible) return;
        const id = `#${visible.target.id}`;
        links.forEach((link) => {
          link.setAttribute("aria-current", String(link.getAttribute("href") === id));
        });
      },
      { rootMargin: "-35% 0px -55% 0px", threshold: [0.1, 0.35, 0.6] }
    );

    sections.forEach((section) => observer.observe(section));
  }

  setupOsSwitch();
  setupCopyButtons();
  setupSectionObserver();
})();
