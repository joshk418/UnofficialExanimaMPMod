# Viability: a Revive spell for downed co-op players

Research note, 2026-12-05. Question: can we build a spell like the self-heal, but one player
revives a **downed non-host player**? The concern was that death shows the game's
"You have died." screen and changes game state, so this document maps what actually happens
on death and on knock-out before any code is written.

Evidence used:

- static strings from `Exanima.exe` (0.9.5.2g, build 25803178, installed at
  `D:\Games\Steam\steamapps\common\Exanima`),
- static strings from UEMM's `gui/game-files/exanima_coop.dll` (0.6.9, read-only; we do not
  rebuild or patch it),
- real session logs: `%APPDATA%\ExanimaCoop\ClientSaves\Exanima\exanima-coop.log` (Dec 2) and
  `...\HostSaves\...\exanima-coop.log` (Dec 1-5),
- `coop-bindings.json` (party roster, character ids like `0x4000000B`).

## Verdict

| Feature | Feasibility | Notes |
| --- | --- | --- |
| **A. Revive an unconscious (KO'd) player** | **Viable, moderate effort** | The game already has the wake path; UEMM already mirrors KO state between PCs. We act on the downed player's own PC; the existing sync carries the change to everyone else. The death screen is never involved. |
| **B. Preempt a killing blow (rescue, not reverse)** | **Likely viable; needs live RE** | Turn "about to die" into "downed" (health floor + the game's own no-death byte + the KO state) so the death flow never starts. Same UX answer to the "You have died." screen: never show it, do not un-show it. |
| **C. Reverse a committed death (after the death screen)** | **Not recommended** | UEMM's death rule deletes the character from the host's save, parks the corpse in the host's world, disables saving, marks the menus DEAD, and tells the player to quit and rejoin. Reversing that fights a shipped DLL we must not patch, on up to three PCs at once, plus the game's own UI state machine. |

The main new engineering compared to the heal mod is not the memory surgery - it is getting a
cast on one player's PC to trigger the write on the downed player's PC (the trigger channel),
because we cannot ride on UEMM's Steam transport without patching `exanima_coop.dll`.

## How down and death actually work

### The game's per-body health block

The co-op DLL reads a per-character health structure it calls "the blood system (its first
0x100 bytes)" and logs these named fields:

`health, stamina, injury, status, stagger amounts, stagger time, stagger clock, wounds,
hit side, flags, brake, drain, pending hit, knock-back, brain, non-lethal, bleeds` and,
notably, **`the no-death byte`**, `the heal cooldown`, `the hurt timer`, `the error byte`.

A body's condition is also carried by a state byte and a status bitfield:

- state `0x11` = **Die** ("the real's state = 0x11 (Die)"),
- status bit `0x800` = **Die** ("the real's status has 0x800 (Die)"),
- status `0xa00` = knocked out or dead (host log, verbatim:
  `its owner P1 is knocked out or dead (status 0xa00, health 0.000)`).

From the real session logs, a player's own body cycles through status words
`0x0 / 0x1 / 0x2 / 0x8 / 0x200 / 0x300 / 0x800` while lying down, and KO'd bodies can sit at
`health 0.000`. Consequence for the existing heal: a downed player can be below the mod's
`dead_threshold`, so the current heal **refuses** while they lie there - the unused
`allow_knocked_out` config key was stubbed for exactly this case.

### Knock-out (the state the user actually sees most)

- Vanilla KO: unconsciousness from non-lethal damage; the screen fades; you later wake up.
  Since game 0.9 you can also **play dead after recovering from unconsciousness** - waking
  leaves you lying with manual get-up control.
- Vanilla wake runs a **time skip plus a checkpoint autosave** (game exe has the paired
  strings `Error processing unconscious character: `, `Awaken`, and script text
  `CheckpointSave(1);`).
- UEMM hooks the game's **`Wake`** function call sites and disables that time skip + autosave
  in co-op (`co-op blackout (no time skip)`; the log line
  `knockout: 0x40000003 knocked out while player 0x40000001 is up: co-op blackout (no time skip)`
  is from our own Dec 2 session).
- KO state is **owner-authoritative and mirrored**: the `kocopy` subsystem holds remote copies
  lying while their owner lies, pushes wake to copies ("wake pushes", "knock-downs mirrored"),
  and counts `self-revives` / `self-get-ups`. The Dec 2 log shows a downed player getting up
  again with everyone else's copies following.

So: a downed-but-alive player already has a complete, syncing, self-recovering state machine.
A revive spell is *only* an early, deliberate trigger of it (plus restoring some red health).

### Death (what we must not try to reverse)

Sequence, assembled from the co-op DLL's own log strings:

1. The body commits Die (state `0x11`, status `0x800`, health 0) and the game shows its
   death screen (game exe string: `You have died.`; also ` has died.`, `pitdeath01`).
2. UEMM's death rule fires (`deadmarker` subsystem):
   - the character is **deleted from the host's save** - `the host's own menu: slot .. was
     deleted at the death, no checkpoint`, `our character died in the host's world (save slot
     .., now gone)`;
   - saving is disabled - `NOT AFTER DEATH`, `SAVING IS DISABLED`, `SAVE is not offered any
     more (death, ...)`, `DELETED by the death rule, saving disabled (guard)`;
   - the dead player's menus are marked - the menu says `DEAD` and `CONTINUE does nothing`,
     plus a persistent marker file (`dead-continue v1 slot=.. char=.. fnv=..`,
     `coop-dead-continue.txt`) and the notice `QUIT AND REJOIN FROM CO OP LAUNCHER`;
   - the host **takes the corpse** as a world object (`the host takes the corpse`, the same
     corpse-release hand-over NPCs already use);
   - the player can only take/create a different character after rejoining
     (`YOUR CHARACTER DIED`, `THAT CHARACTER IS DEAD`, `POSSESS / BEGIN come back when it
     plays again`).
3. Host death is terminal for everyone: `THE HOST DIED  SESSION OVER` - hence the
   "non-host" scope of this proposal.

Two more facts close the case:

- Vanilla death is destructive by design (death erases saves; UEMM mirrors that, and its
  0.6.9 release notes only soften it with manual named saves *before* death).
- The game's own official rescue (the 0.9.5.2 "cheat death" Device) is **deliberately refused
  by UEMM in co-op**: `teleport: the green device (cheat death) was used in a co-op session:
  refused on this PC (its rescue cannot follow one character in the party's world yet)`.
  Upstream already judged death-rescue-in-co-op a real problem. Our variant differs in one
  important way: the Device teleports you away, which is what breaks party sync; a
  **revive-in-place** does not move anyone, so the sync problem upstream hit does not apply.

## Why acting on the downed player's own PC is enough (the sync argument)

The heal mod already relies on UEMM's ownership model: each PC is authoritative for its own
body's health (a host's hit on a client's body is "the client's plain replay of the Strike";
the co-op DLL's wound/strike sync then propagates what the owner decided). The same holds for
down state: `kocopy` mirrors the owner's KO state and wake onto every other PC's copy of that
body.

Therefore a revive needs exactly one writer: **the DLL on the downed player's PC**. Everyone
else's view updates through sync we do not own and do not need to change. This is the same
property that makes the self-heal work, applied to state instead of health.

## Design A: revive an unconscious player (recommended first ship)

On the downed player's PC (our DLL, already running there):

1. Detect own-body down: status word shows the KO bits and the body has been lying for
   `N` ms (fields to locate in Phase 0 below; the kocopy log values give us ground truth).
2. On trigger (see channel below, or auto fallback): restore red to a floor
   (e.g. `0.05`), reset the hurt/heal-cooldown timers if needed, and trigger the wake path -
   preferably by setting the body's **wake timer to now** rather than calling `Wake` directly,
   so the game's own routine (and UEMM's already-installed no-time-skip behavior) runs it.
