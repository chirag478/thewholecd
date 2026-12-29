-- THE WHOLE CD: each person's saved AWBs (Track tab → "Saved & Recent AWBs"), so they follow you
-- from laptop to phone. Run once in Supabase: SQL Editor -> New query -> paste -> Run.
-- One row per person per AWB. Only the app's server (service role key) can read or write it, and
-- api/awbs.js only ever touches the signed-in person's own rows.

create table if not exists public.saved_awbs (
  email       text not null,                       -- verified IMS email of the person who saved it
  awb         text not null,                       -- the AWB / tracking number
  carrier     text,                                -- e.g. "Blue Dart"
  url         text,                                -- courier tracking page
  status      text,                                -- last status seen, if the courier confirmed it
  note        text,                                -- the person's own note (customer, order, branch...)
  searched_at timestamptz not null default now(),  -- last time it was searched (list order)
  updated_at  timestamptz not null default now(),  -- last change from any device
  primary key (email, awb)
);

create index if not exists saved_awbs_email_idx on public.saved_awbs (email, searched_at desc);

alter table public.saved_awbs enable row level security;
