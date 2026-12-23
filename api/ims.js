// Pass-through to the IMS "Instant PI PO" API (cs.twtsc.org).
//
// The IMS API does not allow calls from other websites (no CORS), so THE WHOLE CD talks to it
// through this function. Nothing is stored here: the IMS session token comes from the user's own
// OTP sign-in, is kept in their browser, and is sent along on each call. Only the Instant PI PO
// endpoints, the OTP login and the read-only order lookup (op "orders") are reachable here.
// When a lookup shows an SO as cancelled in IMS, that is saved on the matching Order History entry
// (ims.cancelled_sos), so the order stays out of the PI value totals after IMS drops it (45 days).
// When a lookup shows an SO at Picking or later (Picking, Packing, On Hold, Dispatched), the warehouse
// has started on it, so the client's payment has been approved: the matching Order History entry is set to
// "Paid & Approved" automatically (payment_updated_by "ims-auto"), for everyone's orders. This happens once
// per order (ims.auto_paid_at), so if someone sets it back to Pending by hand, it stays Pending.
// Each confirmed sign-in is noted (email, time, device type) in Supabase app_activity for Team activity.

import crypto from "node:crypto";
import { authConfigured, signSession, endOfDayIST } from "./_auth.js";
import { logActivity } from "./_activity.js";
import { db, dbConfigured } from "./_supabase.js";

const IMS_BASE = process.env.IMS_BASE_URL || "https://cs.twtsc.org";
// The IMS "Order & Outbound" dashboard (ims.twtsc.org/app/oodashboard.html) loads every open
// order (plus recently dispatched / cancelled ones) from /orderdash/bundle. We read the same
// data with the user's own IMS session, filter it here and send back only the matching orders.
const ORDERS_BASES = [...new Set([process.env.IMS_ORDERS_BASE_URL || "https://ims.twtsc.org", IMS_BASE])];
const BUNDLE_TTL_MS = 3 * 60 * 1000;
const bundleCache = new Map(); // sha256(token) -> { at, orders, asOf }

function stageOf(o) {
  if (o.status === "Cancelled") return "cancelled";
  if (o.status === "Dispatched") return "dispatched";
  if (o.onTable > 0) return "on_table";
  if (o.inReserve > 0) return "in_reserve";
  if (o.waveId != null) return "picking";
  if (o.hardQty > 0) return "hard_allocated";
  if (o.softQty > 0) return "soft_reserved";
  return "received";
}
const n = (v) => (Number.isFinite(Number(v)) ? Number(v) : 0);
function slimOrder(o) {
  const lines = (Array.isArray(o.lines) ? o.lines : []).map((l) => ({
    sku: l.sku || "", skuName: l.skuName || "", order: n(l.order), soft: n(l.soft),
    alloc: n(l.alloc), picked: n(l.picked), disp: n(l.disp), mrp: n(l.mrp)
  }));
  const sum = (k) => lines.reduce((t, l) => t + l[k], 0);
  return {
    soId: o.soId ?? null, soNumber: o.soNumber || "", poNumber: o.poNumber || "", poDate: o.poDate || "",
    customerName: o.customerName || "", customerCode: o.customerCode || "",
    customerChannel: o.customerChannel || "", customerChain: o.customerChain || "",
    serviceWh: o.serviceWh || "", defaultWh: o.defaultWh || "",
    status: o.status || "", stage: stageOf(o),
    piRequired: !!o.piRequired, fundStatus: o.fundStatus || "", onlyPacking: !!o.onlyPacking,
    plannedAppointmentDate: o.plannedAppointmentDate || "", actualAppointmentDate: o.actualAppointmentDate || "",
    plannedDispatchDate: o.plannedDispatchDate || "", actualDispatchDate: o.actualDispatchDate || "",
    salesDispatchDate: o.salesDispatchDate || "", timeliness: o.timeliness || "",
    softAt: o.softAt || "", hardAt: o.hardAt || "", waveCreatedAt: o.waveCreatedAt || "",
    lastPickedAt: o.lastPickedAt || "", reserveAt: o.reserveAt || "",
    totals: {
      lines: lines.length, order: sum("order"), soft: sum("soft"), alloc: sum("alloc"),
      picked: sum("picked"), disp: sum("disp"),
      value: Math.round(lines.reduce((t, l) => t + l.order * l.mrp, 0))
    },
    lines
  };
}

