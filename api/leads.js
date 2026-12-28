// Leads tab: the partnerships inbox, sorted. Table public.partner_leads (supabase/partner_leads.sql).
// GET  [?refresh=1] -> reads new or changed threads from Gmail (read-only), sorts them with the free rules
//   in _leads.js, saves the result and returns every thread of the last 60 days, best leads first.
//   A big first read is done in parts: the answer says more:true and the browser asks again.
// POST {threadId, status?, owner?, bucket?} -> sets the pipeline status, owner, or moves a mail to
//   another bucket ("Not a lead" / "It's a lead"). Anyone who can see Leads can do this.
// Who can see it: admins (ADMIN_EMAILS) plus anyone in LEADS_EMAILS. Never listed in the code.
import { requireUser, isAdmin, canSeeLeads } from "./_auth.js";
import { db } from "./_supabase.js";
import { gmail, gmailConfigured, gmailClientReady, threadFacts, GmailError } from "./_gmail.js";
import { classify, BUCKETS } from "./_leads.js";

const STATUSES = ["new", "contacted", "talks", "won", "pass"];
const WINDOW_DAYS = 60;
const QUERY = `in:inbox newer_than:${WINDOW_DAYS}d -category:promotions -category:social`;
const SETUP = "Leads isn't set up yet. Run supabase/partner_leads.sql once in the Supabase SQL Editor.";
const isMissing = (e) => /partner_leads/i.test(String(e && e.message)) && /does not exist|Could not find the table/i.test(String(e && e.message));
const COLS = "thread_id,history_id,subject,sender_name,sender_email,sender_domain,first_at,last_at,last_their_at,their_count,our_count,last_from_us,unread,auto_bucket,bucket_override,score,kind,company,city,size_hint,deadline,summary,status,owner,updated_by,updated_at";

let mailbox = ""; // the connected inbox's own address, read from Gmail once per server instance

async function sync(existing, budgetMs) {
  const stop = Date.now() + budgetMs;
  if (!mailbox) mailbox = String((await gmail("profile")).emailAddress || "").toLowerCase();
  const ourDomain = mailbox.split("@")[1] || "";
  // Thread ids + history ids are cheap; only new or changed threads are opened.
  const listed = [];
  let pageToken = "";
  for (let i = 0; i < 4; i++) {
    const d = await gmail(`threads?maxResults=100&q=${encodeURIComponent(QUERY)}${pageToken ? `&pageToken=${pageToken}` : ""}`);
    listed.push(...(d.threads || []));
    pageToken = d.nextPageToken;
    if (!pageToken) break;
  }
  const todo = listed.filter((t) => existing.get(t.id) !== String(t.historyId));
  let done = 0;
  const rows = [];
  for (let i = 0; i < todo.length && Date.now() < stop; i += 6) {
    const batch = todo.slice(i, i + 6);
    const got = await Promise.all(batch.map((t) => gmail(`threads/${t.id}?format=full`).catch((e) => (e.status === 429 ? "slow" : null))));
    if (got.includes("slow")) break; // Gmail asked us to slow down: carry on next time
    got.forEach((th, k) => {
      done++;
      const f = th && threadFacts(th, ourDomain);
      if (!f) { rows.push({ thread_id: batch[k].id, history_id: String(batch[k].historyId), auto_bucket: "skip" }); return; }
      const c = classify({ from: f.sender_email, name: f.sender_name, subject: f.subject, text: f.text, count: f.their_count + f.our_count, fromUs: f.our_count, lastFromUs: f.last_from_us });
      const { text, ...facts } = f;
      rows.push({ ...facts, auto_bucket: c.bucket, score: c.score, kind: c.kind, company: c.company, city: c.city, size_hint: c.size, deadline: c.deadline, summary: c.summary });
    });
  }
  if (rows.length) await db("partner_leads?on_conflict=thread_id", { method: "POST", body: rows, prefer: "resolution=merge-duplicates,return=minimal" });
  return { listed: listed.length, todo: todo.length, done, more: done < todo.length };
}

export default async function handler(req, res) {
  const email = requireUser(req, res);
  if (!email) return;
  res.setHeader("Cache-Control", "no-store");
  if (!canSeeLeads(email)) return res.status(403).json({ ok: false, error: "Leads is only open to the partnerships team." });
  const admin = isAdmin(email);
  try {
    if (req.method === "POST") {
      const b = req.body || {};
      const id = String(b.threadId || "").replace(/[^a-f0-9]/gi, "").slice(0, 40);
      if (!id) return res.status(400).json({ ok: false, error: "Which mail?" });
      const patch = { updated_by: email, updated_at: new Date().toISOString() };
      if (b.status !== undefined) { if (!STATUSES.includes(b.status)) return res.status(400).json({ ok: false, error: "Unknown status." }); patch.status = b.status; }
      if (b.owner !== undefined) patch.owner = String(b.owner || "").trim().slice(0, 60) || null;
      if (b.bucket !== undefined) { if (b.bucket !== null && !BUCKETS.includes(b.bucket)) return res.status(400).json({ ok: false, error: "Unknown bucket." }); patch.bucket_override = b.bucket; }
      const out = await db(`partner_leads?thread_id=eq.${id}`, { method: "PATCH", body: patch, prefer: "return=representation" });
      if (!out || !out.length) return res.status(404).json({ ok: false, error: "That mail isn't in Leads any more." });
      return res.status(200).json({ ok: true, lead: out[0] });
    }
    if (req.method !== "GET") return res.status(405).json({ ok: false, error: "Method not allowed" });

    if (!gmailConfigured()) return res.status(200).json({ ok: true, connected: false, clientReady: gmailClientReady(), admin });
    const since = new Date(Date.now() - (WINDOW_DAYS + 30) * 24 * 3600 * 1000).toISOString();
    const load = () => db(`partner_leads?select=${COLS}&or=(last_at.gte.${since},last_at.is.null)&limit=2000`);
    let rows = await load();
    let progress = null, syncError = null;
    try {
      progress = await sync(new Map((rows || []).map((r) => [r.thread_id, r.history_id])), req.query && req.query.refresh ? 8000 : 6000);
      if (progress.done) rows = await load();
    } catch (e) {
      if (isMissing(e)) throw e;
      syncError = e.message; // still show what was read before
      if (e instanceof GmailError && e.setup) return res.status(200).json({ ok: true, connected: false, clientReady: gmailClientReady(), admin, error: e.message });
    }
    const leads = (rows || []).filter((r) => r.auto_bucket && r.auto_bucket !== "skip").map(({ history_id, ...r }) => ({ ...r, bucket: r.bucket_override || r.auto_bucket }));
    return res.status(200).json({ ok: true, connected: true, admin, mailbox, syncedAt: new Date().toISOString(), progress, syncError, leads });
  } catch (e) {
    if (isMissing(e)) return res.status(503).json({ ok: false, setup: true, error: SETUP });
    return res.status(e.status || 502).json({ ok: false, error: e.message || "Could not load leads." });
  }
}
