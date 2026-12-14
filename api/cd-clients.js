// Curated Distribution (CD) client tracker, read live from Google Sheets.
// Tabs: "Active" (current clients) and "Potential" (leads).
import { fetchTabCsv, clearSheetCache } from "./_sheets.js";
import { callSheetScript } from "./_sheetscript.js";
import { requireUser } from "./_auth.js";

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

// Leads marked by "Move to Active" while the sheet script couldn't delete rows yet (older script).
const MOVED_STAGE = "Moved to Active";

function parsePotential(text) {
  const { items } = rowsToObjects(parseCsv(text));
  return items.filter((o) => clean(o["Stage"]).toLowerCase() !== MOVED_STAGE.toLowerCase()).map((o) => ({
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

// Sheet column (0-based) for each field, matching the sheet layout.
const COLUMNS = {
  Active: { name: 1, brand: 2, type: 3, outlets: 4, categories: 5, monthlyValue: 6, margin: 7, credit: 8, city: 9, poc: 10, contact: 11, remarks: 12, instagram: 13 },
  Potential: { name: 1, brand: 2, type: 3, outlets: 4, location: 5, categories: 6, terms: 7, stage: 8, instagram: 9 },
};

function toCell(field, value) {
  const v = String(value ?? "").trim();
  if (!v) return "";
  if (field === "outlets" || field === "monthlyValue") {
    const n = num(v);
    return n == null ? v : n;
  }
  if (field === "margin") {
    const n = num(v);
    return n == null ? v : `${n}%`;
  }
  // Keep phone numbers as text so Sheets doesn't drop leading + or 0.
  if (field === "contact" && /^[+\d][\d\s-]*$/.test(v)) return `'${v}`;
  return v;
}

async function writeToSheet(req, res) {
  const { tab, action, matchName, client } = req.body || {};
  const cols = COLUMNS[tab];
  if (!cols) return res.status(400).json({ ok: false, error: "Unknown tab." });
  if (action !== "append" && action !== "update") return res.status(400).json({ ok: false, error: "Unknown action." });
  if (!client || !String(client.name || "").trim()) return res.status(400).json({ ok: false, error: "Customer Name is required." });

  const cells = Object.entries(cols)
    .filter(([field]) => field in client)
    .map(([field, col]) => [col, toCell(field, client[field])]);
  try {
    const data = await callSheetScript({ tab, action, matchName: matchName || client.name, cells });
    return res.status(200).json({ ok: true, row: data.row });
  } catch (err) {
    return res.status(err.status || 502).json({ ok: false, error: err.message });
  }
}

// "Move to Active": a lead from Potential became a client.
// 1. Add it to Active (or update its row there if a client with that name is already in Active).
// 2. Remove it from Potential. Needs version 2 of apps-script/cd-clients.gs; with an older script the
//    lead's Stage is set to "Moved to Active" instead, and the app hides it from Potential.
// Step 1 always comes first, so a client is never lost: at worst it is in both tabs.
async function moveToActive(req, res) {
  const { fromName, client } = req.body || {};
  const from = String(fromName || "").trim();
  if (!from) return res.status(400).json({ ok: false, error: "Which lead should move? (name missing)" });
  if (!client || !String(client.name || "").trim()) return res.status(400).json({ ok: false, error: "Customer Name is required." });
  clearSheetCache(CD_SHEET_ID);
  const active = parseActive(await fetchTabCsv(CD_SHEET_ID, "Active"));
  const name = String(client.name).trim();
  const exists = active.some((c) => String(c.name || "").trim().toLowerCase() === name.toLowerCase());
  const cells = Object.entries(COLUMNS.Active).filter(([f]) => f in client).map(([f, col]) => [col, toCell(f, client[f])]);
  const added = await callSheetScript({ tab: "Active", action: exists ? "update" : "append", matchName: name, cells });
  let removed = false, marked = false;
  try {
    if (Number(added.version) >= 2) {
      await callSheetScript({ tab: "Potential", action: "delete", matchName: from, cells: [] });
      removed = true;
    } else {
      await callSheetScript({ tab: "Potential", action: "update", matchName: from, cells: [[COLUMNS.Potential.stage, MOVED_STAGE]] });
      marked = true;
    }
  } catch (err) {
    return res.status(200).json({ ok: true, row: added.row, existed: exists, removed: false, marked: false,
      warning: `Added to Active, but couldn't take it out of Potential: ${err.message}` });
  }
  return res.status(200).json({ ok: true, row: added.row, existed: exists, removed, marked });
}

export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  if (req.method === "POST") {
    try { return (req.body && req.body.action === "move") ? await moveToActive(req, res) : await writeToSheet(req, res); }
    catch (err) { return res.status(err?.status || 502).json({ ok: false, error: err?.message || "Could not save to the sheet." }); }
    finally { clearSheetCache(CD_SHEET_ID); } // show the change on the next read, not a minute later
  }
  try {
    const [activeCsv, potentialCsv] = await Promise.all([
      fetchTabCsv(CD_SHEET_ID, "Active"),
      fetchTabCsv(CD_SHEET_ID, "Potential").catch(() => ""),
    ]);
    return res.status(200).json({
      ok: true,
      sheetUrl: `https://docs.google.com/spreadsheets/d/${CD_SHEET_ID}/edit`,
      fetchedAt: new Date().toISOString(),
      canEdit: Boolean(process.env.CD_SHEET_WEBHOOK_URL && process.env.CD_SHEET_SECRET),
      active: parseActive(activeCsv),
      potential: parsePotential(potentialCsv),
    });
  } catch (err) {
    return res.status(502).json({ ok: false, error: err?.message || "Could not read the CD clients sheet." });
  }
}
