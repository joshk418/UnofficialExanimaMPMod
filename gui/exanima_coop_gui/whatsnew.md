# UEMM 0.7.0
Released 2026-12-04

> [!NOTE]
> **AI DISCLOSURE: SOFTWARE BUILT WITH THE ASSISTANCE OF AI**
>
> This mod was built with the assistance of AI, under the developer's direction. The AI was the main coder; the developer, the main thinker. On the simpler, well-understood parts, such as the networking code, the AI was given more free rein. Where a problem needed new, out-of-the-box thinking, the concepts, the ideas and the way they were put together were the developer's own. So were the artistic vision, staying true to the original game, and the design decisions that follow from it.
>
> Most of the developer's time goes into keeping the AI honest: building test frameworks, running them, and proving each change works before it ships. Nothing is taken on the AI's word. That discipline is what keeps the mod moving steadily forward, release after release.
>
> **What it does on your PC.** It runs inside Exanima while you play and changes how the game behaves, so you can play together. It connects only to your friends' games through Steam, plus one check with GitHub at start for a newer version, which you can turn off. No account, no analytics, no server of its own. Its settings, logs and co-op saves stay in one folder, `%APPDATA%\ExanimaCoop`.
>
> **How each release is checked.** It's scanned with Microsoft Defender and VirusTotal, and the VirusTotal link is on the release page. The download holds only the mod's own programs and standard Python files, each listed with what it is for. An automated test suite runs before every release.
>
> **The risk.** It's an unofficial mod, still in active development. It is tested extensively, but it isn't possible or practical for the developer to read and vet every single line of code by eye. That leaves a gap between what has been tested and what has been fully understood, and that gap carries a risk. The realistic worst case is a crash, a glitch, or a lost or damaged save, so keep backups. Anything beyond that is unlikely and was never the intent, but it can't be ruled out entirely. If you're not comfortable with that, don't install it.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
>
> See LICENSE.txt sections 9 and 10.

## Features
- **Four-player co-op.** Bring up to three friends over Steam. No port forwarding.
- **Your own character.** Join from the main menu. Make someone new, or pick up where you left off.
- **Combat that holds up.** Hits, blocks and shoves land the way they should, on enemies and on each other.
- **Friendly fire.** Clip a friend mid-fight and they'll feel it.
- **Travel as a party.** Exits wait for everyone. You arrive together.
- **Shared chests.** One looter at a time, and nothing goes missing.
- **One world.** Doors, levers and pressure plates work for everyone.
- **Magic for all.** Everyone casts, and a Bolt flies true on every screen.
- **Drop in, drop out.** Leave, come back, take your character back.
- **Progress that sticks.** Skills and gear stay in the host's save. Co-op saves live apart from your own.
- **The F1 panel.** Who's here, their ping, the join code.
- **A launcher that just works.** Finds your game, installs in one click, checks versions, and writes your bug reports.

## New in 0.7.0
- The launcher's first screen is now a plain AI disclosure: how the mod was built, what it does on your PC, how each release is checked, and the risk. The note after it no longer makes you wait.
- When you host, your camera no longer swings when a friend turns their character. Before, near a friend, their mouse could turn the host's view, even all the way round.
- New: the launcher has a new Extras tab. Its first option, Extra torches, gives every new character a torch in its bag, so nobody has to share one light. It's off unless the host turns it on, and characters that already exist are not changed.
- The host's game no longer closes in two rare cases: at a level change shortly after a character left the level (a summoned creature that ended, for example), and when an enemy woke up on a steep spot. Before, the host's game could close there, ending the session for everyone.
- When a friend joins, rejoins or arrives from a level change, the host's open inventory, loot or chest window now closes, and nothing in it is lost. Before, the host could lose items from their own inventory, even a quest key, when a friend reconnected.
- Faels and demons now look the same on every player's screen: their tails and wings stay with the body. Before, on a friend's screen, a Fael's tail could come loose and be left behind.
- After a level change, a friend's character no longer hops to a nearby spot when they take it over. Before, the host could see it appear in one place and jump to another about a second later.
- A knocked-out friend now lies naturally on your screen while they are out. Before, their legs could stay twisted in an odd pose until they woke up.
- During a level change, a friend still loading the new level now sees what it is waiting for, with a progress bar. Before, the screen stayed plain black, so a slow download looked like a hang.
- A friend joining on a slow connection now keeps the character they chose while it is still downloading. Before, after three minutes another friend could take that character.
- The launcher now finds the game when the Steam folder's name has letters outside plain English. Before, it could not find the game there.
- Everyone in a session needs this version: it cannot play together with the current release.

## Known issues
Not fixed yet:
- Choosing a character on a very slow connection can leave the joining player without control.
- Going to the main menu in the middle of a level change is not handled yet.

Connection:
- On a slow host upload, far-away characters and objects move less smoothly, and joining takes longer. The player with
  the best upload should host.
- On a slow host upload, a friend joining can briefly make the game stutter for the players already in.

Combat:
- Under lag, a parry can look different on each screen. The block still counts.
- Hits on shields can do a few percent more or less damage than in single player.
- In busy fights, a hit can now and then look less natural than in single player. An enemy hit in a friend's fight
  can sink lower than it should.
- Now and then, an enemy that turns from one player to another pauses for a moment.
- Tested less: large fights (several players against several enemies), and companions with several players.

Objects and items:
- After a rejoin, some loose objects can sit at a slightly different angle. They're in the right place.
- Now and then an object a friend moved earlier shows in a slightly different spot on their screen.
- Rarely, a loose object, a dropped item or a carried bag shows differently on another player's screen: it jumps, is
  flung, or shows twice. The items inside agree. Tell us if one goes missing or doubles.
- Using objects as tools, like wedging a lever or a door with a pot, is tested less.
- An item the host is holding on the mouse pointer while a friend joins, rejoins or arrives can still be lost. Put
  it down first.

Other:
- A late joiner may see someone's clothing colours or weapon quality differently.
- A disconnected friend's character stays in the world.
- Enemies in an empty room can now and then fight each other.
- The F1 players list sometimes doesn't open on a friend's PC.
- A few rare crashes seen in testing could not be repeated. Keep a checkpoint.

Limits of this release:
- Steam only. Hosting and joining by address (Manual in the launcher, shown as DISABLED) come later.
- No Arena in co-op.
- POSSESS takes a free character of the party. Never one another player is using, and never the game's own
  characters.
- Everyone needs the same mod version and the supported game version. A game update stops the mod until it's updated.
- If the host's game closes or crashes, the session ends for everyone.
- The host trusts the players it lets in. No cheat protection: play with people you know.
- Ping matters: Exanima's combat is physics-driven. The F1 ping colours are provisional, measured on a local network,
  not a guarantee.
- Windows only.
