# Viability: a Light spell (a torch-like personal light, hands free)

Research note, 2026-12-05. Question: can the heal mod gain a second spell that gives a
player a **permanent light source like a carried torch**, so that in co-op both players
can see without one of them occupying a hand with a torch?

Evidence used:

- static strings from `Exanima.exe` (0.9.5.2g, build 25803178, installed at
  `D:\Games\Steam\steamapps\common\Exanima`),
- static strings from UEMM's `gui/game-files/exanima_coop.dll` (0.6.9, read-only),
- filename scans of every shipped `.rpk` for power data files,
- Bare Mettle's 0.8.3 renderer post (forward renderer, dynamic GI, "glowing objects
  cast their glow on nearby surfaces without any expensive light sources") and the
  0.9.5 update notes (player power acquisition),
- community RE practice: the Exanima Modding Toolkit docs (engine "Rayform", Delphi,
  Borland register convention) and `englishpancake/exanimaMap` (player position read
  by AOB scan, stable across updates).

## Verdict

| Route | Feasibility | Notes |
| --- | --- | --- |
| **A. Parasite an existing level light** (re-point a `TLightSource` at the player, per frame) | **Viable, moderate RE** | Data writes only - the same risk class as the heal. Real torch-quality light (shadows, GI, flicker) for zero new lights in the scene. Fails only where a level has no lights to borrow; needs a fallback there. |
| **B. Create a light via the game's own light call** | **Likely viable; deepest RE** | UEMM's `torchfx` proves a build-stable, callable light/ignite function exists (it fires "the game's own light call" per PC and AOB-checks it per build). Locating it and learning its Borland-register signature is the work. Works even in lightless levels. |
| **C. Screen-space glow on our existing overlay hook** | **Trivially viable; days** | A per-frame additive pass in the `wglSwapBuffers` hook we already run. Not a light (no shadows, no game lighting math), but it fully solves "I can see" and is co-op-trivial. Good v0 and permanent fallback mode. |
| **D. GI emissive on the player** (`TMindGlow`-class) | Possible; renderer RE | The engine supports glowing characters whose emissive lights the room through GI. More RE than A/B for the same payoff; keep as a later variant. |
| **E. Enable the game's own light power** | **Not available today** | The exe names a Light thaumaturgy domain (`pwr_light.pwr`), but no `.pwr` data for `light` (or `body`) ships in any RPK - only `displace`, `energy`, `force`, `mind`. There is nothing to enable; revisit if Bare Mettle ships it. |
| **F. Give the player a torch item** (inventory/hand write) | **Rejected** | Occupies a hand (defeats the purpose), changes gear that UEMM syncs into the host's save, and fights shipped guards (`inventory_guard`, `invsync`, `items::HAND_CHANGE`, `items::TORCH_GUARD`). |

Overall: **viable**, and the co-op requirement makes it *easier* than the revive spell,
not harder - a self-cast light needs **no trigger channel and no sync at all**
(every PC makes its own local light; UEMM's transport and item guards are never
touched). Recommended shape: ship C as the always-works fallback, make A the primary
"real light" mode, and treat B as the follow-up that removes A's dependency on
existing level lights.

## How torch light actually works (engine facts)

- The engine is "Rayform", written in Delphi/Object Pascal with parts in hand-written
  asm; many methods use the Borland register calling convention. The community
  toolkit already wraps cdecl-to-Borland calls, and UEMM already calls engine
  functions in-process - both are existence proofs for Route B.
- The renderer is a forward renderer with **no hard light-source limit** and a
  dynamic GI. Lights are managed in a **light list**: the exe contains
  `TLightListItem`, `TLightSource`, `TLightAlias`, `TALight`, `TVoxelLight`, and the
  error strings `Error expanding object light list.` and `Error repacking
  lightlist pointers` - i.e. a dynamically grown pointer list we can locate by
  string cross-reference and walk.
- Shadow casting is per-light (`TAbstractShadowMap`, `TShadowMap`,
  `TShadowMapDirect`, `TShadowCubeMap`, `Shadow detail`/`Shadow Quality` options).
  A borrowed light keeps its shadows; we add none.
- A torch is an item whose ignition spawns a **fire effect plus light**: `_Fire`,
  `_FireBase`, `_FireL`, `_FireM`, `_FirePrt01/02`, `FirePrt01.rfi`, `FireS01/S02`,
  `FireSizzleA`, `FLX_FX_Fire`, `TFireEffectRow`, `_FlameMat01`, `flameletsa*.rfi`.
  The weapon system even has a dedicated `1H & Torch` class - torch fighting is its
  own mode, which is exactly the cost a light spell removes.
