<div align="center">

<img src="public/icons/icon-192.png" width="88" alt="THE WHOLE CD logo" />

# THE WHOLE CD

**PI orders, Curated Distribution clients and courier tracking for The Whole Truth's CD team, in one place.**

[Open the app](https://thewholecd.vercel.app) · Works on laptop and phone · Installs like an app

</div>

![PI Order Builder](docs/screenshots/desktop-order-builder.png)

> Screenshots use made-up demo customers, SKUs and orders.

---

## What it does

| | |
|---|---|
| **PI Order Builder** | Pick a customer from the CX Sheet (search by name, code, city, GST, contact name or phone; *Address & contact* shows the full address, the contact person and phone with copy buttons, and GST), add SKUs (MRP fills in from the Master list), and get a ready-to-upload PI CSV. |
| **Upload to IMS** | Sends the order straight to IMS *Instant PI PO*: check stock and codes, preview the PI value and tax, then create the sales order, without downloading a CSV by hand. Before you create the PI, a **short-stock list** shows which SKUs IMS can't fully allocate (ordered vs available), with a one-tap *Copy list*. |
| **Order History** | One shared history for the whole team, on every device. Each order shows who placed it and its **SO number** (the *Sales Order Number* on the PI PDF), filled in automatically when the PI is created and copyable in one tap; *+ Add* lets you type one in for older orders. **Payment status** tabs (*All / Pending / Paid & Approved*) track whether the client has paid and finance has approved; only the person who created a PI can change its status. When IMS shows the SO at *Picking* or later, the order is set to *Paid & Approved* automatically (once per order, by the server, for everyone's orders; `payment_updated_by` = `ims-auto`). The value shown is the **PI value** (after margin and GST, as on the PI PDF), saved when the PI is created; older orders without one show the MRP total marked *MRP est.* PIs cancelled in IMS are tagged and left out of the totals (the cancellation is saved on the order, so it sticks after IMS drops it). Filter by person, date, SO, customer, code or SKU; export to CSV. To delete one of your orders, press and hold *Hold to delete* (let go early to cancel); *Undo* brings it back. |
| **CD Clients** | Active clients and potential leads from the CD tracker sheet, with outlets, monthly value, margin and credit terms. Start a new PI for a client in one tap. When a lead becomes a client, **Move to Active** (on each Potential lead) opens the Active form filled in from the lead (Location → City, Terms → Credit Period); saving adds it to the *Active* tab and takes it out of *Potential*. |
| **Track** | **Order Status (IMS):** look up any open or recent order by PO, SO, customer or code and see its stage (in the warehouse, picking, packing, dispatched), quantities, dates and per-SKU allocation, the same data as the IMS Order Lookup. Order History shows each SO's stage as a badge. **AWB lookup:** paste any tracking number; the app checks the couriers that answer directly, ranks the likely ones and links to the right tracking page. |
| **Sign-in** | Only people with IMS access can get in: enter your IMS email, then the 6-digit code IMS emails you. You stay signed in to the app for 7 days. IMS itself ends emailed-code sessions at midnight, so uploading a PI, PI PDFs and order status ask for a fresh code (*Connect IMS*) once a day, then carry on. |
| **Leads** | The partnerships inbox, sorted (admins and anyone in `LEADS_EMAILS` only). The app reads the inbox **read-only** through Google's Gmail API and free, built-in rules (no AI service, no cost) put each mail in a bucket: **Leads** (hotels, cafés, cinemas, gyms, pharmacies, distributors, importers, bulk/corporate orders), **Events** (college fests, sponsorships), **Creators** (influencers, UGC), **Vendors** (agencies, packaging, services, job applications) and **Other**. Each lead card shows a 0–100 priority (Hot / Warm / Cool), company, type, city, size (e.g. *8,000 protein bars*, *40 cinemas*), any deadline, a two-line summary, *Wrote 2×* when the same company wrote more than once, and *No reply · N days* until someone from the team answers (late ones get a red edge). Set a status (*New → Contacted → In talks → Won / Pass*) and an owner, open the thread in Gmail to reply, move a wrongly sorted mail with *Not a lead* / *It's a lead*, and **+ CD Potential** adds the company to CD Clients → Potential, filled in from the mail. The tab shows how many good leads are waiting for a reply. Mail stays in Gmail; only a short summary per thread is stored. |
| **Dark mode & festive touches** | A moon/sun button switches between light and dark (saved per device). Every December (India time) snow falls across the app and moves away from the cursor; the tree button turns it off, and a Santa cap sits on your avatar in the top bar. It all ends by itself at midnight on 31 December. |

## Screenshots

### Customer address and contact

Pick a customer, then tap **Address & contact** for the full address, the contact person and phone (each with a copy button) and GST.

![Customer address and contact](docs/screenshots/desktop-customer-contact.png)

### Upload to IMS, step by step

| 1 · Check | 2 · Preview PI | 3 · Done |
|---|---|---|
| ![Check](docs/screenshots/desktop-ims-check.png) | ![Preview](docs/screenshots/desktop-ims-preview.png) | ![Done](docs/screenshots/desktop-ims-done.png) |

*Done* shows the SO number with a copy button, the PI PDF, the PI value and a **Copy summary for WhatsApp** button; any short-stock SKUs are listed below it.

### Team order history

Everyone's PIs in one list, with the SO number (tap to copy) and payment status (*Pending* or *Paid & Approved*).

![Order History](docs/screenshots/desktop-order-history.png)

### CD Clients

![CD Clients](docs/screenshots/desktop-cd-clients.png)

### Move a won lead to Active

On the *Potential* tab, **Move to Active** opens the Active client form filled in from the lead. Add the monthly value, margin and POC, save, and the client moves from *Potential* to the *Active* tab of the CD sheet.

![Move to Active](docs/screenshots/desktop-move-to-active.png)

### Track AWB

![Track AWB](docs/screenshots/desktop-track-awb.png)

### Sign-in

![Sign in](docs/screenshots/desktop-sign-in.png)

### On the phone

From left: the PI Order Builder, Order History cards, CD Clients leads with *Move to Active*, and the install sheet. A bottom tab bar, bottom-sheet menus and an **Install** button (yellow, next to Sync). On Android it opens Chrome's install prompt; on iPhone it shows the *Add to Home Screen* steps.

![Phone screens](docs/screenshots/phone-strip.png)

---

## How it works

```
Browser (public/index.html, one page, no build step)
   │  every /api call carries the sign-in pass
   ▼
Vercel serverless functions (api/*.js)
   ├── Google Sheets (read-only) ─ customers (CX Sheet), SKUs (Master), My Customers, CD tracker
   ├── IMS (cs.twtsc.org) ─────── sign-in codes, Instant PI PO check / preview / create, PI PDF
   ├── IMS (ims.twtsc.org) ────── order status (read-only, the Order Lookup data)
   ├── Supabase (Postgres) ────── shared order history (table pi_orders)
   └── Courier sites ──────────── AWB lookups
```

- **No framework, no build.** The whole UI is `public/index.html`; each file in `api/` is one Vercel function. Files starting with `_` are shared helpers.
- **Sheets are read-only** and kept on the server for one minute (shared by everyone), so many people syncing at once cost Google one read per tab.
- **Brand features.** The six looks built as the 1.6 design preview (friendly copy & payment nudge, PI done card, Team this week, dotted-path tracking, brand styling, tips) are on for everyone. They are listed in `LAB_FEATURES` in `public/index.html` and add `lab-*` classes to the page; to turn one off, make `lab()` return false for its key.
- **Versions.** `APP_VERSION` and the `WHATS_NEW` list near the end of `public/index.html` drive the version chip and the *What's new* window; they match `package.json` and `CHANGELOG.md`.
- **Sheet tabs.** SKUs always come from the main sheet's **Master** tab. Customers come from **CX Sheet**, plus the extra Unicom customer sheet. Phone numbers that Google would send as "9.18E+11" (numbers stored as numbers) are read again at full length, so contact phones always come through complete. A safety net keeps the last good SKU list if the sheet suddenly comes back empty or half-empty.
- **Sign-in rides on IMS.** IMS checks the email and code; the server then issues its own signed pass, valid for 7 days (`APP_PASS_DAYS` in `api/_auth.js`). The IMS session token from the same code is kept separately and ends at midnight IST (IMS's rule for emailed codes); IMS features ask for a fresh code when it has ended. Every API route except `ims` and `health` requires it.
- **Order status is read-only.** The server fetches the IMS order bundle with the user's own IMS session, keeps it for 3 minutes, and sends back only the orders that match. People see orders only if their IMS account can open the Order & Outbound dashboard.
- **Order history lives in Supabase**, not in a sheet. Only the server talks to the database (row-level security on, no public access). People can only change or delete orders they placed themselves, and every delete is first copied to `pi_orders_deleted` (who, when, the full order) so nothing disappears without a record. Right after a delete, an **Undo** button (10 seconds) puts the order back; the server allows it only for the person who deleted it, within 15 minutes, and then removes that log entry. Admins (`ADMIN_EMAILS`) see the last 200 deleted orders under **Recently deleted** and can restore any of them, still under the person who placed it. Orders made offline are kept on the device and uploaded on the next sync.
- **Team activity (admins).** Each confirmed sign-in is recorded in the Supabase table `app_activity` (email, time, device type such as "Android phone" or "Windows"), and so is opening the app again while signed in (at most once an hour per device). Admins open **⋯ → Team activity** to see how many people have used the app, who was active today and this week, and each person's last visit. Only the server can read the table; the emails are never in this repo.
- **Payment status** is stored on each order (`payment_status`, `payment_updated_at`, `payment_updated_by`). The server only accepts a change from the order's creator, and syncing an order never overwrites its status.
- **Installable (PWA).** `manifest.webmanifest` plus a minimal service worker. Nothing is cached, so everyone always gets the latest version. When a new version is deployed, open pages show a *"new version is ready — Refresh"* bar.

### Project layout

```
public/
  index.html             the whole app (UI, styles, logic)
  manifest.webmanifest   install settings
  sw.js                  minimal service worker (no caching)
  icons/, twt-logo.png
  fonts/                 brand-style fonts (Barlow Condensed, Gochi Hand, IBM Plex Mono; SIL OFL)
api/
  ims.js                 IMS proxy: sign-in codes, Instant PI PO, PI PDF, order status lookup (saves SOs cancelled in IMS on the order, and marks PIs at Picking or later as Paid & Approved)
  orders.js              shared order history (Supabase)
  activity.js            Team activity: visits in, admin summary out (Supabase)
  leads.js               Leads tab: reads the partnerships inbox (read-only), sorts it, saves status/owner (Supabase)
  gmail-connect.js       one-time "Connect the inbox" (Google sign-in, read-only) for admins
  fetch-sheet.js         customers + SKUs from Google Sheets
  sku-master.js          SKU list only
  extra-customers.js     extra Unicom customer sheet
  cd-clients.js          CD tracker (Active / Potential)
  track-awb.js           courier lookup
  health.js              setup check (no sign-in needed)
  uniware-*.js           Uniware invoices (on hold)
  _auth.js  _supabase.js  _activity.js  _sheets.js  _sheetscript.js  _uniware.js   shared helpers
  _gmail.js  _leads.js   Gmail API access, and the free sorting rules for Leads
CHANGELOG.md                    every change, newest first
CLAUDE.md                       working notes for Claude Code sessions
PRODUCT.md                      product view: version, backlog, open questions
.claude/agents/product-manager.md  product manager agent (changelog, versions, release advice)
supabase/pi_orders.sql          database table, run once
supabase/pi_orders_payment.sql  payment status columns, run once
supabase/pi_orders_deleted.sql  log of deleted orders, run once
supabase/app_activity.sql       sign-in and visit log for Team activity, run once
supabase/partner_leads.sql      Leads: one summary row per inbox thread (status, owner), run once
apps-script/cd-clients.gs  optional: lets the app add/edit rows in the CD tracker (version 2 also removes moved leads)
docs/screenshots/        images used in this README
```

---

## Running your own copy

### 1. Deploy to Vercel

Import this repo into Vercel. There's nothing to build: Vercel serves `public/` and turns `api/` into functions.

### 2. Connect a Supabase database

In Vercel go to **Storage → Create → Supabase** and connect it to the project. That adds the Supabase environment variables automatically, under any prefix. Then open the Supabase **SQL Editor** and run [`supabase/pi_orders.sql`](supabase/pi_orders.sql) once, followed by [`supabase/pi_orders_payment.sql`](supabase/pi_orders_payment.sql) for payment status and [`supabase/pi_orders_deleted.sql`](supabase/pi_orders_deleted.sql) for the deleted-orders log, [`supabase/app_activity.sql`](supabase/app_activity.sql) for Team activity, and [`supabase/partner_leads.sql`](supabase/partner_leads.sql) for Leads.

### 3. Environment variables

| Variable | Needed? | What it's for |
|---|---|---|
| `SUPABASE_URL` | yes (added by Vercel) | Database address |
| `SUPABASE_SERVICE_ROLE_KEY` | yes (added by Vercel) | Server-only database key. Never put it in the page or share it. |
| `APP_AUTH_SECRET` | optional | Secret used to sign sign-in passes. If missing, a long Supabase secret is used. |
| `IMS_BASE_URL` | optional | Defaults to `https://cs.twtsc.org` |
| `ADMIN_EMAILS` | optional | Comma-separated emails of admins. Admins get **Recently deleted** in Order History (`GET /api/orders?view=deleted`) and can restore any deleted order at any time, and see **Team activity** in the ⋯ menu (`GET /api/activity`). |
| `IMS_ORDERS_BASE_URL` | optional | Where order status is read from. Defaults to `https://ims.twtsc.org` (falls back to `IMS_BASE_URL`) |
| `CD_SHEET_WEBHOOK_URL`, `CD_SHEET_SECRET` | optional | Lets the CD Clients tab add/edit rows and move leads to Active (via `apps-script/cd-clients.gs`). Moving needs version 2 of that script to take the lead out of *Potential*; with an older copy the lead stays in the sheet with Stage "Moved to Active" and the app hides it. To update: paste the new file in the sheet's Apps Script, Save, then Deploy → Manage deployments → Edit → Version: New version → Deploy (the URL stays the same). |
| `GOOGLE_CLIENT_ID`, `GOOGLE_CLIENT_SECRET` | optional | Leads: a free Google OAuth client (see *Leads setup* below). |
| `GMAIL_REFRESH_TOKEN` | optional | Leads: the read-only key for the partnerships inbox, made once by **Leads → Connect the inbox** (`POST /api/gmail-connect`, Google returns to `GET /api/gmail-connect`). |
| `LEADS_EMAILS` | optional | Comma-separated emails of people (besides admins) who can see Leads (`GET`/`POST /api/leads`). |
| `UNIWARE_USERNAME`, `UNIWARE_PASSWORD`, `UNIWARE_TENANT` | optional | Uniware invoices (on hold) |

### 4. Check it

Open `/api/health` on your deployment. You want `"admins"` of 1 or more (if you use *Recently deleted*), `"signIn": true`, `"table": "ok"`, `"paymentStatus": "ok"` `"deletedLog": "ok"`, `"activityLog": "ok"` and, if you use Leads, `"leads": "ok"` with `"googleClient": true, "inbox": true`.

### Leads setup (free, once)

1. Open [Google Cloud Console](https://console.cloud.google.com/) signed in with your company Google account and create a project (e.g. *THE WHOLE CD*).
2. **APIs & Services → Library →** turn on **Gmail API**.
3. **OAuth consent screen:** choose **Internal** (only people in your company's Google Workspace can use it; no Google review, and the key doesn't expire after 7 days as it does for "External/Testing"). Add the scope `gmail.readonly`.
4. **Credentials → Create credentials → OAuth client ID → Web application.** Authorized redirect URI: `https://<your-app>/api/gmail-connect` (e.g. `https://thewholecd.vercel.app/api/gmail-connect`).
5. Put the client ID and secret in Vercel as `GOOGLE_CLIENT_ID` and `GOOGLE_CLIENT_SECRET`, optionally `LEADS_EMAILS`, then redeploy. Run `supabase/partner_leads.sql`.
6. As an admin, open **Leads → Connect the inbox** and sign in **as the partnerships mailbox**. The page that follows shows a key once: save it in Vercel as `GMAIL_REFRESH_TOKEN` and redeploy.

The first read takes about a minute (about 60 days of mail); after that each visit only reads new mail. To disconnect, delete `GMAIL_REFRESH_TOKEN` in Vercel or remove the app under the mailbox's Google account → Security → Third-party access.

Changed an environment variable? Vercel only uses it from the next deployment: in Vercel open **Deployments**, pick the latest Production one, **⋯ → Redeploy** (or push any commit to `main`).

### Local development

Any small Node server that serves `public/` and routes `/api/<name>` to `api/<name>.js` works. Set the variables above in your shell. The Vercel CLI does both with `vercel dev`.

---

## Google Sheets used

All read-only. The sheets must be shared as *anyone with the link can view*.

| Sheet | Tabs read |
|---|---|
| Main sheet | **Master** (SKUs + MRP), **CX Sheet** (customers), **My Customers** (quick-pick chips) |
| Extra customer sheet | Additional Unicom customers |
| CD tracker | **Active**, **Potential** |

The sheet IDs are in `api/_sheets.js` and `api/cd-clients.js`.

---

<div align="center">
Built for The Whole Truth's Curated Distribution team.
</div>
