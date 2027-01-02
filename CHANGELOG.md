# Changelog

Every change to THE WHOLE CD, newest first, written for the people using the app.
**Unreleased** = done and pushed to the working branch but not yet on the live site. Each version below is a release that went live on https://thewholecd.vercel.app.

Versions: 1.6 = new features, 1.6.1 = fixes only. The live version is also in `package.json`.

## Unreleased

- **Samples always have their own section.** The *PI orders | Samples* switch in Order History is always there now, even before the first sample, so samples are easy to find and never mix with PIs. The Samples view shows what was given at MRP, marked *not revenue*.
- **Samples never count as revenue.** Checked everywhere: PI totals and counts, the Pending / Paid tabs, the "waiting 7+ days" nudge, the Team board, and now also the PI orders shown on a CD client and the "← copy me!" hint.

## 1.10.2 — 2027-01-02

*Silent update: pick the customer before adding a Liquidation or Sample; no Load on them.*

- **Pick the customer before adding a Liquidation or Sample.** The *Add to Order History* window now asks **who it's for**: search the customer list by name, code or city and pick one, or, for someone new who isn't on the list yet (often the case for samples), type their name and tap *Use as a new customer*. It can't be saved without a customer. Order History shows that customer, and "New customer" for typed-in ones. The customer on the IMS order is still saved and searchable.
- **No Load button on Liquidation and Sample orders**, or on any order added from Track, since they can't be placed again from the order builder. Normal PIs keep it.

## 1.10.1 — 2027-01-02

*Silent fix: added Liquidation and Sample orders show at the top; simpler Add window.*

- **Fix: added Liquidation and Sample orders now show at the top of Order History.** They were dated by their IMS PO date, so an older LQ landed far down the list and looked missing. They're now dated by when you add them (the PO date is still saved). Orders you already added move to the top by themselves.
- **Simpler Add window.** No address to check any more: it shows who it's sent to (the customer), the warehouse it goes out from, its value and status. Order History shows the warehouse under the customer, and the Samples view has a *Warehouse* column.

## 1.10 — 2027-01-02

*Liquidation and Samples in Order History.*

- **Add Liquidation and Sample orders to Order History from Track.** Look up any order in *Track → Order Status* and tap **+ Add to Order History**. The app knows the type from the IMS PO number: **LQ/…** is a **Liquidation** (sold stock, so it joins your PI orders with a *Liquidation* tag and counts like a PI), **Sample/…** is a **Sample**. You can change the type before saving. It saves the customer, SKUs, quantities and MRP value from IMS, plus **where it was sent**: the address and contact are filled in from the customer list, and you can edit them.
- **New Samples view in Order History.** A *PI orders | Samples* switch at the top. Samples show what was sent, to whom and where, with their MRP value, and stay out of PI counts, totals, payments and the team board. Each added order keeps its live IMS status badge, like any PI.

## 1.9.1 — 2026-12-29

*Silent update: Check all on saved AWBs.*

- **Check all saved AWBs in one tap.** A **Check all** button on *Saved & Recent AWBs* looks every saved AWB up again and refreshes its courier status, keeping the list in the same order. It shows progress as it goes ("Checking 4/12…"), flashes the rows whose status changed, adds "checked just now" under each one, and ends with a summary such as "Checked 12 AWBs · 3 statuses changed". Updated statuses sync to your other devices.

## 1.9 — 2026-12-29

*Your saved AWBs on every device.*

- **Saved AWBs now follow you to every device.** The *Saved & Recent AWBs* list on the Track tab, notes included, is kept on your account instead of only in one browser. Save an AWB on your laptop and it's on your phone too; add a note or remove one on your phone and the laptop shows it. AWBs you already saved on a device move to your account the first time you open the app there. The card says **Synced to your account** when it's working. If you're offline, changes wait on the device and go up when you're back.

## 1.8.4 — 2026-12-29

*Silent fix: card-title underlines on phones stop where the words stop.*

- **Card titles on phones:** the hand-drawn line under titles like *PI Order History ✦ ✧* now stops where the words stop, as it does on a laptop, instead of running across the whole card. Under *2. Add Products* it sits under the title only, not the SKU count.

## 1.8.3 — 2026-12-29

*Silent update: the team board shows all PIs to date, valuing only paid, packing and dispatched PIs.*

