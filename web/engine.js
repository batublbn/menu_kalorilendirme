/* Menu Kalori - Tarayici ici cevrimdisi eslestirme, CSV ve Excel (.xlsx) motoru */
(function () {
  const STORAGE_KEY = "menukalori_sozluk_v1";

  const ABBR = {
    sosl: "soslu", yog: "yogurtlu", suc: "sucuklu", kiy: "kiymali",
    zeyt: "zeytinyagli", zey: "zeytinyagli", tav: "tavuk", fir: "firin",
    izg: "izgara", pat: "patates", seb: "sebzeli", mant: "mantarli",
    kas: "kasarli", terb: "terbiyeli", krem: "kremali", dom: "domates",
    merc: "mercimek", fas: "fasulye", pil: "pilavi", cor: "corbasi", mak: "makarna",
  };

  const SKIP_WORDS = [
    "pazartesi", "sali", "carsamba", "persembe", "cuma", "cumartesi", "pazar",
    "ocak", "subat", "mart", "nisan", "mayis", "haziran",
    "temmuz", "agustos", "eylul", "ekim", "kasim", "aralik",
    "tarih", "gunler", "yemek listesi", "yemek menusu", "aylik menu",
    "ogle yemegi", "aksam yemegi", "kahvalti", "kalori", "toplam",
  ];

  const DATE_RE = /\d{1,2}[./]\d{2}[./]\d{4}/;
  const KCAL_RE = /(\d+)\s*kcal/i;

  function cleanSpaces(s) {
    return String(s || "").replace(/\s+/g, " ").trim();
  }

  function normalizeText(s) {
    if (!s) return "";
    const trMap = {
      "Ç": "c", "ç": "c", "Ö": "o", "ö": "o", "Ü": "u", "ü": "u",
      "Ğ": "g", "ğ": "g", "İ": "i", "I": "i", "ı": "i", "Ş": "s", "ş": "s",
      "Â": "a", "â": "a", "Î": "i", "î": "i", "Û": "u", "û": "u",
    };
    let out = String(s).normalize("NFC").replace(/[ÇçÖöÜüĞğİIıŞşÂâÎîÛû]/g, (c) => trMap[c] || c);
    out = out.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "");
    return out.replace(/[^a-z0-9]+/g, " ").trim();
  }

  function expandAbbr(norm) {
    return norm ? norm.split(" ").map((t) => ABBR[t] || t).join(" ") : "";
  }

  function hasCalorie(s) {
    return KCAL_RE.test(String(s || ""));
  }

  function extractCalorie(s) {
    const m = KCAL_RE.exec(String(s || ""));
    return m ? parseInt(m[1], 10) : 0;
  }

  function isHeaderOrDate(s) {
    if (!s) return true;
    const str = String(s);
    const letters = (str.match(/[A-Za-zÇçÖöÜüĞğİıŞş]/g) || []).length;
    const digits = (str.match(/\d/g) || []).length;
    const seps = (str.match(/[./-]/g) || []).length;
    if (letters < 3) return true;
    if (digits >= 2 && (seps >= 1 || digits >= letters)) return true;
    const norm = normalizeText(str);
    if (norm.length < 3) return true;
    return SKIP_WORDS.some((w) => norm.includes(w));
  }

  function editDistance(a, b) {
    a = a.slice(0, 120);
    b = b.slice(0, 120);
    const m = a.length, n = b.length;
    if (!m) return n;
    if (!n) return m;
    let prev = Array.from({ length: n + 1 }, (_, i) => i);
    for (let i = 1; i <= m; i++) {
      const curr = [i];
      for (let j = 1; j <= n; j++) {
        const cost = a[i - 1] === b[j - 1] ? 0 : 1;
        curr[j] = Math.min(prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost);
      }
      prev = curr;
    }
    return prev[n];
  }

  function matchDish(dict, cell) {
    const hNorm = normalizeText(cell);
    if (hNorm.length < 3) return { bulundu: false };

    for (const y of dict) {
      if (hNorm === y.norm_ad) {
        return { bulundu: true, kalori: y.kalori, kategori: y.kategori, tur: "Tam", guven: 1.0, eslesen_ad: y.ad };
      }
    }

    for (const y of dict) {
      const idx = y.ad.indexOf("/");
      if (idx > 0) {
        const primary = normalizeText(y.ad.slice(0, idx));
        if (primary && hNorm === primary) {
          return { bulundu: true, kalori: y.kalori, kategori: y.kategori, tur: "Tam", guven: 0.98, eslesen_ad: y.ad };
        }
      }
    }

    const hOpen = expandAbbr(hNorm);
    if (hOpen !== hNorm) {
      for (const y of dict) {
        if (hOpen === y.norm_ad) {
          return { bulundu: true, kalori: y.kalori, kategori: y.kategori, tur: "Kisaltma", guven: 0.96, eslesen_ad: y.ad };
        }
      }
    }

    const inSoup = hOpen.includes("corba");
    const hTok = hOpen.split(" ");
    let best = null, bestScore = 0, bestDiff = 999;

    for (const y of dict) {
      const candSoup = y.kategori === "CORBA" || y.norm_ad.includes("corba");
      if (inSoup !== candSoup) continue;
      const mTok = y.norm_ad.split(" ");
      let common = 0;
      for (const t of hTok) if (mTok.includes(t)) common++;
      if (!common) continue;

      if (hTok.length === 1) {
        if (common === 1 && mTok.length === 2) {
          const other = mTok[0] === hTok[0] ? mTok[1] : mTok[0];
          if (other === "yemegi" || other === "genel") {
            const sc = 0.9;
            if (sc > bestScore) {
              bestScore = sc; best = y; bestDiff = editDistance(hOpen, y.norm_ad);
            }
          }
        }
        continue;
      }

      const jaccard = common / (hTok.length + mTok.length - common);
      if (common >= 2 && jaccard >= 0.6) {
        const diff = editDistance(hOpen, y.norm_ad);
        if (jaccard > bestScore + 1e-6 || (jaccard >= bestScore - 1e-6 && diff < bestDiff)) {
          bestScore = jaccard; best = y; bestDiff = diff;
        }
      }
    }

    if (best) {
      return { bulundu: true, kalori: best.kalori, kategori: best.kategori, tur: "Kelime", guven: bestScore, eslesen_ad: best.ad };
    }

    if (hOpen.length >= 5) {
      let bestLev = null, minDist = 999;
      for (const y of dict) {
        const candSoup = y.kategori === "CORBA" || y.norm_ad.includes("corba");
        if (inSoup !== candSoup) continue;
        const maxLen = Math.max(hOpen.length, y.norm_ad.length);
        const limit = maxLen >= 8 ? 2 : 1;
        if (Math.abs(hOpen.length - y.norm_ad.length) > limit) continue;
        const d = editDistance(hOpen, y.norm_ad);
        if (d <= limit && d / maxLen <= 0.22 && d < minDist) {
          minDist = d; bestLev = y;
        }
      }
      if (bestLev) {
        const maxLen = Math.max(hOpen.length, bestLev.norm_ad.length);
        return { bulundu: true, kalori: bestLev.kalori, kategori: bestLev.kategori, tur: "Benzerlik", guven: 1 - minDist / maxLen, eslesen_ad: bestLev.ad };
      }
    }

    return { bulundu: false };
  }

  function isDateRow(row) {
    let n = 0;
    for (const c of row) if (DATE_RE.test(c || "")) n++;
    return n >= 2;
  }

  function processGrid(dict, grid, standardize, threshold) {
    const outGrid = [], detaylar = [], bulunamayanlar = [], inceleme = [];
    const ist = { tam: 0, kisaltma: 0, kelime: 0, benzerlik: 0, zaten_kalorili: 0, toplam_eslesen: 0, bulunamayan: 0, inceleme: 0 };
    const gunler = [];
    let aktifGun = {};

    function parseDateParts(str) {
      const m = String(str || "").match(/(\d{1,2})[./-](\d{1,2})(?:[./-](\d{2,4}))?/);
      if (!m) return { gun_no: null, ay: null, yil: null };
      const gun = parseInt(m[1], 10);
      const ay = parseInt(m[2], 10);
      let yil = m[3] ? parseInt(m[3], 10) : null;
      if (yil !== null && yil < 100) yil += 2000;
      return {
        gun_no: gun >= 1 && gun <= 31 ? gun : null,
        ay: ay >= 1 && ay <= 12 ? ay : null,
        yil,
      };
    }

    grid.forEach((row, rIdx) => {
      const dateRow = isDateRow(row);
      if (dateRow) {
        aktifGun = {};
        row.forEach((c, cIdx) => {
          const t = cleanSpaces(c);
          if (t) {
            aktifGun[cIdx] = gunler.length;
            const dp = parseDateParts(t);
            gunler.push({
              tarih: t,
              gun_no: dp.gun_no,
              ay: dp.ay,
              yil: dp.yil,
              toplam_kalori: 0,
              yemek_sayisi: 0,
              yemekler: [],
            });
          }
        });
      }

      const outRow = [], metaRow = [];
      row.forEach((rawCell, cIdx) => {
        const temiz = cleanSpaces(rawCell);
        if (!temiz) {
          outRow.push(""); metaRow.push({ tip: "bos", metin: "" }); return;
        }
        if (dateRow) {
          outRow.push(temiz); metaRow.push({ tip: "tarih", metin: temiz }); return;
        }
        if (hasCalorie(temiz)) {
          const kal = extractCalorie(temiz);
          ist.zaten_kalorili++;
          if (kal > 0 && aktifGun[cIdx] !== undefined) {
            const safAd = temiz.replace(/\s*\(\s*\d+\s*kcal\s*\)\s*$/i, "").trim() || temiz;
            gunler[aktifGun[cIdx]].toplam_kalori += kal;
            gunler[aktifGun[cIdx]].yemek_sayisi++;
            gunler[aktifGun[cIdx]].yemekler.push({ ad: safAd, kalori: kal, kategori: "ANA", durum: "zaten" });
          }
          outRow.push(temiz); metaRow.push({ tip: "zaten", metin: temiz, kalori: kal }); return;
        }
        if (isHeaderOrDate(temiz)) {
          outRow.push(temiz); metaRow.push({ tip: "baslik", metin: temiz }); return;
        }

        const res = matchDish(dict, temiz);
        if (res.bulundu) {
          const ad = res.tur === "Tam" || !standardize ? temiz : res.eslesen_ad;
          const metin = `${ad} (${res.kalori} kcal)`;
          outRow.push(metin);
          if (res.tur === "Tam") ist.tam++;
          else if (res.tur === "Kisaltma") ist.kisaltma++;
          else if (res.tur === "Kelime") ist.kelime++;
          else ist.benzerlik++;
          ist.toplam_eslesen++;

          const lowConf = res.guven < threshold;
          if (lowConf) {
            ist.inceleme++;
            inceleme.push({
              satir: rIdx + 1, sutun: cIdx + 1, orijinal: temiz,
              eslesen: res.eslesen_ad, kalori: res.kalori, tur: res.tur, guven: Math.round(res.guven * 100),
            });
          }
          if (aktifGun[cIdx] !== undefined) {
            gunler[aktifGun[cIdx]].toplam_kalori += res.kalori;
            gunler[aktifGun[cIdx]].yemek_sayisi++;
            gunler[aktifGun[cIdx]].yemekler.push({
              ad, kalori: res.kalori, kategori: res.kategori, durum: lowConf ? "inceleme" : "eslesti",
            });
          }
          metaRow.push({
            tip: lowConf ? "inceleme" : "eslesti", metin, orijinal: temiz,
            eslesen: res.eslesen_ad, kalori: res.kalori, tur: res.tur, guven: Math.round(res.guven * 100),
          });
        } else {
          outRow.push(temiz);
          ist.bulunamayan++;
          if (!bulunamayanlar.includes(temiz)) bulunamayanlar.push(temiz);
          if (aktifGun[cIdx] !== undefined) {
            gunler[aktifGun[cIdx]].yemekler.push({ ad: temiz, kalori: 0, kategori: "DIGER", durum: "bulunamadi" });
          }
          metaRow.push({ tip: "bulunamadi", metin: temiz, orijinal: temiz });
        }
      });
      outGrid.push(outRow);
      detaylar.push(metaRow);
    });

    const gunlerOzet = gunler
      .filter((g) => g.yemek_sayisi > 0)
      .map((g) => ({ ...g, ortalama: Math.round(g.toplam_kalori / g.yemek_sayisi) }));

    return { grid: outGrid, detaylar, istatistik: ist, bulunamayanlar, inceleme_onerileri: inceleme, gunler: gunlerOzet };
  }

  /* CSV Okuma / Yazma */
  function parseCsvText(text) {
    const clean = text.replace(/^\uFEFF/, "");
    const sample = clean.split(/\r?\n/).slice(0, 10).join("\n");
    const delim = (sample.match(/,/g) || []).length > (sample.match(/;/g) || []).length ? "," : ";";
    const rows = [];
    for (const line of clean.split(/\r?\n/)) {
      if (line === "" && rows.length > 0) continue;
      const cells = [];
      let i = 0, cur = "", inQ = false;
      while (i < line.length) {
        const ch = line[i];
        if (inQ) {
          if (ch === '"' && line[i + 1] === '"') { cur += '"'; i += 2; continue; }
          if (ch === '"') { inQ = false; i++; continue; }
          cur += ch; i++;
        } else {
          if (ch === '"' && cur === "") { inQ = true; i++; continue; }
          if (ch === delim) { cells.push(cur); cur = ""; i++; continue; }
          cur += ch; i++;
        }
      }
      cells.push(cur);
      rows.push(cells);
    }
    const maxCols = Math.max(1, ...rows.map((r) => r.length));
    return rows.map((r) => (r.length < maxCols ? r.concat(Array(maxCols - r.length).fill("")) : r));
  }

  function buildCsvBlob(grid) {
    const lines = grid.map((row) =>
      row.map((c) => {
        const s = String(c || "");
        return /[;"\r\n]/.test(s) ? `"${s.replace(/"/g, '""')}"` : s;
      }).join(";")
    );
    return new Blob(["\uFEFF" + lines.join("\r\n")], { type: "text/csv;charset=utf-8" });
  }

  /* Tarayici yerel DecompressionStream ile .xlsx okuma */
  async function unzipEntries(buf) {
    const bytes = new Uint8Array(buf);
    const dv = new DataView(buf);
    let eocd = -1;
    for (let i = bytes.length - 22; i >= Math.max(0, bytes.length - 65557); i--) {
      if (dv.getUint32(i, true) === 0x06054b50) { eocd = i; break; }
    }
    if (eocd < 0) throw new Error("Gecersiz .xlsx dosyasi");
    const count = dv.getUint16(eocd + 10, true);
    let pos = dv.getUint32(eocd + 16, true);
    const dec = new TextDecoder("utf-8");
    const entries = {};

    for (let k = 0; k < count; k++) {
      const method = dv.getUint16(pos + 10, true);
      const compSize = dv.getUint32(pos + 20, true);
      const nameLen = dv.getUint16(pos + 28, true);
      const extraLen = dv.getUint16(pos + 30, true);
      const commLen = dv.getUint16(pos + 32, true);
      const localOff = dv.getUint32(pos + 42, true);
      const name = dec.decode(bytes.subarray(pos + 46, pos + 46 + nameLen));
      pos += 46 + nameLen + extraLen + commLen;

      const lNameLen = dv.getUint16(localOff + 26, true);
      const lExtraLen = dv.getUint16(localOff + 28, true);
      const dataStart = localOff + 30 + lNameLen + lExtraLen;
      const slice = bytes.subarray(dataStart, dataStart + compSize);

      if (method === 0) {
        entries[name] = dec.decode(slice);
      } else if (method === 8) {
        const ds = new DecompressionStream("deflate-raw");
        const stream = new Blob([slice]).stream().pipeThrough(ds);
        entries[name] = await new Response(stream).text();
      }
    }
    return entries;
  }

  function colLettersToIdx(str) {
    let n = 0;
    for (const ch of str) n = n * 26 + (ch.charCodeAt(0) - 64);
    return n - 1;
  }

  function idxToCol(idx) {
    let s = "", n = idx + 1;
    while (n > 0) {
      const rem = (n - 1) % 26;
      s = String.fromCharCode(65 + rem) + s;
      n = Math.floor((n - 1) / 26);
    }
    return s;
  }

  async function parseXlsxBuffer(buf) {
    const files = await unzipEntries(buf);
    const parser = new DOMParser();
    let sheetName = "MENU";

    if (files["xl/workbook.xml"]) {
      const wb = parser.parseFromString(files["xl/workbook.xml"], "application/xml");
      const sh = wb.getElementsByTagName("sheet")[0];
      if (sh && sh.getAttribute("name")) sheetName = sh.getAttribute("name");
    }

    const shared = [];
    if (files["xl/sharedStrings.xml"]) {
      const ss = parser.parseFromString(files["xl/sharedStrings.xml"], "application/xml");
      for (const si of Array.from(ss.getElementsByTagName("si"))) {
        const ts = Array.from(si.getElementsByTagName("t")).map((t) => t.textContent || "");
        shared.push(ts.join(""));
      }
    }

    const sheetKey = files["xl/worksheets/sheet1.xml"]
      ? "xl/worksheets/sheet1.xml"
      : Object.keys(files).sort().find((k) => k.startsWith("xl/worksheets/sheet") && k.endsWith(".xml"));
    if (!sheetKey) throw new Error("Calisma sayfasi bulunamadi");

    const doc = parser.parseFromString(files[sheetKey], "application/xml");
    const rowMap = new Map();
    let maxRow = 0, maxCol = 0;

    for (const rEl of Array.from(doc.getElementsByTagName("row"))) {
      const rNum = parseInt(rEl.getAttribute("r") || String(maxRow + 1), 10);
      maxRow = Math.max(maxRow, rNum);
      let cursor = 0;
      const map = new Map();
      for (const cEl of Array.from(rEl.getElementsByTagName("c"))) {
        const ref = cEl.getAttribute("r") || "";
        const letters = ref.replace(/[^A-Za-z]/g, "");
        const cIdx = letters ? colLettersToIdx(letters.toUpperCase()) : cursor;
        cursor = cIdx + 1;
        maxCol = Math.max(maxCol, cIdx + 1);

        const type = cEl.getAttribute("t") || "";
        let val = "";
        if (type === "s") {
          const v = cEl.getElementsByTagName("v")[0];
          if (v) val = shared[parseInt(v.textContent || "0", 10)] || "";
        } else if (type === "inlineStr") {
          val = Array.from(cEl.getElementsByTagName("t")).map((t) => t.textContent || "").join("");
        } else {
          const v = cEl.getElementsByTagName("v")[0];
          if (v) val = v.textContent || "";
        }
        map.set(cIdx, val);
      }
      rowMap.set(rNum, map);
    }

    const grid = [];
    let started = false;
    for (let r = 1; r <= maxRow; r++) {
      const map = rowMap.get(r) || new Map();
      const cells = Array.from({ length: maxCol }, (_, c) => map.get(c) || "");
      if (!started && cells.every((x) => !x.trim())) continue;
      started = true;
      grid.push(cells);
    }
    return { sheetName, grid };
  }

  /* Depolamali (stored) ZIP paketi ile saf tarayici .xlsx olusturma */
  function crc32(bytes) {
    let crc = 0xffffffff;
    for (let i = 0; i < bytes.length; i++) {
      crc ^= bytes[i];
      for (let b = 0; b < 8; b++) {
        crc = (crc >>> 1) ^ (crc & 1 ? 0xedb88320 : 0);
      }
    }
    return (crc ^ 0xffffffff) >>> 0;
  }

  function makeStoredZip(fileMap) {
    const enc = new TextEncoder();
    const localParts = [], centralParts = [];
    let offset = 0;

    for (const [name, text] of Object.entries(fileMap)) {
      const nameB = enc.encode(name);
      const dataB = enc.encode(text);
      const crc = crc32(dataB);

      const lh = new Uint8Array(30 + nameB.length);
      const ldv = new DataView(lh.buffer);
      ldv.setUint32(0, 0x04034b50, true);
      ldv.setUint16(4, 20, true);
      ldv.setUint32(14, crc, true);
      ldv.setUint32(18, dataB.length, true);
      ldv.setUint32(22, dataB.length, true);
      ldv.setUint16(26, nameB.length, true);
      lh.set(nameB, 30);
      localParts.push(lh, dataB);

      const ch = new Uint8Array(46 + nameB.length);
      const cdv = new DataView(ch.buffer);
      cdv.setUint32(0, 0x02014b50, true);
      cdv.setUint16(4, 20, true);
      cdv.setUint16(6, 20, true);
      cdv.setUint32(16, crc, true);
      cdv.setUint32(20, dataB.length, true);
      cdv.setUint32(24, dataB.length, true);
      cdv.setUint16(28, nameB.length, true);
      cdv.setUint32(42, offset, true);
      ch.set(nameB, 46);
      centralParts.push(ch);

      offset += lh.length + dataB.length;
    }

    const centralSize = centralParts.reduce((a, b) => a + b.length, 0);
    const eocd = new Uint8Array(22);
    const edv = new DataView(eocd.buffer);
    edv.setUint32(0, 0x06054b50, true);
    edv.setUint16(8, centralParts.length, true);
    edv.setUint16(10, centralParts.length, true);
    edv.setUint32(12, centralSize, true);
    edv.setUint32(16, offset, true);

    return new Blob([...localParts, ...centralParts, eocd], {
      type: "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet",
    });
  }

  function xmlEsc(s) {
    return String(s || "").replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  }

  function buildXlsxBlob(grid, sheetName) {
    const safeSheet = String(sheetName || "MENU").replace(/[\[\]:*?/\\]/g, " ").trim().slice(0, 31) || "MENU";
    const maxCols = Math.max(1, ...grid.map((r) => r.length));
    const hasBanner = grid.length > 0 && grid[0].filter((c) => String(c).trim()).length === 1 && maxCols > 1;

    const widths = Array(maxCols).fill(18);
    grid.forEach((row, rIdx) => {
      if (rIdx === 0 && hasBanner) return;
      row.forEach((c, cIdx) => {
        const w = Math.min(38, String(c || "").trim().length + 4);
        if (w > widths[cIdx]) widths[cIdx] = w;
      });
    });

    const rowsXml = grid.map((row, rIdx) => {
      const rNum = rIdx + 1;
      const isTitle = rNum === 1 && hasBanner;
      const dRow = isDateRow(row);
      const cells = [];
      for (let c = 0; c < maxCols; c++) {
        const val = row[c] || "";
        const ref = idxToCol(c) + rNum;
        const st = isTitle && c === 0 ? 1 : dRow && val.trim() ? 2 : val.trim() ? 3 : 0;
        if (val) cells.push(`<c r="${ref}" t="inlineStr" s="${st}"><is><t>${xmlEsc(val)}</t></is></c>`);
        else if (st) cells.push(`<c r="${ref}" s="${st}"/>`);
      }
      const ht = isTitle ? 26 : dRow ? 22 : 19;
      return `<row r="${rNum}" ht="${ht}" customHeight="1">${cells.join("")}</row>`;
    }).join("");

    const colsXml = widths.map((w, i) => `<col min="${i + 1}" max="${i + 1}" width="${w}" customWidth="1"/>`).join("");
    const mergeXml = hasBanner ? `<mergeCells count="1"><mergeCell ref="A1:${idxToCol(maxCols - 1)}1"/></mergeCells>` : "";

    const ns = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
    const relNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    const pkgRel = "http://schemas.openxmlformats.org/package/2006/relationships";

    return makeStoredZip({
      "[Content_Types].xml":
        `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` +
        `<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">` +
        `<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>` +
        `<Default Extension="xml" ContentType="application/xml"/>` +
        `<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>` +
        `<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>` +
        `<Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/>` +
        `</Types>`,
      "_rels/.rels":
        `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` +
        `<Relationships xmlns="${pkgRel}">` +
        `<Relationship Id="rId1" Type="${relNs}/officeDocument" Target="xl/workbook.xml"/>` +
        `</Relationships>`,
      "xl/workbook.xml":
        `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` +
        `<workbook xmlns="${ns}" xmlns:r="${relNs}"><sheets><sheet name="${xmlEsc(safeSheet)}" sheetId="1" r:id="rId1"/></sheets></workbook>`,
      "xl/_rels/workbook.xml.rels":
        `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` +
        `<Relationships xmlns="${pkgRel}">` +
        `<Relationship Id="rId1" Type="${relNs}/worksheet" Target="worksheets/sheet1.xml"/>` +
        `<Relationship Id="rId2" Type="${relNs}/styles" Target="styles.xml"/>` +
        `</Relationships>`,
      "xl/styles.xml":
        `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` +
        `<styleSheet xmlns="${ns}">` +
        `<fonts count="3"><font><sz val="11"/><name val="Calibri"/></font><font><b/><sz val="14"/><name val="Calibri"/></font><font><b/><sz val="11"/><name val="Calibri"/></font></fonts>` +
        `<fills count="3"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill><fill><patternFill patternType="solid"><fgColor rgb="FFB9CDE5"/><bgColor indexed="64"/></patternFill></fill></fills>` +
        `<borders count="2"><border><left/><right/><top/><bottom/><diagonal/></border><border><left style="thin"><color rgb="FFD0D7DE"/></left><right style="thin"><color rgb="FFD0D7DE"/></right><top style="thin"><color rgb="FFD0D7DE"/></top><bottom style="thin"><color rgb="FFD0D7DE"/></bottom><diagonal/></border></borders>` +
        `<cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs>` +
        `<cellXfs count="4">` +
        `<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>` +
        `<xf numFmtId="0" fontId="1" fillId="0" borderId="1" xfId="0" applyFont="1" applyBorder="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>` +
        `<xf numFmtId="0" fontId="2" fillId="2" borderId="1" xfId="0" applyFont="1" applyFill="1" applyBorder="1" applyAlignment="1"><alignment horizontal="center" vertical="center"/></xf>` +
        `<xf numFmtId="0" fontId="0" fillId="0" borderId="1" xfId="0" applyBorder="1" applyAlignment="1"><alignment vertical="center" wrapText="1"/></xf>` +
        `</cellXfs></styleSheet>`,
      "xl/worksheets/sheet1.xml":
        `<?xml version="1.0" encoding="UTF-8" standalone="yes"?>` +
        `<worksheet xmlns="${ns}"><cols>${colsXml}</cols><sheetData>${rowsXml}</sheetData>${mergeXml}</worksheet>`,
    });
  }

  /* Yerel tarayici fetch shim: app.js ayni API cagrilariyla sunucusuz calisir! */
  function loadStoredDict() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (raw) return JSON.parse(raw);
    } catch (_) {}
    return (window.__DEFAULT_MENU__ || []).map((x) => ({ ...x }));
  }

  function saveStoredDict(list) {
    try { localStorage.setItem(STORAGE_KEY, JSON.stringify(list)); } catch (_) {}
  }

  function b64ToBuf(b64) {
    const bin = atob(b64);
    const bytes = new Uint8Array(bin.length);
    for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
    return bytes.buffer;
  }

  const origFetch = window.fetch.bind(window);
  window.fetch = async function (url, opts) {
    if (typeof url !== "string" || !url.startsWith("/api/")) {
      return origFetch(url, opts);
    }
    const jsonResp = (obj, status = 200) =>
      new Response(JSON.stringify(obj), { status, headers: { "Content-Type": "application/json" } });

    const body = opts && opts.body ? JSON.parse(opts.body) : {};

    if (url === "/api/dictionary") {
      return jsonResp({ items: loadStoredDict(), path: "Tarayıcı Yerel Deposu (Çevrimdışı)" });
    }

    if (url === "/api/ai-status") {
      return jsonResp({
        active: true,
        mode: "Open Food Facts • Türkçe Vikipedi • Akıllı Tahmin (Ücretsiz)",
        ollama: "",
      });
    }

    if (url === "/api/dictionary/save") {
      const ad = cleanSpaces(body.ad);
      const norm = normalizeText(ad);
      const kalori = parseInt(body.kalori, 10);
      const kategori = body.kategori || "ANA";
      if (norm.length < 2 || !(kalori > 0 && kalori <= 1500)) {
        return jsonResp({ error: "Geçersiz yemek adı veya kalori değeri." }, 400);
      }
      const list = loadStoredDict();
      const idx = list.findIndex((x) => x.norm_ad === norm);
      if (idx >= 0) list[idx] = { ad, norm_ad: norm, kalori, kategori };
      else list.push({ ad, norm_ad: norm, kalori, kategori });
      saveStoredDict(list);
      return jsonResp({ ok: true });
    }

    if (url === "/api/dictionary/delete") {
      const list = loadStoredDict().filter((x) => x.norm_ad !== body.norm_ad);
      saveStoredDict(list);
      return jsonResp({ ok: true });
    }

    if (url === "/api/research") {
      const dishes = Array.isArray(body.dishes) ? body.dishes : [];
      const online = body.online !== false;
      const save = body.save !== false;

      const toTitleTr = (s) => {
        const t = cleanSpaces(s);
        if (!t || /[a-zçğıöşü]/.test(t)) return t;
        return t
          .split(" ")
          .map((w) => {
            const low = w.toLocaleLowerCase("tr-TR");
            return low ? low[0].toLocaleUpperCase("tr-TR") + low.slice(1) : "";
          })
          .join(" ");
      };

      const guessCategory = (name) => {
        const n = expandAbbr(normalizeText(name));
        if (/(corba|tarhana|ezogelin|yayla|yuvalama)/.test(n)) return "CORBA";
        if (/(salata|cacik|ayran|komposto|hosaf|meyve|yogurt|pilav|makarna|eriste|bulgur|borek|gozleme|pide|tatli|sutlac|kazandibi|muhallebi|revani|baklava|kadayif|helva|puding|kek|kisir|piyaz|meze|tursu|pure|coban|sogus)/.test(n)) {
          return "YARDIMCI";
        }
        return "ANA";
      };

      const boundsFor = (cat) => (cat === "CORBA" ? [35, 160] : cat === "YARDIMCI" ? [20, 420] : [70, 380]);

      const offlineEstimate = (name) => {
        const n = expandAbbr(normalizeText(name));
        const rules = [
          [/sezar salata/, 115, "YARDIMCI"],
          [/(rus salata|amerikan salata|patates salata|makarna salata)/, 135, "YARDIMCI"],
          [/(kisir|mercimek kofte|humus)/, 165, "YARDIMCI"],
          [/(piyaz|haydari|tarator)/, 115, "YARDIMCI"],
          [/(salata|coban|sogus|tursu)/, 45, "YARDIMCI"],
          [/(cacik|ayran|komposto|hosaf)/, 55, "YARDIMCI"],
          [/(meyve|elma|armut|portakal|karpuz|kavun|muz|cilek)/, 60, "YARDIMCI"],
          [/yogurt/, 65, "YARDIMCI"],
          [/(kremali|iskembe|paca|dugun|yuvalama)/, 95, "CORBA"],
          [/(corba|tarhana)/, 68, "CORBA"],
          [/(baklava|kadayif|tulumba|revani|lokma|kunefe|helva|sekerpare)/, 315, "YARDIMCI"],
          [/(profiterol|tiramisu|cheesecake|pasta|brownie|ekler)/, 275, "YARDIMCI"],
          [/(sutlac|kazandibi|muhallebi|trilece|puding|asure|gullac)/, 165, "YARDIMCI"],
          [/(tatli|kek|kurabiye)/, 240, "YARDIMCI"],
          [/(borek|gozleme|lahmacun|pide|pizza|manti|siron)/, 245, "YARDIMCI"],
          [/(pilav|makarna|eriste|spagetti|bulgur|kuskus)/, 165, "YARDIMCI"],
          [/(patates kizart|elma dilim)/, 275, "YARDIMCI"],
          [/pure/, 110, "YARDIMCI"],
          [/(doner|iskender|adana|kebap|kofte|biftek|pirzola|kavurma|tandir|ciger)/, 225, "ANA"],
          [/(etli|kiymali|kusbasi|hunkar|karniyarik|musakka)/, 165, "ANA"],
          [/(tavuk|pilic|baget|kanat|snitzel|hindi|sote)/, 175, "ANA"],
          [/(balik|somon|levrek|cupra|hamsi|ton)/, 170, "ANA"],
          [/(fasulye|nohut|barbunya|mercimek|bezelye)/, 140, "ANA"],
          [/(dolma|sarma|imambayildi)/, 135, "ANA"],
          [/(ispanak|pirasa|kabak|patlican|karnabahar|brokoli|bamya|semizotu|kereviz|enginar|turlu)/, 95, "ANA"],
        ];
        let kcal = 135;
        let cat = guessCategory(name);
        for (const [re, base, c] of rules) {
          if (re.test(n)) { kcal = base; cat = c; break; }
        }
        if (!n.includes("salata")) {
          if (/(kizartma|pane)/.test(n)) kcal += 40;
          if (/(kremali|kasarli|besamel|tereyagli|cevizli)/.test(n)) kcal += 25;
          if (/(zeytinyagli|soslu)/.test(n)) kcal += 15;
          if (/(haslama|buharda|diyet|light)/.test(n)) kcal -= 15;
        } else if (/(tavuklu|ton|peynirli|cevizli|avokado)/.test(n)) {
          kcal = Math.max(kcal, 95);
        }
        const [lo, hi] = boundsFor(cat);
        kcal = Math.max(lo, Math.min(hi, Math.round(kcal / 5) * 5));
        return { kalori: kcal, kategori: cat };
      };

      const fetchWithTimeout = async (u, ms = 4000) => {
        const ac = new AbortController();
        const tid = setTimeout(() => ac.abort(), ms);
        try {
          const r = await origFetch(u, { signal: ac.signal });
          if (!r.ok) return null;
          return await r.json();
        } catch (_) {
          return null;
        } finally {
          clearTimeout(tid);
        }
      };

      const median = (arr) => {
        const s = [...arr].sort((a, b) => a - b);
        const m = Math.floor(s.length / 2);
        return s.length % 2 ? s[m] : (s[m - 1] + s[m]) / 2;
      };

      const researchOne = async (rawName) => {
        const orijinal = cleanSpaces(rawName);
        const ad = toTitleTr(orijinal);
        const kategori = guessCategory(orijinal);
        const [lo, hi] = boundsFor(kategori);

        if (online && typeof navigator !== "undefined" && navigator.onLine !== false) {
          // 1. Open Food Facts (CORS acik, ucretsiz)
          const q = encodeURIComponent(orijinal);
          const off = await fetchWithTimeout(
            `https://tr.openfoodfacts.org/cgi/search.pl?search_terms=${q}&search_simple=1&action=process&json=1&page_size=6&fields=product_name,product_name_tr,nutriments`,
            4200
          );
          if (off && Array.isArray(off.products)) {
            const toks = expandAbbr(normalizeText(orijinal)).split(" ").filter((t) => t.length >= 3);
            const vals = [];
            for (const p of off.products) {
              const pname = normalizeText(p.product_name_tr || p.product_name || "");
              const hits = toks.filter((t) => pname.includes(t)).length;
              if (toks.length === 0 || hits === 0 || (toks.length >= 2 && hits < 2)) continue;
              const v = parseFloat(p.nutriments && p.nutriments["energy-kcal_100g"]);
              if (!Number.isNaN(v) && v >= lo && v <= hi) vals.push(v);
            }
            if (vals.length > 0) {
              return { orijinal, ad, kalori: Math.round(median(vals)), kategori, kaynak: "Open Food Facts" };
            }
          }

          // 2. Turkce Vikipedi (CORS origin=*)
          const wq = encodeURIComponent(`${ad} kalori 100 gram`);
          const wiki = await fetchWithTimeout(
            `https://tr.wikipedia.org/w/api.php?action=query&list=search&srsearch=${wq}&format=json&srlimit=4&origin=*`,
            3800
          );
          if (wiki && wiki.query && Array.isArray(wiki.query.search)) {
            const text = wiki.query.search.map((x) => x.snippet || "").join(" ").replace(/<[^>]+>/g, " ");
            const vals = [];
            const re = /(\d{2,3})\s*(?:kcal|kalori)/gi;
            let m;
            while ((m = re.exec(text)) !== null) {
              const v = parseInt(m[1], 10);
              if (v >= lo && v <= hi) vals.push(v);
            }
            if (vals.length > 0) {
              return { orijinal, ad, kalori: Math.round(median(vals)), kategori, kaynak: "Vikipedi (Ücretsiz)" };
            }
          }
        }

        const est = offlineEstimate(orijinal);
        return { orijinal, ad, kalori: est.kalori, kategori: est.kategori, kaynak: "Akıllı Tahmin (Çevrimdışı)" };
      };

      const seen = new Set();
      const results = [];
      for (const d of dishes) {
        const clean = cleanSpaces(d);
        if (!clean) continue;
        const key = normalizeText(clean);
        if (seen.has(key)) continue;
        seen.add(key);
        results.push(await researchOne(clean));
      }

      let added = 0;
      if (save && results.length > 0) {
        const list = loadStoredDict();
        for (const r of results) {
          const norm = normalizeText(r.ad);
          const idx = list.findIndex((x) => x.norm_ad === norm);
          if (idx >= 0) list[idx] = { ad: r.ad, norm_ad: norm, kalori: r.kalori, kategori: r.kategori };
          else list.push({ ad: r.ad, norm_ad: norm, kalori: r.kalori, kategori: r.kategori });
          added++;
        }
        saveStoredDict(list);
      }
      return jsonResp({ ok: true, results, added });
    }

    if (url === "/api/process") {
      try {
        const buf = b64ToBuf(body.content_b64 || "");
        const fname = String(body.filename || "menu.csv").toLowerCase();
        const bytes = new Uint8Array(buf);
        let sheetName = "MENU", grid;
        if (fname.endsWith(".xlsx") || (bytes[0] === 0x50 && bytes[1] === 0x4b)) {
          const parsed = await parseXlsxBuffer(buf);
          sheetName = parsed.sheetName;
          grid = parsed.grid;
        } else {
          grid = parseCsvText(new TextDecoder("utf-8").decode(bytes));
        }
        const res = processGrid(loadStoredDict(), grid, body.standardize !== false, body.threshold || 0.85);
        res.sheet_name = sheetName;
        return jsonResp(res);
      } catch (err) {
        return jsonResp({ error: err.message || "Dosya okunamadı." }, 400);
      }
    }

    if (url === "/api/export/xlsx") {
      return new Response(buildXlsxBlob(body.grid || [], body.sheet_name || "MENU"), { status: 200 });
    }

    if (url === "/api/export/csv") {
      return new Response(buildCsvBlob(body.grid || []), { status: 200 });
    }

    return jsonResp({ error: "Bilinmeyen uç nokta" }, 404);
  };
})();