// Returns { orders, asOf } or throws an Error with .status (401 session not accepted, 403 no access).
async function loadBundle(token, fresh) {
  const key = crypto.createHash("sha256").update(token).digest("hex");
  const hit = bundleCache.get(key);
  if (!fresh && hit && Date.now() - hit.at < BUNDLE_TTL_MS) return hit;
  let last = null;
  for (const base of ORDERS_BASES) {
    let r;
    try {
      r = await fetch(`${base}/orderdash/bundle`, { headers: { "x-session-token": token } });
    } catch (e) {
      last = Object.assign(new Error(`Could not reach IMS: ${e.message}`), { status: 502 });
      continue;
    }
    const text = await r.text();
    let parsed = null;
    try { parsed = JSON.parse(text); } catch { /* not json */ }
    if (r.ok && parsed && Array.isArray(parsed.orders)) {
      const entry = { at: Date.now(), orders: parsed.orders, asOf: r.headers.get("x-data-as-of") || new Date().toISOString() };
      bundleCache.set(key, entry);
      if (bundleCache.size > 30) bundleCache.delete(bundleCache.keys().next().value);
      return entry;
    }
    const msg = (parsed && parsed.error) || `IMS order lookup failed (HTTP ${r.status})`;
    last = Object.assign(new Error(msg), { status: r.status === 401 ? 401 : r.status === 403 ? 403 : 502 });
    if (r.status === 403) break; // signed in, but this account can't open the order dashboard
  }
  throw last || Object.assign(new Error("IMS order lookup failed."), { status: 502 });
}

// SOs already saved as cancelled by this server instance, so repeat lookups don't query Supabase again.
const savedCancelled = new Set();
async function rememberCancelled(orders) {
  if (!dbConfigured()) return;
  const sos = [...new Set(orders.filter((o) => o.status === "Cancelled" && o.soNumber).map((o) => String(o.soNumber).trim()))]
    .filter((so) => so && !savedCancelled.has(so.toUpperCase())).slice(0, 20);
  for (const so of sos) {
    try {
      const rows = await db(`pi_orders?select=id,ims&ims->so_numbers=cs.${encodeURIComponent(JSON.stringify([so]))}`);
      for (const r of rows || []) {
        const ims = r.ims && typeof r.ims === "object" ? r.ims : {};
        const have = (ims.cancelled_sos || []).map(String);
        if (have.some((x) => x.toUpperCase() === so.toUpperCase())) continue;
        await db(`pi_orders?id=eq.${encodeURIComponent(r.id)}`, { method: "PATCH", prefer: "return=minimal", body: { ims: { ...ims, cancelled_sos: [...have, so].slice(0, 20) } } });
      }
      if ((rows || []).length) savedCancelled.add(so.toUpperCase());
    } catch (e) { console.error("Could not save a cancelled SO:", e.message); }
  }
}