- **Team board shows the whole picture, not just this week.** *Team this week* is now **Team so far**: every PI to date. **PI value** only counts PIs that are real: *Paid & Approved*, or at *Packing* or *Dispatched* in IMS. PIs still waiting and cancelled PIs aren't added until they get there. The tiles show PIs confirmed (of all PIs made), PI value, payments approved and dispatched, with a line saying how many people and since when.

## 1.8.2 — 2026-12-29

*Silent update: cancelled PIs get their own tab in Order History.*

- **Order History: cancelled PIs get their own tab.** PIs cancelled in IMS no longer clutter *All*, *Pending* and *Paid & Approved*: they move to a quiet **Cancelled** tab at the end, with a count. The other tabs and their numbers now show only PIs that went through. The top line reads e.g. "42 PIs · 3,120 units · ₹18.4L PI value", and cancelled PIs show "No payment needed" instead of a payment status.
- Searching still finds cancelled PIs: if your search only matches cancelled ones, it says so with a link to show them. Partly cancelled PIs (some SOs still live) stay in the normal tabs.

## 1.8.1 — 2026-12-28

*Silent fix: dark mode readability (pop-up messages, green button, Cancelled tag, type tags, menu icons).*

- **Dark mode: pop-up messages are readable again.** Messages like "Order deleted." (and their Undo button) showed white text on a light box in dark mode; they now use a dark box with light text.
- Dark mode: also made a few faint bits easier to read: the green *Upload to IMS* button, the *Cancelled* stage tag, CD client type tags and the ⋯ menu icons.

## 1.8 — 2026-12-23

*Theme: happy holidays — dark mode, and December snow.*

- **Dark mode.** A moon button in the top bar (*Dark mode* in the ⋯ menu on phones) switches the whole app to a dark theme. The new theme spreads out in a circle from the button you pressed. Your choice is remembered on that device.
- **Festive season (all of December, India time).** Snow falls across the app and drifts away from your cursor or finger. A Christmas tree in the top bar turns the snow on or off, and turning it back on throws a flurry out of the tree. On phones it's *Snow* in the ⋯ menu. A Santa cap sits on the round avatar with your initial in the top bar (on the logo's corner on phones). It all goes away by itself at midnight on 31 December and comes back next December.
- The snow never gets in the way of clicks and pauses when the app is in the background. It stays off if your device is set to reduce motion.

## 1.7.1 — 2026-12-23

*Theme: feels faster — instant feedback, safer deletes and smoother motion.*

- **Hold to delete.** Deleting an order now asks you to press and hold *Hold to delete*. Let go early and it drains back, so a slip of the thumb can't delete anything. The same goes for *Create anyway* when IMS says a PI was already uploaded.
- **Smoother tabs.** The highlight on the top tabs, the phone's bottom bar, *All / Pending / Paid & Approved* and *Active / Potential* now slides to the tab you pick instead of jumping.
- **Buttons show progress.** While IMS prices or creates a PI (or prepares a PI PDF), the button fills up like a progress bar, then turns back into a button.
- **The ⋯ menu drops from its button** on computers, instead of appearing in the middle of the screen. Pop-up questions grow out of the button you pressed.
- **CD Clients loads smoothly.** While the sheet loads you see grey placeholders shaped like the list, and the clients sweep in when they arrive.
- **Payment status changes instantly.** Picking *Paid & Approved* or *Pending* moves the order and the tab counts straight away, before the server answers. If the save fails, it moves back and tells you why. Once saved, the status and its tab count give a small green pulse.
- **Copy buttons confirm with a tick.** The copy icon morphs into a tick and the button pulses.
- **Track: the order you open grows in place**, and the other results fade back so the open one stands out. Closing shrinks it back.
- **A shorter ⋯ menu.** Items already one tap away in the top bar (Sync, Sounds, Install, Open IMS on computers) no longer repeat in the menu.
- **Bigger tap targets on phones** for the small copy and delete buttons.
- **Less fanfare for regulars.** The opening intro gets shorter after your first few visits, and the PI-done confetti calms down after your first 10 PIs (a quick pulse after 30).
- All of this switches off if your phone or computer is set to reduce motion.

## 1.7 — 2026-12-23

*Theme: less signing in, less chasing — a week-long sign-in, and payment status that follows IMS.*

