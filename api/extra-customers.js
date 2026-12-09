import { fetchExtraCustomerCsvs } from "./_sheets.js";
import { requireUser } from "./_auth.js";

// Used by the Excel-upload path, which has no server fetch of its own.
export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  const extraCustomerCsvs = await fetchExtraCustomerCsvs();
  return res.status(200).json({ ok: true, extraCustomerCsvs });
}