// IMS stages that mean the warehouse is working on the order, so payment has been approved.
const PAID_STAGES = new Set(["picking", "on_table", "in_reserve", "dispatched"]);
const AUTO_PAID_BY = "ims-auto";
const savedPaid = new Set();
async function rememberPaid(orders) {
  if (!dbConfigured()) return;
  const sos = [...new Set(orders.filter((o) => o.soNumber && PAID_STAGES.has(stageOf(o))).map((o) => String(o.soNumber).trim()))]
    .filter((so) => so && !savedPaid.has(so.toUpperCase())).slice(0, 30);
  for (const so of sos) {
    try {
      const rows = await db(`pi_orders?select=id,ims,payment_status&ims->so_numbers=cs.${encodeURIComponent(JSON.stringify([so]))}`);
      for (const r of rows || []) {
        const ims = r.ims && typeof r.ims === "object" ? r.ims : {};
        if (r.payment_status === "paid" || ims.auto_paid_at) continue; // already paid, or auto-set once before
        const stage = stageOf(orders.find((o) => String(o.soNumber).trim() === so) || {});
        const now = new Date().toISOString();
        await db(`pi_orders?id=eq.${encodeURIComponent(r.id)}`, {
          method: "PATCH", prefer: "return=minimal",
          body: { payment_status: "paid", payment_updated_at: now, payment_updated_by: AUTO_PAID_BY, ims: { ...ims, auto_paid_at: now, auto_paid_stage: stage } }
        });
      }
      // Remember the SO only once its order was found: an order not synced to the team history yet
      // gets another chance on the next lookup.
      if ((rows || []).length) savedPaid.add(so.toUpperCase());
    } catch (e) {
      // Payment status columns not set up yet (supabase/pi_orders_payment.sql): nothing to do.
      if (/payment_(status|updated)/i.test(String(e && e.message))) return;
      console.error("Could not auto-mark an SO as paid:", e.message);
    }
  }
}

async function ordersLookup(token, b, res) {
  if (!token) return res.status(401).json({ error: "Please sign in to IMS again." });
  try {
    const { orders, asOf } = await loadBundle(token, b.fresh === true);
    let list;
    if (Array.isArray(b.so) && b.so.length) {
      const want = new Set(b.so.slice(0, 200).map((x) => String(x).trim().toUpperCase()).filter(Boolean));
      list = orders.filter((o) => want.has(String(o.soNumber || "").toUpperCase()));
    } else {
      const q = String(b.q || "").trim().toLowerCase();
      if (q.length < 2) return res.status(400).json({ error: "Type at least 2 characters of a PO, SO, customer name or code." });
      const has = (v) => v && String(v).toLowerCase().includes(q);
      list = orders.filter((o) => has(o.poNumber) || has(o.soNumber) || has(o.customerName) || has(o.customerCode));
    }
    list.sort((a, c) => String(c.poDate || "").localeCompare(String(a.poDate || "")));
    const total = list.length;
    await rememberCancelled(list.slice(0, 200));
    const paidBefore = savedPaid.size;
    await rememberPaid(list.slice(0, 200));
    const autoPaid = savedPaid.size > paidBefore;
    return res.status(200).json({ ok: true, total, asOf, autoPaid, orders: list.slice(0, 40).map(slimOrder) });
  } catch (e) {
    if (e.status === 401) return res.status(403).json({ error: "IMS didn't accept your sign-in for order lookup. Sign out and sign in again.", sessionRejected: true });
    if (e.status === 403) return res.status(403).json({ error: "Your IMS account doesn't have access to the order dashboard. Ask the IMS team for the Order & Outbound dashboard role.", noAccess: true });
    return res.status(502).json({ error: e.message });
  }
}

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
  if (b.op === "orders") return ordersLookup(token, b, res);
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
      if (!authConfigured()) return res.status(503).json({ error: "Sign-in isn't set up on the server (no server secret found in Vercel)." });
      const app = signSession(b.email);
      await logActivity(app.email, "signin", req.headers["user-agent"]); // Team activity; never blocks sign-in
      // exp: the app pass (7 days). imsExp: the IMS session itself, which IMS ends at midnight India time.
      return res.status(200).json({ token: parsed.token, appToken: app.token, email: app.email, exp: app.exp, imsExp: endOfDayIST() });
    }
    if (r.status === 401 && op.auth !== false) {
      return res.status(401).json({ ...parsed, error: "Your IMS session has expired. Please sign in again.", expired: true });
    }
    return res.status(r.status).json(parsed);
  } catch (e) {
    return res.status(502).json({ error: `Could not reach IMS: ${e.message}` });
  }
}
