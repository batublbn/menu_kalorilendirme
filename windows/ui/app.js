const state = {
  activeView: "process",
  fileName: "",
  fileBase64: "",
  sheetName: "MENU",
  lastResult: null,
  selectedDayIdx: -1,
  dictionary: [],
  dictCat: "ALL",
  tableFilter: "all",
  standardize: true,
  threshold: 85,
  autoResearch: true,
  isResearching: false,
  researchedItems: [],
  builder: {
    month: new Date().getMonth(),
    year: new Date().getFullYear(),
    includeWeekends: true,
    targetKcal: 650,
    title: "",
    days: [],
    selectedIdx: 0,
    catFilter: "ALL",
  },
  platformPref: "auto",
};

const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => Array.from(document.querySelectorAll(sel));

const VIEW_TITLES = {
  process: "Aylık Menü Kalori Hesaplama",
  builder: "Menü Oluştur",
  daily: "Günlük Liste",
  report: "Günlük Kalori Özeti",
  dictionary: "Yemek Sözlüğü",
  settings: "Ayarlar & Uygulama Bilgisi",
};

const TR_MONTHS = [
  "Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran",
  "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık",
];
const TR_DAYS = ["Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi"];

const ICON_MOON =
  '<svg width="14" height="14" viewBox="0 0 24 24" fill="none"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/></svg>';
const ICON_SUN =
  '<svg width="14" height="14" viewBox="0 0 24 24" fill="none"><circle cx="12" cy="12" r="4" stroke="currentColor" stroke-width="2"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>';

function showToast(msg) {
  const el = $("#toast");
  el.textContent = msg;
  el.hidden = false;
  clearTimeout(showToast._t);
  showToast._t = setTimeout(() => { el.hidden = true; }, 3200);
}

function escapeHtml(str) {
  return String(str || "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function arrayBufferToBase64(buffer) {
  const bytes = new Uint8Array(buffer);
  let binary = "";
  const chunk = 0x8000;
  for (let i = 0; i < bytes.length; i += chunk) {
    binary += String.fromCharCode.apply(null, bytes.subarray(i, i + chunk));
  }
  return btoa(binary);
}

/* Platform Algilama & Figma Windows/macOS Arayuz Gecisi */
function detectOsPlatform() {
  const ua = ((navigator.platform || "") + " " + (navigator.userAgent || "")).toLowerCase();
  return ua.includes("mac") ? "macos" : "windows";
}

function syncMacToolbar() {
  const titleEl = $("#mac-toolbar-title");
  const pillEl = $("#mac-toolbar-pill");
  const exportGroup = $("#mac-export-actions");
  const builderGroup = $("#mac-builder-actions");
  const dailyGroup = $("#mac-daily-actions");
  const addDishBtn = $("#mac-btn-add-dish");
  if (!titleEl) return;

  titleEl.textContent = VIEW_TITLES[state.activeView] || "Menü Kalori";
  if (exportGroup) exportGroup.hidden = true;
  if (builderGroup) builderGroup.hidden = true;
  if (dailyGroup) dailyGroup.hidden = true;
  if (addDishBtn) addDishBtn.hidden = true;

  if (state.activeView === "process") {
    if (state.fileName) {
      pillEl.textContent = state.fileName;
      pillEl.hidden = false;
    } else {
      pillEl.hidden = true;
    }
    if (exportGroup) exportGroup.hidden = !state.lastResult;
  } else if (state.activeView === "builder") {
    const filled = state.builder.days.filter((d) => d.yemekler.length > 0).length;
    pillEl.textContent = `${TR_MONTHS[state.builder.month]} ${state.builder.year} • ${filled}/${state.builder.days.length} gün`;
    pillEl.hidden = false;
    if (builderGroup) builderGroup.hidden = false;
  } else if (state.activeView === "daily") {
    const gunler = (state.lastResult && state.lastResult.gunler) || [];
    const activeDay = gunler[state.selectedDayIdx];
    if (activeDay) {
      pillEl.textContent = activeDay.tarih;
      pillEl.hidden = false;
    } else {
      const now = new Date();
      pillEl.textContent = `Ayın ${now.getDate()}. Günü`;
      pillEl.hidden = false;
    }
    if (dailyGroup) dailyGroup.hidden = !activeDay;
  } else if (state.activeView === "report") {
    const gunSayisi = state.lastResult && state.lastResult.gunler ? state.lastResult.gunler.length : 0;
    if (gunSayisi > 0) {
      pillEl.textContent = `${state.sheetName} • ${gunSayisi} Gün`;
      pillEl.hidden = false;
    } else {
      pillEl.hidden = true;
    }
  } else if (state.activeView === "dictionary") {
    pillEl.textContent = `menu.txt • ${state.dictionary.length} kayıt`;
    pillEl.hidden = false;
    if (addDishBtn) addDishBtn.hidden = false;
  } else {
    pillEl.hidden = true;
  }
}

function applyPlatform(pref) {
  state.platformPref = pref;
  const resolved = pref === "auto" ? detectOsPlatform() : pref;
  document.documentElement.setAttribute("data-platform", resolved);
  localStorage.setItem("mk-platform", pref);

  const isMac = resolved === "macos";
  const badge = $("#brand-badge");
  if (badge) badge.textContent = isMac ? "macOS • Çevrimdışı" : "Çevrimdışı • Ücretsiz";

  const pickBtn = $("#btn-pick-file");
  if (pickBtn) {
    if (state.lastResult) {
      pickBtn.textContent = isMac ? "Finder’dan Seç (Cmd+O)" : "Dosya Değiştir";
      pickBtn.className = "btn btn-secondary";
    } else {
      pickBtn.textContent = isMac ? "Finder’dan Seç (Cmd+O)" : "Dosya Seç";
      pickBtn.className = "btn btn-primary";
    }
  }

  const dzTitle = $("#dropzone-title");
  if (dzTitle && !state.lastResult) {
    dzTitle.textContent = isMac
      ? "Excel (.xlsx) veya CSV dosyasını Finder’dan buraya sürükleyin"
      : "Excel (.xlsx) veya CSV dosyasını buraya sürükleyip bırakın";
  }

  const search = $("#dict-search");
  if (search) {
    search.placeholder = isMac
      ? "Ara (Cmd+F): mercimek, köfte, börek..."
      : "Yemek adı ara (ör. mercimek, köfte, börek)...";
  }

  $$("#platform-switcher .pill-btn").forEach((b) => {
    b.classList.toggle("active", b.dataset.platformOpt === pref);
  });

  syncMacToolbar();
}

const urlParams = new URLSearchParams(window.location.search);
const urlPlatform = urlParams.get("platform");
const initialPlatform =
  urlPlatform === "macos" || urlPlatform === "windows"
    ? urlPlatform
    : localStorage.getItem("mk-platform") || "auto";
applyPlatform(initialPlatform);

$$("#platform-switcher .pill-btn").forEach((btn) => {
  btn.addEventListener("click", () => applyPlatform(btn.dataset.platformOpt));
});

/* Navigasyon */
function switchView(viewName) {
  state.activeView = viewName;
  $$(".nav-item").forEach((b) => b.classList.toggle("active", b.dataset.view === viewName));
  $$(".view").forEach((v) => v.classList.toggle("active", v.id === "view-" + viewName));
  syncMacToolbar();
}

$$(".nav-item").forEach((btn) => {
  btn.addEventListener("click", () => switchView(btn.dataset.view));
});

/* Tema degistirme */
const savedTheme = localStorage.getItem("mk-theme") || "light";
applyTheme(savedTheme);

function applyTheme(theme) {
  document.documentElement.setAttribute("data-theme", theme);
  $("#theme-icon").innerHTML = theme === "dark" ? ICON_SUN : ICON_MOON;
  $("#theme-label").textContent = theme === "dark" ? "Açık Tema" : "Koyu Tema";
  localStorage.setItem("mk-theme", theme);
}

$("#theme-toggle").addEventListener("click", () => {
  const next = document.documentElement.getAttribute("data-theme") === "dark" ? "light" : "dark";
  applyTheme(next);
});

/* Dosya Yukleme (Drag & Drop + Secici) */
const dropzone = $("#dropzone");
const fileInput = $("#file-input");

$("#btn-pick-file").addEventListener("click", (e) => {
  e.stopPropagation();
  fileInput.click();
});
dropzone.addEventListener("click", () => fileInput.click());

dropzone.addEventListener("dragover", (e) => {
  e.preventDefault();
  dropzone.classList.add("dragover");
});
dropzone.addEventListener("dragleave", () => dropzone.classList.remove("dragover"));
dropzone.addEventListener("drop", (e) => {
  e.preventDefault();
  dropzone.classList.remove("dragover");
  if (e.dataTransfer.files && e.dataTransfer.files[0]) {
    handleFile(e.dataTransfer.files[0]);
  }
});

fileInput.addEventListener("change", () => {
  if (fileInput.files && fileInput.files[0]) {
    handleFile(fileInput.files[0]);
    fileInput.value = "";
  }
});

async function handleFile(file) {
  const lower = file.name.toLowerCase();
  if (!lower.endsWith(".xlsx") && !lower.endsWith(".csv")) {
    showToast("Lütfen .xlsx (Excel) veya .csv dosyası seçin.");
    return;
  }
  const buf = await file.arrayBuffer();
  state.fileName = file.name;
  state.fileBase64 = arrayBufferToBase64(buf);
  state.researchedItems = [];
  await processCurrentFile(true);
}

async function processCurrentFile(allowAutoResearch = false) {
  if (!state.fileBase64) return;
  try {
    const res = await fetch("/api/process", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        filename: state.fileName,
        content_b64: state.fileBase64,
        standardize: state.standardize,
        threshold: state.threshold / 100.0,
      }),
    });
    const data = await res.json();
    if (!res.ok || data.error) {
      showToast("Hata: " + (data.error || "Dosya işlenemedi."));
      return;
    }
    state.sheetName = data.sheet_name || "MENU";
    state.lastResult = data;
    renderResult(data);
    renderDailyMenu(data, true);
    renderReport(data);
    applyPlatform(state.platformPref);

    if (
      allowAutoResearch &&
      state.autoResearch &&
      data.bulunamayanlar &&
      data.bulunamayanlar.length > 0 &&
      !state.isResearching
    ) {
      await researchMissingDishes(data.bulunamayanlar);
    } else {
      showToast("Menü başarıyla işlendi!");
    }
  } catch (err) {
    showToast("Bağlantı hatası: " + err.message);
  }
}

