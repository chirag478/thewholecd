// Read-only access to the partnerships Gmail inbox (Leads tab), through Google's Gmail API.
// Needs three Vercel environment variables: GOOGLE_CLIENT_ID and GOOGLE_CLIENT_SECRET (an OAuth client
// in Google Cloud, free) and GMAIL_REFRESH_TOKEN (made once by ⋯ → Leads → Connect, see api/gmail-connect.js).
// The only permission asked for is gmail.readonly: the app can never send, change or delete mail.

export const GMAIL_SCOPE = "https://www.googleapis.com/auth/gmail.readonly";
const TOKEN_URL = process.env.GOOGLE_TOKEN_URL || "https://oauth2.googleapis.com/token";
const API = (process.env.GMAIL_API_URL || "https://gmail.googleapis.com/gmail/v1").replace(/\/+$/, "");

export class GmailError extends Error {
  constructor(message, status = 502, extra = {}) { super(message); this.status = status; Object.assign(this, extra); }
}

export function gmailClientReady() {
  return !!(process.env.GOOGLE_CLIENT_ID && process.env.GOOGLE_CLIENT_SECRET);
}
export function gmailConfigured() {
  return gmailClientReady() && !!process.env.GMAIL_REFRESH_TOKEN;
}

let cached = { token: "", exp: 0 };
async function accessToken() {
  if (!gmailConfigured()) throw new GmailError("The partnerships inbox isn't connected yet.", 503, { setup: true });
  if (cached.token && cached.exp > Date.now() + 60000) return cached.token;
  const r = await fetch(TOKEN_URL, {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({
      client_id: process.env.GOOGLE_CLIENT_ID,
      client_secret: process.env.GOOGLE_CLIENT_SECRET,
      refresh_token: process.env.GMAIL_REFRESH_TOKEN,
      grant_type: "refresh_token"
    })
  });
  const d = await r.json().catch(() => ({}));
  if (!r.ok || !d.access_token) {
    const expired = d.error === "invalid_grant";
    throw new GmailError(expired
      ? "Google stopped accepting the inbox connection (it was revoked or the password changed). An admin needs to connect the inbox again: ⋯ → Leads → Connect."
      : `Google sign-in failed: ${d.error_description || d.error || r.status}`, 502, { setup: expired });
  }
  cached = { token: d.access_token, exp: Date.now() + (Number(d.expires_in) || 3000) * 1000 };
  return cached.token;
}

export async function gmail(path, token) {
  const t = token || await accessToken();
  const r = await fetch(`${API}/users/me/${path}`, { headers: { Authorization: `Bearer ${t}` } });
  const d = await r.json().catch(() => ({}));
  if (!r.ok) throw new GmailError(`Gmail: ${(d.error && d.error.message) || r.status}`, r.status === 429 ? 429 : 502);
  return d;
}

// Exchange the one-time code from Google's consent screen for a long-lived refresh token.
export async function exchangeCode(code, redirectUri) {
  const r = await fetch(TOKEN_URL, {
    method: "POST",
    headers: { "Content-Type": "application/x-www-form-urlencoded" },
    body: new URLSearchParams({
      code, redirect_uri: redirectUri, grant_type: "authorization_code",
      client_id: process.env.GOOGLE_CLIENT_ID, client_secret: process.env.GOOGLE_CLIENT_SECRET
    })
  });
  const d = await r.json().catch(() => ({}));
  if (!r.ok) throw new GmailError(`Google: ${d.error_description || d.error || r.status}`, 400);
  return d; // { access_token, refresh_token, ... }
}

// ---- Reading messages ----
const header = (m, name) => ((m.payload && m.payload.headers) || []).find((h) => h.name.toLowerCase() === name.toLowerCase())?.value || "";
export function parseFrom(v) {
  const s = String(v || "");
  const m = s.match(/^\s*"?([^"<]*?)"?\s*<([^>]+)>/);
  return m ? { name: m[1].trim(), email: m[2].trim().toLowerCase() } : { name: "", email: s.trim().toLowerCase() };
}
const decode = (data) => Buffer.from(String(data || "").replace(/-/g, "+").replace(/_/g, "/"), "base64").toString("utf8");
function findPart(p, type) {
  if (!p) return null;
  if (p.mimeType === type && p.body && p.body.data) return p;
  for (const c of p.parts || []) { const f = findPart(c, type); if (f) return f; }
  return null;
}
const htmlToText = (h) => String(h)
  .replace(/<(style|script)[\s\S]*?<\/\1>/gi, " ")
  .replace(/<br\s*\/?>|<\/(p|div|tr|li|h\d)>/gi, "\n")
  .replace(/<[^>]+>/g, " ")
  .replace(/&nbsp;/g, " ").replace(/&amp;/g, "&").replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&#39;|&rsquo;/g, "'").replace(/&quot;/g, '"');

// The new text of a message: plain text if there is one, without the quoted earlier mails or signatures' legal blocks.
export function messageText(m, max = 4000) {
  const plain = findPart(m.payload, "text/plain");
  let t = plain ? decode(plain.body.data) : "";
  if (!t) { const html = findPart(m.payload, "text/html"); t = html ? htmlToText(decode(html.body.data)) : (m.snippet || ""); }
  t = t.split(/\n\s*On .{6,120}wrote:\s*\n|\n-{2,}\s*Forwarded message|\n_{8,}|\nFrom: .+\nSent: /)[0];
  t = t.split("\n").filter((l) => !/^\s*>/.test(l)).join("\n");
  return t.replace(/[ \t]+/g, " ").replace(/\n{3,}/g, "\n\n").trim().slice(0, max);
}

// One thread -> what the Leads tab needs. `ourDomain` marks replies from the team.
export function threadFacts(thread, ourDomain) {
  const msgs = (thread.messages || []).filter((m) => !(m.labelIds || []).includes("DRAFT"));
  const isUs = (m) => parseFrom(header(m, "From")).email.endsWith("@" + ourDomain);
  const theirs = msgs.filter((m) => !isUs(m));
  if (!theirs.length) return null; // a mail the team sent first, not an incoming enquiry
  const first = theirs[0], last = msgs[msgs.length - 1], lastTheirs = theirs[theirs.length - 1];
  const from = parseFrom(header(first, "From"));
  return {
    thread_id: thread.id,
    history_id: String(thread.historyId || ""),
    subject: header(first, "Subject").slice(0, 300),
    sender_name: from.name.slice(0, 120),
    sender_email: from.email.slice(0, 200),
    sender_domain: (from.email.split("@")[1] || "").slice(0, 120),
    first_at: new Date(Number(first.internalDate)).toISOString(),
    last_at: new Date(Number(last.internalDate)).toISOString(),
    last_their_at: new Date(Number(lastTheirs.internalDate)).toISOString(),
    their_count: theirs.length,
    our_count: msgs.length - theirs.length,
    last_from_us: isUs(last),
    unread: (last.labelIds || []).includes("UNREAD"),
    text: messageText(first)
  };
}
