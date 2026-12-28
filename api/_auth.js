// Sign-in passes for THE WHOLE CD.
// After the IMS confirms a user's email code (api/ims.js "verify"), the server issues a signed
// pass for that email. Every data request must carry it (header x-app-token), and orders are
// stamped with the email inside the pass, so nobody can save orders under someone else's name.
import crypto from "node:crypto";

// Server-only secret used to sign passes. Uses APP_AUTH_SECRET if set, otherwise a long server
// secret the project already has (the Supabase ones added by the Vercel integration).
function envEnding(name) {
  if (process.env[name]) return process.env[name];
  const k = Object.keys(process.env).find((key) => key.endsWith("_" + name) && process.env[key]);
  return k ? process.env[k] : "";
}
function secret() {
  const candidates = [
    process.env.APP_AUTH_SECRET,
    envEnding("SUPABASE_JWT_SECRET"),
    envEnding("SUPABASE_SERVICE_ROLE_KEY"),
    envEnding("SUPABASE_SECRET_KEY"),
    process.env.CD_SHEET_SECRET
  ];
  return candidates.find((v) => v && v.length >= 16) || "";
}

const b64u = (buf) => Buffer.from(buf).toString("base64").replace(/=+$/, "").replace(/\+/g, "-").replace(/\//g, "_");
const unb64u = (s) => Buffer.from(String(s).replace(/-/g, "+").replace(/_/g, "/"), "base64");

// The app's own pass lasts 7 days, so people stay signed in to THE WHOLE CD all week. The IMS session
// from the same email code is separate: IMS ends emailed-code sessions at midnight (India), so features
// that talk to IMS (upload a PI, PI PDF, order status) ask for a fresh code once a day.
export const APP_PASS_DAYS = 7;
export function endOfDayIST(now = Date.now()) {
  const IST = 5.5 * 3600 * 1000;
  const d = new Date(now + IST);
  d.setUTCHours(23, 59, 59, 999);
  return d.getTime() - IST;
}

export function authConfigured() {
  return secret().length >= 16;
}

export function signSession(email) {
  const payload = { email: String(email).trim().toLowerCase(), exp: Date.now() + APP_PASS_DAYS * 24 * 3600 * 1000 };
  const body = b64u(JSON.stringify(payload));
  const sig = b64u(crypto.createHmac("sha256", secret()).update(body).digest());
  return { token: `${body}.${sig}`, ...payload };
}

export function verifySession(token) {
  if (!authConfigured() || !token || !String(token).includes(".")) return null;
  const [body, sig] = String(token).split(".");
  const want = b64u(crypto.createHmac("sha256", secret()).update(body).digest());
  const a = Buffer.from(sig || ""), b = Buffer.from(want);
  if (a.length !== b.length || !crypto.timingSafeEqual(a, b)) return null;
  try {
    const p = JSON.parse(unb64u(body).toString("utf8"));
    if (!p.email || !(p.exp > Date.now())) return null;
    return p;
  } catch {
    return null;
  }
}

// Returns the signed-in email, or answers 401 and returns null.
export function requireUser(req, res) {
  const s = verifySession(req.headers["x-app-token"]);
  if (s) return s.email;
  res.status(401).json({ ok: false, auth: true, error: "Please sign in again." });
  return null;
}

// Admins: comma-separated emails in the ADMIN_EMAILS environment variable (never in the code).
// They can see deleted orders and team activity, and restore any deleted order.
export function isAdmin(email) {
  return String(process.env.ADMIN_EMAILS || "").toLowerCase().split(/[\s,;]+/).filter(Boolean).includes(String(email).toLowerCase());
}

// Leads tab (the partnerships inbox): admins plus anyone in LEADS_EMAILS (never in the code).
export function canSeeLeads(email) {
  if (isAdmin(email)) return true;
  return String(process.env.LEADS_EMAILS || "").toLowerCase().split(/[\s,;]+/).filter(Boolean).includes(String(email).toLowerCase());
}

// Short-lived signed values (e.g. the Google sign-in "state" for connecting the inbox).
export function signValue(obj, minutes = 10) {
  const body = b64u(JSON.stringify({ ...obj, exp: Date.now() + minutes * 60000 }));
  return `${body}.${b64u(crypto.createHmac("sha256", "v:" + secret()).update(body).digest())}`;
}
export function verifyValue(token) {
  if (!authConfigured() || !token || !String(token).includes(".")) return null;
  const [body, sig] = String(token).split(".");
  const want = b64u(crypto.createHmac("sha256", "v:" + secret()).update(body).digest());
  const a = Buffer.from(sig || ""), b = Buffer.from(want);
  if (a.length !== b.length || !crypto.timingSafeEqual(a, b)) return null;
  try { const p = JSON.parse(unb64u(body).toString("utf8")); return p.exp > Date.now() ? p : null; } catch { return null; }
}
