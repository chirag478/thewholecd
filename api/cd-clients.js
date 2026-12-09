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
  const url = process.env.CD_SHEET_WEBHOOK_URL;
  const secret = process.env.CD_SHEET_SECRET;
  if (!url || !secret) {
    return res.status(503).json({
      ok: false,
      error: "Saving to the sheet is not set up yet. Add CD_SHEET_WEBHOOK_URL and CD_SHEET_SECRET in Vercel → Settings → Environment Variables (see apps-script/cd-clients.gs), then redeploy.",
    });
  }
  const { tab, action, matchName, client } = req.body || {};
  const cols = COLUMNS[tab];
  if (!cols) return res.status(400).json({ ok: false, error: "Unknown tab." });
  if (action !== "append" && action !== "update") return res.status(400).json({ ok: false, error: "Unknown action." });
  if (!client || !String(client.name || "").trim()) return res.status(400).json({ ok: false, error: "Customer Name is required." });

  const cells = Object.entries(cols)
    .filter(([field]) => field in client)
    .map(([field, col]) => [col, toCell(field, client[field])]);

  const resp = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ secret, tab, action, matchName: matchName || client.name, cells }),
    redirect: "follow",
  });
  const text = await resp.text();
  let data;
  try { data = JSON.parse(text); } catch {
    const title = (text.match(/<title>([^<]*)<\/title>/i) || [])[1] || text.replace(/<[^>]+>/g, " ").replace(/\s+/g, " ").trim().slice(0, 120);
    const host = (() => { try { return new URL(resp.url).host; } catch { return ""; } })();
    let hint = "Check the Apps Script deployment: type Web app, Execute as Me, Who has access Anyone, and use the Web app URL ending in /exec.";
    if (/sign in|accounts\.google/i.test(text) || host === "accounts.google.com") {
      hint = "Google asked for a sign-in, so the script is not open to 'Anyone'. Edit the deployment (Deploy → Manage deployments) and set Who has access to Anyone. If 'Anyone' is not offered, your Google Workspace admin blocks it.";
    } else if (resp.status === 404 || /not found|unable to open the file/i.test(text)) {
      hint = "Google could not find the script. Re-copy the Web app URL from Deploy → Manage deployments (it ends in /exec).";
    }
    return res.status(502).json({ ok: false, error: `The sheet script did not answer correctly (HTTP ${resp.status}${host ? ` from ${host}` : ""}: "${title}"). ${hint}` });
  }
  if (!data.ok) return res.status(400).json({ ok: false, error: data.error || "The sheet refused the change." });
  return res.status(200).json({ ok: true, row: data.row });
}

export default async function handler(req, res) {
  if (req.method === "POST") {
    try { return await writeToSheet(req, res); }
    catch (err) { return res.status(502).json({ ok: false, error: err?.message || "Could not save to the sheet." }); }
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
