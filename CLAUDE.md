# Working notes for THE WHOLE CD

Internal web app for The Whole Truth's Curated Distribution team. Live at https://thewholecd.vercel.app. See README.md for what it does and how it works.

## Keep the docs current (every change)

With **every** change, in the same commit:
1. Add an entry under `## Unreleased` at the top of `CHANGELOG.md`: what changed, written for users.
2. Update `README.md` if the change adds, removes or changes a feature, a setup step, an env variable, a file or an API route.
3. Keep `PRODUCT.md` current (status, backlog) — the **product-manager** agent (`.claude/agents/product-manager.md`) owns it.

## Versions and releases

- Version numbers start at **1.5** (live 2026-12-10). The live version is in `package.json`. Minor bump (1.6) for features, patch (1.6.1) for fixes only, 2.0 only with the owner's agreement.
- After each change, run the **product-manager** agent (or apply its rules from that file) and end the reply with its short report: version status, release advice and 2–4 product suggestions.
- **Encourage batching.** When the owner wants to deploy a single small, non-urgent change, suggest holding it and bundling it with a few more into one themed version, and say what would pair well. Ship immediately only for fixes to something broken or blocking. The owner still decides.
- On release: rename `Unreleased` to `## <version> — <date>` with a one-line theme, bump `package.json` **and `APP_VERSION` in `public/index.html`**, add the release's 2–4 user-facing highlights to the top of `WHATS_NEW` there (shown once to everyone after the update), start a fresh `Unreleased`, then fast-forward `main`.

## Workflow

- Work on the session's `claude/...` branch and push it. Deploy to Vercel **only when the owner explicitly says so**, by fast-forwarding `main` to the branch and pushing `main`.
- Commit as the owner, with no AI co-author or session trailers:
  `git -c user.name=chirag478 -c user.email=chiragmelanta@gmail.com commit -m "..."`
- This repo is **public**: never commit real customer data, emails, keys or order numbers. Screenshots and examples use made-up data.
- Secrets live only in Vercel environment variables. The Supabase service role key is server-only.
- Google Sheets are read-only: never write order data to them.

## Code

- No build step. The whole UI is `public/index.html`; each `api/*.js` is a Vercel function (`_*.js` are helpers).
- Sign-in: IMS email OTP (`api/ims.js`) → server-signed pass (`api/_auth.js`, header `x-app-token`), valid for 7 days; the IMS session token from the same code ends at midnight IST, so IMS features ask for a fresh code (`needIms()` in `public/index.html`).
- Leads (`api/leads.js`): partnerships inbox via Gmail API, read-only (`gmail.readonly` only, never send/modify); free rules in `api/_leads.js`, summaries in `public.partner_leads`. Never commit real mail content or addresses, even as test data.
- Order history: Supabase table `public.pi_orders` (`supabase/*.sql`), via `api/orders.js`. Users may only change their own orders; payment status is owner-only.
- Test on desktop widths (1440 / 1280 / 1100 / 1024 / 800) and phones (Pixel 7, iPhone 14, Galaxy S8 360px): no clipped or misaligned elements.