async function researchMissingDishes(dishes) {
  if (!dishes || dishes.length === 0 || state.isResearching) return;
  state.isResearching = true;
  const btn = $("#btn-research-missing");
  const hint = $("#missing-status-hint");
  if (btn) {
    btn.disabled = true;
    btn.textContent = "Araştırılıyor...";
  }
  if (hint) {
    hint.textContent = `${dishes.length} eksik yemek ücretsiz kaynaklardan araştırılıyor...`;
  }
  showToast(`${dishes.length} eksik yemeğin kalorisi araştırılıyor...`);

  try {
    const res = await fetch("/api/research", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ dishes, online: true, save: true }),
    });
    const data = await res.json();
    if (!res.ok || data.error) {
      showToast("Araştırma hatası: " + (data.error || "Bilinmeyen hata"));
      return;
    }
    const found = data.results || [];
    if (found.length > 0) {
      state.researchedItems = found;
      await loadDictionary();
      await processCurrentFile(false);
      showToast(`${found.length} yemek araştırılıp sözlüğe ve menüye eklendi!`);
    }
  } catch (err) {
    showToast("Araştırma bağlantısı başarısız: " + err.message);
  } finally {
    state.isResearching = false;
    if (btn) {
      btn.disabled = false;
      btn.textContent = "Eksikleri Araştır & Menüye Ekle";
    }
  }
}

function renderResearchedPanel() {
  const panel = $("#researched-panel");
  const list = $("#researched-list");
  if (!panel || !list) return;
  if (!state.researchedItems || state.researchedItems.length === 0) {
    panel.hidden = true;
    return;
  }
  panel.hidden = false;
  list.innerHTML = state.researchedItems
    .map(
      (r) =>
        `<div class="review-item">
           <span><strong>${escapeHtml(r.ad)}</strong> → <strong>${r.kalori} kcal</strong> ${catBadge(r.kategori)}</span>
           <div style="display:flex;align-items:center;gap:8px;">
             <span class="badge badge-green">${escapeHtml(r.kaynak)}</span>
             <button class="btn btn-secondary btn-sm" data-edit-researched="${escapeHtml(r.ad)}" type="button">Düzenle</button>
           </div>
         </div>`
    )
    .join("");

  list.querySelectorAll("[data-edit-researched]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const item = state.researchedItems.find((x) => x.ad === btn.dataset.editResearched);
      if (item) openDishModal(item.ad, item.kalori, item.kategori, true);
    });
  });
}

$("#btn-reprocess").addEventListener("click", () => processCurrentFile(true));
$("#mac-btn-reprocess").addEventListener("click", () => processCurrentFile(true));
$("#btn-research-missing").addEventListener("click", () => {
  if (state.lastResult && state.lastResult.bulunamayanlar) {
    researchMissingDishes(state.lastResult.bulunamayanlar);
  }
});