- **Stay signed in for 7 days.** One email code now keeps you signed in to THE WHOLE CD for a week instead of until midnight: Order History, CD Clients, the PI Order Builder, CSV downloads and AWB tracking all open straight away. IMS itself still ends emailed-code sessions at midnight, so the first time each day you upload a PI, download a PI PDF or look up an order's status, the app asks for a fresh code (*Connect IMS*) and then carries on with what you were doing. *Not now* takes you back to the app. In Order History, *Show IMS status* connects IMS to load the order-status badges. Every fresh code also restarts the 7 days.
- **Payment status updates itself.** When IMS shows a PI's Sales Order at *Picking* or later (*Packing*, *On Hold*, *Dispatched*), the warehouse is working on it, so the payment has been approved: the order is now set to **Paid & Approved** automatically, for everyone's orders. This happens whenever someone signed in to IMS opens Order History or looks the order up in Track. Hover the status to see "set automatically (IMS showed it at Picking)". It's done once per order: if someone sets it back to *Pending* by hand, it stays *Pending*. Cancelled PIs are never changed.
- **Pending dot on small phones.** On narrow phones the yellow dot on the *Pending* tab no longer disappears.
- **Fix:** an order that wasn't in the team history yet when IMS was first checked is now still picked up later (for cancelled PIs too).

## 1.6.7 — 2026-12-17

