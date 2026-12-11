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
  return text;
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
