# Changelog

Every change to THE WHOLE CD, newest first. Each entry says what changed for the people using the app and whether it is **live** on https://thewholecd.vercel.app yet.

## 2026-12-11

- **Docs:** README updated for the short-stock list, SO numbers, payment status and the update bar. Added this changelog and `CLAUDE.md` (working notes for future sessions). *(not yet live on `main`)*

## 2026-12-10

- **Order history: payment status.** New *All / Pending / Paid & Approved* tabs and a Payment column. Every PI starts as Pending; only the person who created a PI can change it (enforced by the server). Payment status is included in the CSV export. Needs `supabase/pi_orders_payment.sql` run once. *(live)*
- **Order history: SO number only.** The PO number was removed; the SO number (the *Sales Order Number* on the PI PDF) is filled in automatically when a PI is created. *(live)*
- **Order history: + Add SO** for your own orders that have no SO number yet. *(live)*
- **New-version bar.** Open pages show "A new version of THE WHOLE CD is ready — Refresh" after a deploy. *(live)*
- **Order history: copy buttons** for SO numbers, and a fix for a race that could lose the IMS numbers right after creating a PI. *(live)*
- **Order history layout** tidied on laptop and phone. *(live)*
- **Upload to IMS: short-stock list.** Before creating the PI, lists SKUs IMS can't fully allocate (ordered vs available) with *Copy list*; shown again after the PI is created. *(live)*
- **README** with screenshots (made-up demo data). *(live)*
- **Themed dialogs** replace the browser's confirm boxes (sign out, delete order, duplicate warning). *(live)*
- Repo renamed to `chirag478/thewholecd`; commit history attributed to chirag478.

## 2026-12-09

- **Phone:** bright yellow Install button next to Sync.
- **Fix:** Upload to IMS window spilling out of its box.
- **Shared order history in Supabase** (instead of a Google Sheet), with a setup check at `/api/health`.
- **Sign-in with the IMS email code**; orders record who placed them.
- Smoother IMS sign-in: email step, 6-digit code boxes, resend timer.
- Install button in the header; recovery from an interrupted first load.
- Polished mobile app, install prompt, SKU safety net, wrong-tab fix.
- SKUs come only from the main sheet's **Master** tab; MRP read from the column after SKU when its header is blank.
- **Upload PI orders straight to IMS** *Instant PI PO*.
- App renamed to **THE WHOLE CD**; new favicon, app icons and animated splash.
- **CD Clients** tab (active clients and leads from the CD tracker), with add/edit back to the sheet.
- **Order History** tab added; Uniware Invoices tab hidden for now.
- Uniware Invoices tab (on hold), customers merged from the Unicom customer sheet, wordmark logo.

## 2026-12-07 – 08

- First version: PI Order Builder and AWB Tracker, sheet sync, status banner, favicon.
- Fix: Rivigo / Shiprocket Cargo false positives in AWB tracking.