3. Optional flavor: leave the player lying until they press a key ("play dead" exists since
   0.9), so a revive in a dangerous room is not an instant death sentence.

On the caster's PC: consume Focus locally (identical trust model to the heal mod - a local
write to the caster's own Focus bar), run a cooldown, and pick targets by scanning the
caster's **local copies** of other players' bodies: any downed non-host body within `R` metres.
No roster or id mapping is needed for v1; "everyone down within radius" is enough.

### Trigger channel (the new engineering)

We cannot use UEMM's transport without patching `exanima_coop.dll`. Options, in shipping order:

| Option | How | Trade-offs |
| --- | --- | --- |
| **Local-auto (v0, no network)** | The downed player's own DLL revives them after `N` seconds if a teammate's copy is alive and nearby (all visible locally). | Zero new surface; no caster Focus cost; weakest "spell" feel; good first proof of the wake write. |
| **Own UDP side channel (v1)** | Each DLL listens on a configured port; caster's DLL sends `revive <char>` to configured peer IPs. | Real "teammate casts it" UX; needs peers' IPs (Steam relay hides them); fine for a friends group, ugly to configure. |
| **UEMM chat piggyback (later)** | Send/parse a magic chat line. | Zero-config, but needs RE of the chat buffer and send path, and breaks on any UEMM update. |
| **Reuse Steamworks in-process** | Rejected for now: the same SteamAPI instance is owned by the co-op DLL's hooks; adding callbacks risks destabilizing co-op netcode. |

