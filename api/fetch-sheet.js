import { extractSpreadsheetId, fetchTabCsv, fetchExtraCustomerCsvs, MAIN_SHEET_ID } from "./_sheets.js";

export default async function handler(req, res) {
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
    const [cxCsv, masterCsv, myCustomersCsv, extraCustomerCsvs] = await Promise.all([
      fetchTabCsv(id, "CX Sheet"),
      // SKUs always come from the main sheet's Master tab, whichever sheet is loaded.
      fetchTabCsv(MAIN_SHEET_ID, "Master"),
      fetchTabCsv(id, "My Customers").catch(() => ""),
      fetchExtraCustomerCsvs(),
    ]);
    return res.status(200).json({
      ok: true,
      spreadsheetId: id,
      skuSheetId: MAIN_SHEET_ID,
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
