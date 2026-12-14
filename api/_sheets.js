const UA =
  "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36";

// Main order sheet. Its "Master" tab is the only source of SKUs and MRPs; its "CX Sheet" and
// "My Customers" tabs are the default customer data when no other sheet has been loaded.
export const MAIN_SHEET_ID = "1qx7RKmArS8qVpPo9t5cJ1nSNNmVOsSCFzMVhRiSZc28";
export const MAIN_SHEET_URL = `https://docs.google.com/spreadsheets/d/${MAIN_SHEET_ID}/edit`;

// Second customer sheet (Unicom customer masters), always merged into the customer list.
export const EXTRA_CUSTOMER_SHEET_ID = "1qHjtLHHe3thCuU27zp49eAD8YvZLzqJcdtGqHY7K61E";
export const EXTRA_CUSTOMER_TABS = [
  "Unicom_Master_CD",
  "Unicom_Master_Retail",
  "Unicom_Master_MarketPlace",
  "Unicom_International",
];

export function extractSpreadsheetId(input) {
  const m = String(input || "").match(/\/d\/([a-zA-Z0-9-_]+)/);
  return m ? m[1] : String(input || "").trim();
}

// Short-lived server copy of each tab, shared by everyone hitting the same server instance.
// When many people sync at once, Google sees one request per tab per minute instead of one each,
// so it doesn't slow down or refuse us. Requests already in flight are shared too.
const SHEET_TTL_MS = 60 * 1000;
const sheetCache = new Map(); // "id|tab" -> { at, promise }

export function clearSheetCache(spreadsheetId) {
  for (const key of sheetCache.keys()) if (!spreadsheetId || key.startsWith(spreadsheetId + "|")) sheetCache.delete(key);
}

function cached(key, load) {
  const hit = sheetCache.get(key);
  if (hit && Date.now() - hit.at < SHEET_TTL_MS) return hit.promise;
  const promise = load();
  sheetCache.set(key, { at: Date.now(), promise });
  promise.catch(() => { if (sheetCache.get(key)?.promise === promise) sheetCache.delete(key); }); // never keep a failure
  if (sheetCache.size > 50) sheetCache.delete(sheetCache.keys().next().value);
  return promise;
}

export function fetchTabCsv(spreadsheetId, sheetName) {
  return cached(`${spreadsheetId}|${sheetName}`, () => fetchTabCsvFresh(spreadsheetId, sheetName));
}

async function fetchTabCsvFresh(spreadsheetId, sheetName) {
  // headers=1 forces row 1 to be the header row; without it Google drops
  // header names of numeric columns (e.g. "Shipping Address Pincode*").
  const url = `https://docs.google.com/spreadsheets/d/${encodeURIComponent(
    spreadsheetId
  )}/gviz/tq?tqx=out:csv&headers=1&sheet=${encodeURIComponent(sheetName)}`;
  const resp = await fetch(url, {
    headers: { "User-Agent": UA },
    redirect: "follow",
  });
  if (!resp.ok) {
    throw new Error(`HTTP ${resp.status} for tab "${sheetName}"`);
  }
  const text = await resp.text();
  if (text.trim().startsWith("<!DOCTYPE") || text.includes("accounts.google.com")) {
    throw new Error(
      'Sheet is private. Set sharing to "Anyone with the link (Viewer)" or upload the Excel file instead.'
    );
  }
  return fixLongNumbers(text, spreadsheetId, sheetName);
}

