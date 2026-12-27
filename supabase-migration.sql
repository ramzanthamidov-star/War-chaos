-- War Chaos progression-schema migration.
--
-- The game client degrades gracefully when these columns are missing (progress
-- becomes session-only), so apply this in the Supabase SQL editor to enable
-- full cloud persistence for the ordnance stockpile and the tutorial bonus.
--
--   ordnance       6-character text: three digits of bombs then three digits
--                  of rockets, each 000-999. Written by the game client.
--   tutorial_done  one-time +250 thunder_metal tutorial completion bonus flag.

alter table public.profiles
    add column if not exists ordnance text not null default '000000';

alter table public.profiles
    add column if not exists tutorial_done boolean not null default false;

-- These columns are player-writable progression data, like thunder_metal:
-- the existing row-level policies that let a user update their own profile
-- already cover them. is_dev and role must never become client-writable.