function renderResult(data) {
  const ist = data.istatistik;
  const totalProcessed = ist.toplam_eslesen + ist.zaten_kalorili + ist.bulunamayan;
  const matchedAll = ist.toplam_eslesen + ist.zaten_kalorili;
  const rate = totalProcessed > 0 ? Math.round((matchedAll / totalProcessed) * 1000) / 10 : 100;
  const dayCount = (data.gunler || []).length;

  dropzone.classList.add("compact");
  $("#dropzone-title").textContent = "Aktif Menü Dosyası Yüklendi";
  $("#dropzone-sub").textContent = `${dayCount} gün • ${matchedAll} yemek 100g kalori değerleriyle eşleştirildi`;

  const pill = $("#active-file-pill");
  pill.textContent = dayCount > 0 ? `${state.fileName} • ${dayCount} gün` : state.fileName;
  pill.hidden = false;

  $("#export-actions").hidden = false;
  $("#kpi-grid").hidden = false;
  $("#preview-card").hidden = false;
  $("#preview-title").textContent = `Menü Önizlemesi — ${state.sheetName}`;

  $("#kpi-total").textContent = matchedAll;
  $("#kpi-breakdown").textContent = `Tam: ${ist.tam} • Kısaltma: ${ist.kisaltma} • Kelime: ${ist.kelime} • Yazım: ${ist.benzerlik}`;
  $("#kpi-rate").textContent = rate + "%";
  $("#kpi-existing").textContent = `Zaten kalorili: ${ist.zaten_kalorili}`;
  $("#kpi-review").textContent = ist.inceleme;
  $("#kpi-missing").textContent = ist.bulunamayan;

  /* Bulunamayanlar */
  const missingPanel = $("#missing-panel");
  const missingChips = $("#missing-chips");
  if (data.bulunamayanlar.length > 0) {
    missingPanel.hidden = false;
    missingChips.innerHTML = data.bulunamayanlar
      .map(
        (name) =>
          `<div class="missing-chip">
             <span>${escapeHtml(name)}</span>
             <button class="btn btn-primary btn-sm" data-add-missing="${escapeHtml(name)}" type="button">+ Ekle</button>
           </div>`
      )
      .join("");
    missingChips.querySelectorAll("[data-add-missing]").forEach((btn) => {
      btn.addEventListener("click", () => openDishModal(btn.dataset.addMissing, "", "ANA"));
    });
  } else {
    missingPanel.hidden = true;
  }

  /* Inceleme Onerileri */
  const reviewPanel = $("#review-panel");
  const reviewList = $("#review-list");
  if (data.inceleme_onerileri.length > 0) {
    reviewPanel.hidden = false;
    reviewList.innerHTML = data.inceleme_onerileri
      .map(
        (r) =>
          `<div class="review-item">
             <span><strong>${escapeHtml(r.orijinal)}</strong> → ${escapeHtml(r.eslesen)} (${r.kalori} kcal)</span>
             <span class="badge badge-amber">${escapeHtml(r.tur)} • %${r.guven}</span>
           </div>`
      )
      .join("");
  } else {
    reviewPanel.hidden = true;
  }

  renderResearchedPanel();
  renderPreviewTable();
  syncMacToolbar();
}

function renderPreviewTable() {
  if (!state.lastResult) return;
  const { detaylar } = state.lastResult;
  const filter = state.tableFilter;
  const table = $("#menu-table");

  const htmlRows = detaylar.map((row) => {
    const cells = row.map((cell) => {
      if (cell.tip === "bos") return "<td></td>";
      let cls = "cell-" + cell.tip;
      if (filter !== "all" && cell.tip !== "tarih" && cell.tip !== "baslik" && cell.tip !== filter) {
        cls += " cell-dim";
      }
      let title = "";
      if (cell.tur) {
        title = `Eşleşme: ${cell.tur} (%${cell.guven}) | Orijinal: ${cell.orijinal}`;
      } else if (cell.tip === "bulunamadi") {
        title = "Sözlüğe eklemek için tıklayın";
      }
      const clickAttr = cell.tip === "bulunamadi" ? `data-quick-add="${escapeHtml(cell.orijinal)}"` : "";
      return `<td class="${cls}" title="${escapeHtml(title)}" ${clickAttr}>${escapeHtml(cell.metin)}</td>`;
    });
    return `<tr>${cells.join("")}</tr>`;
  });

  table.innerHTML = `<tbody>${htmlRows.join("")}</tbody>`;
  table.querySelectorAll("[data-quick-add]").forEach((td) => {
    td.addEventListener("click", () => openDishModal(td.dataset.quickAdd, "", "ANA"));
  });
}

$$("#table-filters .pill-btn").forEach((btn) => {
  btn.addEventListener("click", () => {
    $$("#table-filters .pill-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    state.tableFilter = btn.dataset.filter;
    renderPreviewTable();
  });
});

/* Gunluk Liste (Ayin Bugunku Gunu & Cikti Alma) */
function todayInfo() {
  const now = new Date();
  const day = now.getDate();
  const month = now.getMonth() + 1;
  const year = now.getFullYear();
  const label = `${day} ${TR_MONTHS[now.getMonth()]} ${year}, ${TR_DAYS[now.getDay()]}`;
  return { day, month, year, label };
}

function initTodayBadges() {
  const t = todayInfo();
  const navBadge = $("#today-day-badge");
  if (navBadge) navBadge.textContent = String(t.day);
  const emptyTitle = $("#daily-empty-date");
  if (emptyTitle) emptyTitle.textContent = `Bugün: ${t.label} (Ayın ${t.day}. Günü)`;
  const sub = $("#daily-subtitle");
  if (sub) sub.textContent = `Bugün ${t.label} — ayın ${t.day}. gününe ait kalorili menüyü görüntüleyin ve çıktı alın.`;
}

function findTodayIndex(gunler) {
  const t = todayInfo();
  // 1. Tam gun + ay eslesmesi
  let idx = gunler.findIndex((g) => g.gun_no === t.day && g.ay === t.month);
  if (idx >= 0) return { idx, exact: true };
  // 2. Ayin ayni gunu (orn. Temmuz menusu yukluyken ayin 15'i)
  idx = gunler.findIndex((g) => g.gun_no === t.day);
  if (idx >= 0) return { idx, exact: true };
  // 3. En yakin mevcut gun
  let bestIdx = 0;
  let bestDiff = 999;
  gunler.forEach((g, i) => {
    const gNo = g.gun_no || i + 1;
    const diff = Math.abs(gNo - t.day);
    if (diff < bestDiff) {
      bestDiff = diff;
      bestIdx = i;
    }
  });
  return { idx: bestIdx, exact: false };
}

function renderDailyMenu(data, resetToToday = false) {
  const gunler = (data && data.gunler) || [];
  if (gunler.length === 0) {
    $("#daily-empty").hidden = false;
    $("#daily-content").hidden = true;
    $("#daily-export-actions").hidden = true;
    state.selectedDayIdx = -1;
    syncMacToolbar();
    return;
  }

  const todayMatch = findTodayIndex(gunler);
  if (resetToToday || state.selectedDayIdx < 0 || state.selectedDayIdx >= gunler.length) {
    state.selectedDayIdx = todayMatch.idx;
  }

  $("#daily-empty").hidden = true;
  $("#daily-content").hidden = false;
  $("#daily-export-actions").hidden = false;

  const sel = $("#daily-day-select");
  sel.innerHTML = gunler
    .map((g, i) => {
      const gunLabel = g.gun_no ? `Gün ${g.gun_no} — ` : "";
      return `<option value="${i}">${escapeHtml(gunLabel + g.tarih)}</option>`;
    })
    .join("");
  sel.value = String(state.selectedDayIdx);

  renderSelectedDayCard(gunler, todayMatch);
}

function renderSelectedDayCard(gunler, todayMatch) {
  const t = todayInfo();
  const day = gunler[state.selectedDayIdx];
  if (!day) return;

  $("#daily-today-pill").textContent = `Bugün • Ayın ${t.day}. Günü`;
  const noteEl = $("#daily-match-note");
  if (day.gun_no === t.day) {
    noteEl.textContent = "Ayın bugünkü menüsü otomatik seçildi";
  } else if (!todayMatch.exact && state.selectedDayIdx === todayMatch.idx) {
    noteEl.textContent = `Ayın ${t.day}. günü bu dosyada yok; en yakın gün gösteriliyor`;
  } else {
    noteEl.textContent = `${t.label} takvimine göre farklı bir gün inceleniyor`;
  }

  $("#btn-daily-prev").disabled = state.selectedDayIdx <= 0;
  $("#btn-daily-next").disabled = state.selectedDayIdx >= gunler.length - 1;

  const sheetTitle = (state.sheetName || "GÜNÜN YEMEK MENÜSÜ").toUpperCase();
  $("#daily-sheet-kicker").textContent = `${sheetTitle} • GÜNÜN MENÜSÜ`;
  $("#daily-sheet-date").textContent = day.tarih;
  $("#daily-sheet-daynum").textContent = `Ayın ${day.gun_no || state.selectedDayIdx + 1}. Günü`;

  const yemekler = day.yemekler || [];
  $("#daily-sheet-count").textContent = `${yemekler.length} çeşit yemek`;
  $("#daily-total-kcal").textContent = `${day.toplam_kalori} kcal`;
  $("#daily-footer-summary").textContent = `Günlük Toplam: ${day.toplam_kalori} kcal (${yemekler.length} çeşit)`;

  const listEl = $("#daily-dish-list");
  listEl.innerHTML = yemekler
    .map((y, idx) => {
      const num = String(idx + 1).padStart(2, "0");
      const badge =
        y.durum === "bulunamadi"
          ? `<span class="badge badge-amber">Sözlükte Yok</span>`
          : catBadge(y.kategori);
      const calCell =
        y.durum === "bulunamadi"
          ? `<span class="daily-dish-cal is-missing" data-daily-add="${escapeHtml(y.ad)}" title="Sözlüğe eklemek için tıklayın">+ Ekle</span>`
          : `<span class="daily-dish-cal">${y.kalori} kcal</span>`;
      return `
        <div class="daily-dish-row">
          <div class="daily-dish-left">
            <span class="daily-dish-idx">${num}</span>
            <span class="daily-dish-name">${escapeHtml(y.ad)}</span>
          </div>
          <div class="daily-dish-right">
            ${badge}
            ${calCell}
          </div>
        </div>
      `;
    })
    .join("");

  listEl.querySelectorAll("[data-daily-add]").forEach((el) => {
    el.addEventListener("click", () => openDishModal(el.dataset.dailyAdd, "", "ANA"));
  });

  syncMacToolbar();
}

function buildSingleDayGrid() {
  const gunler = (state.lastResult && state.lastResult.gunler) || [];
  const day = gunler[state.selectedDayIdx];
  if (!day) return null;
  const rows = [
    [`${state.sheetName || "GÜNÜN MENÜSÜ"} — GÜNLÜK KALORİ LİSTESİ`, "", ""],
    [day.tarih, "KATEGORİ", "100G KALORİ"],
  ];
  (day.yemekler || []).forEach((y) => {
    const katLabel = y.kategori === "CORBA" ? "Çorba" : y.kategori === "YARDIMCI" ? "Yardımcı" : y.kategori === "ANA" ? "Ana Yemek" : "Diğer";
    rows.push([y.ad, katLabel, y.durum === "bulunamadi" ? "Bulunamadı" : `${y.kalori} kcal`]);
  });
  rows.push(["GÜNLÜK TOPLAM", `${(day.yemekler || []).length} çeşit yemek`, `${day.toplam_kalori} kcal`]);
  return { day, rows };
}

async function exportDailyFile(format) {
  const pack = buildSingleDayGrid();
  if (!pack) return;
  const gunNo = pack.day.gun_no || state.selectedDayIdx + 1;
  const suggested = `gunluk_menu_gun_${String(gunNo).padStart(2, "0")}.${format}`;

  const res = await fetch(`/api/export/${format}`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      grid: pack.rows,
      sheet_name: `GUN ${gunNo}`,
      filename: suggested,
    }),
  });

  if (!res.ok) {
    showToast("Günlük liste dışa aktarılamadı.");
    return;
  }

  const ctype = res.headers.get("Content-Type") || "";
  if (ctype.includes("application/json")) {
    const info = await res.json();
    if (info.saved_path) showToast("Kaydedildi: " + info.saved_path);
    return;
  }

  const blob = await res.blob();
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = suggested;
  document.body.appendChild(a);
  a.click();
  a.remove();
  URL.revokeObjectURL(url);
  showToast("İndirildi: " + suggested);
}

