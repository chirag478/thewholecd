// Shared PI order history, kept in the "PI Orders" tab of the CD clients sheet.
// GET  -> every order from everyone (grouped by Order ID).
// POST {action:"upsert", orders:[...]} -> saves orders as the signed-in user.
// POST {action:"delete", id} -> deletes an order, only if the signed-in user placed it.
import { requireUser } from "./_auth.js";
import { callSheetScript } from "./_sheetscript.js";

// Column order of the "PI Orders" tab. The Apps Script writes this header if the tab is new.
export const ORDER_COLUMNS = [
  "Order ID", "Placed On (IST)", "Placed By", "Customer Code", "Customer Name", "City",
  "PO Number", "PO Date", "PO Expiry", "Line Id", "SKU", "MRP", "Qty", "Line Value",
  "IMS PO", "IMS Sales Orders", "PI Value", "File", "Placed At (ISO)", "Updated At (ISO)"
];

const s = (v) => (v == null ? "" : String(v));
function istText(iso) {
  const d = new Date(iso);
  if (isNaN(d)) return "";
  return d.toLocaleString("en-GB", { timeZone: "Asia/Kolkata", day: "2-digit", month: "2-digit", year: "numeric", hour: "2-digit", minute: "2-digit", hour12: false }).replace(",", "");
}

function orderToRows(o, email) {
  const ims = o.ims || {};
  const lines = Array.isArray(o.rows) && o.rows.length ? o.rows : [{}];
  return lines.map((r) => [
    s(o.id), istText(o.placed_at), email, s(o.customer_code || r.customer_code), s(o.customer_name), s(o.customer_city),
    s(r.po_number || o.po_number), s(r.po_date || o.po_date), s(r.po_expiry_date), s(r.po_line_id), s(r.sku),
    s(r.po_mrp), s(r.order_qty), String(Number(r.order_qty || 0) * Number(r.po_mrp || 0)),
    (ims.po_numbers || []).join(", "), (ims.so_numbers || []).join(", "), ims.pi_value == null ? "" : s(ims.pi_value),
    s(o.filename), s(o.placed_at), new Date().toISOString()
  ]);
}

function rowsToOrders(values) {
  if (!values || values.length < 2) return [];
  const head = values[0].map((h) => String(h).trim());
  const col = (name) => head.indexOf(name);
  const C = Object.fromEntries(ORDER_COLUMNS.map((n) => [n, col(n)]));
  const get = (row, name) => (C[name] >= 0 ? String(row[C[name]] ?? "").trim() : "");
  const byId = new Map();
  for (const row of values.slice(1)) {
    const id = get(row, "Order ID");
    if (!id) continue;
    let o = byId.get(id);
    if (!o) {
      const imsSo = get(row, "IMS Sales Orders");
      o = {
        id, placed_at: get(row, "Placed At (ISO)"), updated_at: get(row, "Updated At (ISO)"),
        placed_by: get(row, "Placed By").toLowerCase(),
        customer_code: get(row, "Customer Code"), customer_name: get(row, "Customer Name"), customer_city: get(row, "City"),
        po_number: get(row, "PO Number"), po_date: get(row, "PO Date"), filename: get(row, "File"), rows: [],
        ims: imsSo ? {
          so_numbers: imsSo.split(/,\s*/).filter(Boolean),
          po_numbers: get(row, "IMS PO").split(/,\s*/).filter(Boolean),
          pi_value: get(row, "PI Value") === "" ? null : Number(get(row, "PI Value"))
        } : undefined
      };
      byId.set(id, o);
    }
    if (get(row, "SKU")) {
      o.rows.push({
        po_number: get(row, "PO Number"), po_date: get(row, "PO Date"), po_expiry_date: get(row, "PO Expiry"),
        customer_code: get(row, "Customer Code"), po_line_id: get(row, "Line Id"), sku: get(row, "SKU"),
        po_mrp: get(row, "MRP"), order_qty: Number(get(row, "Qty")) || 0, so_number: "", so_line_id: ""
      });
    }
  }
  const orders = [...byId.values()].map((o) => ({
    ...o,
    timestamp: o.placed_at,
    total_qty: o.rows.reduce((t, r) => t + Number(r.order_qty || 0), 0),
    total_value: o.rows.reduce((t, r) => t + Number(r.order_qty || 0) * Number(r.po_mrp || 0), 0)
  }));
  orders.sort((a, b) => String(b.placed_at).localeCompare(String(a.placed_at)));
  return orders;
}

export default async function handler(req, res) {
  const email = requireUser(req, res);
  if (!email) return;
  try {
    if (req.method === "GET") {
      const data = await callSheetScript({ action: "ordersList", columns: ORDER_COLUMNS });
      return res.status(200).json({ ok: true, me: email, orders: rowsToOrders(data.values) });
    }
    if (req.method !== "POST") return res.status(405).json({ ok: false, error: "Method not allowed" });
    const b = req.body || {};
    if (b.action === "delete") {
      if (!b.id) return res.status(400).json({ ok: false, error: "Order ID missing." });
      const data = await callSheetScript({ action: "ordersDelete", id: String(b.id), email, columns: ORDER_COLUMNS });
      return res.status(200).json({ ok: true, deleted: data.deleted || 0, notYours: !!data.notYours });
    }
    if (b.action === "upsert") {
      const orders = (Array.isArray(b.orders) ? b.orders : []).filter((o) => o && o.id).slice(0, 200);
      if (!orders.length) return res.status(200).json({ ok: true, saved: [], skipped: [] });
      const payload = orders.map((o) => ({ id: String(o.id), rows: orderToRows(o, email) }));
      const data = await callSheetScript({ action: "ordersUpsert", email, columns: ORDER_COLUMNS, orders: payload });
      return res.status(200).json({ ok: true, saved: data.saved || [], skipped: data.skipped || [] });
    }
    return res.status(400).json({ ok: false, error: "Unknown action." });
  } catch (err) {
    return res.status(err.status || 502).json({ ok: false, error: err.message || "Could not reach the order sheet." });
  }
}
