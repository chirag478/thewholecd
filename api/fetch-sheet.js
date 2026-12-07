const UA =
  "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36";

function extractSpreadsheetId(input) {
  const m = String(input || "").match(/\/d\/([a-zA-Z0-9-_]+)/);
  return m ? m[1] : String(input || "").trim();
}

async function fetchTabCsv(spreadsheetId, sheetName) {
  const url = `https://docs.google.com/spreadsheets/d/${encodeURIComponent(
    spreadsheetId
  )}/gviz/tq?tqx=out:csv&sheet=${encodeURIComponent(sheetName)}`;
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
    const [cxCsv, masterCsv, myCustomersCsv] = await Promise.all([
      fetchTabCsv(id, "CX Sheet"),
      fetchTabCsv(id, "Master"),
      fetchTabCsv(id, "My Customers").catch(() => ""),
    ]);
    return res.status(200).json({
      ok: true,
      spreadsheetId: id,
      cxCsv,
      masterCsv,
      myCustomersCsv,
    });
  } catch (err) {
    return res.status(400).json({
      ok: false,
      error: err?.message || "Could not fetch Google Sheet.",
    });
  }
}
