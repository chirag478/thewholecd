// Team activity: who signs in to THE WHOLE CD and when (table public.app_activity, supabase/app_activity.sql).
// POST {kind:"visit"} -> records that the signed-in user opened the app (the browser sends this at most once an hour).
//   Sign-ins themselves are recorded by api/ims.js when the email code is confirmed.
// GET  -> admins only (ADMIN_EMAILS): one line per person plus today's and this week's counts.
import { requireUser, isAdmin } from "./_auth.js";
import { db } from "./_supabase.js";
import { logActivity } from "./_activity.js";

const SETUP = "Team activity isn't set up yet. Run supabase/app_activity.sql once in the Supabase SQL Editor.";
const isMissing = (e) => e && e.setup === "activity";

// Midnight in India, as a UTC ISO time.
function startOfDayIST(now = Date.now()) {
  const IST = 5.5 * 3600 * 1000;
  const d = new Date(now + IST);
  d.setUTCHours(0, 0, 0, 0);
  return new Date(d.getTime() - IST);
}

export default async function handler(req, res) {
  const email = requireUser(req, res);
  if (!email) return;
  res.setHeader("Cache-Control", "no-store");
  try {
    if (req.method === "POST") {
      const b = req.body || {};
      if (b.kind !== "visit") return res.status(400).json({ ok: false, error: "Unknown action." });
      const ok = await logActivity(email, "visit", req.headers["user-agent"]);
      return res.status(200).json({ ok: true, logged: ok });
    }
    if (req.method !== "GET") return res.status(405).json({ ok: false, error: "Method not allowed" });
    if (!isAdmin(email)) return res.status(403).json({ ok: false, error: "Only admins can see team activity." });

    const today = startOfDayIST();
    const week = new Date(today.getTime() - 6 * 24 * 3600 * 1000);
    const [people, recent] = await Promise.all([
      db("app_activity_people?select=email,first_seen,last_seen,sign_ins,visits,last_device&order=last_seen.desc&limit=1000"),
      db(`app_activity?select=email,kind,at&at=gte.${week.toISOString()}&order=at.desc&limit=5000`)
    ]);
    const list = (people || []).map((p) => ({ ...p, sign_ins: Number(p.sign_ins) || 0, visits: Number(p.visits) || 0 }));
    const t = today.getTime();
    const todayRows = (recent || []).filter((r) => new Date(r.at).getTime() >= t);
    return res.status(200).json({
      ok: true,
      totals: {
        people: list.length,
        activeToday: new Set(todayRows.map((r) => r.email)).size,
        activeWeek: new Set((recent || []).map((r) => r.email)).size,
        signInsToday: todayRows.filter((r) => r.kind === "signin").length,
        signInsWeek: (recent || []).filter((r) => r.kind === "signin").length
      },
      people: list
    });
  } catch (e) {
    if (isMissing(e)) return res.status(503).json({ ok: false, setup: true, error: SETUP });
    return res.status(e.status || 502).json({ ok: false, error: e.message || "Could not reach the database." });
  }
}
