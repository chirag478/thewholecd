# THE WHOLE CD — product view

Kept up to date by the product manager agent (`.claude/agents/product-manager.md`). Public repo: no real customer names, numbers or amounts here.

## Status

- **Live:** 1.5.2 (2026-12-11) — *Smoother Track and faster Sync: Clear button, server-side sheet caching, version + What's new.* (1.5.1: order tracking; 1.5: SO numbers, payment status, short stock.)
- **Unreleased:** Design preview with six switchable brand ideas (off on the live site), plus a deleted-orders log (`pi_orders_deleted`, SQL run by the owner) with a 10-second Undo after deleting, and a decluttered PI done screen, and a clutter pass over every screen (header menu, one PO line, CSV menu, merged columns, phone filters, half-height phone History cards, short customer box, icon tools, one-line phone CD Clients cards) and a Recently deleted view for admins (needs `ADMIN_EMAILS` set in Vercel). Owner is reviewing on the preview; approved ones ship as 1.6.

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

### 1.6 — "Team-made, team-proud" (built as switchable previews, awaiting the owner's pick)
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

### Next (1.7 — "Payments & follow-up")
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
