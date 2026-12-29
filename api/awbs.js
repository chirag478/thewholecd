// Saved AWBs, per person, synced across devices (table public.saved_awbs, supabase/saved_awbs.sql).
// GET  -> the signed-in person's saved AWBs, most recently searched first.
// POST {action:"upsert", awbs:[...]} -> saves or updates AWBs (search, note) as the signed-in person.
// POST {action:"delete", awbs:["AWB1", ...]} -> removes them from the signed-in person's list.
// Nobody can read or change anyone else's list: every query is pinned to the signed-in email.
import { requireUser } from "./_auth.js";
import { db } from "./_supabase.js";

const SETUP = "Saved AWBs aren't synced yet. Run supabase/saved_awbs.sql once in the Supabase SQL Editor.";
const MAX = 200;
const txt = (v, max) => (v == null || v === "" ? null : String(v).slice(0, max));
// Same shape as api/track-awb.js gives it back (spaces removed); only plain AWB characters are kept.
const cleanAwb = (v) => { const a = String(v || "").replace(/\s+/g, "").slice(0, 40); return /^[A-Za-z0-9._\/-]+$/.test(a) ? a : ""; };
const time = (v) => { const d = new Date(v); return isNaN(d) ? new Date().toISOString() : d.toISOString(); };
const inList = (list) => `(${list.map((a) => `"${a}"`).join(",")})`;

function toRow(a, email) {
  const awb = cleanAwb(a && a.awb);
  if (!awb) return null;
  const url = txt(a.url, 500);
  return {
    email, awb,
    carrier: txt(a.carrier, 80),
    url: url && /^https?:\/\//i.test(url) ? url : null, // tracking links only
    status: txt(a.status, 200),
    note: txt(a.note, 300),
    searched_at: time(a.searched_at),
    updated_at: time(a.updated_at)
  };
}

export default async function handler(req, res) {
  const me = requireUser(req, res);
  if (!me) return;
  const email = String(me).toLowerCase();
  res.setHeader("Cache-Control", "no-store");
  const mine = `email=eq.${encodeURIComponent(email)}`;
  try {
    if (req.method === "GET") {
      const rows = await db(`saved_awbs?select=awb,carrier,url,status,note,searched_at,updated_at&${mine}&order=searched_at.desc&limit=${MAX}`);
      return res.status(200).json({ ok: true, awbs: rows || [] });
    }
    if (req.method !== "POST") return res.status(405).json({ ok: false, error: "Method not allowed" });
    const b = req.body || {};
    const list = Array.isArray(b.awbs) ? b.awbs.slice(0, MAX) : [];
    if (b.action === "upsert") {
      const byAwb = new Map();
      list.map((a) => toRow(a, email)).filter(Boolean).forEach((r) => byAwb.set(r.awb, r));
      const rows = [...byAwb.values()];
      if (rows.length) await db("saved_awbs?on_conflict=email,awb", { method: "POST", body: rows, prefer: "resolution=merge-duplicates,return=minimal" });
      return res.status(200).json({ ok: true, saved: rows.map((r) => r.awb) });
    }
    if (b.action === "delete") {
      const awbs = [...new Set(list.map(cleanAwb).filter(Boolean))];
      if (awbs.length) await db(`saved_awbs?${mine}&awb=in.${encodeURIComponent(inList(awbs))}`, { method: "DELETE", prefer: "return=minimal" });
      return res.status(200).json({ ok: true, deleted: awbs });
    }
    return res.status(400).json({ ok: false, error: "Unknown action." });
  } catch (e) {
    if (e && e.setup === "awbs") return res.status(503).json({ ok: false, setup: true, error: SETUP });
    return res.status(e.status || 502).json({ ok: false, error: e.message || "Could not reach the database." });
  }
}
