# PocketPager

An Android emulator for the RIM 850, 857, 950 and 957 two-way pagers
(Intel 386EX based, OS 2.x). It emulates the hardware and boots the real
OS image.

**Status: all four models run.** The 850, 857, 950 and 957 boot RIM's
official 2.7 handheld software to the home screen (Messages, Address Book,
Calendar, Calculator, MemoPad, ...), the real RIM Programmer installs apps
over the emulated cradle port, and games such as RimVaders and BlackDice
play with the keyboard and trackwheel.
See [docs/HARDWARE.md](docs/HARDWARE.md).

## Using it

1. Install the APK from the latest GitHub Actions run (artifact `PocketPager-apk`).
2. Tap **Load OS** and choose an OS image: `Pager957.bin`, `Pager950.bin`,
   `Pager857.bin` or `Pager850.bin` (from RIM's handheld SDK 2.x). The app
   descrambles it itself.
3. Or tap **Load Flash** and choose an 8 MB PocketPager flash image with the
   OS and apps installed (made with `ppcli` + Programmer.exe, see below). The
   OS is taken from the image, so no separate OS file is needed. The flash is
   saved automatically, so this survives restarting the app. Loading a new
   OS starts over from an empty device.
4. Controls: ▲/▼ roll the trackwheel, **Click** presses it, **ESC** goes
   back, plus the full thumb keyboard.
5. **Log** shows what the emulated hardware is doing.

### Making a flash image with apps

Run `ppcli` with `PP_SERIAL=1 PP_PTYLINK=/tmp/pp_com PP_SAVEFLASH=flash.bin`,
point Wine's COM1 at `/tmp/pp_com`, and load apps with RIM's
`Programmer.exe`. Stop `ppcli` with Ctrl+C and the flash is saved. In
serial mode the emulator answers the loader without real-time delays, so a
full install takes a few minutes. For RIM's full 2.7 software (from the
"RIM 850/857/950/957 Wireless Handheld Software v2.7" installer) the
sequence is:

```
programmer wipe -a
programmer alloc -e -a *+16 -t 1        (more room for apps, one thunk sector)
programmer load Pager957.bin            (descrambled OS; it must be loaded alone)
programmer load UI32.dll { Address.dll ... transport_MDP.dll } { calendar.dll calculator.dll MemoPad.dll }
programmer load { games... }
```

The 85x (DataTAC) and 95x (Mobitex) models use different builds of every
app. The browser and attachment viewer don't fit in 512 KB of RAM alongside
everything else.

No RIM firmware or software is included in this repository.

## Bold 9000 and Bold 9900 (BlackBerry OS 5 and 7)

A second family runs RIM's later Java handhelds at the OS level: our own VM
(`core/bbos`) loads RIM's `.cod` modules and runs the real OS 5.0 for the
Bold 9000, with the device's native services written in C. BrickBreaker
plays; other built-in games are in progress.

1. In the app tap **Bold 9000 and Bold 9900 (BlackBerry OS 5 and 7)**.
2. Tap **Import OS installer** and choose RIM's Windows installer for the
   Bold 9000 (`9000M_PBr5.0.0_..._Wind.exe`). The app unpacks its 2,300
   modules (about 100 MB); the installer is not kept.
3. Pick a game. Controls: the trackball (drag to roll, tap to press), the
   green/red call keys, Menu, Escape and the QWERTY keyboard (Shift and Alt
   latch for the next key). A gamepad or keyboard works too: D-pad rolls,
   A presses the trackball, B is Escape, Start is Menu.
   Touching the screen works as a touchscreen, for games made for the touch
   BlackBerrys. The Bold 9000 has none, so the OS reports one only once the
   screen has been touched; keyboard games behave as on the real device.
   Many ported Java games want phone keys: `5` (Alt+D) is fire/select, `#`
   (Alt+Q) and `*` (Alt+A) often stand in for the soft keys.
4. **Add apps** takes more `.cod` files or a `.zip` of them.
   [docs/BBOS_GAMES.md](docs/BBOS_GAMES.md) lists which of 137 tested games start.
