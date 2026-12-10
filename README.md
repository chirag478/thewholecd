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
| **PI Order Builder** | Pick a customer from the CX Sheet, add SKUs (MRP fills in from the Master list), and get a ready-to-upload PI CSV. |
| **Upload to IMS** | Sends the order straight to IMS *Instant PI PO*: check stock and codes, preview the PI value and tax, then create the sales order, without downloading a CSV by hand. |
| **Order History** | One shared history for the whole team, on every device. Each order shows who placed it, and IMS sales order numbers once uploaded. Filter by person, date, PO, customer or SKU; export to CSV. |
| **CD Clients** | Active clients and potential leads from the CD tracker sheet, with outlets, monthly value, margin and credit terms. Start a new PI for a client in one tap. |
| **Track AWB** | Paste any tracking number. The app checks the couriers that answer directly, ranks the likely ones and links to the right tracking page. |
| **Sign-in** | Only people with IMS access can get in: enter your IMS email, then the 6-digit code IMS emails you. You stay signed in for the rest of the day. |

## Screenshots

### Upload to IMS, step by step

| 1 · Check | 2 · Preview PI | 3 · Done |
|---|---|---|
| ![Check](docs/screenshots/desktop-ims-check.png) | ![Preview](docs/screenshots/desktop-ims-preview.png) | ![Done](docs/screenshots/desktop-ims-done.png) |

### Team order history

![Order History](docs/screenshots/desktop-order-history.png)

### CD Clients

![CD Clients](docs/screenshots/desktop-cd-clients.png)

### Track AWB

![Track AWB](docs/screenshots/desktop-track-awb.png)

### Sign-in

![Sign in](docs/screenshots/desktop-sign-in.png)

### On the phone

A bottom tab bar, bottom-sheet menus and an **Install** button (yellow, next to Sync). On Android it opens Chrome's install prompt; on iPhone it shows the *Add to Home Screen* steps.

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
   ├── Supabase (Postgres) ────── shared order history (table pi_orders)
   └── Courier sites ──────────── AWB lookups
```

- **No framework, no build.** The whole UI is `public/index.html`; each file in `api/` is one Vercel function. Files starting with `_` are shared helpers.
- **Sheets are read-only.** SKUs always come from the main sheet's **Master** tab. Customers come from **CX Sheet**, plus the extra Unicom customer sheet. A safety net keeps the last good SKU list if the sheet suddenly comes back empty or half-empty.
- **Sign-in rides on IMS.** IMS checks the email and code; the server then issues its own signed pass, valid until the end of the day (IST). Every API route except `ims` and `health` requires it.
- **Order history lives in Supabase**, not in a sheet. Only the server talks to the database (row-level security on, no public access). People can only change or delete orders they placed themselves. Orders made offline are kept on the device and uploaded on the next sync.
- **Installable (PWA).** `manifest.webmanifest` plus a minimal service worker. Nothing is cached, so everyone always gets the latest version.

### Project layout

```
public/
  index.html             the whole app (UI, styles, logic)
  manifest.webmanifest   install settings
  sw.js                  minimal service worker (no caching)
  icons/, twt-logo.png
api/
  ims.js                 IMS proxy: sign-in codes, Instant PI PO, PI PDF
  orders.js              shared order history (Supabase)
  fetch-sheet.js         customers + SKUs from Google Sheets
  sku-master.js          SKU list only
  extra-customers.js     extra Unicom customer sheet
  cd-clients.js          CD tracker (Active / Potential)
  track-awb.js           courier lookup
  health.js              setup check (no sign-in needed)
  uniware-*.js           Uniware invoices (on hold)
  _auth.js  _supabase.js  _sheets.js  _sheetscript.js  _uniware.js   shared helpers
supabase/pi_orders.sql   database table, run once
apps-script/cd-clients.gs  optional: lets the app add/edit rows in the CD tracker
docs/screenshots/        images used in this README
```

---

## Running your own copy

### 1. Deploy to Vercel

Import this repo into Vercel. There's nothing to build: Vercel serves `public/` and turns `api/` into functions.

### 2. Connect a Supabase database

In Vercel go to **Storage → Create → Supabase** and connect it to the project. That adds the Supabase environment variables automatically, under any prefix. Then open the Supabase **SQL Editor** and run [`supabase/pi_orders.sql`](supabase/pi_orders.sql) once.

### 3. Environment variables

| Variable | Needed? | What it's for |
|---|---|---|
| `SUPABASE_URL` | yes (added by Vercel) | Database address |
| `SUPABASE_SERVICE_ROLE_KEY` | yes (added by Vercel) | Server-only database key. Never put it in the page or share it. |
| `APP_AUTH_SECRET` | optional | Secret used to sign sign-in passes. If missing, a long Supabase secret is used. |
| `IMS_BASE_URL` | optional | Defaults to `https://cs.twtsc.org` |
| `CD_SHEET_WEBHOOK_URL`, `CD_SHEET_SECRET` | optional | Lets the CD Clients tab add/edit rows (via `apps-script/cd-clients.gs`) |
| `UNIWARE_USERNAME`, `UNIWARE_PASSWORD`, `UNIWARE_TENANT` | optional | Uniware invoices (on hold) |

### 4. Check it

Open `/api/health` on your deployment. You want `"signIn": true` and `"table": "ok"`.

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
