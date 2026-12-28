-- THE WHOLE CD: the Leads tab (partnerships inbox, sorted). Run once in Supabase:
-- SQL Editor -> New query -> paste -> Run.
-- One row per email thread from the last ~60 days: who wrote, what the free sorting rules made of it
-- (bucket, score, company, city, size, deadline, a short summary) and what the team did with it
-- (status, owner). The mail itself stays in Gmail; only this summary is stored.

create table if not exists public.partner_leads (
  thread_id       text primary key,                 -- Gmail thread id
  history_id      text,                             -- changes when a new mail arrives in the thread
  subject         text,
  sender_name     text,
  sender_email    text,
  sender_domain   text,
  first_at        timestamptz,
  last_at         timestamptz,
  last_their_at   timestamptz,                      -- their latest mail (for "waiting for a reply")
  their_count     int default 0,
  our_count       int default 0,                    -- replies from the team's own domain
  last_from_us    boolean default false,
  unread          boolean default false,
  auto_bucket     text,                             -- lead | event | creator | vendor | other | skip
  bucket_override text,                             -- set by "Not a lead" / "It's a lead"
  score           int default 0,                    -- 0-100 priority
  kind            text,
  company         text,
  city            text,
  size_hint       text,
  deadline        text,
  summary         text,
  status          text not null default 'new' check (status in ('new', 'contacted', 'talks', 'won', 'pass')),
  owner           text,
  updated_by      text,
  updated_at      timestamptz
);

create index if not exists partner_leads_last_idx on public.partner_leads (last_at desc);

-- Locked like pi_orders: only the app's server (service role key) can read or write it.
alter table public.partner_leads enable row level security;
