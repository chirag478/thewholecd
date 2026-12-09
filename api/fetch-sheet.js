import { extractSpreadsheetId, fetchTabCsv, fetchExtraCustomerCsvs } from "./_sheets.js";

export default async function handler(req, res) {
  if (req.method !== "POST") {
    return res.status(405).json({ ok: false, error: "Method not allowed" });
  }
  try {
    const { url } = req.body || {};
    const id = extractSpreadsheetId(url);
    if (!id) {
      return res.status(400).json({ ok: false, error: "Invalid Google Sheet URL or ID." });
    }
    const [cxCsv, masterCsv, myCustomersCsv, extraCustomerCsvs] = await Promise.all([
      fetchTabCsv(id, "CX Sheet"),
      fetchTabCsv(id, "Master"),
      fetchTabCsv(id, "My Customers").catch(() => ""),
      fetchExtraCustomerCsvs(),
    ]);
    return res.status(200).json({
      ok: true,
      spreadsheetId: id,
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