// ---- Long phone numbers ----
// Google's CSV gives numbers as they are displayed, so a phone typed as a number with the 91 prefix
// can come through as "9.18E+11" and its digits are lost. For phone columns only, read those
// cells' real values (gviz JSON, one column) and put the full digits back. On any problem the
// CSV is returned unchanged.
function parseCsv(text) {
  const rows = []; let row = [], cell = "", q = false;
  for (let i = 0; i < text.length; i++) {
    const ch = text[i];
    if (q) {
      if (ch === '"') { if (text[i + 1] === '"') { cell += '"'; i++; } else q = false; }
      else cell += ch;
    } else if (ch === '"') q = true;
    else if (ch === ",") { row.push(cell); cell = ""; }
    else if (ch === "\n" || ch === "\r") {
      if (ch === "\r" && text[i + 1] === "\n") i++;
      row.push(cell); rows.push(row); row = []; cell = "";
    } else cell += ch;
  }
  if (cell !== "" || row.length) { row.push(cell); rows.push(row); }
  return rows;
}
const toCsv = (rows) => rows.map((r) => r.map((c) => `"${String(c).replace(/"/g, '""')}"`).join(",")).join("\n");
const colLetter = (i) => { let s = ""; for (i++; i > 0; i = Math.floor((i - 1) / 26)) s = String.fromCharCode(65 + ((i - 1) % 26)) + s; return s; };
const SCI = /^\d(\.\d+)?E\+\d+$/i;

async function fixLongNumbers(text, spreadsheetId, sheetName) {
  if (!/E\+\d/i.test(text)) return text;
  try {
    const rows = parseCsv(text);
    if (rows.length < 2) return text;
    const cols = rows[0].map((h, i) => (/phone|mobile/i.test(h) && rows.some((r, k) => k && SCI.test(String(r[i] || "").trim())) ? i : -1)).filter((i) => i >= 0);
    if (!cols.length) return text;
    for (const i of cols) {
      const url = `https://docs.google.com/spreadsheets/d/${encodeURIComponent(spreadsheetId)}/gviz/tq?tqx=out:json&headers=1&sheet=${encodeURIComponent(sheetName)}&tq=${encodeURIComponent("select " + colLetter(i))}`;
      const resp = await fetch(url, { headers: { "User-Agent": UA }, redirect: "follow" });
      if (!resp.ok) continue;
      const t = await resp.text();
      const data = JSON.parse(t.slice(t.indexOf("{"), t.lastIndexOf("}") + 1));
      const label = data?.table?.cols?.[0]?.label;
      const vals = data?.table?.rows || [];
      if (label !== rows[0][i] || vals.length !== rows.length - 1) continue; // not the same column or rows: leave it
      vals.forEach((r, k) => {
        const cell = r && r.c && r.c[0];
        const row = rows[k + 1];
        if (cell && typeof cell.v === "number" && SCI.test(String(row[i] || "").trim())) row[i] = String(Math.round(cell.v));
      });
    }
    return toCsv(rows);
  } catch {
    return text;
  }
}

// Tab names of a public sheet, or null if they can't be read. Needed because Google quietly
// returns the FIRST tab when asked for a tab that doesn't exist.
export function listTabs(spreadsheetId) {
  return cached(`${spreadsheetId}|#tabs`, () => listTabsFresh(spreadsheetId));
}

async function listTabsFresh(spreadsheetId) {
  try {
    const resp = await fetch(`https://docs.google.com/spreadsheets/d/${encodeURIComponent(spreadsheetId)}/htmlview`, {
      headers: { "User-Agent": UA }, redirect: "follow"
    });
    if (!resp.ok) return null;
    const html = await resp.text();
    const names = [...html.matchAll(/\{name: "((?:[^"\\]|\\.)*)"/g)].map((m) => m[1].replace(/\\(.)/g, "$1"));
    return names.length ? names : null;
  } catch {
    return null;
  }
}

// Never throws: a failing extra tab is skipped so the main sync still works.
export async function fetchExtraCustomerCsvs() {
  const results = await Promise.all(
    EXTRA_CUSTOMER_TABS.map((tab) =>
      fetchTabCsv(EXTRA_CUSTOMER_SHEET_ID, tab)
        .then((csv) => ({ tab, csv }))
        .catch(() => null)
    )
  );
  return results.filter(Boolean);
}
