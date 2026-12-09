-- THE WHOLE CD: shared PI order history.
-- Run once in Supabase: SQL Editor -> New query -> paste -> Run.

create table if not exists public.pi_orders (
  id            text primary key,              -- order id made by the app
  placed_by     text not null,                 -- verified IMS email of who placed it
  placed_at     timestamptz not null default now(),
  updated_at    timestamptz not null default now(),
  customer_code text,
  customer_name text,
  customer_city text,
  po_number     text,
  po_date       text,
  filename      text,
  total_qty     numeric,
  total_value   numeric,
  ims           jsonb,                         -- { po_numbers, so_numbers, so_ids, pi_value, uploaded_at }
  rows          jsonb not null default '[]'    -- the order lines (SKU, MRP, qty, line id, dates)
);

create index if not exists pi_orders_placed_at_idx on public.pi_orders (placed_at desc);
create index if not exists pi_orders_placed_by_idx on public.pi_orders (placed_by);

-- Lock the table: only the app's server (service role key) can read or write it.
alter table public.pi_orders enable row level security;