## Design B: preempt death (rescue)

When own-body health crosses the death line, instead of letting Die commit: clamp red to a
floor and/or set the field the co-op DLL calls **`the no-death byte`**, steering the body into
the KO/down state instead. The player is then revivable by Design A (or auto). Nothing
upstream fires: no `deadmarker`, no save deletion, no death screen, no corpse hand-over -
verified by watching `exanima-coop.log` stay silent for those subsystems during tests.

Open risks to test in-game:

- **Timing**: the preempt must land in the window between the killing damage application and
  the Die commit. If it lands late, death is committed and (per above) not recoverable that
  session. Needs measurement; may need a per-frame health floor instead of an event reaction.
- **Pit/collapse deaths**: the deadmarker block has its own line for these
  (`our character is dying (a fall into a pit or a collapse)`), suggesting a distinct path
  that a health floor may not cover.
- **Semantics of the no-death byte**: inferred from the co-op DLL's field list only; confirm
  what the game uses it for before relying on it.

If Design B proves unreliable, a defensible fallback is a **self-rescue Focus dump**: when a
killing blow would land and Focus is available, spend all Focus to convert the hit into
non-lethal (the game already has a non-lethal damage concept and KO-from-blunt). This is
purely damage-amount surgery on the owner's PC - the same class of write the heal mod does
today, just applied to a pending strike instead of a bar.

## What Design C would require (and why to skip)

For the record, post-death reversal needs, at minimum, all of: un-die the body on the dead
player's PC (state/status/health/raise-from-corpse pose); revert the UI state machine behind
`You have died.` on that PC; stop/undo the corpse hand-over on the host; un-delete the
character from the host's save; clear the dead-continue marker and menu notices; restore
saving. Five coordinated reversals across processes, racing a shipped DLL's death rule that
we are not allowed to patch, with save corruption as the failure mode. The 0.6.9 manual-save
feature already gives groups a legitimate answer for a death that slips through: save
branches before dangerous moments and continue from one after.

## Live-game experiment plan (probe first, no writes)

Phase 0 - instrumentation (extend the heal DLL, `probe_only`-style, no state changes):

1. Hotkey dumps the player struct region (say +-0x1400) plus candidate health-block pointers
   to `%APPDATA%\ExanimaHealMod`, from three states: standing, knocked out, and (on a solo
   throwaway save) dead. Diff to locate `status`, `state`, `health`, the wake timer, and the
   no-death byte; validate against the log-observed values (`0xa00`, `0x11`, `0x800`,
   `health 0.000`).
2. Confirm what the heal mod's red read shows while KO'd (the `health 0.000` in UEMM logs may
   not be the same float we read at `+0xD5C`) - this decides whether revive must also restore
   red, and whether the current heal's dead-refusal blocks downed players.

Phase 1 - KO revive (Design A): solo first (does the timer write wake the body without the
vanilla time skip and autosave?), then two PCs on LAN in co-op:

- watch the peer's `kocopy` counters (`wake pushes`, `self-revives`) to confirm sync picked
  the revive up;
- confirm no `deadmarker` lines ever fire;
- confirm no time-skip/autosave side effects (the failure UEMM itself warns about when its
  Wake hook misses).

Phase 2 - death preempt (Design B): on a solo throwaway save, then co-op; measure the commit
window by logging timestamps of the killing strike vs `deadmarker` firing; verify the death
screen never appears; treat pit deaths as out of scope initially.

Phase 3 - channel: UDP side channel + caster Focus accounting; overlay button gains a second
glyph (the overlay is ours; UEMM's chat shares only the render hook, which we already
coexist with).

Success criteria per phase, matching repo convention: `heal_spell.log` reports the wake cast
with expected red/status values, the peer's `exanima-coop.log` mirrors it, and the death-rule
subsystems stay silent.

## Non-goals / constraints

- Host death remains out of scope (`THE HOST DIED  SESSION OVER` - reviving the host does not
  save the session; the session is already over at that point).
- No patching or rebuilding of `coop_launcher.dll`, `exanima_coop.dll`, or `winmm.dll`; all
  work stays in our own injected DLL, reading game memory only.
- Everything is fixed-offset against game `V 0.9.5.2g` / UEMM `0.6.9`, exactly like the heal
  mod; a game or UEMM update can break it and must be re-verified.
- Config off by default; `probe_only` mode for every new write path until verified in a live
  session, per repo verification rules.
