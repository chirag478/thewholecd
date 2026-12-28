// Setup check, safe to call without signing in: reports only whether things are configured
// (variable NAMES, never values) and whether the order table answers.
import { dbConfigured, dbVarNames, db } from "./_supabase.js";
import { authConfigured } from "./_auth.js";
import { gmailClientReady, gmailConfigured } from "./_gmail.js";

export default async function handler(req, res) {
  // How many admins ADMIN_EMAILS lists: a count only, never the emails.
  const admins = String(process.env.ADMIN_EMAILS || "").split(/[\s,;]+/).filter((e) => e.includes("@")).length;
  // Leads tab: whether the Google client and the inbox key are set (never their values), and how many extra viewers.
  const leadViewers = String(process.env.LEADS_EMAILS || "").split(/[\s,;]+/).filter((e) => e.includes("@")).length;
  const leads = { googleClient: gmailClientReady(), inbox: gmailConfigured(), viewers: leadViewers };
  const out = { ok: true, signIn: authConfigured(), admins, leads, supabase: { configured: dbConfigured(), ...dbVarNames(), table: "unknown" } };
  if (out.supabase.configured) {
    try { await db("pi_orders?select=id&limit=1"); out.supabase.table = "ok"; }
    catch (e) { out.supabase.table = e.message; }
    try { await db("pi_orders?select=payment_status&limit=1"); out.supabase.paymentStatus = "ok"; }
    catch (e) { out.supabase.paymentStatus = /payment_status/i.test(e.message) ? "run supabase/pi_orders_payment.sql" : e.message; }
    try { await db("pi_orders_deleted?select=log_id&limit=1"); out.supabase.deletedLog = "ok"; }
    catch (e) { out.supabase.deletedLog = e.setup === "deleted" ? "run supabase/pi_orders_deleted.sql" : e.message; }
    try { await db("app_activity_people?select=email&limit=1"); out.supabase.activityLog = "ok"; }
    catch (e) { out.supabase.activityLog = e.setup === "activity" ? "run supabase/app_activity.sql" : e.message; }
    try { await db("partner_leads?select=thread_id&limit=1"); out.supabase.leads = "ok"; }
    catch (e) { out.supabase.leads = e.setup === "leads" ? "run supabase/partner_leads.sql" : e.message; }
  }
  res.setHeader("Cache-Control", "no-store");
  return res.status(200).json(out);
}
