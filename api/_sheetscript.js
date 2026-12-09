// Calls the Apps Script web app attached to the CD clients sheet (see apps-script/cd-clients.gs).
export class SheetScriptError extends Error {
  constructor(message, status = 502) { super(message); this.status = status; }
}

export async function callSheetScript(payload) {
  const url = process.env.CD_SHEET_WEBHOOK_URL;
  const secret = process.env.CD_SHEET_SECRET;
  if (!url || !secret) {
    throw new SheetScriptError("Saving to the sheet is not set up yet. Add CD_SHEET_WEBHOOK_URL and CD_SHEET_SECRET in Vercel → Settings → Environment Variables (see apps-script/cd-clients.gs), then redeploy.", 503);
  }
  const resp = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ secret, ...payload }),
    redirect: "follow",
  });
  const text = await resp.text();
  let data;
  try { data = JSON.parse(text); } catch {
    const title = (text.match(/<title>([^<]*)<\/title>/i) || [])[1] || text.replace(/<[^>]+>/g, " ").replace(/\s+/g, " ").trim().slice(0, 120);
    const host = (() => { try { return new URL(resp.url).host; } catch { return ""; } })();
    let hint = "Check the Apps Script deployment: type Web app, Execute as Me, Who has access Anyone, and use the Web app URL ending in /exec.";
    if (/sign in|accounts\.google/i.test(text) || host === "accounts.google.com") {
      hint = "Google asked for a sign-in, so the script is not open to 'Anyone'. Edit the deployment (Deploy → Manage deployments) and set Who has access to Anyone. If 'Anyone' is not offered, your Google Workspace admin blocks it.";
    } else if (resp.status === 404 || /not found|unable to open the file/i.test(text)) {
      hint = "Google could not find the script. Re-copy the Web app URL from Deploy → Manage deployments (it ends in /exec).";
    }
    throw new SheetScriptError(`The sheet script did not answer correctly (HTTP ${resp.status}${host ? ` from ${host}` : ""}: "${title}"). ${hint}`);
  }
  if (!data.ok) {
    const old = /Tab not found: PI Orders|Unknown action|Header row with 'Customer Name' not found/i.test(data.error || "") && /^orders/.test(payload.action || "");
    throw new SheetScriptError(old
      ? "The sheet script is the old version. Paste the new apps-script/cd-clients.gs into Apps Script and deploy a new version (Deploy → Manage deployments → Edit → New version)."
      : (data.error || "The sheet refused the change."), 400);
  }
  return data;
}
