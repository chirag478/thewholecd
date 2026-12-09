// Shared Uniware API helpers. Needs Vercel environment variables
// UNIWARE_USERNAME and UNIWARE_PASSWORD (optional UNIWARE_TENANT, default "twt").
// Docs: https://documentation.unicommerce.com/docs/using-the-uniware-apis.html

const TENANT = process.env.UNIWARE_TENANT || "twt";
export const BASE = `https://${TENANT}.unicommerce.com`;

let cachedToken = null; // { token, expiresAt }

export async function getToken() {
  if (cachedToken && cachedToken.expiresAt > Date.now() + 60_000) return cachedToken.token;
  const username = process.env.UNIWARE_USERNAME;
  const password = process.env.UNIWARE_PASSWORD;
  if (!username || !password) {
    const missing = [!username && "UNIWARE_USERNAME", !password && "UNIWARE_PASSWORD"].filter(Boolean).join(" and ");
    const env = process.env.VERCEL_ENV ? ` (${process.env.VERCEL_ENV} deployment)` : "";
    throw new Error(`Uniware login is not set up: ${missing} missing${env}. Add it in Vercel → Settings → Environment Variables for this environment, then redeploy.`);
  }
  const qs = new URLSearchParams({ grant_type: "password", client_id: "my-trusted-client", username, password });
  const resp = await fetch(`${BASE}/oauth/token?${qs}`, { headers: { "Content-Type": "application/json" } });
  const data = await resp.json().catch(() => ({}));
  if (!resp.ok || !data.access_token) {
    throw new Error("Uniware login failed. Check UNIWARE_USERNAME / UNIWARE_PASSWORD (the user must be an Uniware Admin).");
  }
  cachedToken = { token: data.access_token, expiresAt: Date.now() + (Number(data.expires_in) || 3600) * 1000 };
  return cachedToken.token;
}

// Per-request trace of Uniware calls (no credentials), returned to the page on errors.
export const trace = [];

export async function uniwarePost(path, body, token, facility) {
  const headers = { "Content-Type": "application/json", Authorization: `bearer ${token}` };
  if (facility) headers.Facility = facility;
  const resp = await fetch(`${BASE}${path}`, { method: "POST", headers, body: JSON.stringify(body) });
  const text = await resp.text();
  let data = {};
  try { data = JSON.parse(text); } catch {}
  trace.push({
    call: path.replace("/services/rest/v1", ""),
    facility: facility || "",
    sent: JSON.stringify(body).slice(0, 200),
    http: resp.status,
    reply: (text || "").replace(/"label"\s*:\s*"[^"]{200,}"/, '"label":"<pdf>"').slice(0, 400),
  });
  if (resp.status === 403) {
    throw Object.assign(
      new Error("Uniware denied access (HTTP 403). The Uniware user in UNIWARE_USERNAME must have an Admin role and access to the warehouse: in Uniware go to Settings → Users, open the user, check Role and add the facilities."),
      { status: 403 }
    );
  }
  return { status: resp.status, data };
}

export function errorText(data, fallback) {
  const e = (data && data.errors && data.errors[0]) || {};
  return e.description || e.message || (data && data.message) || fallback;
}

let cachedFacilities = null; // { list, at }

export async function listFacilities(token) {
  if (cachedFacilities && Date.now() - cachedFacilities.at < 30 * 60_000) return cachedFacilities.list;
  const { data } = await uniwarePost(
    "/services/rest/v1/facility/search",
    { facilityStatus: "ENABLED", fromDate: "2000-01-01T00:00:00.000Z", toDate: new Date().toISOString(), dateType: "CREATED" },
    token
  );
  if (!data || !data.successful) throw new Error(errorText(data, "Could not load warehouses from Uniware."));
  const list = (data.parties || data.facilities || [])
    .map((f) => f.facilityCode || f.code)
    .filter(Boolean)
    .sort((a, b) => a.localeCompare(b));
  cachedFacilities = { list, at: Date.now() };
  return list;
}
