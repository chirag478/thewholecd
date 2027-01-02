// Shared PI order history, stored in the Supabase table public.pi_orders (see supabase/pi_orders.sql).
// GET  -> every order from everyone, newest first.
// POST {action:"upsert", orders:[...]} -> saves orders as the signed-in user.
// POST {action:"delete", id} -> deletes an order, only if the signed-in user placed it. The full order is
//   first copied into pi_orders_deleted (who, when, what); if that log can't be written, nothing is deleted.
// POST {action:"restore", logId} -> Undo: puts a just-deleted order back (own deletes only, within 15 minutes)
//   and removes its log entry, since the delete never really happened.
// POST {action:"status", id, status} -> sets the payment status ("pending" | "paid"), only if the signed-in user placed it.
import { requireUser, isAdmin } from "./_auth.js";
import { db } from "./_supabase.js";

const COLS = "id,placed_by,placed_at,updated_at,customer_code,customer_name,customer_city,po_number,po_date,filename,total_qty,total_value,ims,rows";
// Payment status columns come from supabase/pi_orders_payment.sql; until that's run the app works without them.
const PAY_COLS = ",payment_status,payment_updated_at,payment_updated_by";
const PAY_STATUSES = ["pending", "paid"];
const isMissingPayCols = (e) => /payment_(status|updated)/i.test(String(e && e.message));
const PAY_SETUP = "Payment status isn't set up yet. Run supabase/pi_orders_payment.sql once in the Supabase SQL Editor.";
const inList = (ids) => `(${ids.map((id) => `"${String(id).replace(/["\\]/g, "")}"`).join(",")})`;
const txt = (v, max = 500) => (v == null ? null : String(v).slice(0, max));

function cleanRows(rows) {
  return (Array.isArray(rows) ? rows : []).slice(0, 500).map((r) => ({
    po_number: txt(r.po_number, 60), po_date: txt(r.po_date, 20), po_expiry_date: txt(r.po_expiry_date, 20),
    customer_code: txt(r.customer_code, 40), po_line_id: txt(r.po_line_id, 20), sku: txt(r.sku, 80),
    po_mrp: txt(r.po_mrp, 20), order_qty: Number(r.order_qty) || 0, so_number: "", so_line_id: ""
  }));
}

// PI value per SO (from the IMS create reply), so a partly cancelled order can leave out just that SO.
function cleanSoValues(v) {
  if (!v || typeof v !== "object") return undefined;
  const out = {};
  Object.entries(v).slice(0, 20).forEach(([k, n]) => { if (Number.isFinite(Number(n))) out[String(k).slice(0, 40)] = Number(n); });
  return Object.keys(out).length ? out : undefined;
}

function toRecord(o, email) {
  const rows = cleanRows(o.rows);
  const placed = new Date(o.placed_at);
  return {
    id: txt(o.id, 80),
    placed_by: email,
    placed_at: isNaN(placed) ? new Date().toISOString() : placed.toISOString(),
    updated_at: new Date().toISOString(),
    customer_code: txt(o.customer_code, 40), customer_name: txt(o.customer_name, 200), customer_city: txt(o.customer_city, 100),
    po_number: txt(o.po_number, 60), po_date: txt(o.po_date, 20), filename: txt(o.filename, 200),
    total_qty: rows.reduce((t, r) => t + Number(r.order_qty || 0), 0),
    total_value: rows.reduce((t, r) => t + Number(r.order_qty || 0) * Number(r.po_mrp || 0), 0),
    ims: o.ims && typeof o.ims === "object" ? {
      po_numbers: (o.ims.po_numbers || []).map(String).slice(0, 20),
      so_numbers: (o.ims.so_numbers || []).map(String).slice(0, 20),
      so_ids: (o.ims.so_ids || []).map(String).slice(0, 20),
      pi_value: o.ims.pi_value == null ? null : Number(o.ims.pi_value),
      so_values: cleanSoValues(o.ims.so_values),
      cancelled_sos: (o.ims.cancelled_sos || []).map(String).slice(0, 20),
      auto_paid_at: txt(o.ims.auto_paid_at, 40) || undefined,
      auto_paid_stage: txt(o.ims.auto_paid_stage, 20) || undefined,
      // Orders added from a Track lookup (Liquidation "LQ/...", Sample "Sample/..." or any SO): what kind it is,
      // where it came from, and where it was sent (address and contact, as confirmed when it was added).
      kind: ["pi", "liquidation", "sample"].includes(o.ims.kind) ? o.ims.kind : undefined,
      source: o.ims.source === "ims" ? "ims" : undefined,
      ship_to: o.ims.ship_to && typeof o.ims.ship_to === "object" ? {
        address: txt(o.ims.ship_to.address, 400) || undefined,
        contact: txt(o.ims.ship_to.contact, 120) || undefined,
        city: txt(o.ims.ship_to.city, 80) || undefined,
        state: txt(o.ims.ship_to.state, 60) || undefined
      } : undefined,
      warehouse: txt(o.ims.warehouse, 40) || undefined, // the IMS warehouse it ships from (orders added from Track)
      // Orders added from Track: the customer on the IMS order (often a general samples/liquidation account), when the
      // person picked who it's really for; new_customer = typed in by hand because they aren't on the customer list yet.
      ims_customer: o.ims.ims_customer && typeof o.ims.ims_customer === "object" ? { code: txt(o.ims.ims_customer.code, 40) || undefined, name: txt(o.ims.ims_customer.name, 200) || undefined } : undefined,
      new_customer: o.ims.new_customer === true ? true : undefined,
      manual: o.ims.manual === true ? true : undefined,
      uploaded_at: txt(o.ims.uploaded_at, 40)
    } : null,
    rows
  };
}

