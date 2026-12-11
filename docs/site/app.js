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

  // ---- 4. Hero ZZhuyin Typing Animation ----
  const heroCardBody = document.querySelector(".hero-card-body");
  const editorSim = document.querySelector(".editor-sim");
  const heroCommitted = document.getElementById("hero-committed");
  const heroPreedit = document.getElementById("hero-preedit");
  const heroCandList = document.getElementById("hero-cand-list");
  const heroCandPage = document.getElementById("hero-cand-page");
  const reduceMotion = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;

  if (heroCardBody && editorSim && heroCommitted && heroPreedit && candPreview && heroCandList && heroCandPage && !reduceMotion) {
    const CAND_SETS = {
      "ㄓㄨˋ": { page: "1/6", items: ["住","著","助","注","祝","駐","註","柱","蛀"] },
      "ㄧㄣ":  { page: "1/8", items: ["因","音","陰","姻","殷","茵","慇","氤","瘖"] },
      "ㄉㄚˇ": { page: "1/2", items: ["打","沓","疸","荅","答","搭","瘩","靼","妲"] },
      "ㄗˋ":  { page: "1/3", items: ["自","字","恣","漬","眥","孳","剚","胔","胾"] },
      "ㄅㄨˋ": { page: "1/5", items: ["不","部","布","步","怖","佈","簿","埠","鈽"] },
      "ㄊㄧㄠˋ": { page: "1/2", items: ["跳","眺","糶","朓","覜","頫","絩","窱","脁"] },
    };

    // Timeline of realistic ZZhuyin typing: "Z注音，打字不跳字"
    const FRAMES = [
      { c: "", p: "", cand: null, ms: 450 },
      { c: "Z", p: "", cand: null, ms: 320 },
      { c: "Z", p: "ㄓ", cand: null, ms: 160 },
      { c: "Z", p: "ㄓㄨ", cand: null, ms: 160 },
      { c: "Z", p: "ㄓㄨˋ", cand: "ㄓㄨˋ", active: 0, ms: 340 },
      { c: "Z", p: "ㄓㄨˋ", cand: "ㄓㄨˋ", active: 3, ms: 340 }, // highlight 4. 注
      { c: "Z注", p: "", cand: null, ms: 200 },
      { c: "Z注", p: "ㄧ", cand: null, ms: 150 },
      { c: "Z注", p: "ㄧㄣ", cand: "ㄧㄣ", active: 0, ms: 300 },
      { c: "Z注", p: "ㄧㄣ", cand: "ㄧㄣ", active: 1, ms: 320 }, // highlight 2. 音
      { c: "Z注音", p: "", cand: null, ms: 200 },
      { c: "Z注音，", p: "", cand: null, ms: 300 },
      { c: "Z注音，", p: "ㄉ", cand: null, ms: 150 },
      { c: "Z注音，", p: "ㄉㄚ", cand: null, ms: 150 },
      { c: "Z注音，", p: "ㄉㄚˇ", cand: "ㄉㄚˇ", active: 0, ms: 360 },
      { c: "Z注音，打", p: "", cand: null, ms: 180 },
      { c: "Z注音，打", p: "ㄗ", cand: null, ms: 150 },
      { c: "Z注音，打", p: "ㄗˋ", cand: "ㄗˋ", active: 0, ms: 300 },
      { c: "Z注音，打", p: "ㄗˋ", cand: "ㄗˋ", active: 1, ms: 320 }, // highlight 2. 字
      { c: "Z注音，打字", p: "", cand: null, ms: 180 },
      { c: "Z注音，打字", p: "ㄅ", cand: null, ms: 150 },
      { c: "Z注音，打字", p: "ㄅㄨ", cand: null, ms: 150 },
      { c: "Z注音，打字", p: "ㄅㄨˋ", cand: "ㄅㄨˋ", active: 0, ms: 360 },
      { c: "Z注音，打字不", p: "", cand: null, ms: 180 },
      { c: "Z注音，打字不", p: "ㄊ", cand: null, ms: 140 },
      { c: "Z注音，打字不", p: "ㄊㄧ", cand: null, ms: 140 },
      { c: "Z注音，打字不", p: "ㄊㄧㄠ", cand: null, ms: 140 },
      { c: "Z注音，打字不", p: "ㄊㄧㄠˋ", cand: "ㄊㄧㄠˋ", active: 0, ms: 360 },
      { c: "Z注音，打字不跳", p: "", cand: null, ms: 180 },
      { c: "Z注音，打字不跳", p: "ㄗ", cand: null, ms: 150 },
      { c: "Z注音，打字不跳", p: "ㄗˋ", cand: "ㄗˋ", active: 0, ms: 300 },
      { c: "Z注音，打字不跳", p: "ㄗˋ", cand: "ㄗˋ", active: 1, ms: 320 }, // highlight 2. 字
      { c: "Z注音，打字不跳字", p: "", cand: null, ms: 2200 },
    ];

    let step = 0;
    function tickHeroAnimation() {
      const f = FRAMES[step];
      heroCommitted.textContent = f.c;
      heroPreedit.textContent = f.p;

      if (f.cand && CAND_SETS[f.cand]) {
        const set = CAND_SETS[f.cand];
        const activeIdx = f.active || 0;
        heroCandList.innerHTML = set.items
          .map((ch, idx) => `<div class="cand-item ${idx === activeIdx ? "active" : ""}"><span class="cand-num">${idx + 1}.</span><span>${ch}</span></div>`)
          .join("");
        heroCandPage.textContent = set.page;

        const bodyRect = heroCardBody.getBoundingClientRect();
        const edRect = editorSim.getBoundingClientRect();
        const preRect = heroPreedit.getBoundingClientRect();
        const maxLeft = Math.max(16, heroCardBody.clientWidth - candPreview.offsetWidth - 16);
        const targetLeft = Math.min(maxLeft, Math.max(16, preRect.left - bodyRect.left));
        candPreview.style.top = `${edRect.bottom - bodyRect.top + 6}px`;
        candPreview.style.left = `${targetLeft}px`;

        candPreview.classList.remove("is-hidden");
      } else {
        candPreview.classList.add("is-hidden");
      }

      step = (step + 1) % FRAMES.length;
      setTimeout(tickHeroAnimation, f.ms);
    }

    tickHeroAnimation();
  }
})();
