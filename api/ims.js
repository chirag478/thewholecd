// Pass-through to the IMS "Instant PI PO" API (cs.twtsc.org).
//
// The IMS API does not allow calls from other websites (no CORS), so THE WHOLE CD talks to it
// through this function. Nothing is stored here: the IMS session token comes from the user's own
// OTP sign-in, is kept in their browser, and is sent along on each call. Only the Instant PI PO
// endpoints and the OTP login are reachable through this proxy.

import { authConfigured, signSession } from "./_auth.js";

const IMS_BASE = process.env.IMS_BASE_URL || "https://cs.twtsc.org";

const OPS = {
  otp: { method: "POST", path: "/login/otp", auth: false, body: (b) => ({ email: b.email }) },
  verify: { method: "POST", path: "/login/verify", auth: false, body: (b) => ({ email: b.email, otp: b.otp }) },
  meta: { method: "GET", path: "/instantpipo/meta", query: (b) => ({ userEmail: b.email }) },
  validate: { method: "POST", path: "/instantpipo/validate", body: (b) => ({ csvRows: b.csvRows, userEmail: b.email }) },
  preview: { method: "POST", path: "/instantpipo/preview", body: (b) => ({ rows: b.rows, userEmail: b.email }) },
  create: {
    method: "POST", path: "/instantpipo/create",
    body: (b) => ({ rows: b.rows, userEmail: b.email, confirmDuplicate: b.confirmDuplicate === true })
  }
};

function readQuery(req) {
  if (req.query && Object.keys(req.query).length) return req.query;
  try { return Object.fromEntries(new URL(req.url, "http://x").searchParams); } catch { return {}; }
}

export default async function handler(req, res) {
  const token = String(req.headers["x-ims-token"] || "");

  // PI PDF download (binary), e.g. GET /api/ims?op=pdf&soId=123&email=me@x
  if (req.method === "GET") {
    const q = readQuery(req);
    if (q.op !== "pdf" || !q.soId) return res.status(400).json({ error: "Unknown request." });
    if (!token) return res.status(401).json({ error: "Please sign in to IMS again." });
    try {
      const r = await fetch(`${IMS_BASE}/instantpipo/pi-pdf/${encodeURIComponent(q.soId)}?userEmail=${encodeURIComponent(q.email || "")}`, {
        headers: { "x-session-token": token }
      });
      const ct = r.headers.get("content-type") || "";
      if (!r.ok || !ct.includes("application/pdf")) {
        const text = await r.text();
        let err; try { err = JSON.parse(text).error; } catch { /* not json */ }
        return res.status(r.status >= 400 ? r.status : 502).json({ error: err || `PI download failed (HTTP ${r.status})` });
      }
      const buf = Buffer.from(await r.arrayBuffer());
      res.setHeader("Content-Type", "application/pdf");
      const cd = r.headers.get("content-disposition");
      if (cd) res.setHeader("Content-Disposition", cd);
      res.statusCode = 200;
      return res.end(buf);
    } catch (e) {
      return res.status(502).json({ error: `Could not reach IMS: ${e.message}` });
    }
  }

  if (req.method !== "POST") return res.status(405).json({ error: "Method not allowed" });

  const b = req.body || {};
  const op = OPS[b.op];
  if (!op) return res.status(400).json({ error: "Unknown IMS action." });
  if (op.auth !== false && !token) return res.status(401).json({ error: "Please sign in to IMS again." });
  if (!b.email) return res.status(400).json({ error: "Email is missing." });

  let url = IMS_BASE + op.path;
  if (op.query) url += "?" + new URLSearchParams(op.query(b)).toString();
  const init = { method: op.method, headers: {} };
  if (token && op.auth !== false) init.headers["x-session-token"] = token;
  if (op.body) {
    init.headers["Content-Type"] = "application/json";
    init.body = JSON.stringify(op.body(b));
  }

  try {
    const r = await fetch(url, init);
    const text = await r.text();
    let parsed = null;
    try { parsed = JSON.parse(text); } catch { /* not json */ }
    if (parsed === null) {
      return res.status(502).json({ error: `IMS sent an unexpected reply (HTTP ${r.status}).` });
    }
    // A confirmed email code also signs the user in to THE WHOLE CD itself.
    if (b.op === "verify" && r.ok && parsed.token) {
      if (!authConfigured()) return res.status(503).json({ error: "Sign-in isn't set up on the server (CD_SHEET_SECRET is missing in Vercel)." });
      const app = signSession(b.email);
      return res.status(200).json({ token: parsed.token, appToken: app.token, email: app.email, exp: app.exp });
    }
    if (r.status === 401 && op.auth !== false) {
      return res.status(401).json({ ...parsed, error: "Your IMS session has expired. Please sign in again.", expired: true });
    }
    return res.status(r.status).json(parsed);
  } catch (e) {
    return res.status(502).json({ error: `Could not reach IMS: ${e.message}` });
  }
}
