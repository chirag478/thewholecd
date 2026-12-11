# THE WHOLE CD — product view

Kept up to date by the product manager agent (`.claude/agents/product-manager.md`). Public repo: no real customer names, numbers or amounts here.

## Status

- **Live:** 1.5.1 (2026-12-11) — *Order tracking: IMS order status in the Track tab and SO status badges in Order History.* (1.5 on 2026-12-10: SO numbers, payment status, short stock.)
- **Unreleased:** Clear button for the order lookup (Track tab). Next planned: 1.6.

## Release policy

- Bundle changes into themed versions instead of deploying each one. Ship right away only for fixes to something broken or blocking.
- Minor (1.6) = new features · patch (1.6.1) = fixes only · major (2.0) = big redesign, owner's call.
- Every release: changelog section with a one-line theme, `package.json` version, README if features changed.

## Backlog

### Now (1.6)
- **Check order status with real IMS data** after 1.5.1 goes live (built against the IMS page's own calls; not yet tried with a real session).
- **Cache sheet data on the server** so Sync is fast for everyone and Google doesn't rate-limit us. *S*

### Next (1.7 — "Payments & follow-up")
1. **Show the version in the app** (e.g. "v1.6" in the account menu, and in the *new version ready* bar with a "What's new" link to the changelog). Lets people confirm they're on the latest and see what changed. *S*
2. **Payment follow-up view:** sort/filter Pending PIs by age ("pending for 7+ days"), so overdue payments stand out. Uses data we already have. *S*
3. **Payment note / reference** when marking *Paid & Approved* (UTR or finance approver), visible to the team. Saves digging through email later. *M* (one more DB column)
4. **Retake README screenshots** with demo data, showing the payment tabs and SO numbers. *S*

### After that
5. **Google sign-in via the IMS's shared login** (needs `cd.twtsc.org` DNS from IT and a "which email is this session" check from the IMS team). Removes the daily OTP wait. *M*, blocked on other teams.
6. **Vercel Web Analytics** to see which tabs are used and on which devices (owner enables it in Vercel; we add two script lines). *S*
7. **AWB straight from Unicommerce** for dispatched orders (auto-fill the tracker instead of copying from Unicommerce). Needs Uniware access, which is on hold. *M*

### Later
8. Notifications (email/WhatsApp) when a PI has been pending payment too long. *L*
9. Simple dashboard: PIs created per week, value, % paid. *M*

## Open questions / blocked

- Google SSO: waiting on IT (DNS for `cd.twtsc.org`) and IMS team (session identity check).
- Uniware Invoices tab: on hold.