5. **Save** / **Load** (top bar while playing) keep four save slots. The
   first save also writes a shared base file (about 75 MB); each slot then
   holds only what differs from it, usually well under 1 MB. Saves belong
   to the app build that made them: after an update, older ones won't load.

**Sound.** MIDI music plays on both handhelds: the OS hands a game's MIDI
file to the device, and here it is played with
[TinySoundFont](https://github.com/schellingb/TinySoundFont) (MIT, see
`core/bbos/LICENSE.TinySoundFont`) using the bundled TimGM6mb SoundFont by
Tim Brechbill (GPL-2, see `android/app/src/main/assets/TimGM6mb.txt`).
Sampled sound (WAV, MP3, AMR effects and music) is not played yet. A save
made while music has played is larger, as it holds the instruments too.

**Bold 9900 (OS 7.1).** *Switch to the Bold 9900* in the game list makes the
app a second handheld with its own OS, games and saves: 640x480, a
touchscreen, and OpenGL ES 1.1 drawn in software, for games built for OS 6
and 7. Import RIM's OS 7.1 installer for the 9900 (about 270 MB) the same
way. It is early: Need for Speed Shift's OS 7 build reaches its 3D menu and
a race in testing on a PC; speed on a phone is untested. The 9900's accelerometer is the phone's: lean the phone left and
right to steer (a gamepad's left stick does the same). A game started by name opens on whichever handheld has it.

Pager models: each of the 850, 857, 950 and 957 keeps its own saved device. **Model** switches
between the ones set up, and a launch request with `game_id` set to `850`, `857`, `950` or `957`
opens that model directly.

Tools for this family: `tools/bbimport` (unpack an installer:
`bbimport installer.exe outdir`), `tools/bbrun` (boot headlessly:
`bbrun -d outdir net_rim_app_manager net.rim.device.api.system.ApplicationManagerApp`,
with `BBLAUNCH=module` (or `a|b|c` to try several) and `BBINPUT="10:menu,10:click,5:shot"`
scripted input; `BBSHOTDIR` sets where `shot` saves).

## Layout

* `core/cpu` – 386 CPU, 8259 and 8254, from [tiny386](https://github.com/hchunhui/tiny386)
  (BSD-3-Clause / MIT, see `core/cpu/LICENSE.tiny386`), with small hooks for this board.
* `core/rim` – the pager board: memory map, flash, RTC, LCD, image descrambler.
* `tools/ppcli` – headless runner used for reverse engineering:
  `make -C tools && tools/ppcli Pager957.bin 3000 screen.pgm`
  * `PP_TRACE=1` keeps an instruction trace and prints it on reset or crash
  * `PP_STOPAT=<hex eip>` stops at an address (with `PP_TRACE`)
  * `PP_DUMP=file` writes the 64 MB address space at exit
  * `PP_PORTLOG=<hex port>` logs every access to that port group
  * `PP_FLASHLOG=1` logs flash commands
  * `PP_BP=addr,addr` logs registers at addresses (with `PP_TRACE`)
  * `PP_DSPLOG=1` logs radio DSP traffic, `PP_UARTLOG=1` UART register access
  * `PP_SERIAL=1` runs in real time with COM2 on a pseudo-terminal
    (`PP_PTYLINK=/tmp/pp_com` makes a stable link to it, e.g. for Wine's COM1)
  * `PP_SAVEFLASH=file` saves both flash chips (8 MB) at exit,
    `PP_LOADFLASH=file` starts from such an image
  * `PP_INPUT="ms:key[:up],..."` scripted input (letters, `WU`/`WD` wheel,
    `CL` click, `ESC`, `ENT`, `SP`, `BS`, `ALT`, `SH`),
    `PP_SHOT="ms:file.pgm,..."` screenshots at given times
* `core/bbos` – the BlackBerry OS family: `.cod` loader, RIM Java VM, device natives,
  installer importer (`bbimport.c`) and the front-end API (`bbhost.c`).
* `android/` – the app (Kotlin + JNI).