- Powers exist and are per-character persisted (`SG_Thaumaturgy`, `TDomainWheel`,
  `domainwheel.rfi`, "Store domain: invalid persistant power data.", "Combine
  effects from different domains."), and since 0.9.5 players absorb powers from
  defeated shapers. But the six domains the exe expects (`pwr_body/displace/energy/
  force/light/mind`) are only four in data: **no light-domain power ships**, so the
  "just unlock it" path is closed today.
- The GI makes emissives cast real light ("glowing objects and effects cast their
  glow on nearby surfaces... without any expensive light sources", with class support
  like `TGIEmissive` and `TMindGlow`) - this is Route D's engine precedent.

## Why no sync is needed (the co-op argument)

The heal mod's ownership model already assumes each PC is authoritative for its own
body. A personal light is *purely local visual state*, which is even weaker than
health: nothing in UEMM syncs scene lights between PCs, and nothing needs to.

- Each player's DLL casts on its **own** player only. Both players then see - the
  stated goal - with zero network bytes.
- Our light is not an item, so UEMM's torch machinery (`torchfx`, item byte sync for
  `glow`/`flame`, `items::TORCH_GUARD`, hand-change guards) simply never sees it.
  The thing to avoid is Route F: mutating real items, which both syncs into the
  host's save and trips shipped guards.
- Lights are not saved world state; a light we create or borrow per session touches
  no save, including the host's.
- Optional later phase: mirror a small glow onto each *local copy* of the other
  players (they already exist in memory; the revive doc plans the same scan), so you
  can see teammates across a dark room. Not needed for v1 - and note UEMM's
  `torchfx` already lights *actual* remote torches on every PC.

## Recommended design

Config additions (all off by default, per repo rules): `light_spell` (mode: `off` /
`screen` / `parasite`), `light_hotkey` (e.g. F9), `light_focus_cost` (e.g. 0.10,
charged once per level load), `light_color`/`light_radius` defaulting to values
**copied from a real torch light** during Phase 0 probing, so the spell's light looks
native (same warmth, falloff and flicker).

Cast flow, identical trust model to the heal: refused while dead
(`dead_threshold`), partial-cast rules reuse the heal's Focus accounting, one
overlay glyph + hotkey, auto-recast silently when the player pointer re-locates
after a level change (the mod already rescans on pointer loss). "Permanent" means
per session: the light is re-established on every level load.

- **Mode `screen` (v0):** in the `wglSwapBuffers` hook we already own, draw a
  full-screen additive pass - a soft warm radial glow centred on screen centre
  (the isometric camera keeps the player near centre), gated on the player pointer
  being valid. No new RE. It is a cheat-shaped light (no shadows), so it stays a
  fallback mode, not the headline.
- **Mode `parasite` (primary):** locate a `TLightSource` instance in the current
  level (Phase 0: find the light list via the `Error expanding object light list.`
  cross-reference, or RTTI->vtable->heap scan), then per frame write its position -
  or, if the game re-derives position from an owning anchor, write the anchor's
  transform - to the player's world position. Player position is readable by AOB
  scan (the community minimap does exactly this, update-stable). Writes happen from
  the present hook, after the game's scene update, so we never race the sim.
  Cost: zero extra lights; the borrowed light's original sconce going dark on *your*
  screen only is the one cosmetic trade-off, acceptable for a mod, configurable.
- **Mode via Route B (follow-up):** locate and call the game's own light-ignition
  call - the same function class UEMM's `torchfx` locates per build ("the light
  call is not where this build expects it" is their AOB miss message) - to create a
  genuine light attached to the player. Removes the dependency on existing level
  lights and the stolen-sconce trade-off.

## Live-game experiment plan (probe first, no writes)

Phase 0 - instrumentation (read-only, built again on a branch; the original F10 probe has been removed):

1. Locate the light list on 0.9.5.2g via the `Error expanding object light list.`
   string cross-reference; dump all `TLightSource` entries with candidate fields
   (position float3, colour, radius/intensity, flicker) from a lit room.
2. A/B with a held torch: equip/drop a torch and diff the light dumps - the delta
   identifies the torch light's field layout and its parameter values (our
   spell's defaults).
3. Locate the player's world position by AOB scan (fresh pattern for 0.9.5.2g; the
   minimap's `mov rdx,[rax+0xAA0]` write-instruction technique is the template).
4. Test persistence: per-frame position write from the present hook. If the game
   overwrites it from an anchor, find the anchor object and write that instead.

Phase 1 - solo: parasite light end-to-end; verify visuals (shadows/GI/flicker look
torch-like), perf (no added light count), and that the light survives level change
via auto-recast. `heal_spell.log` lines follow repo convention ("light: borrowed
0x... at player", "light: recast (level)").

Phase 2 - co-op, two PCs: confirm `exanima-coop.log` stays silent (no `torchfx`,
item-guard or inventory lines fire - our light is not an item), host save untouched,
both players self-sufficient in the dark. Optional: local-copy glow for teammates.

Phase 3 - either Route B (create, not borrow) or stop at A + C if B's RE cost is not
worth it; A + C together already cover the goal.

## Non-goals / constraints

- No item, inventory or hand-slot writes (Route F): they sync into the host's save
  and fight shipped guards we must not patch.
- No patching or rebuilding of `coop_launcher.dll`, `exanima_coop.dll`, or
  `winmm.dll`; all work stays in our own injected DLL.
- Everything is fixed-offset against game `V 0.9.5.2g` / UEMM `0.6.9`, exactly like
  the heal mod; Delphi object layouts re-shuffle on game updates and must be
  re-verified.
- `probe_only` honored for every new write path; the light's `screen` mode ships on by default because it writes no game memory and has been verified live.
- The screen-glow mode is a visibility aid, not a promise of torch fidelity; ship it
  labelled as such.
