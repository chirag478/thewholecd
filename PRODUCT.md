# THE WHOLE CD — product view

Kept up to date by the product manager agent (`.claude/agents/product-manager.md`). Public repo: no real customer names, numbers or amounts here.

## Status

- **Live:** 1.5 (2026-12-10) — *Order history you can act on: SO numbers, payment status, short stock.*
- **Unreleased (planned 1.6):** docs and process only (README refresh, changelog, PM agent). Nothing user-facing yet, so **hold** and bundle it with the next features.

## Release policy

- Bundle changes into themed versions instead of deploying each one. Ship right away only for fixes to something broken or blocking.
- Minor (1.6) = new features · patch (1.6.1) = fixes only · major (2.0) = big redesign, owner's call.
- Every release: changelog section with a one-line theme, `package.json` version, README if features changed.

## Backlog

### Now (good candidates for 1.6 — "Payments & follow-up")
1. **Show the version in the app** (e.g. "v1.6" in the account menu, and in the *new version ready* bar with a "What's new" link to the changelog). Lets people confirm they're on the latest and see what changed. *S*
2. **Payment follow-up view:** sort/filter Pending PIs by age ("pending for 7+ days"), so overdue payments stand out. Uses data we already have. *S*
3. **Payment note / reference** when marking *Paid & Approved* (UTR or finance approver), visible to the team. Saves digging through email later. *M* (one more DB column)
4. **Retake README screenshots** with demo data, showing the payment tabs and SO numbers. *S*

### Next
5. **Google sign-in via the IMS's shared login** (needs `cd.twtsc.org` DNS from IT and a "which email is this session" check from the IMS team). Removes the daily OTP wait. *M*, blocked on other teams.
6. **Vercel Web Analytics** to see which tabs are used and on which devices (owner enables it in Vercel; we add two script lines). *S*
7. **Order status from IMS** in history (allocated / dispatched / invoiced) using the SO number, so the team doesn't have to open IMS. *M–L*, depends on IMS endpoints.

### Later
8. Notifications (email/WhatsApp) when a PI has been pending payment too long. *L*
9. Simple dashboard: PIs created per week, value, % paid. *M*

## Open questions / blocked

- Google SSO: waiting on IT (DNS for `cd.twtsc.org`) and IMS team (session identity check).
- Uniware Invoices tab: on hold.
