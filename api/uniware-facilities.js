import { getToken, listFacilities } from "./_uniware.js";

export default async function handler(req, res) {
  try {
    const token = await getToken();
    return res.status(200).json({ ok: true, facilities: await listFacilities(token) });
  } catch (err) {
    return res.status(502).json({ ok: false, error: err?.message || "Could not load warehouses." });
  }
}
