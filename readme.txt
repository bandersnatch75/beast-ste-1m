==============================================================================
          SHADOW OF THE BEAST - Atari STE port, 1 MB floppy version
                               version 0.6
==============================================================================

A personal, non-distributed port of Shadow of the Beast (Amiga, Psygnosis /
Reflections, 1989) to the Atari STE with 1 MB of memory, on three floppy
disks. The port follows the original as closely as possible: same levels,
same enemies, same speeds and animations, original music and sound effects.
Built with AGT (Atari Game Tools, by Douglas Little), developed and tested
under the Hatari emulator. A sibling of the 4 MB STE version (hard disk) and
of the Atari Falcon030 port.


------------------------------------------------------------------------------
1. THE GAME
------------------------------------------------------------------------------

Abducted as a child by the priests of the Beast Lord Maletoth, Aarbron was
turned into a beast warrior in his service. The day he witnesses a man being
put to death - his own father - his memory comes back: he sets out for
revenge.

The whole of the original game:
  - the introduction and its painting, the title screen;
  - the plains, with their enemies and parallax scrolling;
  - the well and its underground passage;
  - the tree house and its caverns (keys, levers, teleporter, potions,
    guardians);
  - the castle (torch, hydra), then the jetpack flight and its boss;
  - the final plains, the final fight and the end screen.
Between levels: loading screens with the original scrolling texts.


------------------------------------------------------------------------------
2. REQUIREMENTS
------------------------------------------------------------------------------

  - Atari STE (8 MHz) or Mega STE (switched to 16 MHz with its cache by
    the game: smoother), with its Blitter;
  - 1 MB of memory (TOS 1.62, 2.06 or EmuTOS; no hard disk driver needed);
  - colour monitor or TV (RGB, PAL 50 Hz);
  - a double-sided disk drive (three 800 KB disks: 80 tracks, 10 sectors).

Making the game files: the game's data are not provided. They are made
from your own copy of the original (Amiga), on a PC or a Mac, by the
converter beast1m-convert.zip: two IPF images (DISK1.IPF, DISK2.IPF) or a
WHDLoad install (Init, Disk.1, Disk.2), US or European release. Unzip it
and run, with Python 3 (numpy, pillow and capstone):
  python3 tools-py/install_1m.py <folder of your disks> <output folder>
It writes the game for a hard disk and, in DISKS, the three disk images
(see its README.TXT; about 30 seconds).

Installation: write the three disk images BEAST1M1.ST, BEAST1M2.ST and
BEAST1M3.ST to three double-sided disks (or use them in a floppy emulator).
Insert disk 1 and run BEAST.PRG from the desktop. When the game needs
another disk, a loading screen (or a black screen) says "Please insert disk
one / two / three": swap the disk, the game sees it by itself, no key to
press. The game also runs from a hard disk or memory card: copy the files of
the three disks into one folder (no disk change is then asked).

At startup, a text screen shows the machine found (computer, processor and
its frequency, TOS, monitor, memory, Blitter). If the machine is not
suitable (not an STE or Mega STE, monochrome monitor, less than 1 MB, no
Blitter), it says what is missing and returns to the desktop after a key
press.

  Disk 1   BEAST.PRG (the program, compressed), the introduction, the
           title screen, the plains, the loading screens of the level
           entrances, the game over screen
  Disk 2   the tree, the well and their caverns, the jetpack flight, and
           the loading screens of their exits
  Disk 3   the castle, the final plains, the end screen and its music

  SOUTER.OVL               the cavern / castle / jetpack engine (loaded on
                           entering a level, disks 2 and 3)
  PSY, REFL, TITRE .PCS    introduction screens (PhotoChrome images)
  TABL16.BIN               the introduction painting (16 colours)
  TITRE1M.BIN              the title screen
  PLAIN2P.BIN, OBJ2P1M.BIN the plains and their objects (OBJP*: per zone)
  SOUTR2P, CHAT2P, JET2P   the caverns, the castle, the jetpack (with their
  .BIN                     zone files SO2PZ*, CH2PZ*)
  PLFIN2P, OBJF2P1M .BIN   the final plains
  CH*.BIN                  loading screens
  CRANE.BIN, FELIC.BIN     game over and congratulations screens
  SON*.BIN, SON*.COR       music and sound banks (one per level)
  DISQUE.BIN, BEAST1M.Dn   disk change message, disk markers


------------------------------------------------------------------------------
3. CONTROLS
------------------------------------------------------------------------------

Joystick (port 1), STE / Jaguar joypad (port A) or keyboard (arrow keys):

  Left / right        walk (the scenery scrolls)
  Up                  jump; climb a ladder, go through a door
  Down                crouch; climb down a ladder
  Fire / Space        punch (or shoot, with the weapon / the jetpack)
  Down + fire         crouching punch
  Fire while jumping  flying kick
  Esc                 in game or on a loading screen: quit the game (back
                      to the title screen); on the title screen: back to
                      the desktop

