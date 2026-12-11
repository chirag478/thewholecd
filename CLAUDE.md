# Working notes for THE WHOLE CD

Internal web app for The Whole Truth's Curated Distribution team. Live at https://thewholecd.vercel.app. See README.md for what it does and how it works.

## Keep the docs current (every change)

With **every** change, in the same commit:
1. Add an entry at the top of `CHANGELOG.md` under today's date: what changed for users, and mark it *(not yet live on `main`)*. When it is deployed, change the mark to *(live)*.
2. Update `README.md` if the change adds, removes or changes a feature, a setup step, an env variable, a file or an API route.

## Workflow

- Work on the session's `claude/...` branch and push it. Deploy to Vercel **only when the owner explicitly says so**, by fast-forwarding `main` to the branch and pushing `main`.
- Commit as the owner, with no AI co-author or session trailers:
  `git -c user.name=chirag478 -c user.email=chiragmelanta@gmail.com commit -m "..."`
- This repo is **public**: never commit real customer data, emails, keys or order numbers. Screenshots and examples use made-up data.
- Secrets live only in Vercel environment variables. The Supabase service role key is server-only.
- Google Sheets are read-only: never write order data to them.

## Code

- No build step. The whole UI is `public/index.html`; each `api/*.js` is a Vercel function (`_*.js` are helpers).
- Sign-in: IMS email OTP (`api/ims.js`) → server-signed pass (`api/_auth.js`, header `x-app-token`), valid until end of day IST.
- Order history: Supabase table `public.pi_orders` (`supabase/*.sql`), via `api/orders.js`. Users may only change their own orders; payment status is owner-only.
- Test on desktop widths (1440 / 1280 / 1100 / 1024 / 800) and phones (Pixel 7, iPhone 14, Galaxy S8 360px): no clipped or misaligned elements.