function printDailyMenu() {
  const gunler = (state.lastResult && state.lastResult.gunler) || [];
  if (!gunler[state.selectedDayIdx]) {
    showToast("Yazdırmak için önce bir menü dosyası yükleyin.");
    return;
  }
  switchView("daily");
  setTimeout(() => window.print(), 80);
}

$("#btn-daily-go-upload").addEventListener("click", () => {
  switchView("process");
  fileInput.click();
});
$("#daily-day-select").addEventListener("change", (e) => {
  const gunler = (state.lastResult && state.lastResult.gunler) || [];
  state.selectedDayIdx = parseInt(e.target.value, 10) || 0;
  renderSelectedDayCard(gunler, findTodayIndex(gunler));
});
$("#btn-daily-prev").addEventListener("click", () => {
  const gunler = (state.lastResult && state.lastResult.gunler) || [];
  if (state.selectedDayIdx > 0) {
    state.selectedDayIdx--;
    $("#daily-day-select").value = String(state.selectedDayIdx);
    renderSelectedDayCard(gunler, findTodayIndex(gunler));
  }
});
$("#btn-daily-next").addEventListener("click", () => {
  const gunler = (state.lastResult && state.lastResult.gunler) || [];
  if (state.selectedDayIdx < gunler.length - 1) {
    state.selectedDayIdx++;
    $("#daily-day-select").value = String(state.selectedDayIdx);
    renderSelectedDayCard(gunler, findTodayIndex(gunler));
  }
});
$("#btn-daily-today").addEventListener("click", () => {
  if (state.lastResult) renderDailyMenu(state.lastResult, true);
});
$("#btn-daily-print").addEventListener("click", printDailyMenu);
$("#mac-btn-daily-print").addEventListener("click", printDailyMenu);
$("#btn-daily-xlsx").addEventListener("click", () => exportDailyFile("xlsx"));
$("#mac-btn-daily-xlsx").addEventListener("click", () => exportDailyFile("xlsx"));
$("#btn-daily-csv").addEventListener("click", () => exportDailyFile("csv"));
$("#mac-btn-daily-csv").addEventListener("click", () => exportDailyFile("csv"));

/* Gunluk Ozet & Dikey Sutun Grafigi (Figma Screen 2) */
function renderReport(data) {
  const gunler = data.gunler || [];
  if (gunler.length === 0) {
    $("#report-empty").hidden = false;
    $("#report-content").hidden = true;
    return;
  }
  $("#report-empty").hidden = true;
  $("#report-content").hidden = false;

  const totals = gunler.map((g) => g.toplam_kalori);
  const maxVal = Math.max(...totals);
  const minVal = Math.min(...totals);
  const avgVal = Math.round(totals.reduce((a, b) => a + b, 0) / totals.length);
  const maxDay = gunler.find((g) => g.toplam_kalori === maxVal);
  const minDay = gunler.find((g) => g.toplam_kalori === minVal);

  $("#rep-days").textContent = gunler.length;
  $("#rep-avg").textContent = avgVal + " kcal";
  $("#rep-max").textContent = maxVal + " kcal";
  $("#rep-max-date").textContent = maxDay ? maxDay.tarih : "—";
  $("#rep-min").textContent = minVal + " kcal";
  $("#rep-min-date").textContent = minDay ? minDay.tarih : "—";

  const barsHtml = gunler
    .map((g) => {
      const h = maxVal > 0 ? Math.max(24, Math.round((g.toplam_kalori / maxVal) * 210)) : 24;
      const isPeak = g.toplam_kalori === maxVal;
      const shortDate = String(g.tarih || "").split(" ")[0].slice(0, 5) || g.tarih;
      return `
        <div class="chart-bar-col${isPeak ? " is-peak" : ""}" title="${escapeHtml(g.tarih)}: ${g.toplam_kalori} kcal (${g.yemek_sayisi} yemek)">
          <span class="chart-bar-num">${g.toplam_kalori}</span>
          <div class="chart-bar-stem" style="height:${h}px"></div>
          <span class="chart-bar-day">${escapeHtml(shortDate)}</span>
        </div>
      `;
    })
    .join("");

  $("#daily-chart").innerHTML = `<div class="chart-plot">${barsHtml}</div>`;
}