function fromRecord(r) {
  return {
    id: r.id, placed_by: r.placed_by, placed_at: r.placed_at, updated_at: r.updated_at, timestamp: r.placed_at,
    customer_code: r.customer_code || "", customer_name: r.customer_name || "", customer_city: r.customer_city || "",
    po_number: r.po_number || "", po_date: r.po_date || "", filename: r.filename || "",
    total_qty: Number(r.total_qty) || 0, total_value: Number(r.total_value) || 0,
    ims: r.ims || undefined, rows: r.rows || [],
    payment_status: PAY_STATUSES.includes(r.payment_status) ? r.payment_status : "pending",
    payment_updated_at: r.payment_updated_at || null, payment_updated_by: r.payment_updated_by || null
  };
}

// Admins (ADMIN_EMAILS, see isAdmin in _auth.js) can see every deleted order and restore any of them,
// at any time. Everyone else can only undo their own delete for 15 minutes.

export default async function handler(req, res) {
  const email = requireUser(req, res);
  if (!email) return;
  try {
    if (req.method === "GET" && req.query && req.query.view === "deleted") {
      if (!isAdmin(email)) return res.status(403).json({ ok: false, error: "Only admins can see deleted orders." });
      const rows = await db("pi_orders_deleted?select=log_id,order_id,deleted_by,deleted_at,placed_by,placed_at,customer_code,customer_name,so_numbers,total_value&order=deleted_at.desc&limit=200");
      return res.status(200).json({ ok: true, deleted: rows || [] });
    }
    if (req.method === "GET") {
      let data, paymentReady = true;
      try { data = await db(`pi_orders?select=${COLS}${PAY_COLS}&order=placed_at.desc&limit=5000`); }
      catch (e) {
        if (!isMissingPayCols(e)) throw e;
        paymentReady = false;
        data = await db(`pi_orders?select=${COLS}&order=placed_at.desc&limit=5000`);
      }
      return res.status(200).json({ ok: true, me: email, paymentReady, orders: (data || []).map(fromRecord), admin: isAdmin(email) });
    }
    if (req.method !== "POST") return res.status(405).json({ ok: false, error: "Method not allowed" });
    const b = req.body || {};

    if (b.action === "delete") {
      if (!b.id) return res.status(400).json({ ok: false, error: "Order ID missing." });
      const mine = await db(`pi_orders?select=*&id=eq.${encodeURIComponent(b.id)}&placed_by=eq.${encodeURIComponent(email)}`);
      if (!mine || !mine.length) {
        const still = await db(`pi_orders?select=id&id=eq.${encodeURIComponent(b.id)}`);
        return res.status(200).json({ ok: true, deleted: 0, notYours: !!(still && still.length) });
      }
      const row = mine[0];
      let logged;
      try {
        logged = await db("pi_orders_deleted", {
          method: "POST", prefer: "return=representation",
          body: [{
            order_id: row.id, deleted_by: email, deleted_at: new Date().toISOString(),
            placed_by: row.placed_by || null, placed_at: row.placed_at || null,
            customer_code: row.customer_code || null, customer_name: row.customer_name || null,
            so_numbers: ((row.ims && row.ims.so_numbers) || []).join(", ") || null,
            total_value: row.total_value ?? null, order_data: row
          }]
        });
      } catch (e) {
        if (e.setup === "deleted") return res.status(503).json({ ok: false, setup: true, error: e.message });
        throw e;
      }
      const gone = await db(`pi_orders?id=eq.${encodeURIComponent(b.id)}&placed_by=eq.${encodeURIComponent(email)}`, { method: "DELETE", prefer: "return=representation" });
      return res.status(200).json({ ok: true, deleted: (gone || []).length, logged: true, logId: logged && logged[0] ? logged[0].log_id : null });
    }

    if (b.action === "restore") {
      const logId = Number(b.logId);
      if (!Number.isInteger(logId) || logId <= 0) return res.status(400).json({ ok: false, error: "Nothing to undo." });
      const admin = isAdmin(email);
      const found = await db(`pi_orders_deleted?select=*&log_id=eq.${logId}${admin ? "" : `&deleted_by=eq.${encodeURIComponent(email)}`}`);
      const entry = found && found[0];
      if (!entry) return res.status(404).json({ ok: false, error: "That delete can't be undone any more." });
      const row = entry.order_data || {};
      if (!row.id) return res.status(422).json({ ok: false, error: "This log entry has no order to restore." });
      if (!admin) {
        if (Date.now() - new Date(entry.deleted_at).getTime() > 15 * 60 * 1000) return res.status(410).json({ ok: false, error: "Undo is only available for 15 minutes after deleting." });
        if (row.placed_by !== email) return res.status(403).json({ ok: false, error: "Only the person who placed an order can restore it." });
      }
      // Restored as it was, still under the person who placed it.
      await db("pi_orders?on_conflict=id", { method: "POST", prefer: "resolution=merge-duplicates,return=minimal", body: [row] });
      await db(`pi_orders_deleted?log_id=eq.${logId}`, { method: "DELETE" });
      return res.status(200).json({ ok: true, restored: row.id, order: fromRecord(row) });
    }

    if (b.action === "status") {
      if (!b.id) return res.status(400).json({ ok: false, error: "Order ID missing." });
      const status = String(b.status || "");
      if (!PAY_STATUSES.includes(status)) return res.status(400).json({ ok: false, error: "Unknown payment status." });
      let updated;
      try {
        updated = await db(`pi_orders?id=eq.${encodeURIComponent(b.id)}&placed_by=eq.${encodeURIComponent(email)}`, {
          method: "PATCH", prefer: "return=representation",
          body: { payment_status: status, payment_updated_at: new Date().toISOString(), payment_updated_by: email }
        });
      } catch (e) {
        if (isMissingPayCols(e)) return res.status(503).json({ ok: false, setup: true, error: PAY_SETUP });
        throw e;
      }
      if (updated && updated.length) return res.status(200).json({ ok: true, order: fromRecord(updated[0]) });
      const still = await db(`pi_orders?select=id&id=eq.${encodeURIComponent(b.id)}`);
      if (still && still.length) return res.status(403).json({ ok: false, notYours: true, error: "Only the person who created this PI can change its payment status." });
      return res.status(404).json({ ok: false, error: "This order isn't in the team history yet. Wait for it to sync, then try again." });
    }

    if (b.action === "upsert") {
      const orders = (Array.isArray(b.orders) ? b.orders : []).filter((o) => o && o.id).slice(0, 200);
      if (!orders.length) return res.status(200).json({ ok: true, saved: [], skipped: [] });
      // Never overwrite an order someone else placed.
      const existing = await db(`pi_orders?select=id,placed_by,ims&id=in.${encodeURIComponent(inList(orders.map((o) => o.id)))}`);
      const theirs = new Set((existing || []).filter((r) => r.placed_by !== email).map((r) => r.id));
      const mine = orders.filter((o) => !theirs.has(String(o.id)));
      if (mine.length) {
        // A cancellation or an automatic "paid" seen in IMS is saved by the server; an older copy from a
        // browser must not drop it.
        const before = Object.fromEntries((existing || []).map((r) => [r.id, r.ims || {}]));
        const records = mine.map((o) => {
          const rec = toRecord(o, email), prev = before[rec.id] || {};
          if (rec.ims && (prev.cancelled_sos || []).length) rec.ims.cancelled_sos = [...new Set([...rec.ims.cancelled_sos, ...prev.cancelled_sos.map(String)])].slice(0, 20);
          if (rec.ims && prev.auto_paid_at && !rec.ims.auto_paid_at) { rec.ims.auto_paid_at = prev.auto_paid_at; rec.ims.auto_paid_stage = prev.auto_paid_stage; }
          return rec;
        });
        await db("pi_orders?on_conflict=id", { method: "POST", body: records, prefer: "resolution=merge-duplicates,return=minimal" });
      }
      return res.status(200).json({ ok: true, saved: mine.map((o) => String(o.id)), skipped: [...theirs] });
    }
    return res.status(400).json({ ok: false, error: "Unknown action." });
  } catch (err) {
    return res.status(err.status || 502).json({ ok: false, error: err.message || "Could not reach the order database." });
  }
}
