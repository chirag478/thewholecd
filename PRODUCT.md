# THE WHOLE CD — product view

Kept up to date by the product manager agent (`.claude/agents/product-manager.md`). Public repo: no real customer names, numbers or amounts here.

## Status

- **Live:** 1.10.2 (2027-01-02) — *Silent update: customer picked before adding Liquidation/Samples; no Load on them.* Before that, 1.10.1 (2027-01-02) — *Silent fix: Track-added orders at the top; Add window shows customer + warehouse.* Before that, 1.10 (2027-01-02) — *Liquidation and Samples in Order History (added from Track, with ship-to; Samples view).* Before that, 1.9.1 (2026-12-29) — *Silent update: Check all on saved AWBs.* Before that, 1.9 (2026-12-29) — *Your saved AWBs on every device (saved_awbs table, run by the owner).* Before that, 1.8.4 (2026-12-29) — *Silent fix: phone card-title underlines stop where the words stop.* Before that, 1.8.3 (2026-12-29) — *Silent update: "Team so far" board, all PIs to date; PI value counts only paid, packing and dispatched PIs.* Before that, 1.8.2 (2026-12-29) — *Silent update: cancelled PIs in their own Order History tab, out of the other tabs and counts.* Before that, 1.8.1 (2026-12-28) — *Silent fix: dark mode readability (pop-up messages, green button, Cancelled tag, type tags, menu icons).* Before that, 1.8 (2026-12-23) — *Happy holidays: dark mode (circular theme switch), festive December snow with cursor interaction, tree toggle and Santa cap.* Before that, 1.7.1 (2026-12-23) — *Feels faster: motion polish: hold to delete, sliding tab highlight, progress-bar buttons for IMS, ⋯ menu from its button, CD Clients loading placeholders; instant payment status with a success pulse, copy tick, Track expand-in-place with dimmed others, shorter ⋯ menu, bigger phone tap targets, quieter intro and confetti for frequent users.* Before that, 1.7 (2026-12-23) — *Less signing in, less chasing: 7-day sign-in (IMS asks for a fresh code once a day), payment status set to Paid & Approved automatically from IMS.* Before that, 1.6.7 (2026-12-17) — *Silent tidy-up: CD Clients and Track made consistent (text style, credit periods, dashes, link colour, copy buttons, page width).* Before that, 1.6.6 (2026-12-17) — *Silent tidy-up: customer names shown in one consistent style.* Before that, 1.6.5 (2026-12-17) — *Silent tidy-up: payment pill text centred, Load/CSV same size on every phone card.* Before that, 1.6.4 (2026-12-16) — *Silent tidy-up: payment pills in Order History all the same size.* Before that, 1.6.3 (2026-12-16) — *Honest numbers: Order History shows the PI value (as on the PI PDF) instead of the MRP estimate, cancelled PIs left out of totals; Instagram shown once on phone lead cards.* Before that, 1.6.2 (2026-12-14) — *Move to Active: a won CD lead moves from Potential to Active in one step (sheet script v2).* Before that, 1.6.1 (2026-12-14) — *Customer contacts at hand: contact name + phone (copyable) in the customer box, full-length phone numbers.* Before that, 1.6 (2026-12-11) — *Cleaner, calmer and more us: The Whole Truth look (all six brand features), clutter pass on every screen, Undo after delete or clear, deleted-orders log with Recently deleted for admins, decluttered upload screens.* (1.5.2: Clear button, sheet caching, What's new; 1.5.1: order tracking; 1.5: SO numbers, payment status, short stock.)
- **Unreleased:** Samples section always visible (PI orders | Samples); samples kept out of CD client PI lists and "copy me" too.

## Design principles

- **Uncluttered.** Show each fact once; hide raw or technical detail behind a click; no zero-value badges. Owner's standing criterion.
- **Apt for an internal team.** Brand touches are light and never get in the way of the work. Celebrate only real wins.

## Release policy

- Bundle changes into themed versions instead of deploying each one. Ship right away only for fixes to something broken or blocking.
- Minor (1.6) = new features · patch (1.6.1) = fixes only · major (2.0) = big redesign, owner's call.
- Every release: changelog section with a one-line theme, `package.json` version, README if features changed.

## Backlog

### Now (1.6)
- **Check order status with real IMS data** after 1.5.1 goes live (built against the IMS page's own calls; not yet tried with a real session).

### 1.6 — "Team-made, team-proud" (shipped 2026-12-11, all six on for everyone)
Built: friendly copy & 7-day nudge · "PI done" card + confetti + WhatsApp summary · Team this week board + ticker · dotted-path tracking · brand styling · did-you-know tips. Note: with brand styling on, the 800px-wide layout scrolls a bit more in Order History; tune if approved.

### Original brand review notes (thewholetruthfoods.com)
Brand cues: huge bold condensed headlines, typewriter (mono) body text, handwritten maroon notes with doodles (sparkles, arrows, underlines), outlined pill buttons, pastel blocks (pink, butter yellow, lavender), cheeky honest copy and asides ("short story looong", "(and we didn't even have to pay for it)", "no hidden * marks either").
- **Brand voice everywhere it's cheap:** empty states, loading, errors, toasts and dialogs rewritten in TWT voice. *S*
- **Handwritten notes and doodles** on headings and key numbers (e.g. "← copy me!" next to SO numbers, a scribbled underline on totals). *S*
- **PI "receipt" moment:** after creating a PI, a pack-style card that lists the order like an ingredients panel (SKU % of the order, "100%"), with a celebration and a punchy line. *M*
- **Order tracking as a dotted-path journey** (like the careers "hiring process"): Received → Packed → Dispatched with doodle icons. *S*
- **Sign-in / splash with a manifesto line** in big type plus a typewriter tagline. *S*
- **Team "Love wall" / weekly scoreboard:** PIs and value this week, top customer, streaks; press-marquee-style ticker of recent wins. *M*
- **Pastel colour-blocking per tab** and new fonts (free look-alikes, or the brand fonts if design shares the licence). *M*

### Next (1.7 — "Team & data")
- **Team activity** — live in 1.7, admin-only; kept out of the changelog and What's new on purpose.
- **Customer sync fixes:** Excel upload / linked sheet stops new customers arriving on Sync; read only the `Unicom_Master_CD` tab. *S* (owner to confirm)
- **Customer source line** in ⋯ (source, count, last updated). *S*

### On hold (owner's call, 2026-12-28)
- **Leads tab** (partnerships inbox, sorted by free rules, read-only Gmail): fully built and tested, then parked. The code is in commit `391c906` on the working branch; bring it back with `git revert` of the "Put Leads on hold" commit. Before it can go live it needs a one-time Google Cloud OAuth client (Internal), `GOOGLE_CLIENT_ID` / `GOOGLE_CLIENT_SECRET` in Vercel, `supabase/partner_leads.sql`, and a sign-in as the partnerships mailbox.

### Then ("Payments & follow-up")
1. **Payment follow-up view:** sort/filter Pending PIs by age ("pending for 7+ days"), so overdue payments stand out. Uses data we already have. *S*
2. **Payment note / reference** when marking *Paid & Approved* (UTR or finance approver), visible to the team. Saves digging through email later. *M* (one more DB column)
3. **Retake README screenshots** with demo data, showing the payment tabs and SO numbers. *S*

### After that
4. **Google sign-in via the IMS's shared login** (needs `cd.twtsc.org` DNS from IT and a "which email is this session" check from the IMS team). Removes the daily OTP wait. *M*, blocked on other teams.
5. **Vercel Web Analytics** to see which tabs are used and on which devices (owner enables it in Vercel; we add two script lines). *S*
6. **AWB straight from Unicommerce** for dispatched orders (auto-fill the tracker instead of copying from Unicommerce). Needs Uniware access, which is on hold. *M*

### Later
8. Notifications (email/WhatsApp) when a PI has been pending payment too long. *L*
9. Simple dashboard: PIs created per week, value, % paid. *M*

## Open questions / blocked

- Google SSO: waiting on IT (DNS for `cd.twtsc.org`) and IMS team (session identity check).
- Uniware Invoices tab: on hold.