/* Disa Aktarma (Excel & CSV) */
async function exportFile(format) {
  if (!state.lastResult) return;
  const baseName = state.fileName.replace(/\.(xlsx|csv)$/i, "") || "aylik_menu";
  const suggested = `${baseName}_kalorili.${format}`;

  const res = await fetch(`/api/export/${format}`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      grid: state.lastResult.grid,
      sheet_name: state.sheetName,
      filename: suggested,
    }),
  });

  if (!res.ok) {
    showToast("Dışa aktarma başarısız oldu.");
    return;
  }

  const ctype = res.headers.get("Content-Type") || "";
  if (ctype.includes("application/json")) {
    const info = await res.json();
    if (info.saved_path) {
      showToast("Kaydedildi: " + info.saved_path);
    }
    return;
  }

  const blob = await res.blob();
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = suggested;
  document.body.appendChild(a);
  a.click();
  a.remove();
  URL.revokeObjectURL(url);
  showToast("İndirildi: " + suggested);
}

$("#btn-export-xlsx").addEventListener("click", () => exportFile("xlsx"));
$("#btn-export-csv").addEventListener("click", () => exportFile("csv"));
$("#mac-btn-export-xlsx").addEventListener("click", () => exportFile("xlsx"));
$("#mac-btn-export-csv").addEventListener("click", () => exportFile("csv"));

/* Sozluk Yonetimi */
async function loadDictionary() {
  const res = await fetch("/api/dictionary");
  const data = await res.json();
  state.dictionary = data.items || [];
  $("#dict-count-badge").textContent = state.dictionary.length;
  $("#settings-menu-path").textContent = data.path || "menu.txt";
  renderDictionary();
  renderBuilderPicker();
  syncMacToolbar();
}

function catBadge(cat) {
  if (cat === "CORBA") return `<span class="badge badge-blue">Çorba</span>`;
  if (cat === "YARDIMCI") return `<span class="badge badge-amber">Yardımcı</span>`;
  return `<span class="badge badge-green">Ana Yemek</span>`;
}

function renderDictionary() {
  const q = ($("#dict-search").value || "").toLowerCase().trim();
  const filtered = state.dictionary.filter((item) => {
    if (state.dictCat !== "ALL" && item.kategori !== state.dictCat) return false;
    if (q && !item.ad.toLowerCase().includes(q) && !item.norm_ad.includes(q)) return false;
    return true;
  });

  const tbody = $("#dict-tbody");
  tbody.innerHTML = filtered
    .map(
      (item) => `
      <tr>
        <td><strong>${escapeHtml(item.ad)}</strong></td>
        <td>${catBadge(item.kategori)}</td>
        <td class="dict-cal">${item.kalori} kcal</td>
        <td style="text-align:right;">
          <button class="btn btn-secondary btn-sm" data-edit="${escapeHtml(item.norm_ad)}" type="button">Düzenle</button>
          <button class="btn btn-danger-ghost btn-sm" data-del="${escapeHtml(item.norm_ad)}" type="button">Sil</button>
        </td>
      </tr>`
    )
    .join("");

  tbody.querySelectorAll("[data-edit]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const item = state.dictionary.find((x) => x.norm_ad === btn.dataset.edit);
      if (item) openDishModal(item.ad, item.kalori, item.kategori, true);
    });
  });

  tbody.querySelectorAll("[data-del]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const item = state.dictionary.find((x) => x.norm_ad === btn.dataset.del);
      if (!item || !confirm(`'${item.ad}' kaydını sözlükten silmek istiyor musunuz?`)) return;
      const res = await fetch("/api/dictionary/delete", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ norm_ad: item.norm_ad }),
      });
      if (res.ok) {
        showToast("Silindi: " + item.ad);
        await loadDictionary();
        if (state.fileBase64) await processCurrentFile();
      }
    });
  });
}

$("#dict-search").addEventListener("input", renderDictionary);
$$("#dict-cat-filters .pill-btn").forEach((btn) => {
  btn.addEventListener("click", () => {
    $$("#dict-cat-filters .pill-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    state.dictCat = btn.dataset.cat;
    renderDictionary();
  });
});

/* Modal */
const modal = $("#dish-modal");
function openDishModal(name = "", cal = "", cat = "ANA", isEdit = false) {
  $("#modal-title").textContent = isEdit ? "Yemeği Düzenle" : "Yeni Yemek Ekle";
  $("#dish-name").value = name;
  $("#dish-cal").value = cal;
  $("#dish-cat").value = cat;
  const hint = $("#modal-research-hint");
  if (hint) {
    hint.textContent = "";
    hint.hidden = true;
  }
  modal.hidden = false;
  setTimeout(() => ($("#dish-cal").value ? $("#dish-name").focus() : $("#dish-cal").focus()), 20);
}

$("#btn-modal-research").addEventListener("click", async () => {
  const ad = $("#dish-name").value.trim();
  if (ad.length < 2) {
    showToast("Önce araştırılacak yemek adını yazın.");
    return;
  }
  const btn = $("#btn-modal-research");
  const hint = $("#modal-research-hint");
  btn.disabled = true;
  btn.textContent = "Araştırılıyor...";
  try {
    const res = await fetch("/api/research", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ dishes: [ad], online: true, save: false }),
    });
    const data = await res.json();
    const first = data.results && data.results[0];
    if (first) {
      $("#dish-name").value = first.ad;
      $("#dish-cal").value = first.kalori;
      $("#dish-cat").value = first.kategori;
      if (hint) {
        hint.textContent = `Bulundu: ${first.kalori} kcal (${first.kaynak})`;
        hint.hidden = false;
      }
    }
  } catch (err) {
    showToast("Araştırma başarısız: " + err.message);
  } finally {
    btn.disabled = false;
    btn.textContent = "Kalorisini Araştır";
  }
});

function closeDishModal() {
  modal.hidden = true;
}

$("#btn-open-add-dish").addEventListener("click", () => openDishModal());
$("#mac-btn-add-dish").addEventListener("click", () => openDishModal());
$("#modal-close").addEventListener("click", closeDishModal);
$("#modal-cancel").addEventListener("click", closeDishModal);
modal.addEventListener("click", (e) => { if (e.target === modal) closeDishModal(); });

$("#dish-form").addEventListener("submit", async (e) => {
  e.preventDefault();
  const ad = $("#dish-name").value.trim();
  const kalori = parseInt($("#dish-cal").value, 10);
  const kategori = $("#dish-cat").value;

  const res = await fetch("/api/dictionary/save", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ ad, kalori, kategori }),
  });
  const data = await res.json();
  if (!res.ok || data.error) {
    showToast("Hata: " + (data.error || "Kaydedilemedi."));
    return;
  }
  closeDishModal();
  showToast(`'${ad}' (${kalori} kcal) sözlüğe kaydedildi.`);
  await loadDictionary();
  if (state.fileBase64) await processCurrentFile();
});

