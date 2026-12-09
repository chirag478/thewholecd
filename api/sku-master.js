import { fetchTabCsv, MAIN_SHEET_ID } from "./_sheets.js";
import { requireUser } from "./_auth.js";

// SKUs and MRPs from the main sheet's Master tab (used when customers come from an Excel upload).
export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  try {
    const masterCsv = await fetchTabCsv(MAIN_SHEET_ID, "Master");
    return res.status(200).json({ ok: true, masterCsv });
  } catch (err) {
    return res.status(502).json({ ok: false, error: err?.message || "Could not read the SKU sheet." });
  }
}
