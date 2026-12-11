-- THE WHOLE CD: log of orders deleted from the team history.
-- Run once in Supabase: SQL Editor -> New query -> paste -> Run.
-- Every delete first copies the full order here (who deleted it, when, and the order itself),
-- then removes it from pi_orders. Nothing is deleted without a record.

create table if not exists public.pi_orders_deleted (
  log_id      bigint generated always as identity primary key,
  order_id    text not null,                    -- the pi_orders.id that was deleted
  deleted_by  text not null,                    -- verified IMS email of who deleted it
  deleted_at  timestamptz not null default now(),
  placed_by   text,
  placed_at   timestamptz,
  customer_code text,
  customer_name text,
  so_numbers  text,                             -- comma-separated, for quick searching
  total_value numeric,
  order_data  jsonb not null                    -- the full order row as it was
);

create index if not exists pi_orders_deleted_at_idx on public.pi_orders_deleted (deleted_at desc);

-- Locked like pi_orders: only the app's server (service role key) can read or write it.
alter table public.pi_orders_deleted enable row level security;