/* Klavye Kisayollari (Cmd/Ctrl+O, Cmd/Ctrl+F, Esc) */
document.addEventListener("keydown", (e) => {
  if (e.key === "Escape" && !modal.hidden) {
    closeDishModal();
    return;
  }
  const mod = e.metaKey || e.ctrlKey;
  if (!mod) return;
  if (e.key.toLowerCase() === "o") {
    e.preventDefault();
    switchView("process");
    fileInput.click();
  } else if (e.key.toLowerCase() === "f") {
    e.preventDefault();
    switchView("dictionary");
    $("#dict-search").focus();
  }
});

/* Ayarlar */
const savedAutoResearch = localStorage.getItem("mk-auto-research");
if (savedAutoResearch !== null) {
  state.autoResearch = savedAutoResearch === "true";
  const optAr = $("#opt-auto-research");
  if (optAr) optAr.checked = state.autoResearch;
}
$("#opt-auto-research").addEventListener("change", (e) => {
  state.autoResearch = e.target.checked;
  localStorage.setItem("mk-auto-research", String(state.autoResearch));
  if (state.autoResearch && state.lastResult && state.lastResult.bulunamayanlar.length > 0) {
    researchMissingDishes(state.lastResult.bulunamayanlar);
  }
});

$("#opt-standardize").addEventListener("change", (e) => {
  state.standardize = e.target.checked;
  if (state.fileBase64) processCurrentFile();
});

$("#opt-threshold").addEventListener("input", (e) => {
  state.threshold = parseInt(e.target.value, 10);
  $("#opt-threshold-val").textContent = state.threshold + "%";
});
$("#opt-threshold").addEventListener("change", () => {
  if (state.fileBase64) processCurrentFile();
});

/* Menu Olustur (Aylik Menu Planlayici) */
const BUILDER_DRAFT_KEY = "mk-builder-draft-v1";
const TR_DAYS_SHORT = ["Paz", "Pzt", "Sal", "Çar", "Per", "Cum", "Cmt"];

function defaultBuilderTitle(monthIdx, year) {
  return `${TR_MONTHS[monthIdx].toLocaleUpperCase("tr-TR")} ${year} YEMEK MENÜSÜ`;
}

function buildMonthDays(monthIdx, year, includeWeekends, preserveMap = {}) {
  const count = new Date(year, monthIdx + 1, 0).getDate();
  const list = [];
  for (let d = 1; d <= count; d++) {
    const dt = new Date(year, monthIdx, d);
    const dow = dt.getDay();
    if (!includeWeekends && (dow === 0 || dow === 6)) continue;
    const dd = String(d).padStart(2, "0");
    const mm = String(monthIdx + 1).padStart(2, "0");
    const tarih = `${dd}.${mm}.${year} ${TR_DAYS[dow].toLocaleUpperCase("tr-TR")}`;
    list.push({
      gun_no: d,
      ay: monthIdx + 1,
      yil: year,
      shortLabel: `${dd} ${TR_DAYS_SHORT[dow]}`,
      tarih,
      yemekler: preserveMap[d] ? preserveMap[d].map((x) => ({ ...x })) : [],
    });
  }
  return list;
}

function saveBuilderDraft() {
  try {
    localStorage.setItem(BUILDER_DRAFT_KEY, JSON.stringify({
      month: state.builder.month,
      year: state.builder.year,
      includeWeekends: state.builder.includeWeekends,
      targetKcal: state.builder.targetKcal,
      title: state.builder.title,
      days: state.builder.days,
    }));
  } catch (_) {}
}

function initBuilder() {
  const monthSel = $("#builder-month");
  if (!monthSel) return;
  monthSel.innerHTML = TR_MONTHS.map((m, i) => `<option value="${i}">${m}</option>`).join("");

  let loaded = false;
  try {
    const raw = localStorage.getItem(BUILDER_DRAFT_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      if (parsed && Array.isArray(parsed.days) && parsed.days.length > 0) {
        state.builder.month = parsed.month;
        state.builder.year = parsed.year;
        state.builder.includeWeekends = parsed.includeWeekends !== false;
        state.builder.targetKcal = parsed.targetKcal || 650;
        state.builder.title = parsed.title || defaultBuilderTitle(parsed.month, parsed.year);
        state.builder.days = parsed.days;
        loaded = true;
      }
    }
  } catch (_) {}

  if (!loaded) {
    const now = new Date();
    state.builder.month = now.getMonth();
    state.builder.year = now.getFullYear();
    state.builder.title = defaultBuilderTitle(state.builder.month, state.builder.year);
    state.builder.days = buildMonthDays(state.builder.month, state.builder.year, state.builder.includeWeekends);
  }

  monthSel.value = String(state.builder.month);
  $("#builder-year").value = String(state.builder.year);
  $("#builder-title").value = state.builder.title;
  $("#builder-target-kcal").value = String(state.builder.targetKcal);
  $("#builder-weekends").checked = state.builder.includeWeekends;

  const todayDay = new Date().getDate();
  const todayPos = state.builder.days.findIndex((d) => d.gun_no === todayDay);
  state.builder.selectedIdx = todayPos >= 0 ? todayPos : 0;

  renderBuilderAll();
}

function regenerateBuilderCalendar() {
  const preserve = {};
  state.builder.days.forEach((d) => {
    if (d.yemekler.length > 0) preserve[d.gun_no] = d.yemekler;
  });
  state.builder.month = parseInt($("#builder-month").value, 10) || 0;
  state.builder.year = parseInt($("#builder-year").value, 10) || new Date().getFullYear();
  state.builder.includeWeekends = $("#builder-weekends").checked;
  state.builder.title = defaultBuilderTitle(state.builder.month, state.builder.year);
  $("#builder-title").value = state.builder.title;
  state.builder.days = buildMonthDays(state.builder.month, state.builder.year, state.builder.includeWeekends, preserve);
  state.builder.selectedIdx = Math.min(state.builder.selectedIdx, Math.max(0, state.builder.days.length - 1));
  saveBuilderDraft();
  renderBuilderAll();
}

function pickBalancedMenuForDay(usedRecently, targetKcal) {
  const corbalar = state.dictionary.filter((x) => x.kategori === "CORBA");
  const analar = state.dictionary.filter((x) => x.kategori === "ANA");
  const yardimcilar = state.dictionary.filter((x) => x.kategori === "YARDIMCI");
  if (state.dictionary.length === 0) return [];

  const pickOne = (pool, excludeSet) => {
    if (pool.length === 0) return null;
    const fresh = pool.filter((x) => !excludeSet.has(x.norm_ad));
    const src = fresh.length > 0 ? fresh : pool;
    return src[Math.floor(Math.random() * src.length)];
  };

  const chosen = [];
  const dayUsed = new Set(usedRecently);
  const c = pickOne(corbalar, dayUsed);
  if (c) { chosen.push(c); dayUsed.add(c.norm_ad); }
  const a = pickOne(analar, dayUsed);
  if (a) { chosen.push(a); dayUsed.add(a.norm_ad); }

  let sum = chosen.reduce((acc, x) => acc + x.kalori, 0);
  const y1 = pickOne(yardimcilar, dayUsed);
  if (y1) { chosen.push(y1); dayUsed.add(y1.norm_ad); sum += y1.kalori; }

  // Hedef kaloriye yaklasmak icin 2. yardimci sec
  const rem = targetKcal - sum;
  if (yardimcilar.length > 1 && rem > 45) {
    const cands = yardimcilar.filter((x) => !dayUsed.has(x.norm_ad));
    if (cands.length > 0) {
      cands.sort((p, q) => Math.abs(p.kalori - rem) - Math.abs(q.kalori - rem));
      const topPool = cands.slice(0, Math.min(5, cands.length));
      const y2 = topPool[Math.floor(Math.random() * topPool.length)];
      chosen.push(y2);
    }
  }

  return chosen.map((x) => ({ ad: x.ad, kalori: x.kalori, kategori: x.kategori, durum: "eslesti" }));
}

