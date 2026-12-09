// Curated Distribution (CD) client tracker, read live from Google Sheets.
// Tabs: "Active" (current clients) and "Potential" (leads).
import { fetchTabCsv } from "./_sheets.js";

export const CD_SHEET_ID = "1vOCpRWOcfxjZGk6b04aKCPGs2S6M8Jrzckjfm54_A1A";

function parseCsv(text) {
  const rows = [];
  let row = [], cell = "", q = false;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (q) {
      if (c === '"' && text[i + 1] === '"') { cell += '"'; i++; }
      else if (c === '"') q = false;
      else cell += c;
    } else if (c === '"') q = true;
    else if (c === ",") { row.push(cell); cell = ""; }
    else if (c === "\n" || c === "\r") {
      if (c === "\r" && text[i + 1] === "\n") i++;
      row.push(cell); rows.push(row); row = []; cell = "";
    } else cell += c;
  }
  if (cell || row.length) { row.push(cell); rows.push(row); }
  return rows;
}

const num = (v) => {
  const n = parseFloat(String(v || "").replace(/[₹,%\s]/g, ""));
  return Number.isFinite(n) ? n : null;
};
const clean = (v) => {
  const s = String(v ?? "").replace(/\s+/g, " ").trim();
  return s === "-" ? "" : s;
};

// Finds the header row (the one containing "Customer Name") and maps rows by header name.
// Columns with a blank header are named by position: outlets after "Type", etc.
function rowsToObjects(rows) {
  const h = rows.findIndex((r) => r.some((c) => clean(c).toLowerCase() === "customer name"));
  if (h < 0) return { headers: [], items: [] };
  const headers = rows[h].map(clean);
  const items = [];
  for (const r of rows.slice(h + 1)) {
    const o = {};
    headers.forEach((name, i) => { o[name || `col${i}`] = clean(r[i]); });
    if (!o["Customer Name"] && !o["Brand Name"]) continue;
    items.push(o);
  }
  return { headers, items };
}

function parseActive(text) {
  const { items } = rowsToObjects(parseCsv(text));
  return items.map((o) => ({
    name: o["Customer Name"],
    brand: o["Brand Name"],
    type: o["Type"],
    outlets: num(o.col4),
    categories: o["Categories"],
    monthlyValue: num(o.col6),
    margin: num(o.col7),
    credit: o["Credit Period"],
    city: o["City"],
    poc: o["POC"],
    contact: o["Contact"],
    remarks: o["Remarks"],
    instagram: o["Instagram Handle"],
  }));
}

function parsePotential(text) {
  const { items } = rowsToObjects(parseCsv(text));
  return items.map((o) => ({
    name: o["Customer Name"],
    brand: o["Brand Name"],
    type: o["Type"],
    outlets: num(o.col4),
    location: o["Location"],
    categories: o["Categories"],
    terms: o["Terms"],
    stage: o["Stage"],
    instagram: o["Instagram Handle"],
  }));
}

export default async function handler(req, res) {
  try {
    const [activeCsv, potentialCsv] = await Promise.all([
      fetchTabCsv(CD_SHEET_ID, "Active"),
      fetchTabCsv(CD_SHEET_ID, "Potential").catch(() => ""),
    ]);
    return res.status(200).json({
      ok: true,
      sheetUrl: `https://docs.google.com/spreadsheets/d/${CD_SHEET_ID}/edit`,
      fetchedAt: new Date().toISOString(),
      active: parseActive(activeCsv),
      potential: parsePotential(potentialCsv),
    });
  } catch (err) {
    return res.status(502).json({ ok: false, error: err?.message || "Could not read the CD clients sheet." });
  }
}
