// Setup check, safe to call without signing in: reports only whether things are configured
// (variable NAMES, never values) and whether the order table answers.
import { dbConfigured, dbVarNames, db } from "./_supabase.js";
import { authConfigured } from "./_auth.js";

export default async function handler(req, res) {
  // How many admins ADMIN_EMAILS lists: a count only, never the emails.
  const admins = String(process.env.ADMIN_EMAILS || "").split(/[\s,;]+/).filter((e) => e.includes("@")).length;
  const out = { ok: true, signIn: authConfigured(), admins, supabase: { configured: dbConfigured(), ...dbVarNames(), table: "unknown" } };
  if (out.supabase.configured) {
    try { await db("pi_orders?select=id&limit=1"); out.supabase.table = "ok"; }
    catch (e) { out.supabase.table = e.message; }
    try { await db("pi_orders?select=payment_status&limit=1"); out.supabase.paymentStatus = "ok"; }
    catch (e) { out.supabase.paymentStatus = /payment_status/i.test(e.message) ? "run supabase/pi_orders_payment.sql" : e.message; }
    try { await db("pi_orders_deleted?select=log_id&limit=1"); out.supabase.deletedLog = "ok"; }
    catch (e) { out.supabase.deletedLog = e.setup === "deleted" ? "run supabase/pi_orders_deleted.sql" : e.message; }
    try { await db("app_activity_people?select=email&limit=1"); out.supabase.activityLog = "ok"; }
    catch (e) { out.supabase.activityLog = e.setup === "activity" ? "run supabase/app_activity.sql" : e.message; }
    try { await db("saved_awbs?select=awb&limit=1"); out.supabase.savedAwbs = "ok"; }
    catch (e) { out.supabase.savedAwbs = e.setup === "awbs" ? "run supabase/saved_awbs.sql" : e.message; }
  }
  res.setHeader("Cache-Control", "no-store");
  return res.status(200).json(out);
}
