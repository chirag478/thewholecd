-- THE WHOLE CD: payment status for each PI (Pending / Paid & Approved).
-- Run once in Supabase: SQL Editor -> New query -> paste -> Run. Safe to run again.

alter table public.pi_orders
  add column if not exists payment_status     text not null default 'pending',  -- 'pending' or 'paid'
  add column if not exists payment_updated_at timestamptz,
  add column if not exists payment_updated_by text;                             -- email of who changed it

create index if not exists pi_orders_payment_status_idx on public.pi_orders (payment_status);
