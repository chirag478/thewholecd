import { extractSpreadsheetId, fetchTabCsv, fetchExtraCustomerCsvs, listTabs, MAIN_SHEET_ID } from "./_sheets.js";
import { requireUser } from "./_auth.js";

export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  if (req.method !== "POST") {
    return res.status(405).json({ ok: false, error: "Method not allowed" });
  }
  try {
    const { url } = req.body || {};
    // No link given = the built-in main sheet.
    const id = url ? extractSpreadsheetId(url) : MAIN_SHEET_ID;
    if (!id) {
      return res.status(400).json({ ok: false, error: "Invalid Google Sheet URL or ID." });
    }

    // A linked sheet is only used for the tabs it really has; anything missing comes from the
    // main sheet. (Otherwise Google hands back the first tab, e.g. CD clients as "My Customers".)
    let cxFrom = MAIN_SHEET_ID, myFrom = MAIN_SHEET_ID;
    const notes = [];
    if (id !== MAIN_SHEET_ID) {
      const tabs = await listTabs(id);
      if (tabs && tabs.includes("CX Sheet")) cxFrom = id;
      else notes.push('The loaded sheet has no "CX Sheet" tab, so customers come from the main sheet.');
      if (tabs && tabs.includes("My Customers")) myFrom = id;
    }

    const [cxCsv, masterCsv, myCustomersCsv, extraCustomerCsvs] = await Promise.all([
      fetchTabCsv(cxFrom, "CX Sheet"),
      // SKUs always come from the main sheet's Master tab, whichever sheet is loaded.
      fetchTabCsv(MAIN_SHEET_ID, "Master"),
      fetchTabCsv(myFrom, "My Customers").catch(() => ""),
      fetchExtraCustomerCsvs(),
    ]);
    return res.status(200).json({
      ok: true,
      spreadsheetId: id,
      customerSheetId: cxFrom,
      skuSheetId: MAIN_SHEET_ID,
      usedLinkedSheet: cxFrom === id,
      notes,
      cxCsv,
      masterCsv,
      myCustomersCsv,
      extraCustomerCsvs,
    });
  } catch (err) {
    return res.status(400).json({
      ok: false,
      error: err?.message || "Could not fetch Google Sheet.",
    });
  }
}