*Theme: tidy-up, part four — CD Clients and Track made consistent (silent update, no What's new popup).*

- **CD Clients and Track look consistent.**
  - CD Clients: type, city, POC, location, terms and stage typed ALL IN CAPS or all in lower case in the sheet show in the same style as the rest ("HOTEL/RESORTS" and "Hotel/Resorts" are now one type, also in the Type filter). Credit periods read the same way ("15 Days" → "15 days"). A missing margin shows "—" like a missing monthly value. Instagram links use the brand colour instead of browser blue. On phones, the credit or stage tag always sits on its own line. *Edit* and *Move to Active* still use the sheet's text exactly as it is.
  - Track: the page is as wide as Order History and CD Clients, so the header no longer jumps when switching tabs. SO, PO and saved AWB numbers use the same copy button as Order History (the separate *Copy AWB* button is gone; the icon next to the number does it).
  - The quick-pick customer chips in the PI Order Builder show names in the same style too.

## 1.6.6 — 2026-12-17

*Theme: tidy-up, part three — a silent update (no What's new popup).*

- **Customer names look the same everywhere.** Names written in ALL CAPS in the sheets (like "JALAPENO FOODS PRIVATE LIMITED") are now shown in the same style as the rest ("Jalapeno Foods Private Limited") in Order History, customer search, the customer box, CD Clients, Track and the Done screen. Short codes like LLP, OPC or KFC stay in capitals. Only the display changes; the sheets keep the original text. Cancelled orders keep the customer name in the normal colour too (the crossed-out value and *Cancelled* tag already show it).

## 1.6.5 — 2026-12-17

*Theme: tidy-up, part two — a silent update (no What's new popup).*

- **Payment pills, centred.** The status text now sits in the middle of each payment pill, so short labels like *Pending* no longer leave a gap on one side.
- **Phone history cards match.** On someone else's order, *Load* and *CSV* used to stretch wider because there's no delete button; they're now the same size on every card.

## 1.6.4 — 2026-12-16

*Theme: tidy-up — a silent update (no What's new popup).*

- **Payment column lines up.** In Order History, the payment status pills are now all the same size, whether it's your own order (with the dropdown) or someone else's (read-only), so the column is a clean, straight line.

## 1.6.3 — 2026-12-16

*Theme: honest numbers — Order History shows the real PI value and leaves cancelled PIs out.*

- **Order History shows the real PI value.** The value column used to be the MRP total, which was far above the PI because it left out margin and GST. It now shows the **PI value**, the same Grand Total as on the PI PDF (to the paisa), for every order uploaded to IMS. Orders with no saved PI value (made before the value was kept, or never uploaded) still show the MRP total, marked **MRP est.** The *Team this week* value and the CSV export use the PI value too.
- **Cancelled PIs don't count.** When IMS shows a PI as cancelled, Order History marks it (crossed-out value, *Cancelled* tag) and leaves it out of the total value and unit count. The cancellation is saved with the order, so it stays out even after IMS stops listing it. Order History now also shows the total PI value of the orders you're looking at. Cancellations are picked up whenever someone signed in to IMS opens Order History or looks up the order in Track.
- **Instagram shown once on phones.** In *CD Clients → Potential*, a lead's Instagram handle appeared twice on phone cards. It now shows once, under the name.
- **Fresh README screenshots.** The README now shows the current look with made-up demo data, including the customer contact box and *Move to Active*.

## 1.6.2 — 2026-12-14

*Theme: closing the loop on leads — move a won lead from Potential to Active in one step.*

- **Move to Active.** Closed a lead? Each lead in *CD Clients → Potential* now has a **Move to Active** button. It opens the Active client form already filled in from the lead (location becomes city, terms become credit period); add the monthly value, margin and POC if you have them, then save. The client is added to the *Active* tab of the CD sheet and taken out of *Potential*. If a client with that name is already in Active, its row is updated instead of added twice. Needs the updated sheet script (`apps-script/cd-clients.gs`, version 2) to remove the row from Potential; until then the lead is marked "Moved to Active" in the sheet and hidden in the app.
- **Potential list is tidier.** The Instagram handle now sits under the lead's name instead of in its own column, and on laptop screens the row buttons stack so nothing is cut off.

## 1.6.1 — 2026-12-14

*Theme: customer contacts at hand — the contact person and phone right in the customer box, with every phone number in full.*

- **Contact name and phone on the customer.** After picking a customer, *Address & contact* now shows the contact person and phone number from the customer sheet right under the address, each with a copy button (tap the phone to call on a phone). You can also search customers by contact name or phone number.
- **Full phone numbers.** Some phone numbers in the customer sheet came through from Google as "9.88E+09" instead of the digits. The app now reads those again at full length.
- **Setup check shows admins.** `/api/health` now reports how many admins `ADMIN_EMAILS` lists (a number only, never the emails), so it's easy to confirm *Recently deleted* is switched on.

## 1.6 — 2026-12-11

*Theme: cleaner, calmer and more us — The Whole Truth look, less clutter everywhere, Undo, and a record of every deleted order.* (The brand features were added to 1.6 on the same day, right after the first 1.6 deploy; everyone sees the updated What's new once.)

- **Less clutter across the app.** Each fact now shows once:
  - *Header:* Load sheet, Install app and Sounds moved into the ⋯ menu on laptops too, leaving Sync, your name, ⋯ and Open IMS.
  - *PI Order Builder:* the green "Live from Google Sheet" bar only appears when something needs attention. The PO number, dates and customer code show once above the order lines instead of on every row. Copy / Save As / Download are in one *CSV ▾* menu next to Upload to IMS. Shorter card titles; the Enter tip moved into the SKU box.
  - *Upload to IMS preview:* one PI value box (taxable, tax and units on its right) instead of four, and no empty "Preview ok" line.
  - *Order History:* the customer code sits under the customer name (one column fewer), a shorter summary line, and on phones the date and person filters fold behind a *Filters* button (fixed: the button now really opens them).
  - *CD Clients:* City / POC moved under the client name, *PI Orders* only shows when a client has one, and *Refresh* is gone (Sync Now already re-reads the sheet).
  - *Track:* shorter captions, no extra help line, and an empty AWB list no longer takes up a big box.
  - *Phone History cards are about half as tall:* customer and code, one line with value · units · who · when, then the SO with its status, payment, and Load / CSV.
  - *Selected customer box:* shows the name, city and code; the full address, GST and contact open with *Address & GST ▾*.
  - *Bulk paste* and *Clear all rows* are small icons (hover for the name). Clearing all rows can be undone for 10 seconds.
  - *Phone CD Clients cards:* the client, then one line with type · outlets · monthly value · margin · credit (and PI count), then the categories, then New PI / Edit. The number tiles are smaller (3 + 2), and Type, Credit and Open Sheet fold behind a *Filters* button.
  - *Team this week* tiles are lighter (one row on phones), and the tip bar moved below the order.
- **Deleted orders are logged.** Deleting an order from Order History now first saves a full copy (who deleted it, when, and the order) to a new `pi_orders_deleted` table in Supabase; if that log can't be written, nothing is deleted. Needs `supabase/pi_orders_deleted.sql` run once.
- **Recently deleted (admins).** Admins see a *Recently deleted* button in Order History: the last 200 deleted orders, with who placed and who deleted each one and when, and a *Restore* button that puts the order back exactly as it was (still under the person who placed it), any time. Admins are set with the `ADMIN_EMAILS` environment variable in Vercel.
- **Undo a delete.** After deleting an order from Order History, an *Undo* button shows in the message for 10 seconds and brings the order back exactly as it was, for everyone. You can only undo your own deletes, within 15 minutes; an undone delete is removed from the log, since it never really happened.
- **Cleaner "PI done" screen (preview):** with the PI done card on, the screen shows each thing once. The card holds the SO (copy + PI PDF), value, units and IMS PO; the repeated totals boxes, the one-row SO table and IMS's raw message are gone (the message and tax split are under *IMS details*). The short-stock list stays when something is short. The headline matches the result: a celebration only when everything was in stock, a calm "PI created, mostly" when some SKUs were short, and "SO created, PI is empty" (no confetti) when nothing was in stock.
- **Team board fix (preview):** deleted orders disappear from *Team this week* and its ticker straight away, and the ticker no longer repeats the same orders when there are only a few.

- **The Whole Truth look, for everyone.** The six brand ideas reviewed on the preview are now on for everyone (no more switches): friendly copy & a 7-day payment nudge, a "PI done" card with celebration and *Copy summary for WhatsApp*, a *Team this week* board with a wins ticker, dotted-path order tracking, brand styling (condensed titles, doodle underlines, typewriter numbers, pastel tab colours, "← copy me!"), and did-you-know tips.

## 1.5.2 — 2026-12-11

*Theme: smoother Track and faster Sync.*

- **Version and "What's new".** The app shows its version (chip next to the title on laptops, *What's new* in the ⋯ menu on phones). After each update, a short "What's new" opens once with the highlights; a link goes to this changelog.
- **Faster Sync.** The server keeps each Google Sheet tab for one minute and shares it between everyone, so Sync is quicker and Google doesn't slow us down when many people sync at once. Saving a CD client still shows up immediately.
- **Track: Clear button for the order lookup.** After a lookup, *✕ Clear* (or Esc) empties the results so the AWB tracker below comes straight back into view.

## 1.5.1 — 2026-12-11

*Theme: order tracking — see where every order is without opening IMS.*

- **Order status from IMS (Track tab).** New *Order Status (IMS)* lookup, the same data as the IMS Order Lookup: search by PO, SO, customer name or code and see where each order is (Received → Material Available → Allocated → Picking → Packing → On Hold → Dispatched), ordered / allocated / dispatched quantities, planned and actual dispatch and appointment dates, PI fund status, and a per-SKU table. Dispatched orders point you to the AWB tracker right below. The *Track AWB* tab is now called *Track*.
- **Order history: live status badge** under each SO number (e.g. *Packing*, *Dispatched*). Tap it to open the full order status.
- **Docs:** README updated for the short-stock list, SO numbers, payment status and the update bar.
- **Docs:** added this changelog, `CLAUDE.md` (working notes for every session) and `PRODUCT.md` (product view: versions, backlog, open questions).
- **Process:** a product manager agent (`.claude/agents/product-manager.md`) records every change, suggests what to build next and when to bundle changes into a release. Version numbering starts at 1.5.

## 1.5 — 2026-12-10

*Theme: order history you can act on — SO numbers, payment status, short stock.*

- **Order history: payment status.** New *All / Pending / Paid & Approved* tabs and a Payment column. Every PI starts as Pending; only the person who created a PI can change it (enforced by the server). Payment status is included in the CSV export. Needs `supabase/pi_orders_payment.sql` run once.
- **Order history: SO number only.** The PO number was removed; the SO number (the *Sales Order Number* on the PI PDF) is filled in automatically when a PI is created.
- **Order history: + Add SO** for your own orders that have no SO number yet.
- **New-version bar.** Open pages show "A new version of THE WHOLE CD is ready — Refresh" after a deploy.
- **Order history: copy buttons** for SO numbers, and a fix for a race that could lose the IMS numbers right after creating a PI.
- **Order history layout** tidied on laptop and phone.
- **Upload to IMS: short-stock list.** Before creating the PI, lists SKUs IMS can't fully allocate (ordered vs available) with *Copy list*; shown again after the PI is created.
- **README** with screenshots (made-up demo data).
- **Themed dialogs** replace the browser's confirm boxes (sign out, delete order, duplicate warning).
- Repo renamed to `chirag478/thewholecd`; commit history attributed to chirag478.

## Before 1.5

### 2026-12-09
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

### 2026-12-07 – 08

- First version: PI Order Builder and AWB Tracker, sheet sync, status banner, favicon.
- Fix: Rivigo / Shiprocket Cargo false positives in AWB tracking.