Joypad: A = fire, B = jump, C = jump then flying kick; on the title
screen, keys 1 / 2 / 3 = difficulty.

During the introduction: fire, Space or Return to skip to the painting,
Esc to skip the introduction.


------------------------------------------------------------------------------
4. TITLE SCREEN
------------------------------------------------------------------------------

Below the BEAST logo, the DIFFICULTY selector:
  left / right (or keys 1 / 2 / 3, also on the joypad) = change the value,
  fire = start the game.

  Normal       as in the original.
  Easy         10 extra energy points.
  Story        30 extra energy points, to see the whole game.


------------------------------------------------------------------------------
5. FEATURES OF THE PORT
------------------------------------------------------------------------------

  - Built on AGT (Atari Game Tools): screens, hardware scrolling, vertical
    blank and keyboard / joystick services; the game engine itself is
    written for the port, in C++ and 68000 assembly.
  - Plains: hardware fine scrolling of the STE and a display list
    (Timer B) that changes the 16 colours from line to line, for the
    parallax background bands and the fence; hero, enemies and objects
    drawn by the Blitter. Background and trees in 2 + 2 bitplanes: the
    trees scroll over the background with a real parallax, in the whole
    game. To fit in 1 MB, the well is an object, and the hero's
    left-facing images are mirrored when drawn.
  - Animated title screen (clouds, airship, the great tree).
  - Caverns, castle and jetpack: tile engine that only redraws what
    changed (a still camera costs almost nothing), in 2 + 2 bitplanes
    with a real parallax (the jetpack: background scrolled with the
    tiles); the well scrolls vertically.
  - Game logic at a fixed 50 Hz, like the PAL Amiga: the original speeds,
    timers and animations are kept as they are; display aims at 25
    frames/s, as on the Amiga.
  - Original music and sound effects: David Whittaker's player runs on the
    68000; the 4 Paula voices are mixed by the 68000 into the STE DMA sound
    (6258 Hz stereo); in 1 MB, the samples are stored at half rate.
  - Introduction in PhotoChrome images (many colours per line), with the
    original fades in 8 steps; the painting in 16 colours, kept on screen
    while the plains load.
  - Data loaded per level, like the original; the cavern engine itself is
    a module loaded with its level; compressed files, read while the
    loading screen text scrolls.
  - Floppy version: the files are spread over three disks; the program
    detects the disk in the drive by its boot sector and makes the TOS
    read the new directory (no key to press); a disk swapped at the
    wrong time is asked for again.
  - Mega STE: run at 16 MHz with its cache (25 frames/s almost
    everywhere); the PhotoChrome introduction has its own Mega STE
    timing.
  - Clean return to the desktop (video, palette, sound and keyboard
    restored).

Notes (development version):
  - several configurations have only been tested under emulation (real
    machines: TOS versions, Mega STE, monochrome monitor).


------------------------------------------------------------------------------
6. CREDITS
------------------------------------------------------------------------------

Shadow of the Beast (Amiga, 1989)
  Publisher ............. Psygnosis
  Developer ............. Reflections
  Programming ........... Martin Edwards
  Graphics .............. Paul Howarth
  Music and sound ....... David Whittaker
  Cover art and logo .... Roger Dean

All graphics, music, sounds, texts and game design are those of the
original and belong to their authors and rights holders. This port is a
personal learning project, non-commercial and not distributed.

Third-party code the port directly relies on
  - AGT, Atari Game Tools (Douglas Little, "dml"): the system layer of the
    program (machine set-up and restoration, display, vertical blank,
    keyboard and joystick) and its minimal start-up and link; the
    PhotoChrome display routine of the introduction is adapted from its
    module.
  - David Whittaker's music player (68000 code from the original): run
    as is on the STE; only its accesses to the Amiga hardware are
    redirected to the Paula emulation.
  - The original game code (Reflections): the game routines (movement,
    enemies, collisions, scenario) were studied by disassembly and
    rewritten; tables and values are taken as they are. The analysis was
    done for the Falcon030 port and is shared with it.
  - ByteKiller: decompression of the original files is a transcription of
    the routine in the game's bootblock (extraction tool only, not in the
    program).

Tools used (not included in the program)
  - AGT tools: RMAC assembler, PhotoChrome converter and other host tools;
  - gcc 4.6.4 and binutils m68k-atari-mint (cross-compiler packages by
    Thorsten Otto), MiNTLib headers, fdlibm;
  - Hatari: Atari emulator; EmuTOS: free TOS;
  - FS-UAE: Amiga emulator (analysis of the original);
  - WHDLoad: installable version of the original, source of the data;
  - Capstone (disassembler), machine68k (68000 emulator for Python),
    lhasa, Python, NumPy, Pillow.