function autoFillBuilderMonth() {
  if (state.dictionary.length < 4) {
    showToast("Otomatik menü için sözlükte yeterli yemek yok.");
    return;
  }
  const target = parseInt($("#builder-target-kcal").value, 10) || 650;
  state.builder.targetKcal = target;
  let prevSet = new Set();
  state.builder.days.forEach((day) => {
    day.yemekler = pickBalancedMenuForDay(prevSet, target);
    prevSet = new Set(day.yemekler.map((y) => y.ad.toLowerCase()));
  });
  saveBuilderDraft();
  renderBuilderAll();
  showToast(`${state.builder.days.length} günlük dengeli menü otomatik oluşturuldu!`);
}

function renderBuilderAll() {
  const days = state.builder.days;
  let filled = 0, totalDishes = 0, totalKcal = 0;
  days.forEach((d) => {
    if (d.yemekler.length > 0) {
      filled++;
      totalDishes += d.yemekler.length;
      totalKcal += d.yemekler.reduce((s, y) => s + y.kalori, 0);
    }
  });
  $("#builder-filled-days").textContent = `${filled} / ${days.length}`;
  $("#builder-total-dishes").textContent = String(totalDishes);
  $("#builder-avg-kcal").textContent = filled > 0 ? `${Math.round(totalKcal / filled)} kcal` : "0 kcal";

  const gridEl = $("#builder-day-grid");
  gridEl.innerHTML = days
    .map((d, idx) => {
      const sum = d.yemekler.reduce((s, y) => s + y.kalori, 0);
      return `
        <button class="builder-day-chip${idx === state.builder.selectedIdx ? " active" : ""}" data-bday="${idx}" type="button">
          <span class="builder-day-chip-top">${escapeHtml(d.shortLabel)}</span>
          <span class="builder-day-chip-cal${sum === 0 ? " empty" : ""}">${sum > 0 ? `${sum} kcal (${d.yemekler.length})` : "Boş"}</span>
        </button>
      `;
    })
    .join("");
  gridEl.querySelectorAll("[data-bday]").forEach((btn) => {
    btn.addEventListener("click", () => {
      state.builder.selectedIdx = parseInt(btn.dataset.bday, 10) || 0;
      renderBuilderAll();
    });
  });

  renderBuilderActiveDay();
  renderBuilderPicker();
  syncMacToolbar();
}

function renderBuilderActiveDay() {
  const day = state.builder.days[state.builder.selectedIdx];
  if (!day) return;
  const sum = day.yemekler.reduce((s, y) => s + y.kalori, 0);
  $("#builder-active-date").textContent = day.tarih;
  $("#builder-active-meta").textContent = `${day.yemekler.length} yemek • Günlük toplam: ${sum} kcal`;

  const box = $("#builder-day-dishes");
  if (day.yemekler.length === 0) {
    box.innerHTML = `<div class="builder-empty-day">Bu gün için henüz yemek eklenmedi. Sağdaki sözlükten tıklayarak ekleyebilir veya <strong>Bu Günü Öner</strong> butonunu kullanabilirsiniz.</div>`;
    return;
  }
  box.innerHTML = day.yemekler
    .map(
      (y, i) => `
      <div class="builder-dish-row">
        <div class="builder-dish-info">
          <span class="daily-dish-idx">${String(i + 1).padStart(2, "0")}</span>
          <strong>${escapeHtml(y.ad)}</strong>
        </div>
        <div class="builder-dish-right">
          ${catBadge(y.kategori)}
          <span class="dict-cal">${y.kalori} kcal</span>
          <button class="btn btn-danger-ghost btn-sm" data-bremove="${i}" type="button" title="Kaldır">✕</button>
        </div>
      </div>`
    )
    .join("");

  box.querySelectorAll("[data-bremove]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const idx = parseInt(btn.dataset.bremove, 10);
      day.yemekler.splice(idx, 1);
      saveBuilderDraft();
      renderBuilderAll();
    });
  });
}

function renderBuilderPicker() {
  const listEl = $("#builder-picker-list");
  if (!listEl) return;
  const q = ($("#builder-search").value || "").toLowerCase().trim();
  const filtered = state.dictionary.filter((item) => {
    if (state.builder.catFilter !== "ALL" && item.kategori !== state.builder.catFilter) return false;
    if (q && !item.ad.toLowerCase().includes(q) && !item.norm_ad.includes(q)) return false;
    return true;
  });

  listEl.innerHTML = filtered
    .slice(0, 120)
    .map(
      (item) => `
      <div class="builder-pick-row">
        <div>
          <div class="builder-pick-name">${escapeHtml(item.ad)}</div>
          <div class="builder-pick-meta">${catBadge(item.kategori)} <span>${item.kalori} kcal</span></div>
        </div>
        <button class="btn btn-secondary btn-sm" data-bpick="${escapeHtml(item.norm_ad)}" type="button">+ Ekle</button>
      </div>`
    )
    .join("");

  listEl.querySelectorAll("[data-bpick]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const item = state.dictionary.find((x) => x.norm_ad === btn.dataset.bpick);
      const day = state.builder.days[state.builder.selectedIdx];
      if (!item || !day) return;
      day.yemekler.push({ ad: item.ad, kalori: item.kalori, kategori: item.kategori, durum: "eslesti" });
      saveBuilderDraft();
      renderBuilderAll();
    });
  });
}

