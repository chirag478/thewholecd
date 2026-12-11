// Records who uses THE WHOLE CD in the Supabase table public.app_activity (supabase/app_activity.sql).
// Logging never gets in the way: if the table is missing or Supabase is down, the sign-in or visit
// still goes ahead and the error is only written to the server log.
import { db, dbConfigured } from "./_supabase.js";

export function deviceOf(ua) {
  const s = String(ua || "");
  if (/iPhone|iPod/i.test(s)) return "iPhone";
  if (/iPad/i.test(s)) return "iPad";
  if (/Android/i.test(s)) return /Mobile/i.test(s) ? "Android phone" : "Android tablet";
  if (/Windows/i.test(s)) return "Windows";
  if (/Macintosh|Mac OS X/i.test(s)) return "Mac";
  if (/CrOS/i.test(s)) return "Chromebook";
  if (/Linux/i.test(s)) return "Linux";
  return "Other";
}

export async function logActivity(email, kind, ua) {
  if (!dbConfigured() || !email) return false;
  try {
    await db("app_activity", {
      method: "POST",
      body: { email: String(email).trim().toLowerCase().slice(0, 200), kind, device: deviceOf(ua) },
      prefer: "return=minimal"
    });
    return true;
  } catch (e) {
    console.error(`activity log (${kind}) failed: ${e.message}`);
    return false;
  }
}
