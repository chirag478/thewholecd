// Shared PI order history, stored in the Supabase table public.pi_orders (see supabase/pi_orders.sql).
// GET  -> every order from everyone, newest first.
// POST {action:"upsert", orders:[...]} -> saves orders as the signed-in user.
// POST {action:"delete", id} -> deletes an order, only if the signed-in user placed it.
import { requireUser } from "./_auth.js";
import { db } from "./_supabase.js";

const COLS = "id,placed_by,placed_at,updated_at,customer_code,customer_name,customer_city,po_number,po_date,filename,total_qty,total_value,ims,rows";
const inList = (ids) => `(${ids.map((id) => `"${String(id).replace(/["\\]/g, "")}"`).join(",")})`;
const txt = (v, max = 500) => (v == null ? null : String(v).slice(0, max));

function cleanRows(rows) {
  return (Array.isArray(rows) ? rows : []).slice(0, 500).map((r) => ({
    po_number: txt(r.po_number, 60), po_date: txt(r.po_date, 20), po_expiry_date: txt(r.po_expiry_date, 20),
    customer_code: txt(r.customer_code, 40), po_line_id: txt(r.po_line_id, 20), sku: txt(r.sku, 80),
    po_mrp: txt(r.po_mrp, 20), order_qty: Number(r.order_qty) || 0, so_number: "", so_line_id: ""
  }));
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
    ims: r.ims || undefined, rows: r.rows || []
  };
}

export default async function handler(req, res) {
  const email = requireUser(req, res);
  if (!email) return;
  try {
    if (req.method === "GET") {
      const data = await db(`pi_orders?select=${COLS}&order=placed_at.desc&limit=5000`);
      return res.status(200).json({ ok: true, me: email, orders: (data || []).map(fromRecord) });
    }
    if (req.method !== "POST") return res.status(405).json({ ok: false, error: "Method not allowed" });
    const b = req.body || {};

    if (b.action === "delete") {
      if (!b.id) return res.status(400).json({ ok: false, error: "Order ID missing." });
      const gone = await db(`pi_orders?id=eq.${encodeURIComponent(b.id)}&placed_by=eq.${encodeURIComponent(email)}`, { method: "DELETE", prefer: "return=representation" });
      if (gone && gone.length) return res.status(200).json({ ok: true, deleted: gone.length });
      const still = await db(`pi_orders?select=id&id=eq.${encodeURIComponent(b.id)}`);
      return res.status(200).json({ ok: true, deleted: 0, notYours: !!(still && still.length) });
    }

    if (b.action === "upsert") {
      const orders = (Array.isArray(b.orders) ? b.orders : []).filter((o) => o && o.id).slice(0, 200);
      if (!orders.length) return res.status(200).json({ ok: true, saved: [], skipped: [] });
      // Never overwrite an order someone else placed.
      const existing = await db(`pi_orders?select=id,placed_by&id=in.${encodeURIComponent(inList(orders.map((o) => o.id)))}`);
      const theirs = new Set((existing || []).filter((r) => r.placed_by !== email).map((r) => r.id));
      const mine = orders.filter((o) => !theirs.has(String(o.id)));
      if (mine.length) {
        await db("pi_orders?on_conflict=id", { method: "POST", body: mine.map((o) => toRecord(o, email)), prefer: "resolution=merge-duplicates,return=minimal" });
      }
      return res.status(200).json({ ok: true, saved: mine.map((o) => String(o.id)), skipped: [...theirs] });
    }
    return res.status(400).json({ ok: false, error: "Unknown action." });
  } catch (err) {
    return res.status(err.status || 502).json({ ok: false, error: err.message || "Could not reach the order database." });
  }
}
