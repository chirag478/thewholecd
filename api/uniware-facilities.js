import { getToken, listFacilities, trace } from "./_uniware.js";
import { requireUser } from "./_auth.js";

export default async function handler(req, res) {
  if (!requireUser(req, res)) return;
  trace.length = 0;
  try {
    const token = await getToken();
    return res.status(200).json({ ok: true, facilities: await listFacilities(token) });
  } catch (err) {
    return res.status(502).json({ ok: false, error: err?.message || "Could not load warehouses.", debug: trace.slice(0, 10) });
  }
}
