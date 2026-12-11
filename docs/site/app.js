(() => {
  "use strict";

  const REPO = "BuglifeStudio/ZZhuyin";
  const RELEASE_API = `https://api.github.com/repos/${REPO}/releases/latest`;
  const RELEASE_PAGE = `https://github.com/${REPO}/releases/latest`;

  // ---- 1. Site Theme & Preview Theme ----
  const root = document.documentElement;
  const themeBtn = document.getElementById("theme-toggle");
  const savedTheme = localStorage.getItem("zzhuyin-site-theme");
  const systemDark = window.matchMedia && window.matchMedia("(prefers-color-scheme: dark)").matches;
  const initialTheme = savedTheme || (systemDark ? "dark" : "light");

  function applyTheme(theme) {
    root.setAttribute("data-theme", theme);
    if (themeBtn) {
      themeBtn.setAttribute("aria-label", theme === "dark" ? "切換為淺色主題" : "切換為深色主題");
      themeBtn.textContent = theme === "dark" ? "☀️" : "🌙";
    }
  }

  applyTheme(initialTheme);

  if (themeBtn) {
    themeBtn.addEventListener("click", () => {
      const next = root.getAttribute("data-theme") === "dark" ? "light" : "dark";
      localStorage.setItem("zzhuyin-site-theme", next);
      applyTheme(next);
    });
  }

  const candPreview = document.getElementById("hero-cand-window");
  const previewBtns = document.querySelectorAll("[data-preview-theme]");
  previewBtns.forEach((btn) => {
    btn.addEventListener("click", () => {
      const mode = btn.getAttribute("data-preview-theme");
      previewBtns.forEach((b) => b.classList.toggle("active", b === btn));
      if (candPreview) {
        candPreview.classList.toggle("is-dark", mode === "dark");
      }
    });
  });

  // ---- 2. OS Detection & Install Tabs ----
  function detectOS() {
    const ua = navigator.userAgent.toLowerCase();
    const plat = (navigator.platform || "").toLowerCase();
    if (ua.includes("win") || plat.includes("win")) return "windows";
    if (ua.includes("mac") || plat.includes("mac")) return "macos";
    if (ua.includes("linux") || plat.includes("linux")) return "linux";
    return "windows";
  }

  const userOS = detectOS();
  document.querySelectorAll(".dl-card[data-os]").forEach((card) => {
    if (card.getAttribute("data-os") === userOS) {
      card.classList.add("recommended");
    }
  });

  const installTabs = document.querySelectorAll(".install-tab");
  const installPanels = document.querySelectorAll(".install-panel");
  function activateInstallTab(os) {
    installTabs.forEach((t) => t.classList.toggle("active", t.getAttribute("data-os") === os));
    installPanels.forEach((p) => p.classList.toggle("active", p.getAttribute("data-os") === os));
  }
  activateInstallTab(userOS);
  installTabs.forEach((tab) => {
    tab.addEventListener("click", () => activateInstallTab(tab.getAttribute("data-os")));
  });

  // ---- 3. Fetch Latest GitHub Release ----
  async function loadLatestRelease() {
    const badgeVer = document.getElementById("latest-version");
    const heroPrimaryBtn = document.getElementById("hero-download-btn");
    const osLabels = {
      windows: "下載 Windows 版",
      macos: "下載 macOS 版",
      linux: "查看 Linux 安裝套件",
    };
    if (heroPrimaryBtn) {
      heroPrimaryBtn.textContent = osLabels[userOS] || "立即下載";
    }

    try {
      const res = await fetch(RELEASE_API, { headers: { Accept: "application/vnd.github+json" } });
      if (!res.ok) return;
      const data = await res.json();
      const tag = data.tag_name || "";
      if (badgeVer && tag) {
        badgeVer.textContent = tag;
      }
      const assets = Array.isArray(data.assets) ? data.assets : [];
      const findAsset = (re) => assets.find((a) => re.test(a.name));

      const map = {
        "dl-win-x64": findAsset(/ZZhuyin-Setup-.*-x64\.exe$/i),
        "dl-win-arm64": findAsset(/ZZhuyin-Setup-.*-arm64\.exe$/i),
        "dl-win-x86": findAsset(/ZZhuyin-Setup-.*-x86\.exe$/i),
        "dl-mac-pkg": findAsset(/ZZhuyin-.*-macOS-Universal\.pkg$/i),
        "dl-linux-deb": findAsset(/ibus-zzhuyin_.*\.deb$/i),
        "dl-linux-rpm": findAsset(/ibus-zzhuyin-.*\.rpm$/i),
      };

      Object.entries(map).forEach(([id, asset]) => {
        const el = document.getElementById(id);
        if (el && asset && asset.browser_download_url) {
          el.href = asset.browser_download_url;
          el.setAttribute("title", asset.name);
        }
      });
    } catch {
      // Fallback links to GitHub Releases page remain intact.
    }
  }
  loadLatestRelease();
})();
