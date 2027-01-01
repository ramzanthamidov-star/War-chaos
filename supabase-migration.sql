-- War Chaos progression-schema & RLS migration (v0.4.0).
--
-- Apply this in the Supabase SQL editor (or via the Management API) on a
-- fresh or existing project. It is idempotent and brings cloud sync fully
-- online:
--   * adds the ordnance / tutorial_done columns the v0.4.0 client writes;
--   * gives callsign a safe default so the upsert fallback can create rows;
--   * marks the owner account as developer/owner, which unlocks every
--     vehicle client-side (is_dev = true is read back from Supabase);
--   * restores the `authenticated` table/column privileges that were missing
--     (without them PostgREST returned 42501 permission denied);
--   * installs tight RLS: anon reads nothing, players only touch their own
--     row, and is_dev / role are never client-writable.

begin;

alter table public.profiles
    add column if not exists ordnance text not null default '000000';

alter table public.profiles
    add column if not exists tutorial_done boolean not null default false;

alter table public.profiles
    alter column callsign set default 'Pilot';

-- Developer/owner account: is_dev = true unlocks the whole roster in-client.
update public.profiles
   set is_dev = true,
       role = 'owner',
       unlocked_aircraft = -1,
       unlocked_tanks = -1
 where id = '0114cc46-405a-48f4-a034-32a8926f6629';

-- Table privileges. The anon role must not read profiles at all; signed-in
-- players get SELECT plus column-level INSERT/UPDATE that deliberately
-- excludes is_dev and role so those can never be escalated from the client.
revoke all on public.profiles from anon, authenticated;
grant select on public.profiles to authenticated;
grant insert (id, callsign, thunder_metal, unlocked_aircraft, unlocked_tanks,
              tank_upgrades, fighter_upgrades, ordnance, tutorial_done)
    on public.profiles to authenticated;
grant update (id, callsign, thunder_metal, unlocked_aircraft, unlocked_tanks,
              tank_upgrades, fighter_upgrades, ordnance, tutorial_done)
    on public.profiles to authenticated;
grant all on public.profiles to service_role;

-- Row-level security: each player sees and edits only their own row.
drop policy if exists "Users can view their own profile" on public.profiles;
create policy "Users can view their own profile"
    on public.profiles for select
    using (auth.uid() = id);

drop policy if exists "Users can insert their own profile" on public.profiles;
create policy "Users can insert their own profile"
    on public.profiles for insert to authenticated
    with check (auth.uid() = id and is_dev = false and role = 'player');

-- Drop the legacy broad policies before installing the strict ones.
drop policy if exists "Users can update their own profile" on public.profiles;
drop policy if exists "Players can update only their own stats" on public.profiles;
create policy "Players can update only their own stats"
    on public.profiles for update
    using (auth.uid() = id)
    with check (auth.uid() = id
        and role = (select role from public.profiles where id = auth.uid()));

commit;

-- v1.0.3: Red Diamonds premium currency and the custom-vehicle line.
alter table public.profiles
    add column if not exists red_diamonds integer not null default 10;
alter table public.profiles
    add column if not exists custom_vehicles bigint not null default 0;
grant insert (red_diamonds, custom_vehicles) on public.profiles to authenticated;
grant update (red_diamonds, custom_vehicles) on public.profiles to authenticated;
