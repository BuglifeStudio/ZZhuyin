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

  // ---- 4. Interactive 4-Slot Bopomofo Playground ----
  const INITIALS = ["ㄅ","ㄆ","ㄇ","ㄈ","ㄉ","ㄊ","ㄋ","ㄌ","ㄍ","ㄎ","ㄏ","ㄐ","ㄑ","ㄒ","ㄓ","ㄔ","ㄕ","ㄖ","ㄗ","ㄘ","ㄙ"];
  const MEDIALS  = ["ㄧ","ㄨ","ㄩ"];
  const FINALS   = ["ㄚ","ㄛ","ㄜ","ㄝ","ㄞ","ㄟ","ㄠ","ㄡ","ㄢ","ㄣ","ㄤ","ㄥ","ㄦ"];
  const TONES    = ["","ˊ","ˇ","ˋ","˙"];

  // Exact key tables mirrored from src/core/key_mapper.cpp
  const LAYOUTS = {
    standard: {
      name: "標準大千",
      initials: ["1","q","a","z","2","w","s","x","e","d","c","r","f","v","5","t","g","b","y","h","n"],
      medials:  ["u","j","m"],
      finals:   ["8","i","k",",","9","o","l",".","0","p",";","/","-"],
      tones:    [" ","6","3","4","7"],
    },
    eten: {
      name: "倚天 (ETen)",
      initials: ["b","p","m","f","d","t","n","l","v","k","h","g","7","c",",",".","/","j",";","'","s"],
      medials:  ["e","x","u"],
      finals:   ["a","o","r","w","i","q","z","y","8","9","0","-","="],
      tones:    [" ","2","3","4","1"],
    },
    ibm: {
      name: "IBM",
      initials: ["1","2","3","4","5","6","7","8","9","0","-","q","w","e","r","t","y","u","i","o","p"],
      medials:  ["a","s","d"],
      finals:   ["f","g","h","j","k","l",";","z","x","c","v","b","n"],
      tones:    [" ","m",",",".","/"],
    },
    ginyieh: {
      name: "精業 (Gin-Yieh)",
      initials: ["2","w","s","x","3","e","d","c","r","f","v","t","g","b","6","y","h","n","u","j","m"],
      medials:  ["-","[","'"],
      finals:   ["8","i","k",",","9","o","l",".","0","p",";","/","="],
      tones:    [" ","q","a","z","1"],
    },
  };

  const QWERTY_ROWS = [
    ["1","2","3","4","5","6","7","8","9","0","-","="],
    ["q","w","e","r","t","y","u","i","o","p","["],
    ["a","s","d","f","g","h","j","k","l",";","'"],
    ["z","x","c","v","b","n","m",",",".","/"],
  ];

  // Static mini dictionary (fixed candidate order, classic Zhuyin feel)
  const MINI_DICT = {
    "ㄓㄨˋ": ["注","住","助","著","祝","駐","柱","築","鑄","註"],
    "ㄧㄣ": ["音","因","陰","殷","姻","茵","湮","吟","寅","銀"],
    "ㄕㄨ": ["書","輸","舒","殊","梳","疏","蔬","叔","淑","熟"],
    "ㄖㄨˋ": ["入","褥","辱","乳"],
    "ㄈㄚˇ": ["法","髮","砝","伐","乏"],
    "ㄊㄞˊ": ["台","臺","抬","苔","颱"],
    "ㄨㄢ": ["彎","灣","腕","豌"],
    "ㄨㄢˊ": ["完","玩","丸","頑","挽","晚"],
    "ㄅ": ["ㄅ"],
    "ㄅㄚ": ["八","巴","吧","芭","疤","叭"],
    "ㄅㄢˋ": ["半","辦","伴","拌","扮","瓣"],
    "ㄐㄧㄢˋ": ["鍵","建","見","件","健","劍","漸","箭","艦","薦"],
    "ㄆㄢˊ": ["盤","磐","胖","攀"],
    "ㄉㄧㄢˋ": ["電","店","墊","殿","澱","奠","惦"],
    "ㄋㄠˇ": ["腦","惱","瑙"],
    "ㄖㄨㄢˇ": ["軟"],
    "ㄊㄧˇ": ["體"],
    "ㄎㄞ": ["開","揩","凱","慨"],
    "ㄩㄢˊ": ["源","元","原","圓","園","員","援","緣","猿","袁"],
    "ㄗ": ["資","姿","滋","諮","茲","字","自","子"],
    "ㄗˋ": ["字","自","恣","漬","寺"],
    "ㄔㄥˊ": ["程","成","城","誠","承","乘","呈","澄","懲"],
    "ㄕˋ": ["式","是","事","市","世","室","視","試","士","示"],
    "ㄘㄜˋ": ["測","策","側","冊","廁"],
    "ㄨㄟˊ": ["微","維","唯","為","圍","違","危","韋","惟"],
    "ㄨㄟˇ": ["尾","委","偉","偽","緯","葦"],
    "ㄆㄧㄥˊ": ["蘋","平","評","瓶","屏","憑","坪","萍"],
    "ㄍㄨㄛˇ": ["果","裹","菓"],
    "ㄋㄧˇ": ["你","妳","擬","泥"],
    "ㄏㄠˇ": ["好","豪","毫"],
    "ㄓ": ["之","知","支","枝","織","脂","汁","隻","芝","肢"],
    "ㄉㄜ˙": ["的","得","地"],
    "ㄨㄛˇ": ["我"],
    "ㄧㄠˋ": ["要","藥","耀","鑰","曜"],
    "ㄧㄡˇ": ["有","友","又","右","誘","幼","由","游"],
    "ㄕㄨㄛ": ["說"],
    "ㄇㄚ˙": ["嗎","嘛"],
    "ㄓㄜˋ": ["這"],
    "ㄍㄜ˙": ["個"],
    "ㄏㄣˇ": ["很"],
    "ㄎㄨㄞˋ": ["快","塊","筷","會"],
    "ㄨㄣˇ": ["穩","吻","紊"],
    "ㄉㄧㄥˋ": ["定","訂","釘","錠"],
  };

  let currentLayout = "standard";
  let committedText = "";
  let slots = { initial: "", medial: "", final: "", tone: "" };
  let hasTone = false;
  let candidates = [];
  let pageIndex = 0;
  let demoTimer = null;

  const pgTextEl = document.getElementById("pg-committed");
  const pgPreeditEl = document.getElementById("pg-preedit");
  const pgSlotsEl = document.getElementById("pg-slots");
  const pgCandGridEl = document.getElementById("pg-cand-grid");
  const pgPageInfoEl = document.getElementById("pg-page-info");
  const pgKeyboardEl = document.getElementById("pg-keyboard");
  const pgHintEl = document.getElementById("pg-hint");

  function getPreedit() {
    return slots.initial + slots.medial + slots.final + (hasTone ? slots.tone : "");
  }

  function buildReverseMap(layoutKey) {
    const tbl = LAYOUTS[layoutKey];
    const map = {};
    tbl.initials.forEach((k, i) => { map[k] = { slot: "initial", sym: INITIALS[i] }; });
    tbl.medials.forEach((k, i) => { map[k] = { slot: "medial", sym: MEDIALS[i] }; });
    tbl.finals.forEach((k, i) => { map[k] = { slot: "final", sym: FINALS[i] }; });
    tbl.tones.forEach((k, i) => { map[k] = { slot: "tone", sym: TONES[i], toneIndex: i }; });
    return map;
  }

  function renderSlots() {
    if (!pgSlotsEl) return;
    const items = [
      { label: "聲母", val: slots.initial },
      { label: "介音", val: slots.medial },
      { label: "韻母", val: slots.final },
      { label: "聲調", val: hasTone ? (slots.tone || "ˉ(一聲)") : "" },
    ];
    pgSlotsEl.innerHTML = items
      .map((it) => `<span class="slot-chip ${it.val ? "filled" : ""}">${it.label}：${it.val || "—"}</span>`)
      .join("");
  }

  function renderOutput() {
    if (pgTextEl) pgTextEl.textContent = committedText;
    if (pgPreeditEl) pgPreeditEl.textContent = getPreedit();
    renderSlots();
  }

  function renderCandidates() {
    if (!pgCandGridEl || !pgPageInfoEl) return;
    if (candidates.length === 0) {
      pgCandGridEl.innerHTML = `<div class="pg-cand-empty">輸入聲／介／韻／調後<br>這裡會顯示固定排序候選字</div>`;
      pgPageInfoEl.textContent = "等待輸入";
      return;
    }

    const pageSize = 9;
    const totalPages = Math.ceil(candidates.length / pageSize);
    if (pageIndex >= totalPages) pageIndex = 0;
    const start = pageIndex * pageSize;
    const slice = candidates.slice(start, start + pageSize);

    pgCandGridEl.innerHTML = slice
      .map((ch, idx) => `<button type="button" class="pg-cand-btn ${idx === 0 ? "first" : ""}" data-cand-idx="${start + idx}"><span class="num">${idx + 1}</span><span>${ch}</span></button>`)
      .join("");

    pgCandGridEl.querySelectorAll(".pg-cand-btn").forEach((btn) => {
      btn.addEventListener("click", () => {
        const idx = Number(btn.getAttribute("data-cand-idx"));
        commitCandidate(idx);
      });
    });

    pgPageInfoEl.textContent = `第 ${pageIndex + 1} / ${totalPages} 頁（共 ${candidates.length} 字）`;
  }

  function clearComposition() {
    slots = { initial: "", medial: "", final: "", tone: "" };
    hasTone = false;
    candidates = [];
    pageIndex = 0;
  }

  function commitCandidate(idx) {
    if (idx < 0 || idx >= candidates.length) return;
    committedText += candidates[idx];
    clearComposition();
    renderOutput();
    renderCandidates();
  }

  function lookupCandidates() {
    const key = getPreedit();
    const list = MINI_DICT[key];
    if (list && list.length > 0) {
      if (list.length === 1) {
        // 唯一候選字無條件自動上字
        committedText += list[0];
        clearComposition();
        if (pgHintEl) pgHintEl.textContent = `「${list[0]}」為唯一候選字，已自動上字！`;
        return;
      }
      candidates = list;
      pageIndex = 0;
      if (pgHintEl) pgHintEl.textContent = "按 1～9 選字、空白鍵翻頁，或直接繼續輸入下一個注音自動上字";
    } else {
      hasTone = false;
      slots.tone = "";
      candidates = [];
      if (pgHintEl) pgHintEl.textContent = "精簡展示字庫查無此音（已依 Z注音規則僅撤銷聲調，保留聲／介／韻母）";
    }
  }

  function handleKeyChar(ch) {
    const lower = ch.toLowerCase();

    // If candidate window is open: 1-9 selects candidate; Space pages down
    if (candidates.length > 0) {
      if (lower >= "1" && lower <= "9") {
        const idx = pageIndex * 9 + (Number(lower) - 1);
        if (idx < candidates.length) {
          commitCandidate(idx);
          return;
        }
      }
      if (lower === " ") {
        const totalPages = Math.ceil(candidates.length / 9);
        pageIndex = (pageIndex + 1) % totalPages;
        renderCandidates();
        return;
      }
    }

    const rmap = buildReverseMap(currentLayout);
    const mapped = rmap[lower];
    if (!mapped) return;

    // Continuous typing: if candidates are open and user types a new Bopomofo key, auto-commit 1st candidate first!
    if (candidates.length > 0) {
      committedText += candidates[pageIndex * 9] || candidates[0];
      clearComposition();
    }

    if (mapped.slot === "tone") {
      if (!slots.initial && !slots.medial && !slots.final) return;
      slots.tone = mapped.sym;
      hasTone = true;
      lookupCandidates();
    } else {
      slots[mapped.slot] = mapped.sym;
      hasTone = false;
    }

    renderOutput();
    renderCandidates();
  }

  function renderKeyboard() {
    if (!pgKeyboardEl) return;
    const rmap = buildReverseMap(currentLayout);
    const rowsHtml = QWERTY_ROWS.map((row) => {
      const keys = row
        .map((k) => {
          const m = rmap[k];
          const zh = m ? (m.slot === "tone" ? (m.sym || "ˉ") : m.sym) : "";
          return `<button type="button" class="keycap" data-key="${k}"><span class="en">${k.toUpperCase()}</span><span class="zh">${zh}</span></button>`;
        })
        .join("");
      return `<div class="kb-row">${keys}</div>`;
    }).join("");

    const spaceRow = `
      <div class="kb-row">
        <button type="button" class="keycap fn-key" data-action="backspace">Backspace</button>
        <button type="button" class="keycap space-key" data-key=" "><span class="en">SPACE</span><span class="zh">一聲 / 翻頁</span></button>
        <button type="button" class="keycap fn-key" data-action="clear">清空</button>
      </div>`;

    pgKeyboardEl.innerHTML = rowsHtml + spaceRow;

    pgKeyboardEl.querySelectorAll(".keycap[data-key]").forEach((btn) => {
      btn.addEventListener("click", () => {
        const k = btn.getAttribute("data-key");
        handleKeyChar(k);
      });
    });

    const bsBtn = pgKeyboardEl.querySelector('[data-action="backspace"]');
    if (bsBtn) {
      bsBtn.addEventListener("click", handleBackspace);
    }
    const clrBtn = pgKeyboardEl.querySelector('[data-action="clear"]');
    if (clrBtn) {
      clrBtn.addEventListener("click", () => {
        committedText = "";
        clearComposition();
        renderOutput();
        renderCandidates();
      });
    }
  }

  function handleBackspace() {
    if (candidates.length > 0) {
      candidates = [];
      hasTone = false;
      slots.tone = "";
    } else if (slots.final) {
      slots.final = "";
    } else if (slots.medial) {
      slots.medial = "";
    } else if (slots.initial) {
      slots.initial = "";
    } else if (committedText.length > 0) {
      committedText = committedText.slice(0, -1);
    }
    renderOutput();
    renderCandidates();
  }

  // Layout tabs
  document.querySelectorAll(".layout-tab").forEach((tab) => {
    tab.addEventListener("click", () => {
      currentLayout = tab.getAttribute("data-layout");
      document.querySelectorAll(".layout-tab").forEach((t) => t.classList.toggle("active", t === tab));
      renderKeyboard();
    });
  });

  // Demo button: types 「注音輸入法」(demonstrates 4-slot + auto-commit + candidate)
  const demoBtn = document.getElementById("pg-demo-btn");
  if (demoBtn) {
    demoBtn.addEventListener("click", () => {
      if (demoTimer) clearInterval(demoTimer);
      committedText = "";
      clearComposition();
      renderOutput();
      renderCandidates();

      // Switch to Standard layout for deterministic demo, or map via currentLayout!
      // Let's switch to Standard so the keystrokes match standard Daqian clearly.
      currentLayout = "standard";
      document.querySelectorAll(".layout-tab").forEach((t) =>
        t.classList.toggle("active", t.getAttribute("data-layout") === "standard")
      );
      renderKeyboard();

      // Sequence for 「注音輸入法」:
      // 注: 5 j 4 (ㄓㄨˋ) -> 1
      // 音: u p Space (ㄧㄣˉ) -> 1
      // 輸: g j Space (ㄕㄨˉ) -> 1
      // 入: b j 4 (ㄖㄨˋ) -> 1
      // 法: z 8 3 (ㄈㄚˇ) -> 1
      const seq = ["5","j","4","1","u","p"," ","1","g","j"," ","1","b","j","4","1","z","8","3","1"];
      let i = 0;
      demoTimer = setInterval(() => {
        if (i >= seq.length) {
          clearInterval(demoTimer);
          demoTimer = null;
          return;
        }
        const k = seq[i++];
        const cap = pgKeyboardEl && pgKeyboardEl.querySelector(`.keycap[data-key="${k === " " ? " " : k}"]`);
        if (cap) {
          cap.classList.add("pressed");
          setTimeout(() => cap.classList.remove("pressed"), 140);
        }
        handleKeyChar(k);
      }, 210);
    });
  }

  const clearBtn = document.getElementById("pg-clear-btn");
  if (clearBtn) {
    clearBtn.addEventListener("click", () => {
      if (demoTimer) {
        clearInterval(demoTimer);
        demoTimer = null;
      }
      committedText = "";
      clearComposition();
      renderOutput();
      renderCandidates();
    });
  }

  // Physical keyboard support when playground is focused or active
  const pgBox = document.getElementById("playground-box");
  if (pgBox) {
    pgBox.addEventListener("keydown", (e) => {
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      if (e.key === "Backspace") {
        e.preventDefault();
        handleBackspace();
        return;
      }
      if (e.key === "Escape") {
        e.preventDefault();
        clearComposition();
        renderOutput();
        renderCandidates();
        return;
      }
      if (e.key.length === 1) {
        e.preventDefault();
        const k = e.key.toLowerCase();
        const cap = pgKeyboardEl && pgKeyboardEl.querySelector(`.keycap[data-key="${k}"]`);
        if (cap) {
          cap.classList.add("pressed");
          setTimeout(() => cap.classList.remove("pressed"), 120);
        }
        handleKeyChar(e.key);
      }
    });
  }

  renderKeyboard();
  renderOutput();
  renderCandidates();
})();
