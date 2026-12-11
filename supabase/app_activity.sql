-- THE WHOLE CD: who uses the app (sign-ins and visits). Admins see it in ⋯ → Team activity.
-- Run once in Supabase: SQL Editor -> New query -> paste -> Run.
-- One row each time someone signs in with their IMS email code ("signin"), and when someone who is
-- already signed in opens the app again ("visit", at most once an hour per device).

create table if not exists public.app_activity (
  id      bigint generated always as identity primary key,
  email   text not null,                          -- verified IMS email
  kind    text not null check (kind in ('signin', 'visit')),
  at      timestamptz not null default now(),
  device  text                                    -- e.g. "Android phone", "Windows", from the browser
);

create index if not exists app_activity_at_idx on public.app_activity (at desc);
create index if not exists app_activity_email_idx on public.app_activity (email);

-- One line per person: first and last time seen, how many sign-ins and visits, last device.
create or replace view public.app_activity_people as
select
  email,
  min(at)                                         as first_seen,
  max(at)                                         as last_seen,
  count(*) filter (where kind = 'signin')         as sign_ins,
  count(*) filter (where kind = 'visit')          as visits,
  (array_agg(device order by at desc))[1]         as last_device
from public.app_activity
group by email;

-- Locked like pi_orders: only the app's server (service role key) can read or write it.
alter table public.app_activity enable row level security;
revoke all on public.app_activity_people from anon, authenticated;