function buildBuilderExportPackage() {
  const title = ($("#builder-title").value || defaultBuilderTitle(state.builder.month, state.builder.year)).trim();
  const nonEmpty = state.builder.days.filter((d) => d.yemekler.length > 0);
  if (nonEmpty.length === 0) return null;

  const colsPerWeek = state.builder.includeWeekends ? 7 : 5;
  const grid = [];
  const detaylar = [];
  const bannerRow = [title].concat(Array(colsPerWeek - 1).fill(""));
  grid.push(bannerRow);
  detaylar.push([{ tip: "baslik", metin: title }].concat(Array(colsPerWeek - 1).fill({ tip: "bos", metin: "" })));

  for (let start = 0; start < nonEmpty.length; start += colsPerWeek) {
    const chunk = nonEmpty.slice(start, start + colsPerWeek);
    const maxDishes = Math.max(1, ...chunk.map((d) => d.yemekler.length));
    const dateRow = [];
    const dateMeta = [];
    for (let c = 0; c < colsPerWeek; c++) {
      if (chunk[c]) {
        dateRow.push(chunk[c].tarih);
        dateMeta.push({ tip: "tarih", metin: chunk[c].tarih });
      } else {
        dateRow.push("");
        dateMeta.push({ tip: "bos", metin: "" });
      }
    }
    grid.push(dateRow);
    detaylar.push(dateMeta);

    for (let r = 0; r < maxDishes; r++) {
      const row = [];
      const meta = [];
      for (let c = 0; c < colsPerWeek; c++) {
        const dish = chunk[c] && chunk[c].yemekler[r];
        if (dish) {
          const text = `${dish.ad} (${dish.kalori} kcal)`;
          row.push(text);
          meta.push({
            tip: "eslesti",
            metin: text,
            orijinal: dish.ad,
            eslesen: dish.ad,
            kalori: dish.kalori,
            tur: "Olusturuldu",
            guven: 100,
          });
        } else {
          row.push("");
          meta.push({ tip: "bos", metin: "" });
        }
      }
      grid.push(row);
      detaylar.push(meta);
    }
  }

  let totalMatched = 0;
  const gunler = nonEmpty.map((d) => {
    const toplam = d.yemekler.reduce((s, y) => s + y.kalori, 0);
    totalMatched += d.yemekler.length;
    return {
      tarih: d.tarih,
      gun_no: d.gun_no,
      ay: d.ay,
      yil: d.yil,
      toplam_kalori: toplam,
      yemek_sayisi: d.yemekler.length,
      ortalama: Math.round(toplam / d.yemekler.length),
      yemekler: d.yemekler.map((y) => ({ ...y })),
    };
  });

  const slug = `${TR_MONTHS[state.builder.month].toLowerCase()}_${state.builder.year}_menu`;
  return {
    title,
    slug,
    result: {
      sheet_name: title,
      grid,
      detaylar,
      istatistik: {
        tam: totalMatched,
        kisaltma: 0,
        kelime: 0,
        benzerlik: 0,
        zaten_kalorili: 0,
        toplam_eslesen: totalMatched,
        bulunamayan: 0,
        inceleme: 0,
      },
      bulunamayanlar: [],
      inceleme_onerileri: [],
      gunler,
    },
  };
}

function applyBuilderToSystem() {
  const pkg = buildBuilderExportPackage();
  if (!pkg) {
    showToast("Önce en az bir güne yemek ekleyin veya 'Otomatik Aylık Doldur' butonuna basın.");
    return;
  }
  state.fileName = `${pkg.slug}.xlsx`;
  state.sheetName = pkg.title;
  state.lastResult = pkg.result;
  state.researchedItems = [];
  renderResult(pkg.result);
  renderDailyMenu(pkg.result, true);
  renderReport(pkg.result);
  applyPlatform(state.platformPref);
  switchView("daily");
  showToast("Oluşturulan menü Günlük Liste, Önizleme ve Özet ekranlarına aktarıldı!");
}

async function exportBuilderFile(format) {
  const pkg = buildBuilderExportPackage();
  if (!pkg) {
    showToast("Dışa aktarmak için önce en az bir güne yemek ekleyin.");
    return;
  }
  const suggested = `${pkg.slug}_kalorili.${format}`;
  const res = await fetch(`/api/export/${format}`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ grid: pkg.result.grid, sheet_name: pkg.title, filename: suggested }),
  });
  if (!res.ok) {
    showToast("Menü dışa aktarılamadı.");
    return;
  }
  const ctype = res.headers.get("Content-Type") || "";
  if (ctype.includes("application/json")) {
    const info = await res.json();
    if (info.saved_path) showToast("Kaydedildi: " + info.saved_path);
    return;
  }
  const blob = await res.blob();
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = suggested;
  document.body.appendChild(a);
  a.click();
  a.remove();
  URL.revokeObjectURL(url);
  showToast("İndirildi: " + suggested);
}

$("#builder-month").addEventListener("change", regenerateBuilderCalendar);
$("#builder-year").addEventListener("change", regenerateBuilderCalendar);
$("#builder-weekends").addEventListener("change", regenerateBuilderCalendar);
$("#builder-title").addEventListener("input", (e) => {
  state.builder.title = e.target.value;
  saveBuilderDraft();
});
$("#builder-target-kcal").addEventListener("change", (e) => {
  state.builder.targetKcal = parseInt(e.target.value, 10) || 650;
  saveBuilderDraft();
});
$("#btn-builder-auto").addEventListener("click", autoFillBuilderMonth);
$("#mac-btn-builder-auto").addEventListener("click", autoFillBuilderMonth);
$("#btn-builder-clear").addEventListener("click", () => {
  state.builder.days.forEach((d) => { d.yemekler = []; });
  saveBuilderDraft();
  renderBuilderAll();
  showToast("Aylık menü taslağı temizlendi.");
});
$("#btn-builder-fill-day").addEventListener("click", () => {
  const day = state.builder.days[state.builder.selectedIdx];
  if (!day) return;
  const target = parseInt($("#builder-target-kcal").value, 10) || 650;
  day.yemekler = pickBalancedMenuForDay(new Set(), target);
  saveBuilderDraft();
  renderBuilderAll();
});
$("#btn-builder-clear-day").addEventListener("click", () => {
  const day = state.builder.days[state.builder.selectedIdx];
  if (!day) return;
  day.yemekler = [];
  saveBuilderDraft();
  renderBuilderAll();
});
$("#builder-search").addEventListener("input", renderBuilderPicker);
$$("#builder-cat-filters .pill-btn").forEach((btn) => {
  btn.addEventListener("click", () => {
    $$("#builder-cat-filters .pill-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    state.builder.catFilter = btn.dataset.bcat;
    renderBuilderPicker();
  });
});
$("#builder-custom-form").addEventListener("submit", async (e) => {
  e.preventDefault();
  const input = $("#builder-custom-name");
  const rawName = input.value.trim();
  const day = state.builder.days[state.builder.selectedIdx];
  if (rawName.length < 2 || !day) return;

  const existing = state.dictionary.find((x) => x.ad.toLowerCase() === rawName.toLowerCase());
  if (existing) {
    day.yemekler.push({ ad: existing.ad, kalori: existing.kalori, kategori: existing.kategori, durum: "eslesti" });
    input.value = "";
    saveBuilderDraft();
    renderBuilderAll();
    return;
  }

  const btn = $("#btn-builder-custom-add");
  btn.disabled = true;
  btn.textContent = "Araştırılıyor...";
  try {
    const res = await fetch("/api/research", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ dishes: [rawName], online: true, save: true }),
    });
    const data = await res.json();
    const found = data.results && data.results[0];
    if (found) {
      day.yemekler.push({ ad: found.ad, kalori: found.kalori, kategori: found.kategori, durum: "eslesti" });
      input.value = "";
      await loadDictionary();
      saveBuilderDraft();
      renderBuilderAll();
      showToast(`'${found.ad}' (${found.kalori} kcal • ${found.kaynak}) araştırılıp eklendi!`);
    }
  } catch (err) {
    showToast("Yemek araştırılamadı: " + err.message);
  } finally {
    btn.disabled = false;
    btn.textContent = "+ Araştır & Ekle";
  }
});
$("#btn-builder-apply").addEventListener("click", applyBuilderToSystem);
$("#mac-btn-builder-apply").addEventListener("click", applyBuilderToSystem);
$("#btn-builder-xlsx").addEventListener("click", () => exportBuilderFile("xlsx"));
$("#mac-btn-builder-xlsx").addEventListener("click", () => exportBuilderFile("xlsx"));
$("#btn-builder-csv").addEventListener("click", () => exportBuilderFile("csv"));

/* Baslangic */
async function loadAiStatus() {
  try {
    const res = await fetch("/api/ai-status");
    if (!res.ok) return;
    const data = await res.json();
    const el = $("#settings-ai-status");
    if (el && data.mode) el.textContent = data.mode;
  } catch (_) {}
}

initTodayBadges();
initBuilder();
loadDictionary();
loadAiStatus();
