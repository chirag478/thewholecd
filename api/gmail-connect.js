// One-time connection of the partnerships inbox to the Leads tab (admins only).
// POST (signed in, admin)   -> { url }: Google's consent page, asking only for read-only Gmail access.
// GET ?code=…&state=…      -> Google sends the browser back here. The page shows the new refresh token
//   once, to paste into Vercel as GMAIL_REFRESH_TOKEN (secrets live only in Vercel), and which inbox it reads.
import { requireUser, isAdmin, signValue, verifyValue } from "./_auth.js";
import { gmailClientReady, exchangeCode, gmail, GMAIL_SCOPE } from "./_gmail.js";

const AUTH_URL = process.env.GOOGLE_AUTH_URL || "https://accounts.google.com/o/oauth2/v2/auth";
const esc = (s) => String(s ?? "").replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");

function redirectUri(req) {
  if (process.env.GOOGLE_REDIRECT_URI) return process.env.GOOGLE_REDIRECT_URI;
  const proto = String(req.headers["x-forwarded-proto"] || "https").split(",")[0];
  return `${proto}://${req.headers.host}/api/gmail-connect`;
}

function page(res, status, title, body) {
  res.setHeader("Content-Type", "text/html; charset=utf-8");
  res.setHeader("Cache-Control", "no-store");
  res.setHeader("Referrer-Policy", "no-referrer");
  res.status(status).send(`<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="robots" content="noindex">
<title>${esc(title)} · THE WHOLE CD</title>
<style>body{font:15px/1.55 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:#f6f7f9;color:#1d2228;margin:0;padding:24px}
.box{max-width:640px;margin:6vh auto;background:#fff;border:1px solid #e3e6ea;border-radius:16px;padding:26px 24px}
h1{font-size:20px;margin:0 0 6px}ol{padding-left:20px}li{margin:6px 0}code{background:#f1f3f5;padding:1px 6px;border-radius:6px}
textarea{width:100%;box-sizing:border-box;height:92px;font:13px ui-monospace,Menlo,monospace;border:1px solid #d6dae0;border-radius:10px;padding:10px;resize:none}
button,a.b{display:inline-block;margin-top:10px;background:#8b2440;color:#fff;border:0;border-radius:10px;padding:10px 16px;font-weight:700;font-size:14px;cursor:pointer;text-decoration:none}
.mut{color:#66707c;font-size:13px}.bad{color:#b4233a}</style></head><body><div class="box">${body}</div></body></html>`);
}

export default async function handler(req, res) {
  if (req.method === "POST") {
    const email = requireUser(req, res);
    if (!email) return;
    if (!isAdmin(email)) return res.status(403).json({ ok: false, error: "Only an admin can connect the inbox." });
    if (!gmailClientReady()) return res.status(503).json({ ok: false, error: "Add GOOGLE_CLIENT_ID and GOOGLE_CLIENT_SECRET in Vercel first (see README → Leads)." });
    const q = new URLSearchParams({
      client_id: process.env.GOOGLE_CLIENT_ID, redirect_uri: redirectUri(req), response_type: "code",
      scope: GMAIL_SCOPE, access_type: "offline", prompt: "consent select_account", include_granted_scopes: "false",
      state: signValue({ by: email, p: "gmail" })
    });
    return res.status(200).json({ ok: true, url: `${AUTH_URL}?${q}` });
  }
  if (req.method !== "GET") return res.status(405).json({ ok: false, error: "Method not allowed" });

  const { code, state, error } = req.query || {};
  if (error) return page(res, 400, "Not connected", `<h1>Not connected</h1><p>Google said: <b>${esc(error)}</b>. Nothing was changed. Close this tab and try again from THE WHOLE CD.</p>`);
  const st = verifyValue(state);
  if (!code || !st || st.p !== "gmail" || !isAdmin(st.by)) {
    return page(res, 400, "Link expired", `<h1>This link has expired</h1><p>Start again from THE WHOLE CD: <b>Leads → Connect the inbox</b>. The link works for 10 minutes.</p>`);
  }
  try {
    const t = await exchangeCode(String(code), redirectUri(req));
    let inbox = "";
    try { inbox = (await gmail("profile", t.access_token)).emailAddress || ""; } catch { /* shown as unknown */ }
    if (!t.refresh_token) {
      return page(res, 400, "Try again", `<h1>Google didn't give a lasting key</h1><p>Open <a href="https://myaccount.google.com/permissions" target="_blank" rel="noopener">Google account → Third-party access</a>, remove THE WHOLE CD, then connect again.</p>`);
    }
    return page(res, 200, "Inbox connected", `<h1>Almost done ✓</h1>
<p>Google gave THE WHOLE CD <b>read-only</b> access to <b>${esc(inbox || "this inbox")}</b>. It can never send, change or delete mail.</p>
<p class="mut">Last step: save this key in Vercel. It is shown only once and isn't stored anywhere else.</p>
<textarea id="k" readonly>${esc(t.refresh_token)}</textarea>
<button type="button" onclick="var k=document.getElementById('k');k.select();navigator.clipboard&&navigator.clipboard.writeText(k.value);this.textContent='Copied ✓'">Copy key</button>
<ol><li>Vercel → this project → <b>Settings → Environment Variables</b>.</li>
<li>Add <code>GMAIL_REFRESH_TOKEN</code> and paste the key (Production).</li>
<li><b>Deployments → ⋯ → Redeploy</b> the latest one.</li>
<li>Open <b>Leads</b> in THE WHOLE CD. The first read of the inbox takes about a minute.</li></ol>
<p class="mut">To disconnect later: delete the variable in Vercel, or remove THE WHOLE CD under the inbox's Google account → Security → Third-party access.</p>`);
  } catch (e) {
    return page(res, 400, "Not connected", `<h1>Not connected</h1><p class="bad">${esc(e.message)}</p><p>Check that the Google OAuth client lists this redirect address exactly:<br><code>${esc(redirectUri(req))}</code></p>`);
  }
}
