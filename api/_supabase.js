// Supabase (PostgREST) access from the server, using the service role key that the
// Vercel <-> Supabase integration adds to the project. No extra packages needed.
export class DbError extends Error {
  constructor(message, status = 502) { super(message); this.status = status; }
}

// Vercel's Storage tab may add the variables with a prefix (e.g. STORAGE_SUPABASE_URL), so look
// for the plain names first, then any variable ending in the same name.
function findEnv(names) {
  for (const n of names) if (process.env[n]) return { name: n, value: process.env[n] };
  for (const n of names) {
    const k = Object.keys(process.env).find((key) => key.endsWith("_" + n) && process.env[key]);
    if (k) return { name: k, value: process.env[k] };
  }
  return { name: "", value: "" };
}
function config() {
  const u = findEnv(["SUPABASE_URL", "NEXT_PUBLIC_SUPABASE_URL"]);
  const k = findEnv(["SUPABASE_SERVICE_ROLE_KEY", "SUPABASE_SECRET_KEY"]);
  return { url: u.value.replace(/\/+$/, ""), key: k.value, urlVar: u.name, keyVar: k.name };
}
export function dbVarNames() {
  const { urlVar, keyVar } = config();
  return { urlVar, keyVar };
}

export function dbConfigured() {
  const { url, key } = config();
  return !!(url && key);
}

export async function db(path, { method = "GET", body, prefer } = {}) {
  const { url, key } = config();
  if (!url || !key) {
    throw new DbError("Order history storage isn't connected yet. Connect Supabase to this Vercel project (SUPABASE_URL and SUPABASE_SERVICE_ROLE_KEY), then redeploy.", 503);
  }
  const headers = { apikey: key, Authorization: `Bearer ${key}`, "Content-Type": "application/json" };
  if (prefer) headers.Prefer = prefer;
  const r = await fetch(`${url}/rest/v1/${path}`, { method, headers, body: body === undefined ? undefined : JSON.stringify(body) });
  const text = await r.text();
  let data = null;
  try { data = text ? JSON.parse(text) : null; } catch { /* not json */ }
  if (!r.ok) {
    const msg = (data && (data.message || data.hint)) || text.slice(0, 160) || `HTTP ${r.status}`;
    if (/pi_orders_deleted/i.test(msg) && /does not exist|Could not find the table/i.test(msg)) {
      throw Object.assign(new DbError("The deleted-orders log isn't set up yet. Run supabase/pi_orders_deleted.sql in the Supabase SQL Editor (one time), then try again.", 503), { setup: "deleted" });
    }
    if (/app_activity/i.test(msg) && /does not exist|Could not find the table/i.test(msg)) {
      throw Object.assign(new DbError("Team activity isn't set up yet. Run supabase/app_activity.sql in the Supabase SQL Editor (one time).", 503), { setup: "activity" });
    }
    if (/partner_leads/i.test(msg) && /does not exist|Could not find the table/i.test(msg)) {
      throw Object.assign(new DbError("Leads isn't set up yet: partner_leads does not exist. Run supabase/partner_leads.sql in the Supabase SQL Editor (one time).", 503), { setup: "leads" });
    }
    if (/relation .*pi_orders.* does not exist|Could not find the table/i.test(msg)) {
      throw new DbError("The pi_orders table doesn't exist yet. Run supabase/pi_orders.sql in the Supabase SQL Editor.", 503);
    }
    throw new DbError(`Supabase: ${msg}`, r.status >= 500 ? 502 : 400);
  }
  return data;
}
