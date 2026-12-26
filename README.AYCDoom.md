# AYCDoom: Crispy Doom for RetroArch

AYCDoom is a libretro core, a port of [Crispy Doom](https://github.com/fabiangreffrath/crispy-doom)
7.2 to RetroArch and other libretro frontends. It runs DOOM and, with the
Crispy Heretic, Crispy Hexen and Crispy Strife engines of the same sources,
Heretic, Hexen and Strife: the WAD that is loaded picks the game (see
[Heretic, Hexen and Strife](#heretic-hexen-and-strife)). The core boots
straight to the title screen of the game, or into the game's setup program
first (`crispy-doom-setup`, `crispy-heretic-setup`...: core option "Boot
Into Setup"). Up to sixteen
players can play DOOM on one screen (local multiplayer), up to four
Heretic and up to eight Hexen; network multiplayer is not implemented.

The port lives in `libretro/` and `Makefile.libretro`. The changes it needs in
the Crispy Doom sources are marked `__LIBRETRO__` and leave the regular Crispy
Doom builds unchanged.

## Building

Only a C compiler and `make` are needed: the core does not use SDL.

```bash
make -f Makefile.libretro
```

This makes `aycdoom_libretro.so` on Linux and `aycdoom_libretro.dylib` on
macOS (`arch=arm64` builds for Apple Silicon). Windows and ARM handhelds
are below.

Options: `DEBUG=1` for a debug build, `TRUECOLOR=1` for Crispy Doom's
true-color renderer instead of the default 8-bit one. `make -f
Makefile.libretro clean` removes the build.

Each kind of build (compiler target, renderer, debug) keeps its objects in
a folder of its own under `obj-libretro/`, so one source tree builds them
all one after another. They all write the same `aycdoom_libretro.so` (or
`.dll`), though: copy it away before building the next one.

### Windows (64-bit RetroArch)

From Windows, install [MSYS2](https://www.msys2.org/), open its **MSYS2
MINGW64** shell, and in the source folder:

```bash
pacman -S --needed make mingw-w64-x86_64-gcc
```

```bash
make -f Makefile.libretro CC=gcc
```

From Linux or WSL (Ubuntu), cross-compile instead:

```bash
sudo apt install make gcc-mingw-w64-x86-64
```

```bash
make -f Makefile.libretro platform=win CC=x86_64-w64-mingw32-gcc
```

Either way the result is `aycdoom_libretro.dll`, which only needs the
system's own DLLs.

### ARM Linux handhelds (Anbernic RG ARC, RG35XX, RG34XX...)

These run RetroArch on 64-bit ARM Linux: the RG ARC (Rockchip RK3566) and
the RG35XX Plus/H/SP/Pro, RG34XX, RG28XX, RG40XX and RG CubeXX (Allwinner
H700). Current firmware (muOS, Knulli, ROCKNIX, Anbernic's own since its
64-bit update) normally runs 64-bit RetroArch, which needs the `aarch64`
build. Older stock firmware, and the original RG35XX of 2023 (a 32-bit
Cortex-A9), run 32-bit RetroArch, which needs the `armhf` build. To tell,
look at a core already in the device's `cores` folder: `file` (on Linux or
WSL) says "ELF 64-bit ... ARM aarch64" or "ELF 32-bit ... ARM".

Cross-compile from Ubuntu 20.04, on Linux or in WSL (`wsl --install -d
Ubuntu-20.04`, or `wsl --install --from-file` with the `.wsl` image from
releases.ubuntu.com/20.04):

```bash
sudo apt install make gcc-aarch64-linux-gnu gcc-arm-linux-gnueabihf
```

```bash
make -f Makefile.libretro CC=aarch64-linux-gnu-gcc
```

```bash
make -f Makefile.libretro CC=arm-linux-gnueabihf-gcc
```

The first makes the 64-bit core, the second the 32-bit one, both named
`aycdoom_libretro.so`. Built on Ubuntu 20.04, a core needs glibc 2.29 or
later on the device (firmware from 2019 on). The compilers of newer Ubuntu
releases make cores that need glibc 2.33 or 2.34, which older firmware
lacks: RetroArch then fails to load the core.

To install, copy the core to RetroArch's `cores` folder and
`libretro/aycdoom_libretro.info` to its `info` folder (see Settings >
Directory, "Cores" and "Core Info").

## Loading games

Load a `.wad` file with the core:

* An **IWAD** (a WAD whose header says `IWAD`: `doom.wad`, `doom2.wad`,
  `plutonia.wad`, `tnt.wad`, `freedoom1.wad`, `freedoom2.wad`, ...) runs on
  its own.
* A **PWAD** (a mod or map set) needs a compatible IWAD, which the core looks
  for in the PWAD's own folder, in the folder above it, in the one above
  that, and last in `<system>/aycdoom/` (the frontend's system folder, its
  `aycdoom` folder itself, not the folders in it). It picks the IWAD that
  suits the maps of the PWAD: `MAPxx` maps need a Doom II type IWAD, `ExMy`
  maps a Doom / Ultimate Doom type IWAD (episode 4 needs Ultimate Doom). The
  commercial IWADs are preferred over Freedoom, and an IWAD in a nearer
  folder over one further up; one in the system folder is used only when
  the PWAD's folders have no IWAD as good. For example:

  ```
  Doom/
    doom2.wad
    doom.wad
    mods/
      scythe.wad      -> runs on doom2.wad
      eviternity.wad  -> runs on doom2.wad
  ```

  or, with the IWADs kept in one place for every PWAD:

  ```
  <system>/aycdoom/
    doom2.wad
    doom.wad
  ```

* A DEHACKED patch with the same name as the loaded WAD, IWAD or PWAD, in
  the same folder (`scythe.deh` or `scythe.bex`, any letter case) is loaded
  with it. DEHACKED lumps inside the WADs are loaded as in Crispy Doom; when
  the WAD has one too, the separate patch is loaded after it, so that its
  changes win.
* Zipped WADs work: RetroArch unpacks them, and the IWAD of a zipped PWAD is
  looked for next to the zip.
* Renamed Final Doom IWADs are recognized when the name still contains
  `plutonia` or `tnt`.
* The IWADs of Heretic (`heretic.wad`, or the shareware `heretic1.wad`),
  Hexen (`hexen.wad`) and Strife (`strife1.wad`, or the demo's
  `strife0.wad`) run those games. A PWAD for one of them is told apart by
  its maps (Hexen's scripts, Strife's dialogues, Heretic's monsters in
  `ExMy` maps) and finds the IWAD of its game in the same folders as above;
  one with episodes 4 and 5 of Heretic needs the IWAD of Heretic: Shadow of
  the Serpent Riders. In Heretic, the patch next to the WAD can also be
  named `.hhe`; Hexen has no DEHACKED patches. See
  [Heretic, Hexen and Strife](#heretic-hexen-and-strife).

To play several PWADs together, or to always load a WAD with an IWAD, use
Crispy Doom's autoload folders, in RetroArch's "system" folder (Settings >
Directory > System/BIOS): the core makes `<system>/aycdoom/autoload/` and
in it, as Crispy Doom does, a folder for the IWAD it runs (for example
`autoload/doom2.wad/`, or `autoload/heretic.wad/`, `autoload/hexen.wad/`,
`autoload/strife1.wad/` for the other games) and `autoload/doom-all/` (all
Doom IWADs but Freedoom). The WAD and DEH files of those folders are loaded with every game
on that IWAD. A folder named after a PWAD (`autoload/scythe.wad/`, made by
hand) is loaded with that PWAD. Without a system folder from the frontend,
the autoload folders go in `<savefiles>/AYCDoom/autoload/`.

DOOM also gets a WAD of the core's own, built into it
(`libretro/data/AYCDOOM_Doom.wad`): graphics that the games lack, for now
the tiny key icons of the smaller split views (AYKEYS0 to AYKEYS5: the blue,
yellow and red key cards, then skull keys). It is loaded right after the
IWAD, before the autoload folders and the PWADs, whose lumps of the same
names replace its own.

Quick Menu > Restart goes back to the title screen. Loading a different game
needs a fresh start of the core, as Crispy Doom keeps its state in global
variables: RetroArch reloads the core when it loads other content, and a
frontend that does not gets a message asking for a restart.

## Title screen demos

The title screen plays the demos of the WADs that are loaded (a PWAD's own
`DEMO1`, `DEMO2`... in place of the IWAD's), as the original games do, and
goes on past the original's last demo:

* **DOOM** plays `DEMO1` to `DEMO3` between its title and credit screens,
  as the original does, then `DEMO4` (as The Ultimate DOOM does), `DEMO5`,
  `DEMO6`... each one right after the one before, with no title or credit
  screen between them. The first number the WADs do not have goes back to
  the title screen.
* **Heretic** and **Hexen** likewise, after `DEMO3`.
* **Hexen** with **Deathkings of the Dark Citadel** (`hexdd.wad` in the
  folder of `hexen.wad`, see Heretic, Hexen and Strife) goes on after
  Hexen's last demo with Deathkings' title screen and its demos, with its
  credits between them as Hexen has (its `DEMO4` and on too, if it had
  them, right after the one before), then Hexen's title screen again. Each
  demo plays in its own game's episode, with that game's map info and
  sound scripts, as it was recorded.
* **Strife** plays `DEMO1` after its intro, then `DEMO2`, `DEMO3`... each
  one right after the one before, and then its credits.

A demo lump that is empty (0 bytes), as some mods leave one to remove a
demo, is not played: the title screen goes on to what comes next, as in
PrBoom+ (Chocolate Doom, and Crispy Heretic, Hexen and Strife, read past
its end, which can crash the game). So is one too short to hold a demo's
header, a missing `DEMO1`, `DEMO2` or `DEMO3` (which the original games
quit on with an error), and, in Strife, a demo of another version of the
game (which Strife quits on; the log names its version). A demo that stops
without its end marker ends at the end of its lump.

Every demo plays as it was recorded, whatever the game before it:

* The Vanilla-Breaking options are off while a demo plays (on the title
  screen, or from Setup's "Replay a demo"), as are Level Warp's Time limit
  and Frag limit and the Multiplayer options Spawn With Shotgun, Keep Keys
  on Death and Keep Weapons on Death.
* Hexen's status bar (its health chain, life gem and weapon pieces) is that
  of the class of the demo's player 1, not of the class played last.
* Level Warp's Respawn, No Monsters and Fast Monsters do not carry over to
  a demo: DOOM's and Strife's demos say in their header whether they were
  recorded with them, and the demos of Heretic and Hexen are played without
  them (unless the header of one recorded by Crispy Heretic or Hexen says
  otherwise). As with the original DOOM's `-respawn`, `-nomonsters` and `-fast`,
  the games started from the menu after a demo has played do not have them
  either.

## Skins

The core plays Doom Legacy skins: WAD files with an `S_SKIN` lump, a
status bar face, player sprites and player sounds. They go in
`<system>/aycdoom/skins/doom-all/`, a folder the core makes next to the
autoload one (without a system folder from the frontend:
`<savefiles>/AYCDoom/skins/doom-all/`). Heretic, Hexen and Strife use the
skins of the same folder (see [Heretic, Hexen and Strife](#heretic-hexen-and-strife));
skins drawn in those games' own palettes may get folders of their own
there later.

Quick Menu > Core Options > Skins > Player 1 Skin to Player 16 Skin pick
the skins of the players (see Local multiplayer), by the skin's name
(`name` in `S_SKIN`, or else the file's name). The list is read when content
is loaded, so skins added to the folder show up at the next load; it holds
up to 126 skins. A different skin applies immediately.

* The `S_SKIN` keys read are `name`, `face` (the three letters that replace
  `STF` in the status bar face graphics), the sounds `dsplpain`,
  `dspldeth`, `dspdiehi`, `dsoof`, `dsnoway`, `dsslop`, `dspunch` and
  `dsradio`, and the ZDoom keys `sprite` (the sprite prefix) and `game`
  (a skin for Heretic, Hexen or another game is left out). Without
  `sprite`, the sprites are those that follow `S_SKIN`, as in Doom Legacy.
  `dsjump` and `dsouch` are Doom Legacy sounds Doom has no use for.
* A WAD can hold several skins. A skin with no name gets the file's name,
  and a skin whose name is taken is left out (the log says why).
* Frames, faces and sounds a skin lacks are the game's own.
* A skin's lumps only serve the skin: they never replace the game's
  graphics, sounds, palette or DEHACKED patches, and only the chosen skin
  is loaded.
* In single player, the face and the sounds are what you see and hear most.
  The sprites show on voodoo dolls, on the gibbed player of the Crispy HUD's
  Health widget and as "Our Hero" in the DOOM II cast. In a local
  multiplayer game, each player has the face, sounds and sprites of their
  own skin, and sees the others' sprites.
* A player's body keeps the player's skin after the player respawns: the
  rest of the death animation, the corpse left on the ground and the death
  scream are those of the skin, in savegames too.
* As with autoload, the shareware DOOM gets no skins. With PC speaker sound
  effects, the player keeps the game's sounds.
* Skins are drawn for DOOM's palette. A game with a palette (`PLAYPAL`) of
  its own, as some custom IWADs have, shows their pixels in its own colors,
  often the wrong ones. Skins > **Preserve Original PLAYPAL** shows the skins'
  sprites and status bar faces in the colors they have in DOOM's palette:
  each is drawn in the game palette's closest color, after the player's
  color (green, gray, brown, red) has been applied as Doom does. With DOOM's
  own palette (or Freedoom's, which has DOOM's colors), nothing changes. The
  colors of DOOM's palette come from Freedoom's `PLAYPAL` (see Credits).

## Where files go

Everything goes to RetroArch's "savefiles" folder (Settings > Directory >
Save Files), in a folder named `AYCDoom`. If RetroArch already sorts saves
into folders named after the core, that folder is used as it is.

| File | Contents |
| --- | --- |
| `AYCDoom/default.cfg`, `AYCDoom/crispy-doom.cfg` | Crispy Doom's configuration: key bindings, menu settings, volumes... |
| `AYCDoom/heretic.cfg`, `AYCDoom/crispy-heretic.cfg`, and the same for `hexen` and `strife` | The configuration of Heretic, Hexen and Strife |
| `AYCDoom/savegames/<iwad>/` | Savegames of an IWAD on its own (Heretic's, Hexen's and Strife's in `heretic.wad/`, `hexen.wad/` and `strife1.wad/`, whatever the IWAD's name) |
| `AYCDoom/savegames/<iwad>/<pwad>/` | Savegames of a PWAD, kept apart for each PWAD |

The autoload, skin and demo folders are in RetroArch's "system" folder
instead: `<system>/aycdoom/autoload/`, `<system>/aycdoom/skins/doom-all/`
(see above) and `<system>/aycdoom/demos/`, where Setup's "Record a demo"
saves DOOM's demos and "Replay a demo" finds them (see Setup); those of
Heretic, Hexen and Strife are in `<system>/aycdoom/demos/heretic/`,
`demos/hexen/` and `demos/strife/`.

The core options override the matching settings of the configuration files.
The game's own screenshot key, if you bind one, saves PCX files in
`AYCDoom/`; RetroArch's screenshot hotkey works as with any core.

## Controls

Player 1 plays with the gamepad and with the keyboard and mouse, both at
once. Quick Menu > Controls > Port 1 Controls > Device Type offers Gamepad
(default) and None: None leaves the gamepad out, and the keyboard and mouse
keep working. The core option Input > "Keyboard and Mouse Controls" turns the
keyboard and mouse off, should they get in the way; only player 1 reads them.

### Gamepad

| RetroPad | Xbox / PlayStation | Action |
| --- | --- | --- |
| Left stick | | Move and strafe; with the automap not following the player: pan the map |
| Right stick | | Turn, pushed sideways twice quickly: turn around; up/down: look (with Free Look) |
| D-Pad | | Up/down: move, left/right: turn as the arrow keys do (strafe with B held), pressed twice quickly: turn around; with the automap not following the player: pan the map; menu navigation |
| B | A / Cross | Use / Strafe On: opens doors when pressed, strafes while held; in menus: select |
| Y | X / Square | Jump (with Jumping allowed); in menus: back |
| X | Y / Triangle | Previous weapon; with the automap open: zoom out (while held) |
| A | B / Circle | Next weapon; with the automap open: zoom in (while held) |
| L1 | LB / L1 | Quick save (F6) |
| R1 | RB / R1 | Quick load (F9) |
| L2 | LT / L2 | Run (while held) |
| R2 | RT / R2 | Fire; with the automap open: follow mode on/off |
| L3 | Left stick click | Toggle always run |
| R3 | Right stick click | Turn 180 (see below) |
| Select | View / Share | Automap; in the menu and in Setup: back (see below) |
| Start | Menu / Options | Game menu; in the menu: close it, back to the game or the demo |

In every game's menu, Y goes back to the previous menu and does nothing on
the main menu, and Start closes the menu from any of them (in Heretic and
Hexen too, where Y used to close the main menu and Start did not close it).
Select goes back as Y does (no to a question, out of a savegame name being
typed) and, on the main menu (or Heretic's and Hexen's F1 info screens),
closes the menu, as Esc does in Setup. Every player's gamepad works the
DOOM menu so.

B and Y held as a menu closes (B picking a menu item or the answer of a
Strife dialogue, Y going back) are ignored until they are let go, on every
gamepad: they do not use or jump in the game at once, and B no longer
starts a Strife dialogue again right after it closes.

All of these can be reassigned in Quick Menu > Controls > Port 1 Controls,
which lists them by name: a controller without sticks or extra shoulder
buttons (SNES-style) can move Fire, Run and the rest to the buttons it has.
The sticks' directions are in that list too (Strafe Left / Right, Move
Forward / Backward, Turn Left / Right, Look Up / Down), and a button
assigned to one of them acts as the stick pushed all the way: assigned to
the left stick's left and right (Left Analog X- and X+), L1 and R1 strafe
left and right at the speed of the keyboard's strafe keys (with Gamepad
Movement Sensitivity at 10), once Quick Save and Quick Load are moved off
them.

Jumping and free look are off by default, as in Crispy Doom: turn on the
core options Vanilla-Breaking > "Allow Jumping" and Input > "Allow Free
Look".

**Turn 180** (R3): turns the player around to the left, in the same four
tics as a double tap does (see Double-Tap for 180 Turn below), whether
Double-Tap for 180 Turn is on or off, and while strafing too. Show Last
Message (Enter) is on the keyboard alone.

**SR50**: with Input > Always Run on **SR50**, a running player strafes at
the game's top speed, 50, up from the running 40 (the left stick pushed all
the way to one side, the strafe keys, Strafe On with the D-pad), without
holding Strafe On. With the left stick pushed forward and to one side, the
player moves at SR50, the fastest straferunning of the original game, and
can still turn. A tic in which the player turns (the right stick, the
D-pad, the turn keys, the mouse, a quick turn) strafes at 40: in the
original game, strafing past 40 takes Strafe On, which makes the turn keys,
the mouse and the joystick strafe instead of turning, so no vanilla control
turns and strafes past 40 in the same tic. The demo format would hold
both, and a vanilla engine plays such tics back in sync, but no player
could have made them; with this rule, every tic is one that vanilla
controls could make. Walking (the Run button held, or Toggle Always Run
off) strafes at the walking speed, as before. Always Run on ON runs as
always, strafing at 40.

Quick save first opens Save Game to pick a slot (B on a slot saves at once),
then saves there straight away; quick load loads that slot (or first opens
Load Game to pick one), as F6 and F9 do on the keyboard.

### Keyboard and mouse

The keyboard and mouse controls of Crispy Doom: arrow keys or WASD to move,
Ctrl or left mouse button to fire, Space to use, Alt or right mouse button to
strafe, Shift to run, Caps Lock to toggle always run, 1-7 or the mouse wheel
to pick weapons, Tab for the automap, Esc for the menu. Double-clicking the
right or middle mouse button is "use" (core option "Double Click Acts as
Use").

Turn on RetroArch's **Game Focus** (Scroll Lock by default) while playing with
the keyboard: otherwise RetroArch's own hotkeys (Esc, F1, F2, Space, P...)
take those keys. Game Focus also captures the mouse. RetroArch's setting
Input > "Auto Enable 'Game Focus' Mode" set to ON turns it on whenever content
starts ("Detect" does not, as the core polls the keyboard rather than
registering a keyboard callback).

The keys that gamepad buttons press (Quick Save, Quick Load, Run, Toggle
Always Run) are shared with the keyboard: holding Run on both and letting
go of one keeps running.

While the automap is open (its overlay mode too), whatever is bound to
Previous Weapon and Next Weapon (gamepad X and A, the mouse wheel, keys if
bound) zooms it out and in instead of changing weapons; Run zooms faster.
Fire (R2, Ctrl, the left mouse button) turns follow mode on and off instead
of firing, as the Follow Mode key (F) does. With follow mode off, the left
stick and the D-pad pan the map (faster with Run) and the player stays
where they are; the arrow keys pan it as in Crispy Doom. In local
multiplayer every player's automap has its own follow mode, turned on and
off with their R2, and panned with their stick and D-pad.

The Turn Left and Turn Right keys (the arrow keys by default) and the D-pad
of every player turn at the speed of Input > Arrow/D-Pad Turn Sensitivity,
or of Arrow/D-Pad Turn Sensitivity (Running) when running (Run held, or
Always Run on). 10 is Doom's own speed; turning starts slower for a moment,
as in Doom.

With Input > **Double-Tap for 180 Turn** on (the default), pressing one of
them twice quickly turns the player around (180 degrees, that way) in a few
tics; not while strafing (Strafe On held). So does pushing the right stick
sideways twice quickly (each push past halfway, with the stick back under
halfway in between; halfway of its range outside the dead zone), for every
player; not with Strafe On held, which makes it strafe. The Turn 180 button
(R3) turns the player around the same way whatever this option.
Input > **Double-Tap Sensitivity** sets how quickly: the second press or
push must come within 100, 150, 200 (the default), 250 or 300 ms of the
first, for the keys, the D-pad and the stick alike. A longer time catches
slower double taps; a shorter one keeps quick left-right turning from
turning the player around.
The other turning stops while the player turns around. It takes four tics,
each a whole step of the original's demo turning, so a demo records it
exactly and plays it back the same (Shorttic Turning on or off).

Input > **Shorttic Turning** turns in the coarse steps that the original
game uses while it records a demo (`-shorttics` in Chocolate Doom and Crispy
Doom), whether a demo is recorded or not: smaller turns add up until they
make a step.

RetroArch cannot reassign the keys of a keyboard-driven core. The keyboard
and mouse bindings are those of Crispy Doom's configuration: change them in
Setup (below), or edit the `key_*` and `mouseb_*` lines of
`AYCDoom/default.cfg` and `AYCDoom/crispy-doom.cfg` (keys are written as scan
codes).

### Load Game and Save Game

The Load Game and Save Game menus have 8 pages of 8 slots, as in Crispy Doom.
Left and right turn the pages (arrow keys, D-Pad or left stick); "<" and ">"
at the bottom show that there are more pages. PgUp and PgDn, which turn them
in Crispy Doom, do nothing there.

Saving with the gamepad skips typing a name: B on a slot saves at once. The
slot keeps the name it has, and an empty slot, or one whose name starts with
a map (as Crispy Doom names saves), gets Crispy Doom's default name: the map,
plus the WAD for a PWAD's map ("MAP12", "MAP12 (SCYTHE)"). With the keyboard,
Enter on a slot asks for a name as usual.

### Quit Game

Quit Game in DOOM's menu, once confirmed, plays one of the game's quit
sounds as the original does (one of eight, picked at random: DOOM's or
DOOM II's), then shows the **ENDOOM** screen, the text screen that DOOM
printed when it quit (the `ENDOOM` lump of the IWAD, or of a PWAD that has
one). A key or a button closes it, and the content. A game without an
`ENDOOM` lump closes after the sound.

Heretic and Strife end the same way, as their originals did: Heretic shows
its **ENDTEXT** screen right away (it has no quit sound), and Strife first
plays one of its quit voices (with `voices.wad`) over its exit picture
(`PANEL7`, with music, for three seconds), then shows **ENDSTRF**. Hexen
has no such screen and closes at once.

## Heretic, Hexen and Strife

The core runs Heretic, Hexen and Strife with Crispy Heretic, Crispy Hexen
and Crispy Strife, from the same Crispy Doom 7.2 sources. Load their IWADs
or PWADs as above. Each game has its own menus, configuration files and
savegames (its Crispness settings are core options, as DOOM's are); what
the core adds to DOOM comes to them where it is said below, and the rest
of this README is about DOOM.

* Hexen loads Deathkings of the Dark Citadel (`hexdd.wad`) with `hexen.wad`
  when it is in the IWAD's folder, as Crispy Hexen does (its name in any
  case: `hexdd.wad`, `HEXDD.WAD`...). The title screen shows both games'
  demos (see Title screen demos). New Game then asks which of the two to
  play, in a menu without Crispy Hexen's "CHOOSE EPISODE:" title (as
  Heretic's episode menu). Strife plays the
  voices of `voices.wad` when it is in the folder of `strife1.wad`.
* Quick Menu > Restart goes back to the title screen, as in DOOM.

### Controls

The gamepad works as in DOOM's table above, with these differences:

| RetroPad | Action |
| --- | --- |
| L2 | **Shift** (while held), see below; not Run |
| L3 | Toggle always run (running comes from it and from Input > Always Run) |
| D-Pad left/right | Turn (as the arrow keys do, at the game's speed) |
| Y | Jump in Hexen and Strife; nothing in Heretic |

While **Shift** (L2) is held:

| RetroPad | Action |
| --- | --- |
| D-Pad left/right | Move through the inventory (left / right) |
| R2 | Use the selected item |
| D-Pad up/down | Fly up / down while flying (Heretic and Hexen, with the Wings of Wrath or Wings of Active Flight in use); look up / down otherwise |
| L3 | Stop flying: back to the floor, the view centered (Heretic and Hexen); center the view when not flying |

Strife has no flying: there, Shift + D-pad up/down and Shift + L3 do
nothing. The sticks are not shifted: they move, turn and look as always.
A button keeps what it did when it was pressed until it is let go, whether
Shift is let go or pressed in between (R2 pressed without Shift keeps
firing).

In Heretic and Hexen, without mouse look (Input > Permanent Mouse Look
off), a view looking up or down centers again by itself once the
player has walked for about two seconds since looking (with the look keys,
Shift + D-pad up/down or the right stick).

R3 is Turn 180, Double-Tap for 180 Turn and Double-Tap Sensitivity work,
and Input > Always Run on SR50 strafes as in DOOM (a tic that turns
strafes at the running speed): Heretic and Strife at 50 from 40; Hexen up
to each class's top speed, the Fighter at 60 from 59, the Cleric at 50
from 40, the Mage at 45 from 37. These games have no Show Last Message on
the gamepad, and in Heretic and Hexen none on the keyboard either (Enter
uses the item).

Quick Menu > Controls lists L2 as Shift, for the gamepads of all 16 ports
(Port 1 to Port 16 Controls). Keyboard and mouse: the game's own
bindings (Crispy Heretic's, Hexen's and Strife's defaults: `[` and `]` for
the inventory, Enter to use the item...), changed in the game's own menus
or configuration files.

### Saving with the gamepad

As in DOOM, B on a Save Game slot saves at once, without typing a name. The
slot keeps a name you gave it; an empty slot, or one with a default name,
gets the game's default name: the map in Heretic ("E1M1"), the hub, map and
class in Hexen ("HUB 1.1, FIGHTR"), the map in Strife ("MAP02"). Strife's
New Game asks for the name of the new character in the same way, and the
gamepad names it after its first map ("MAP02", "MAP33" in the demo). L1 and
R1 quick save and quick load with the game's own prompts: B answers yes, Y
no.

### Skins

The skins of `<system>/aycdoom/skins/doom-all/` (see Skins) replace the
player's sprites and sounds in these games too, with Skins > Player 1 Skin
(and, for local players, Player 2 to 16 Skin):

* Their graphics are recolored to the nearest colors of the game's
  palette, but for DOOM's player colors (its green, colors 112 to 127),
  which become the game's player 1 colors, darkest to darkest: Heretic's
  green (225 to 240), Hexen's blue (the Cleric's and the Mage's, 146 to
  163) and Strife's (128 to 143). The game's own translations then give the
  skin each player's color, as they do the game's own sprites (in Heretic
  player 1 green, 2 yellow, 3 red, 4 blue; in Hexen 1 blue, 2 red, 3 gold,
  4 green...). The skin's other colors keep out of those ranges, so that
  no other part of it changes color with the player.
* DOOM's frames are placed where the game has the like: walking, attacking,
  pain, death and gibbing. Frames DOOM has no like of stay the game's own:
  Hexen's frozen players, burning deaths, Heretic's chicken, Hexen's pig and
  Strife's gibbing sprite.
* Hexen gives the skin to all three classes, also to the afterimages of the
  Boots of Speed. A skin has the Cleric's and the Mage's player colors with
  every class (the Fighter's own sprite has others: gold, and blue as a
  translation for player 1), so each player has the same color with a
  skin, whatever the class.
* Hexen's class screen shows player 1's skin walking for all three classes,
  unless the skin is Default, in the same place for all three (where the
  Mage's own graphics stand, three pixels to the left, in the middle of the
  box): the Fighter in gold and the Mage in a red robe, the colors the
  class has there with the Default skin (its player 2 colors, which the
  game's own graphics of that screen have), and the Cleric in maroon,
  player 15's color.
* The skin's sounds replace the player's pain, death, gibbing and landing
  ("oof") sounds, and in Hexen and Strife the failed-use sound
  (`dsnoway`).
* Heretic's intermission faces stay the game's own.
* The shareware Heretic and Hexen and the Strife demo get no skins, as with
  autoload.

### Menus

HUD/Menus > **Main Menu Layout** sets out the main menu of these games too,
each with its own logo and lettering:

* **Default**: the game's own menu.
* **DOOM**: New Game, Options, Load Game, Save Game, Read This!
  (Info in Heretic and Hexen), Quit Game.
* **DOOM II**: the same without Read This! (Info).
* **Heretic/Hexen**: Game Files (which opens Load Game and Save Game) in
  place of Load Game and Save Game.

Strife's own menu has DOOM's items, so Default is the same as DOOM there.
Each game keeps its own spacing between the items with every layout (and
in Game Files): DOOM's 16 pixels (its Heretic/Hexen layout too), Heretic's
and Hexen's 20, Strife's 19. In DOOM and Strife, five items sit half a line
lower than six, as DOOM II's do in DOOM.

While the menu is shown, and once it is gone, Heretic and Hexen draw their
status bar again whole, so nothing of the menu stays on it (the last item
of a six-item layout reaches over it).

### Crispness settings

The **Crispness** settings of these games are core options, as DOOM's
are: the core leaves the Crispness menu out of each game's Options menu,
which has the original's four items again. Each game shows the settings
its Crispness menu has, and only those, in the submenu of DOOM's same
setting:

* DOOM's own core option where the values are the same: Player
  View/Weapon Bobbing and Weapon Attack Alignment (Gameplay), Show Level
  Stats, Show Level Time and Report Revealed Secrets (HUD/Menus, Heretic;
  Show Level Time in Strife too), Color Indicates Health (HUD/Menus,
  Strife), Smooth Automap Lines (Automap, Strife) and Show Player Coords
  (Automap), Smooth Diminishing Lighting and Apply Brightmaps to (Visuals;
  no brightmaps in Strife), Play Sounds in Full Length and Misc. Sound
  Fixes (Audio, Strife), Sound Channels and Mono SFX (Audio), Permanent
  Mouse Look (Input).
* The game's own where they are not:
  * HUD/Menus > **Draw Crosshair**: OFF, Opaque or Translucent in Heretic
    and Hexen, OFF or ON in Strife. As in Crispy Heretic and Hexen, there
    is none with a weapon that takes no ammo or mana (the first weapons of
    Hexen's classes). **Crosshair Shape** (Dot, Cross 1, Cross 2) and
    **Crosshair Color** (Gold, White, and Green in Heretic, Red in Hexen:
    the color of the fullscreen HUD's numbers): Heretic and Hexen.
  * HUD/Menus > **Default Difficulty**, with the game's names for the
    skills: Bringest Them Oneth in Heretic, Medium in Hexen (each class
    names them its own way: Knight, Acolyte, Enchanter...) and Rookie in
    Strife, by default.
  * Visuals > **Enable Translucency**: Projectiles, Weapon Flashes (the
    items of DOOM's) or Both in Heretic and Hexen; Projectiles in Strife,
    which draws some things translucent itself.
  * Input > **Free Look Mode** (Lock, Spring): these games always let the
    player look up and down; Spring recenters the view when the look
    controls are released, Lock leaves it where it is.
  * Audio > **Align Weapon Volumes** (Heretic): the Gauntlets of the
    Necromancer and the Dragon Claw are quieter when the player uses them,
    closer to the other weapons.
* Strife's Run Centering is Input > Run Centers View.

The first page of these menus already left out what the core options and
the frontend set (hi-res rendering, the aspect ratio, the framerate limit
and uncapped framerate, smooth pixel scaling and VSync). The values a
game's Crispness menu saved in its configuration file stay there, but the
core options take precedence over them, as in DOOM: set them again in
Core Options.

### Core options

Core Options shows only the options these games use: Boot Into Setup (and
Graphical Startup in Hexen), Main Menu Layout, the game's Crispness
settings (see Crispness settings above), the Visuals options Hi-Res Rendering, Aspect Ratio, Aspect
Ratio Correction, Framerate Limit, Gamma Correction, Graphic Detail,
Textureless Visplanes, Walls and Sky (and Alt. Gauntlet Animation in Hexen) and the accessibility
options that the game has (see Visuals: accessibility), the Audio options
Sound Effects, Music and Sample Rate (and Pitch-Shifted Sounds in Heretic
and Hexen), the Input options for the keyboard, mouse and gamepad sticks,
Always Run (and Run Centers View in Strife), Double-Tap for 180 Turn and
Double-Tap Sensitivity, the Skins of the players
(players 1 to 16), Multiplayer > 2P
Screen Layout (and Keep Keys on Death and Keep Weapons on Death in Heretic),
Automap Opponent Peek and Vanilla Savegame Limit. They apply immediately, as in DOOM. DOOM's Vanilla-Breaking
options, Walk Over/Under Monsters among them, are not shown: Heretic and
Hexen already let the player walk over and under monsters, and so does
Strife, where things have a height.

General > **Graphical Startup** (Hexen; OFF by default) starts Hexen with
its original loading screen: the startup picture (the `STARTUP` lump)
fading in to the "orb" music, then filling with its notches, a tick for
each, before the title screen. Hexen loads in no time here, so the screen
shows once it has loaded, for about three seconds; a key or a button skips
it. It takes effect when content is loaded.

### Local multiplayer in Heretic and Hexen

Heretic and Hexen play local games of up to 16 players split in views as
DOOM does (see Local multiplayer), each player in the game's own player
colors, skins included: in Heretic green, yellow, red and blue, then gray,
brown, purple, white, orange, pink, lime, black, sky, tan, violet and navy
for players 5 to 16; in Hexen those of the class and the player's number
(the automap's blue, red, yellow, green, jade, white, hazel and purple;
the Hexen demo has those of four players and makes the others), then
orange, pink, black, sky, steel, sage, maroon and peach for players 9 to
16. The colors after the game's own are made from the game's palette;
they show in the views, the automap and the intermission. Strife plays
local deathmatch (see [Local deathmatch in Strife](#local-deathmatch-in-strife)).

* A local game starts from Setup's Level Warp (see Setup): Local players
  and Game mode, **Co-operative** or **Deathmatch**, the network game types
  of these games. In Hexen, Level Warp's Class is player 1's, and the
  **Player classes** button opens the classes of players 2 to 16 (by
  default Cleric, Mage, Fighter, and so on), saved in `crispy-hexen.cfg` as
  `local_class2` to `local_class16`.
* The game goes on with its rules for network games: in Hexen a co-op
  player killed comes back with their keys and weapons, the Wings of Wrath
  last a while instead of the whole map, and moving to another map of the
  hub (or the `visit` cheat) takes all the players along. In Heretic the
  core options Multiplayer > **Keep Keys on Death** and **Keep Weapons on
  Death** (OFF by default) do the same in co-op (see Local multiplayer).
  Level Warp's Time limit and Frag limit end a level as in DOOM (see
  Setup), Hexen's going on to the map that comes next. What restarts or
  skips a level keeps the players; New Game in the main menu starts a
  single-player game and sets Local players and Game mode back to 1 and
  Co-operative.
* Player 1 plays with the keyboard, mouse and gamepad of port 1, players 2
  to 16 with the gamepads of ports 2 to 16, all with the buttons of these
  games (see Controls above): Shift (L2) moves through their own inventory,
  uses their item and flies or looks, R3 turns them around (Turn 180),
  Select opens their own automap (zoomed with their previous and next
  weapon buttons), L3 toggles always run for them alone, Start opens the
  menu. Cheats typed on the keyboard are player 1's; there is no chat.
* Each view has its player's weapon and a HUD in its corners: health
  (Hexen: red below 25) with armor above it (Hexen: the armor class) at the
  bottom left; at the bottom right the item ready to use with, above it,
  the ammo of the weapon in hand and the keys (Heretic, not in deathmatch,
  where every player has them all) or the green and blue mana (Hexen); the
  frags at the top right in deathmatch; the inventory bar along the bottom
  while it is open. With five views the numbers are the status bar's small
  ones; with more than five players there is no HUD, only the inventory
  bar while it is open. Each player has their
  own messages (Hexen's yellow ones in yellow), crosshair and screen tints:
  damage and pickups, and in Hexen poison, freezing and the flashes of the
  Bloodscourge and the Wraithverge.
* The screen layouts (DOOM's before its own, see
  [Local multiplayer](#local-multiplayer-splitscreen)):
  * 2 players: core option Multiplayer > **2P Screen Layout**, Horizontal
    (player 1 above, player 2 below) or Vertical (player 1 on the left,
    player 2 on the right), changed at once.
  * 3 players: player 1 above, across the screen; players 2 and 3 below, on
    the left and on the right.
  * 4 players: a quarter of the screen each, players 1 and 2 above, 3 and 4
    below.
  * 5 to 16 players: a grid, in the order of the players, left to right and
    top to bottom. Its rows and columns are the ones whose views come
    closest to the shape of a 4:3 screen at the core option Visuals >
    Aspect Ratio, an empty place counting against them a little; a last row
    with fewer views is centred, on black. Columns by rows:

    | Players | 4:3, 3:2 | 16:10 | 16:9 | 21:9 |
    |---|---|---|---|---|
    | 5, 6 | 3 x 2 | 3 x 2 | 3 x 2 | 3 x 2 |
    | 7, 8 | 3 x 3 | 3 x 3 | 4 x 2 | 4 x 2 |
    | 9 | 3 x 3 | 3 x 3 | 3 x 3 | 5 x 2 |
    | 10 | 4 x 3 | 4 x 3 | 4 x 3 | 5 x 2 |
    | 11, 12 | 4 x 3 | 4 x 3 | 4 x 3 | 4 x 3 |
    | 13 to 15 | 4 x 4 | 5 x 3 | 5 x 3 | 5 x 3 |
    | 16 | 4 x 4 | 4 x 4 | 4 x 4 | 6 x 3 |

* Sounds are heard from the player nearest to them.
* Players start on the map's player starts (Hexen: those of the hub's
  entrance they came by; players 5 to 8 on Hexen's starts 9100 to 9103).
  Those without one (players 5 to 16 in Heretic, 9 to 16 in Hexen, or a
  PWAD's map with fewer starts) start next to player 1, or next to
  another player where there is no room, else on a free deathmatch start.
  A dead co-op player comes back at their start, else another player's
  start, else next to another player or on a free deathmatch start. In
  deathmatch, players start and come back on the deathmatch starts as in
  DOOM: at random, and when the random ones are taken, taking turns over
  the starts (with four starts, player 5 gets start 1, player 6 start 2,
  and so on), or the next free one after it. A limit-removing map's
  deathmatch starts past the original's limit (10, 16 in Hexen) are used
  too with more than four players in the game, so that fewer of them wait
  (see Local multiplayer).
* A player with no room to spawn (every spot taken, by other players or
  monsters) waits as in DOOM (see [Local
  multiplayer](#local-multiplayer-splitscreen)): only "WAITING TO RESPAWN"
  in their view ("RESPAWNING" with five views or more), unseen and left
  alone by monsters, until one of their spots is free. Savegames keep
  waiting players waiting, and in Hexen they go on waiting in the hub's
  next map.
* With five players or more, messages are short as in DOOM: none for
  pickups; a locked door says the key it needs ("BLUE KEY?" in Heretic,
  in the key's color; "STEEL KEY?" in Hexen); in Heretic a secret found
  (HUD/Menus > Report Revealed Secrets on) is "SECRET
  FOUND", an ordinary message instead of one in the middle of the view. In
  deathmatch, a message takes the place of the frags at the top right
  while it shows.
* Savegames keep the players, in the games' own format; one with players
  after the game's own (5 to 16 in Heretic, 9 to 16 in Hexen, 5 to 16 in
  the Hexen demo) saves in the same format with all 16 and a version of
  its own, `version 130 16p` (Heretic) or `HXS Ver 2.37 16p` (Hexen),
  which only AYCDoom loads. As in the original games the game mode is not
  saved: a local savegame loads co-operative, or deathmatch when loaded
  during a local deathmatch.
* With players after the game's own, the intermission's tallies are
  compact: a box of each player's color for the player, in rows (and, in
  deathmatch, columns) small enough for 16, with the game's sounds.
* Demos of more than one player (the games' network game demos) play back
  split the same way.

### Local deathmatch in Strife

Strife plays local games of up to 16 players split in views as DOOM does,
each player in Strife's player colors, skins included (the colors of
players 9 to 16, after Strife's eight, are blue, white, peach, orange,
black, sky, brown and sage, made from Strife's palette; they show in the
views and the automap). Its network games are deathmatch only, and so are
its local games, with the game types of crispy-strife-setup.

* A local game starts from Setup's Level Warp (see Setup): **Local
  players** (1 to 16), **Game mode**, **Normal deathmatch** or **Items
  respawn** (the network games' `-altdeath`: items come back a while after
  they are picked up), and **Exit lock**, in minutes, Strife's own
  `-timer` (Time limit before): until the time is up, the level's exits
  only show the minutes left (0 is no lock). Level Warp's **Time limit** and
  **Frag limit** end the level as in the other games (see Setup), the next
  level being the map that comes next in number (MAP03 after MAP02...,
  back to the first after the last).
* Players start and come back on the map's deathmatch starts (on a map
  with fewer than 4 of them, the story's maps or a PWAD's, the player
  starts too) as in DOOM: at random, and when the random ones are taken,
  taking turns over the starts, or the next free one after it (with more
  than four players, past Strife's 10 starts too, as in DOOM). A player
  with no room to spawn waits until one is free, with only "WAITING TO
  RESPAWN" ("RESPAWNING" with five views or more) in their view, unseen;
  savegames keep them waiting.
* Another map starts afresh each time (the hub's saves are for single
  player), the players keeping what they carry. What restarts the level
  keeps the players; New Game in the main menu starts a single-player game
  and sets Local players and Game mode back to 1 and Normal deathmatch.
* Player 1 plays with the keyboard, mouse and gamepad of port 1, players 2
  to 16 with the gamepads of ports 2 to 16, all with Strife's buttons (see
  Controls above): Shift (L2) moves through their own inventory and uses
  their item, Y jumps, the right stick looks up and down, R3 turns them
  around (Turn 180), Select opens their own automap (zoomed with their
  previous and next weapon buttons), L3 toggles always run for them alone,
  Start opens the menu. Cheats typed on the keyboard are player 1's; there
  is no chat.
* Each view has its player's weapon and a HUD in its corners, as Crispy
  Strife's: health and armor at the bottom left, the item ready to use and
  the ammo of the weapon in hand at the bottom right, the frags at the top
  right; the inventory bar along the bottom while it is open (D-pad left
  or right with Shift, as player 1's). With five views the numbers alone
  are drawn; with more than five players there is no HUD, only the
  inventory bar while it is open. Each player has their own messages, crosshair and
  screen tints (damage, pickups, nukage). The keys and mission objectives
  popups are not shown in split views. Underscores in messages show as
  spaces, as Strife's HUD draws them (the item names: "You picked up the
  energy pod.").
* A frag is told to the two players it concerns, by number: the killer
  sees "KILLED 2", the one killed "KILLED BY 1" (and "KILLED YOURSELF"
  for a player who killed themselves), where Strife told every player
  "1: KILLED 2:".
* With five players or more, messages are short as in DOOM: none for
  pickups (Strife's deathmatch gives every key, so no door is locked to
  anyone), and with five views a message takes the place of the frags at
  the top right while it shows.
* The screen layouts are those of Heretic and Hexen (see
  [above](#local-multiplayer-in-heretic-and-hexen)). Sounds are heard
  from the player nearest to them.
* Savegames keep the players, and the game mode in Crispy Strife's extended
  savegame data: a local deathmatch loads as it was saved. One with players
  9 to 16 saves in Strife's format with all 16 and a version of its own,
  `v101 16p`, which only AYCDoom loads.
* Demos of more than one player play back split the same way.

### Not supported yet in these games

* Strife: co-operative local games (Strife's network games have none).
* Heretic and Hexen: Deathmatch 2.0 and 3.0; in these games and Strife,
  DOOM's intermission changes.
* Arrow/D-Pad Turn Sensitivity and Shorttic Turning.
* The DOOM Crispness options that the games' own Crispness menus do not
  have (Colorize HUD Elements, Colored Blood, Extended Automap Colors...),
  Preserve Original PLAYPAL, the Vanilla-Breaking and Demos options.
* DOOM's automap additions: zooming with Previous/Next Weapon, Fire for
  follow mode, panning with the stick.
* Skins drawn in the games' own palettes (only DOOM skins, recolored).

## Local multiplayer (splitscreen)

Up to sixteen players can play on one screen, split in views (Heretic and
Hexen: see [Local multiplayer in Heretic and
Hexen](#local-multiplayer-in-heretic-and-hexen); Strife: see [Local
deathmatch in Strife](#local-deathmatch-in-strife)). Until the game's
menus get items of their own for it, a local game is set up and started in
Setup's Level Warp window (see Setup), with two items of its "Multiplayer"
section:

* **Local players**: 1 (single player) to 16, a number field (Left and
  Right change it; Enter, then digits and Enter again, types it).
* **Game mode**: the game types of Crispy Doom's network games:
  Co-operative, Deathmatch (weapons stay), Deathmatch 2.0 (weapons are taken
  and items come back after 30 seconds) and Deathmatch 3.0 (weapons stay,
  items come back).

Level Warp's **Launch DOOM** saves them in `crispy-doom.cfg` and starts a
local game of that many players and that mode at the chosen level. Within
that game, what restarts or skips a level (the IDCLEV cheat, Crispy Doom's
"restart level" and "next level" keys) keeps the players. **New Game in the game's main menu
always starts a single-player game**, and sets Local players and Game mode
back to 1 and Co-operative. A loaded savegame keeps the players it was saved
with: a single-player savegame plays alone, a multiplayer one with its
players, whatever Setup says.

* **Player 1** plays with the keyboard, the mouse and the gamepad of port 1,
  as in single player; **players 2 to 16** with the gamepads of ports 2 to 16
  (Quick Menu > Controls > Port N Controls: Device Type Gamepad, the
  default). They have the buttons of the table above, reassignable there,
  and follow the same Input core options (dead zone, sensitivities, invert
  look, free look, always run). L3 toggles always run for that player alone,
  R3 turns that player around (Turn 180); quick save and quick load work
  from any player's gamepad.
* Any player's Start opens the game's menu, which pauses the game. Players
  2 to 16 move through it with the D-Pad or the left stick, B selects, Y goes
  back. Cheats typed on the keyboard are player 1's. There is no chat, and
  the spy key (F12) does nothing.
* The screen layouts, in rows of views in the order of the players, left
  to right and top to bottom, the fuller rows at the bottom; the core
  options Multiplayer > **2P Screen Layout**, **3P Screen Layout**, **4P
  Screen Layout** and **8P Screen Layout** change them at once:
  * 2 players: Horizontal (player 1 above, player 2 below) or Vertical
    (player 1 on the left, player 2 on the right).
  * 3 players: Horizontal (player 1 above, across the screen; players 2
    and 3 below, on the left and on the right) or Vertical (three columns).
  * 4 players: Horizontal (a quarter of the screen each, players 1 and 2
    above, 3 and 4 below), Vertical (four columns) or Head-to-Head (the
    quarters, with the players' faces together in the middle of the
    screen).
  * 5 to 8 players: two rows: 2 and 3 views, 3 and 3, 3 and 4; for 8,
    Boxed (4 and 4) or Head-to-Head (three rows of three, the faces of the
    eight players in the middle of the screen in place of a view).
  * 9 to 15 players: three rows (3, 3 and 3 views; 3, 3, 4; 3, 4, 4; 4, 4,
    4; 4, 4, 5; 4, 5, 5; 5, 5, 5).
  * 16 players: four rows of four.

  The views keep these rows at every Visuals > Aspect Ratio (narrower at
  4:3). Heretic, Hexen and Strife have the layouts of
  [their own section](#local-multiplayer-in-heretic-and-hexen).
  In every layout the sky reaches the top of each view, as on a full
  screen.
* Each view has its player's weapon and a HUD in its corners, laid out for
  the size of the view: the face on the player's color (the face of their
  skin), health, armor, the ammo of the weapon in hand, the keys (not in
  deathmatch, where every player has them all), and the frags in
  deathmatch.
  * The larger views (two players, three and four in rows, the top row of
    five) have the status bar's big numbers (STTNUM) and keys: the face
    at the bottom left with armor above health beside it, the keys above
    the ammo at the bottom right, the frags at the top right. Three
    players in columns have the face at the bottom right with the ammo
    above it, and the keys above armor and health at the bottom left.
  * The smaller views (four players in columns, the bottom row of five,
    six to eight players, the top rows of nine to eleven) have the
    numbers of the small font of the messages (STCFN) and tiny keys
    (AYKEYS0 to AYKEYS5, the core's own: see
    [Loading games](#loading-games)): the keys above armor and health at
    the bottom left, the face at the bottom right with the ammo above it,
    the frags at the top right.
  * The smallest views (rows of four, with nine players or more) have no
    armor: health and armor in one number (or the health alone when it is
    below the armor) at the bottom left, a strip of the face (its eyes)
    in the middle of the bottom, the keys above the ammo at the bottom
    right; in rows of five, the keys above the strip of the face at the
    bottom left, the ammo above the health at the bottom right.
  * The weapon stands on the bottom of its view, as large as the view
    allows; in the smallest views of all, those of fifteen and sixteen
    players, it is larger than that, the 200 rows of the screen at 4/3 of
    the view's height, so that the strip of the face does not hide it: the
    shotgun shows above the strip, its muzzle somewhat below the middle of
    the view (the crosshair), in the taller views of fifteen players and
    the shorter ones of sixteen alike.
  * Four players head-to-head: each face in the corner at the middle of
    the screen, with the player's frags on it in the status bar's small
    yellow digits (STYSNUM, those of the weapons owned) and the status
    bar's keys beyond it; armor, health and ammo along the bottom of the
    view in the small font. Eight players head-to-head: their faces in the
    middle of the screen, four by two, with their frags, the views with
    the small font's numbers and no face.

  A face with no room left beside the numbers (at narrower aspect ratios)
  is left out. With five players or more, the views with the small font
  show health, armor, ammo and frags in the player's color, whatever the
  Colored HUD setting.
* Core options Multiplayer > **Spawn With Shotgun**, **Keep Keys on Death**
  and **Keep Weapons on Death**, all OFF by default:
  * Spawn With Shotgun (deathmatch): every player starts, and comes back,
    with the shotgun in hand and the shells that picking one up gives in
    deathmatch (20; 8 in Deathmatch 2.0; twice that on the easiest and
    the hardest skill).
  * Keep Keys on Death and Keep Weapons on Death (co-operative): a player
    killed comes back with the keys, or the weapons, they had (not their
    ammo, armor or backpack), the pistol in hand.

  They change the original game, so they are off while a demo records or
  plays, as they will be in network games. Heretic has the Keep options
  too (Hexen's co-op keeps both already); Strife has no co-op.
* Core option Multiplayer > **Automap Opponent Peek** (OFF by default, in
  every game): in deathmatch, the automap shows the other players' arrows
  in their colors, as it does in co-op, for the players to find their way
  around the level in the small views. Only the automap changes, so it
  works in demos too. It is never on in a network game of the games' own
  netplay (Chocolate Doom's, with players on other computers), where it
  would be cheating; RetroArch's netplay, which runs the same local game
  on each computer, is not one.
* With five players or more, messages are short: none for pickups; a
  locked door or switch says the key it needs ("RED KEY?", "BLUE KEY?",
  "YELLOW KEY?"); a secret found (core option Report Revealed Secrets on) is
  "SECRET FOUND", an ordinary message instead of one in the middle of the
  view. In deathmatch, a message takes the place of the frags at the top
  right of the views with the small font while it shows.
* The players' colors are Doom's green, gray (indigo), brown and red for
  players 1 to 4, and for players 5 to 16, which Doom never had, blue,
  yellow, purple, white, orange, pink, lime, black, sky blue, tan, olive and
  navy: color ramps of the palette (PLAYPAL) that the green of the marine's
  suit is mapped to. Their face backgrounds (status bar, HUD, intermission)
  are player 1's, recolored the same way, unless a PWAD has its own (STFB4
  to STFB15, STPB4 to STPB15), and the automap shows them in those colors. Each player
  has their own messages, crosshair, automap (Tab for player 1, Select on
  each gamepad: one player can look at the map while the others play,
  zoomed with their own previous and next weapon buttons) and screen tints
  (damage, item pickups, radiation suit). Messages too long for a view go
  on over as many lines as they need (a word too long for a line is cut
  over two). Screen Size and the status bar do not apply to split views.
* Co-operative games have the multiplayer things of the maps. Doom's maps
  have the starts of four players: players 5 to 8 start on thing types 4001
  to 4004 (their starts in ZDoom) where a map has them, and otherwise, like
  players 9 to 16, next to player 1, or to another player where there is no
  room, or else on a free deathmatch start. A dead player comes back with
  Use, and the game goes on: at their start, else another player's start
  (as in Doom), else next to another player or on a free deathmatch start.
* In deathmatch, players start on the deathmatch starts (on maps with fewer
  than four, the player starts too) and come back on one of them, at
  random as in Doom. When the random ones are taken, the players take turns
  over the starts instead of all piling onto the last one tried: with four
  starts, player 5 gets start 1, player 6 start 2, and so on, or the next
  free one after it.
* Doom keeps ten deathmatch starts. With more than four players in the
  game, a limit-removing map's starts past the tenth are used too (up to
  64), so that the players after the tenth start at once instead of
  waiting their turn; with four players or fewer, the game uses the first
  ten as Doom does. The same goes for Heretic (10 starts), Hexen (16) and
  Strife (10); in Hexen's and Strife's demos of five to eight players,
  which the original games play back, only their own number of starts is
  used.
* A player with no room to spawn (every spot taken, by other players or
  monsters) waits instead of spawning inside something: their view stays at
  the start of their turn (deathmatch) or at their start (co-op), with only
  "WAITING TO RESPAWN" in it ("RESPAWNING" at the top left of the views
  with the small font), no weapon and no HUD. No one sees or hits a waiting player, and monsters
  leave them alone. They spawn, in a teleport fog, as soon as one of their
  spots is free, at the first free one in the order above (in deathmatch,
  the start of their turn first). When several players wait, the lower
  numbers spawn first. Savegames keep waiting players waiting.
* Monsters are in all modes, as in Doom.
* Sounds are heard from the player nearest to them; each player's own
  sounds (weapon, pain, pickups) are heard as theirs.
* Savegames, Load Game, Save Game and quicksaves work as in single player.
  A game of up to four players saves in Doom's format; one with players 5
  to 16 in an extended one (its version line ends in "16p"), which only
  AYCDoom loads, the "8p" savegames of the builds of eight players
  included.
* The intermission screen marks every local player as "you", with the face
  of the player's skin on each portrait (the dead face atop the deathmatch
  table). At the end of a deathmatch map it shows the map's name without
  "Finished!" (WIF).
  * With five to eight players the portraits are cut to fit: the victims
    across the top of the deathmatch table narrower (with seven or eight,
    their left part), and the portraits down the left (the killers, and
    the players of the co-op tally) to the middle rows of the face. The
    numbers are in the big digits up to six players (a deathmatch frag of
    two digits in the small font where the column is too narrow for the
    big ones), in the small font with seven or eight.
  * With more than eight players the tally is a list of the players under
    the map's name, in the small font and in the players' colors: the name
    of each player's skin (PLAYER 1 to PLAYER 16 with the game's own) and,
    in deathmatch, the frags (K.: the other players killed, less the
    player's own deaths, as Doom's total) and the deaths (D.: by any
    player, the player included, or by the world), the most frags first,
    then the fewest deaths. In co-op the kills, items and secrets (K., I.,
    S.) and the frags (F.), the most kills first, then items and secrets.
* **Demos** of more than one player (co-operative or deathmatch demos, as
  recorded by the games' network games or by Setup's "Record a demo"; up
  to four players in DOOM and Heretic, eight in Hexen and Strife) play back
  split
  the same way, with a view, a HUD, messages and screen tints for each
  player. When such a demo ends, the screen wipe to what comes next starts
  from the demo's last split frame. Single-player demos play as before.

## Setup

With the core option General > **Boot Into Setup** turned on, loading a game
starts its setup program instead of the game: `crispy-doom-setup` for DOOM,
`crispy-heretic-setup`, `crispy-hexen-setup` or `crispy-strife-setup` for
the others. It is the setup program of Crispy Doom, built into the core,
with what still applies in RetroArch:

* **Configure Keyboard**: all key bindings (movement, actions, weapons, menu
  and automap keys, and the inventory, flying and other keys of Heretic,
  Hexen and Strife...).
* **Configure Mouse**: mouse on/off, speeds and button bindings.
* **Save parameters and launch DOOM** (Heretic, Hexen, STRIFE): saves the
  configuration and starts the game.
* **Warp to level** (F2 in Chocolate Doom and Crispy Doom; a menu item here,
  so that a gamepad reaches it): the Level Warp window. Pick the skill, the
  level (a grid of the levels that the IWAD and PWAD hold, MAP33 included),
  the monster options, a **Time limit** in minutes, a **Frag limit** and,
  under Multiplayer, **Local players** and **Game mode** (see Local
  multiplayer), then **Launch DOOM** saves the configuration and runs the
  game at that level. Time limit, Frag limit and Local players are number
  fields: Left and Right (the D-pad) change them, and Enter, then digits
  and Enter again, types a number. With a time limit (1 to 999 minutes; 0,
  the default, is none), every level ends that long after it starts, as
  with Doom's `-timer` but in every game mode, single player and
  co-operative too (`-timer` only does it in deathmatch). With a frag limit
  (1 to 999; 0, the default, is none), a deathmatch level ends as soon as a
  player's frags (as the HUD counts them) reach it: the intermission, then
  the next level. New Game in the game's main menu starts without either. The skill starts at the core option
  HUD/Menus > "Default Difficulty". As in every window of Setup, the bar at
  the bottom shows ESC=Close and ENTER=Select: Esc (Y or Select on a
  gamepad) closes the window, Enter (B) selects.

  In Heretic, Hexen and Strife the window has the game's skills (Hexen's
  are those of the class), its levels (E1M1... in Heretic, MAP01... in
  Hexen and Strife, Strife starting on MAP02 as its new games do) and the
  monster options; Hexen's also has **Class** (Fighter, Cleric, Mage), the
  class of player 1. Heretic's and Hexen's have the Multiplayer section
  (see Local multiplayer in Heretic and Hexen): Local players (1 to 16),
  Game mode (Co-operative or Deathmatch) and, in Hexen, **Player
  classes**, a window with the class of each of players 2 to 16. Strife's
  has the Multiplayer section too (see Local deathmatch in Strife): Local
  players (1 to 16) and Game mode (Normal deathmatch or
  Items respawn). All three have DOOM's Time limit and Frag limit, and
  Strife's also **Exit lock**, Strife's own time limit (for deathmatch
  only), which keeps the exits closed for that long. The skill
  starts at the third one. **Launch Heretic** (Hexen, STRIFE) starts the game at
  that level: Hexen at the map chosen itself (its `-warp` counts in the
  game's own warp numbers), Strife as a new game with nothing kept of the
  last one's maps.
* **Record a demo**: records a demo that the original game plays (see
  Recording and replaying demos). Pick the skill, the level, the monster
  options and, under Multiplayer, **Players** (a number field as Local
  players) and **Game mode**, then **Start recording**:
  * DOOM: 1 to 4 players; Co-operative, Deathmatch or Deathmatch 2.0.
  * Heretic: 1 to 4 players; Co-operative or Deathmatch. No Fast monsters
    (the original has none).
  * Hexen: **Class** (player 1's) above the skill, 1 to 8 players (4 in
    the Hexen demo), Co-operative or Deathmatch, and **Player classes**
    (players 2 to 8). No Fast monsters (the original has none).
  * Strife: 1 to 8 players; Normal deathmatch or Items respawn.
* **Replay a demo**: the list of the game's demos in
  `<system>/aycdoom/demos/` (DOOM's) or its `heretic/`, `hexen/` or
  `strife/` folder (files ending in `.lmp`); select one to play it.

The Accessibility window is gone: its options are core options (Visuals:
accessibility, under Core options).

Esc > Quit closes the content (asking whether to save). Setup has no help
pages (F1 in Crispy Doom, which opens a web page). The display and
sound pages of the program are left out, as those settings are core options,
and so are the gamepad page (RetroArch's Controls menu does it) and the
network game pages.

Setup reads the keyboard, the mouse and the gamepad whatever the port's
device type and the "Keyboard and Mouse Controls" option (it binds their
controls). With a gamepad: D-Pad or left stick to move, B to select, Y or
Select to go back, X to clear a binding, L1 / R1 to scroll a page. Use Game Focus to bind keys that RetroArch
uses as hotkeys. A change of "Boot Into Setup" takes effect the next time
content is loaded or reset.

With "Boot Into Setup" on, Quick Menu > Restart (resetting the content)
also comes back to Setup, wherever the game was: the game stops, its
configuration is saved, and Setup starts afresh. Warp to level or "Save
parameters and launch DOOM" (or the other game) starts the game again from
there, with what was changed in Setup, and Esc > Quit closes the content.

### Recording and replaying demos

"Record a demo" saves the demo in `<system>/aycdoom/demos/` (DOOM's) or
`<system>/aycdoom/demos/heretic/`, `hexen/` or `strife/` (made if
missing) as `<WAD>-<date>_<time>-<N>P.lmp`: the PWAD's name (the IWAD's
without one), the date and time it started, and the number of players, as
in `freedoom2-20261223_185816-1P.lmp` (a demo started in the same second as
another one gets `-00000`, `-00001`... after it). A "Recording demo" message
shows its name. With more than one player, it is a local game of that many
players (see Local multiplayer, and Local multiplayer in Heretic and Hexen
or Local deathmatch in Strife), recorded as the game's network games
record theirs.

The demo is recorded by the rules of the original game, whatever the core
options say, so that the original plays it back the same: DOOM v1.9 (and
Chocolate Doom, Crispy Doom, PrBoom+ in its vanilla mode...), Heretic v1.3,
Hexen v1.1 or Strife v1.2 and later (and Chocolate and Crispy Heretic,
Hexen and Strife):

* Turning is in the original's coarse demo steps (Input > Shorttic Turning
  on), and the Doom v1.91 format of fine turning (`-longtics`) is not used.
* The Vanilla-Breaking options are off: no vertical aiming, jumping,
  walking over or under monsters, projectile self-damage or longer
  intermission, and things are infinitely tall.
* Cheats that change the game are refused ("Cheater!" in DOOM), as Crispy
  Doom does while it records. In a single-player demo the few left work
  as in the original: in DOOM IDCLEV, IDMUS, IDBEHOLD A and L...; in
  Heretic ENGAGE, NOISE and TICKER; in Hexen the music cheats; in Strife
  SPIN, DOTS and SHOWFPS. In a demo of more than one player none do, as
  in the original's network games (Hexen's music cheats still do).
* No time limit or frag limit (nor Strife's Exit lock), none of the
  Multiplayer options Spawn With Shotgun, Keep Keys on Death and Keep
  Weapons on Death, and the intermission screens last as long as in the
  original.
* Heretic's and Hexen's demos do not say whether they are a deathmatch: the
  original plays a deathmatch demo as one only with `-deathmatch` on its
  command line. The core writes the command line that plays the demo
  (`-deathmatch` included) in a footer after the demo's end, as Crispy
  Doom does for its own demos, and reads it back from there. Respawning
  monsters and No monsters are kept only in flags of the demo header that
  vvHeretic and Crispy Heretic and Hexen read, not the original ("Not
  vanilla").
* A Strife deathmatch recorded keeps the original's hub: a level gone back
  to is as it was left (a local deathmatch otherwise starts each level
  afresh).
* With Compatibility > **Vanilla Demo Limit** enabled (the default),
  recording stops when the demo reaches the size of the original's demo
  buffer (128 KiB: about 15 minutes for one player, 7 for two, 4 for four),
  with the message "Demo saved (vanilla size limit reached)". Disabled, the
  demo goes on as long as the game does, and only ports without that limit
  play all of it.

If one of these comes back on while the demo records, a "Not vanilla: ..."
message says what it was, and the core turns it off again where it can. The
same message appears if a DOOM demo somehow gets more than four players, or
if a level lacks a player start (DOOM and Hexen) or has fewer than four
deathmatch starts (DOOM and Strife; most of Strife's levels do), which the
original stops or crashes on; the core's own replay plays such a demo as
it was recorded. Loading a savegame is refused while a demo records ("you
can't load a game while recording a demo!"), as the original would make
that a different demo, and so is New Game in the menu (a message in
Heretic, Hexen and Strife; DOOM's does nothing, as in Crispy Doom).

Recording stops, and the demo is saved, when:

* Q is pressed (the original's key for it; "Finish recording demo" in
  Setup's Configure Keyboard changes it): back to Setup.
* End Game in the game's menu: back to Setup.
* The content is reset (Quick Menu > Restart): back to Setup if Boot Into
  Setup is on, to the title screen if not.
* Quit in the game's menu, or the content is closed.
* The demo reaches the vanilla limit: back to Setup.

A "Demo saved" message shows its name each time. What restarts the game or
the level while recording (DOOM's IDCLEV and Heretic's ENGAGE cheats, the
"restart level" key, Crispy Doom's "next level" key) ends the demo there
and starts a new one, as in Crispy Doom: the new file is named in a new
"Recording demo" message.

"Replay a demo" plays the demos of DOOM v1.9, as Crispy Doom does: those
of the original and of ports that record in its format, and those of the
Doom v1.91 format of fine turning (`-longtics`). It says so instead if the
file is too short to be a demo, is from an older version of DOOM (v1.0 to
v1.8) or in another format (Boom, MBF, PrBoom+ complevels...), or is of a
level the game lacks. In the other games it plays the demos of Heretic
v1.3, Hexen v1.1 and Strife v1.2 and later (and those of Chocolate and
Crispy Heretic, Hexen and Strife, with their header flags and footer),
and says so instead if the file is too short or not a demo of the game,
is from Strife v1.0, or is of a level the game lacks. Pause pauses the
playback.
When the demo ends, or on End Game in the game's menu, the game goes back
to Setup. In DOOM, pressing Q while a demo plays takes over from there, as
in Crispy Doom: the game goes on with the controls in your hands, recorded
as a new demo in `<system>/aycdoom/demos/` (single-player demos only).

## Core options

Quick Menu > Core Options holds the settings that `crispy-doom-setup` and
the Crispness menu of the game handle in Crispy Doom: the core leaves the
Crispness menu out of the game's Options menu (in Heretic, Hexen and
Strife too: see [Crispness settings](#crispness-settings)). That menu draws Graphic
Detail's HIGH / LOW and the "Screen Size" label from the IWAD's own graphics
(M_GDHIGH, M_GDLOW, M_SCRNSZ) as in Doom, also with the BFG Edition IWADs,
for which Crispy Doom shows ON / OFF and "Display" instead. With those IWADs
M_GDHIGH is not a "HIGH" graphic, so the menu writes HIGH / LOW, and
M_SCRNSZ shows what the IWAD has there. Graphic Detail's third value,
POTATO, has no graphic in any IWAD: the menu writes it (see Graphic Detail
below). All options but "Boot Into Setup" and
"Graphical Startup" apply immediately.

| Category | Option | Values (default first) |
| --- | --- | --- |
| General | Boot Into Setup | OFF, ON |
| | Graphical Startup (Hexen) | OFF, ON |
| Gameplay | Player View/Weapon Bobbing | Full, 75%, OFF |
| | Weapon Attack Alignment | OFF, Centered, Bobbing |
| | Weapon Recoil Pitch | OFF, ON |
| HUD/Menus | Colorize HUD Elements | OFF, Status Bar, HUD Texts, Both |
| | Negative Player Health | OFF, ON |
| | Draw Crosshair (DOOM) | OFF, Static, Projected |
| | Draw Crosshair (Heretic, Hexen) | OFF, Opaque, Translucent |
| | Draw Crosshair (Strife) | OFF, ON |
| | Crosshair Shape (DOOM) | Cross, Chevron, Dot |
| | Crosshair Shape (Heretic, Hexen) | Dot, Cross 1, Cross 2 |
| | Crosshair Color (Heretic, Hexen) | Gold, White, Green (Hexen: Red) |
| | Color Indicates Health | OFF, ON |
| | Highlight on Target | OFF, ON |
| | Show Level Stats | Never, In Automap, Always, Status Bar |
| | Level Stats Format | Ratio, Remaining, Percent, Boolean |
| | Show Level Time | Never, In Automap, Always |
| | Report Revealed Secrets | OFF, ON, Count |
| | Default Difficulty | The game's third skill (Hurt Me Plenty; Heretic: Bringest Them Oneth; Hexen: Medium), the other four; Strife: Rookie, the other four |
| | Main Menu Layout | Default (the game's own: "Read This!" in DOOM and The Ultimate DOOM, none in DOOM II and Final DOOM), DOOM (always "Read This!"), DOOM II (never), Heretic/Hexen (Game Files instead of Load Game and Save Game) |
| | Black HUD Borders | OFF, ON |
| Automap | Extended Automap Colors | ON, OFF |
| | Smooth Automap Lines | OFF, ON |
| | Show Player Coords | Never, In Automap |
| Visuals | Hi-Res Rendering | ON (640x400, shown as 640x480), OFF (320x200, shown as 320x240) |
| | Aspect Ratio | 16:9, 4:3, 3:2, 16:10, 21:9 |
| | Aspect Ratio Correction | Enabled, Disabled |
| | Framerate Limit | 60 fps, 35 fps (original), 70 to 240 fps |
| | Gamma Correction | OFF, -4 to -0.8, 0.5 to 4 |
| | Graphic Detail | High, Low, Potato (Heretic, Hexen and Strife only) |
| | Textureless Visplanes | OFF, ON, Fullbright |
| | Textureless Walls | OFF, ON, Fullbright |
| | Textureless Sky | OFF, ON |
| | Enable Translucency | OFF, Projectiles, Items, Both; Heretic and Hexen: OFF, Projectiles, Weapon Flashes, Both; Strife: OFF, Projectiles |
| | Smooth Diminishing Lighting | OFF, ON (ON in the `TRUECOLOR=1` build) |
| | Apply Brightmaps to | None, Walls, Items, Both |
| | Colored Blood | OFF, Blood, All |
| | Randomly Mirrored Corpses | OFF, ON |
| | Alt. Gauntlet Animation | OFF, ON (Hexen only) |
| | Flickering Sector Lighting | ON, OFF |
| | Weapon Flash Lighting | ON, OFF |
| | Weapon Flash Sprite | ON, OFF |
| | Palette Changes | ON, OFF |
| | Invulnerability Colormap | ON, OFF |
| | Ultimate Weapon Palette | ON, OFF (Hexen and Strife only) |
| | Extra Lighting | 0 to 8 |
| Audio | Sound Effects | Digital, PC Speaker, Disabled |
| | Pitch-Shifted Sounds | Disabled, Enabled |
| | Music | OPL3, OPL2, Disabled |
| | Sample Rate | 44100 Hz, 11025 to 48000 Hz |
| | Play Sounds in Full Length | OFF, ON |
| | Misc. Sound Fixes | ON, OFF |
| | Sound Channels | 8, 16, 32 |
| | Mono SFX | OFF, ON |
| | Align Weapon Volumes (Heretic) | OFF, ON |
| Input | Keyboard and Mouse Controls | ON, OFF |
| | Always Run | OFF, ON, SR50 |
| | Allow Free Look (DOOM) | OFF, Spring, Lock |
| | Free Look Mode (Heretic, Hexen, Strife) | Lock, Spring |
| | Permanent Mouse Look | OFF, ON |
| | Run Centers View | Enabled, Disabled |
| | Arrow/D-Pad Turn Sensitivity | 10, 0 to 20 |
| | Arrow/D-Pad Turn Sensitivity (Running) | 10, 0 to 20 |
| | Double-Tap for 180 Turn | ON, OFF |
| | Double-Tap Sensitivity | 200 ms, 100 to 300 ms in steps of 50 |
| | Shorttic Turning | OFF, ON |
| | Gamepad Stick Dead Zone | 15%, 0% to 30% |
| | Gamepad Movement / Turn / Look Sensitivity | 10, 0 to 20 |
| | Gamepad Invert Look | Disabled, Enabled |
| | Vertical Mouse Movement | Disabled, Enabled |
| | Double Click Acts as Use | Enabled, Disabled |
| | Mouse Acceleration and Threshold (Horizontal / Vertical) | 2.0 and 10 / 1.0 and 0 |
| Demos | Show Demo Timer | OFF, Recording, Playback, Both |
| | Playback Timer Direction | Forward, Backward |
| | Show Demo Progress Bar | OFF, ON |
| | "Use" Button Timer | OFF, ON |
| Vanilla-Breaking | Vertical Aiming | Autoaim, Direct, Both |
| | Allow Jumping | OFF, Low, High |
| | Walk Over/Under Monsters | OFF, ON |
| | Projectile Self-Damage | OFF, ON |
| | Fix Intermission Delay | OFF, ON |
| Skins | Preserve Original PLAYPAL | Disabled, Enabled |
| | Player 1 Skin | Default, then the skins found (see Skins) |
| | Player 2 to Player 16 Skin | Default, then the skins found |
| Multiplayer | 2P Screen Layout | Horizontal, Vertical |
| | 3P Screen Layout (DOOM) | Horizontal, Vertical |
| | 4P Screen Layout (DOOM) | Horizontal, Vertical, Head-to-Head |
| | 8P Screen Layout (DOOM) | Boxed, Head-to-Head |
| | Spawn With Shotgun | OFF, ON |
| | Keep Keys on Death | OFF, ON |
| | Keep Weapons on Death | OFF, ON |
| | Automap Opponent Peek | OFF, ON |
| Compatibility | Vanilla Savegame Limit | Enabled, Disabled |
| | Vanilla Demo Limit | Enabled, Disabled |

The game logic always runs at Doom's 35 tics per second; framerates above 35
show interpolated frames in between (Crispy Doom's uncapped framerate). Set
the framerate limit to your display's refresh rate for smooth motion. The
core holds the selected framerate itself when RetroArch does not (VSync and
Audio Sync both off), and never slows down fast-forward.

Two Crispness entries have no core option, as RetroArch does them: "Enable
VSync" (Settings > Video > Synchronization) and "Smooth Pixel Scaling"
(Settings > Video > Scaling, or a shader). The Vanilla-Breaking options
change how the game plays compared with the original, so they only act in
single player and local multiplayer games, not while a demo records or
plays, as in Crispy Doom (see [Title screen demos](#title-screen-demos)).

Vanilla-Breaking > **Projectile Self-Damage** lets a projectile (rocket,
plasma, fireball, BFG ball...) hit whoever launched it, player or monster,
once it has been clear of them: never as it leaves them, but a player who
outruns their own rocket, or a revenant whose homing missile comes back
through it, is hit. A monster hurt by its own projectile keeps after its
target rather than turning on itself. Colored Blood and Randomly Mirrored
Corpses are always off in Chex Quest.

Black HUD Borders puts plain black where the game draws its border pattern
(FLOOR7_2 in DOOM, GRNROCK in DOOM II): around the view once the screen size
is shrunk, and beside the status bar when the picture is wider than it. The
bevelled edge drawn from the BRDR_* graphics goes too.

Vanilla-Breaking > **Fix Intermission Delay** gives DOOM II the "Entering"
screen that DOOM shows after the tally of a level: it stays until a button
is pressed, or for 4 seconds at most as in DOOM, instead of DOOM II going on
to the next level at once. It is not shown before the final episode's ending
(after MAP30, or the last level of No Rest for the Living and the Master
Levels). It changes the game's timing, so it is off while a demo records or
plays, and in RetroArch netplay every player needs the same setting.

Compatibility > **Vanilla Demo Limit** ends the recording of a demo at the
size the original game could record (see Recording and replaying demos).

Visuals > **Gamma Correction** brightens the picture (0.5 to 4: the
original game's levels 1 to 4 and the half levels between them) or darkens
it (-0.8 to -4), as Crispy Doom's gamma key (F11) does. F11 still cycles
through the levels; the option sets the level again when it changes, and
when the game starts (or comes back from Setup).

**Graphic Detail**, as on slow PCs: High draws every column of pixels of
the view, Low draws columns two pixels wide (the original game's low
detail), and **Potato** four pixels wide, as [FastDoom](https://github.com/viti95/FastDoom)'s
Potato detail: 80 columns across a 320-pixel view. With Hi-Res Rendering
on, the columns are two and four of its pixels, as Crispy Doom's low
detail is. In DOOM it is the game's own Options > Graphic Detail (and its
key, F5), which goes High, Low, Potato and around, and is saved with the
game's settings; Potato has no menu graphic in the IWADs, so the menu
writes the word in the small font. In Heretic, Hexen and Strife, which
have no such menu item (Strife has no low detail at all), it is the core
option Visuals > Graphic Detail. There, Low and Potato draw the view
narrower with the high detail drawers and widen it once it is drawn, so
that the translucent and translated sprites, which have no low detail
drawers in Heretic and Hexen, are as blocky as the rest. The widening
copies each pixel two or four times with one write (in the 8-bit
build), not pixel by pixel.

Visuals > **Textureless Visplanes**, **Textureless Walls** and
**Textureless Sky** draw the view without some of its textures, as
FastDoom does, each surface in one color, the most common color of what
would be drawn there, and much faster (a span or column of one color is
one fill, with no texture to read or light pixel by pixel).

- **Textureless Visplanes**: floors and ceilings (the visplanes), each in
  the most common color of its flat (of the frame shown, for an animated
  flat).
- **Textureless Walls**: walls, each in the most common color of its
  texture, as its patches compose it (of the frame shown, for an
  animated texture). See-through middle textures (fences, grates and
  the like) keep their outline: their pixels are of one color, their
  holes show what is behind them. Strife's translucent walls (windows,
  force fields) keep their textures.
- For both, ON lights them as they would be lit, darker in dark places
  and with distance (FastDoom's Flat visplanes and walls); Fullbright
  draws them at full brightness (its Flatter ones), though light
  amplification and invulnerability still color them.
- **Textureless Sky**: the sky in the most common color of the sky
  texture in use, so that each sky keeps a color of its own (FastDoom
  draws every sky in one color whatever its texture). In Hexen, a sky of
  two layers is in the most common color of the two as they are drawn,
  the front one over the back one where the front one is see-through;
  the color changes with the sky in a lightning flash. The sky is drawn
  at full brightness, as it is with its texture.

Sprites (monsters, items, weapons) keep their textures. In every game.
Only the drawing changes: demos, saved games and netplay are the same
with them on or off. The option Textureless Flats of earlier versions is
Textureless Visplanes now (set it again, as its old setting is not
read).

Visuals > **Alt. Gauntlet Animation** (Hexen): the Fighter's one-two-three
punch with the Spiked Gauntlets, the third of three hits in a row being
the strong one, swings the right fist, then the left, then the right; the
next three hits in a row go left, right, left, and so on, until a punch
misses (which starts the count again, as in the game, from the right).
The left fist is the right one's sprite mirrored. Only the drawing
changes: demos, saved games and netplay are the same with it on or off.

### Visuals: accessibility

The accessibility options of Crispy Doom (its setup program's Accessibility
window) are in Visuals, and apply at once, in every game that has them:

* **Flickering Sector Lighting**: lights that flicker, glow, strobe and
  flash in the levels; OFF keeps them steady.
* **Weapon Flash Lighting**: the light a weapon throws on the walls as it
  fires (Heretic: the Gauntlets and the Torch; Hexen: the Torch).
* **Weapon Flash Sprite**: the muzzle flash drawn over the weapon (not in
  Strife).
* **Palette Changes**: the screen tinted when the player is hurt, picks up
  an item, wears the radiation suit...
* **Invulnerability Colormap**: the picture turned white (DOOM) or gray
  (Heretic) while invulnerable (DOOM and Heretic).
* **Ultimate Weapon Palette**: the screen flashing as Hexen's ultimate
  weapons and Strife's Sigil fire (Hexen and Strife).
* **Extra Lighting**: lights up the whole level by 0 to 8 steps.

The rest of the game's menus (mouse sensitivity, volumes, screen size...)
works as in Crispy Doom and is saved in its configuration files.

In Heretic, Hexen and Strife, Core Options shows only the options those
games use (see [Heretic, Hexen and Strife](#heretic-hexen-and-strife)).

## Not supported (yet)

* Network multiplayer.
* Save states, rewind and run-ahead: use the game's own savegames.
* Music other than OPL (FM synthesis) emulation: no MIDI, FluidSynth, GUS or
  music packs.
* Reassigning keyboard keys from RetroArch (see above).
* In Heretic, Hexen and Strife: see
  [Not supported yet in these games](#not-supported-yet-in-these-games).

## Credits

* The tiny key icons of DOOM's split views (`libretro/data/AYCDOOM_Doom.wad`)
  and the designs of DOOM's split views, HUDs and intermission tallies
  were made for AYCDoom.
* [Crispy Doom](https://github.com/fabiangreffrath/crispy-doom), by Fabian
  Greffrath and contributors, on [Chocolate Doom](https://www.chocolate-doom.org/),
  by Simon Howard and contributors (GNU GPL, version 2 or later).
* The colors of DOOM's palette that Skins > Preserve Original PLAYPAL uses
  are the first palette of the `PLAYPAL` lump of
  [Freedoom](https://freedoom.github.io/) 0.13.0
  (`src/doom/freedoom_playpal.h`), under Freedoom's license:

  > Copyright © 2001-2024 Contributors to the Freedoom project. All rights
  > reserved.
  >
  > Redistribution and use in source and binary forms, with or without
  > modification, are permitted provided that the following conditions are
  > met:
  >
  > * Redistributions of source code must retain the above copyright
  >   notice, this list of conditions and the following disclaimer.
  > * Redistributions in binary form must reproduce the above copyright
  >   notice, this list of conditions and the following disclaimer in the
  >   documentation and/or other materials provided with the distribution.
  > * Neither the name of the Freedoom project nor the names of its
  >   contributors may be used to endorse or promote products derived from
  >   this software without specific prior written permission.
  >
  > THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS
  > IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
  > TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
  > PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
  > OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
  > EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
  > PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
  > PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
  > LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
  > NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
  > SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
