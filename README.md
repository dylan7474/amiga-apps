# Amiga apps

Programs for the Amiga 1200, written in C on Christmas Day 2026 and after.
They are made for Workbench 3.1 on THEA1200, and tested in Amiberry with its own disks.

| App | What it is |
|---|---|
| [galaxian](galaxian) | Full-screen arcade game, 50 pictures a second. Joystick or keys |
| [radar1090](radar1090) | Live aircraft on a glowing radar, from a dump1090 receiver on your network. Beeps, inbound alerts, names |
| [shedtemp](shedtemp) | One or two temperatures in very big digits, live from Home Assistant through an MQTT broker |
| [newsscroller](newsscroller) | Rows of BBC headlines, each with its own speed and colour. Gets them by itself over https |
| [testdrive](testdrive) | Shows what the machine can do: menus, sound, speech, moving graphics |
| [browser](browser) | AWeb 3.5.09 in one drawer, set up for the A1200, with a start page of sites that still work |
| [internet](internet) | A real IP stack for THEA1200: the AmiTCP drawer, icons to go online, connect a network drive and do both at every start, SSH, and small Fetch and Telnet programs |
| [claude](claude) | Claude in a real Amiga window: wraps to any window and font size, scrolls back, Yes / Always / No buttons, list of old conversations. Claude runs on phobos (`claude-link`), reached through an SSH login |
| [opencode](opencode) | A terminal window for [opencode](https://github.com/anomalyco/opencode), which writes and builds Amiga programs on a Linux server: chats, models, projects, and running the result on the Amiga so that opencode sees what it printed |
| [terminal](terminal) | A modern terminal over SSH: UTF-8, colours, boxes. Runs Claude Code and opencode. There is a ready-made download |
| [dial](dial) | A small terminal: calls bulletin boards through a Wi-Fi modem on the serial port |
| [portcheck](portcheck) | Shows whether the emulator and the Linux under it can see a USB serial device. Can also switch the modem port on until power-off, if you say yes |
| [soundcheck](soundcheck) | Finds out what makes a sound buzz, with Galaxian's own sound and drawing. Writes what it measured to a file |
| [speedcheck](speedcheck) | Which kind of screen runs at full speed on THEA1200? Compares the Amiga's clocks with the battery clock |
| [formdemo](formdemo) | A parts list: the example to copy for a program with a form, a list, menus and file windows |
| [hello](hello) | The smallest useful program: one window with a button. Copy it to start a new app |

**To start:** set up the compiler (see [Building](#building)), then run `make -C hello` and copy `hello` and its icon `hello.info` to the Amiga.
For the internet, browser and Claude programs you also need a Raspberry Pi Pico W with the program from
[zorrozero](https://github.com/dylan7474/zorrozero).

**Change these to your own:** "phobos" is our home server, at `192.168.50.2`, with the login name `djones`. Both are in
`internet/Phobos login`, `claude/Claude` and `opencode/Opencode` (its container is in `opencode/opencode-amiga`), and the address and share are in `internet/Phobos drive`. "DJ Apps" is our drawer on the
Work disk: it is in the same scripts, in `internet/startup`, and in `DRAWER` for `tools/to-stick.sh`.

![Galaxian](docs/galaxian.png)

![Radar1090](docs/radar1090.png)

![TestDrive](docs/testdrive.png)

## Galaxian

Based on our SDL2 game [dylan7474/galaxian](https://github.com/dylan7474/galaxian), with new
drawing, sound and controls for the Amiga's own chips.

- **Move:** joystick, arrow keys, or A and D
- **Fire and start:** joystick button, space or Ctrl
- **P** pause, **Esc** back to the title and then out, **F** show pictures a second

The high score is kept in `Galaxian.high` next to the program.

## NewsScroller

From the idea of our SDL2 program [dylan7474/newsScroller](https://github.com/dylan7474/newsScroller), with new code. Each row is one
bitplane that the copper slides, so moving the text costs almost nothing. It gets the BBC's headlines every 15 minutes over https, with
[BearSSL](https://bearssl.org) built in: no AmiSSL and no other computer needed, only the network (see [Internet](#internet)) and the right date.

- **Space** pause, **1 2 3** size of the letters, **+ -** speed, **Esc** stop
- A red OFFLINE line comes by when the BBC can not be reached; the old headlines stay

On THEA1200 a visit to the BBC takes about 5 seconds, in the background. The tests are described in [its own README](newsscroller/README.md).

## TestDrive

Hold the right mouse button for the menus. Speech needs `narrator.device` and
`translator.library`, which THEA1200's own Workbench has. Without them the rest still works.

## Dial

Needs a modem on the serial port at 9600 baud. We use an ESP8266 (D1 mini) running Zimodem, see
[zorrozero](https://github.com/dylan7474/zorrozero). Hold the right mouse button for the menu, or type:

    ATDT"host:port"     connect, for example ATDT"telehack.com:23" (the quotes are needed)

It only uses calls from Kickstart 1.3 and is built for a plain 68000, so it should run on an A500 too
(not tried yet). Tested in Amiberry with a real D1 mini:

    tools/to-stick.sh --dry-run dial
    AMIGA_EXTRA="-s serial_port=/dev/ttyUSB0" tools/hidden-amiga.sh start

The Modem menu has Ping, Call an address, Hang up and Test the line (five ways of sending 8192 letters, shows the size of each gap, keeps the
fastest speed that loses none; needs our Pico modem). The Phone book menu comes from the text file `Dial.book` beside the
program, one `Name|host:port` on each line, up to 20.

![Dial](docs/dial.png)

## Internet

`tools/to-stick.sh internet` makes the drawer `Internet` and puts it in DJ Apps. It holds AmiTCP 3.0b2 (GNU licence, fetched
from Aminet, not kept here) set up for SLIP on serial.device at 115200, for the Pico W in
[zorrozero](https://github.com/dylan7474/zorrozero). `Go online` only makes assigns and settings in memory. Nothing outside
the drawer changes, except that the icon `Start every time` adds or removes `Internet` in SYS:WBStartup. The Amiga is 10.77.0.2 and the Pico is 10.77.0.1.

- **Fetch** `http://address/file [name]`: downloads to a file. No https.
- **Telnet** `host [port]`: Ctrl-] hangs up. AmiTCP's own telnet hangs when the other end closes.
- **ssh / scp**: BebboSSH. Its programs ask for bsdsocket.library 4 but use nothing AmiTCP 3 lacks, so `make-drawer.sh`
  changes that one number. The `Phobos login` icon opens a Linux command line on phobos with one double-click. It sets
  `TERM` to `amiga-8bit`, which Linux knows, so nano and top work. Another computer: change its ssh line.
- **Drive** `server/share [Name] [write]`: a Windows (Samba) share on the Workbench, with smb2-handler. It asks for the name
  and password, and only a hash goes to the handler, in a RAM file that is deleted. Read only unless `write` is added.
  The `Phobos drive` icon does this for one folder of one share, with writing on.

- **Drive** `saved` uses the drive saved on the Pico's settings page (`http://10.77.0.1`), and `Phobos drive` does this first. With
  **Start every time** on, a saved drive appears by itself at each start.
- **PicoUpdate** `FILE.pup` puts a new program into the Pico over its USB cable (made in the bridge repo); `Update Pico` is its icon script.
- **PicoCheck**: is the Pico there, and has it Wi-Fi? `Go online` uses it, because AmiTCP's `ping` can hang when nothing answers.
- When the autostart, Phobos drive or Web browser goes online, no Internet window opens (`T:quiet`), and the Starting window closes
  after 2 seconds. In an IconX icon `DELAY=0` means "wait for Ctrl-C", not "close at once".
- **NetTime** `[server]`: sets the clock by SNTP, in UK time with summer time. `Go online` runs it.
- The icon **Start every time** puts `Internet` into SYS:WBStartup, or takes it out again: going online at every start.

Drive, measured with Samba 4.25: reading 10 KB a second, writing about 2 KB a second (AmiTCP sends 512-byte pieces, cause not
found). Files were identical both ways.

Measured in Amiberry with the real Pico: 11 KB a second, 211 KB file identical.

![Internet](docs/internet.png)

## Browser

`tools/to-stick.sh browser` makes the drawer `Browser`: AWeb 3.5.09 and the ClassAct 2 parts it needs, both fetched from
Aminet and not kept here. The icon only makes assigns and settings in memory. No https, so use FrogFind for modern sites: it
turns them into simple pages. Tested in Amiberry through AmiTCP and the real Pico. The icon goes online by itself if needed.

![Browser](docs/browser.png)

## Building

You need the [amiga-gcc](https://codeberg.org/bebbo/amiga-gcc) compiler with NDK 3.2 in
`~/amiga-dev/toolchain`, and Python 3 (it draws the icons and sprites).

    make -C galaxian

Each app makes a program and its icon (`.info`). Copy both to the Amiga.

## Tools

These are for Linux and need [Amiberry](https://amiberry.com), your own Kickstart 3.1 ROM
and your own Workbench 3.1 files. **None of those are in this repo and they must never be added.**

| Command | What it does |
|---|---|
| `make -C galaxian run` | Opens Workbench in a window, with this repo as the disk "Dev" |
| `tools/to-stick.sh galaxian` | Builds the app and puts it on the THEA1200 stick, in Work:DJ Apps |
| `tools/to-stick.sh --dry-run galaxian` | The same, but leaves the stick alone |
| `tools/hidden-amiga.sh start` | Tests on an Amiga with no window and no sound, so it cannot take the mouse |
| `tools/pretend-pad.py` | A pretend gamepad, to test joystick games |

`to-stick.sh` makes a backup in `~/amiga-dev/backups` every time, and stops if anything
other than the app has changed on the disk. The stick must be called `A1200`.

Settings, if your folders are different: `AMIGA_DEV` (default `~/amiga-dev`), `AMIGA_ROM`,
`STICK` and `DRAWER`. The scripts expect a Workbench folder in `$AMIGA_DEV/workbench`,
`AmiQuit` (from the THEA1200 WHDLoad package) in `$AMIGA_DEV/local`, and `amitools`
installed in `$AMIGA_DEV/venv`.

## Things we learned

- `printf` in a program started from its icon opens an extra text window. Do not use it.
- `RawDoFmt` needs a real `va_list`. Taking the address of the first argument breaks when optimised.
- `WriteChunkyPixels` is much faster when the width is a multiple of 16.
- Waiting 20 ms with `UNIT_VBLANK` gives 25 pictures a second. Wait 1 ms to get 50.
- Read the joystick straight from the chips (`JOY1DAT` and CIA-A). It works with any stick.
- THEA1200 keeps its Workbench on the stick, in `thea1200_system.vhd` and `thea1200_work.vhd`.
  Always work from a fresh copy: people change things on the machine too.

## Licence

MIT, see [LICENSE](LICENSE). BearSSL in `newsscroller/bearssl` is by Thomas Pornin, also MIT: see its `LICENSE.txt`. The programs that the `make-drawer.sh` scripts fetch from Aminet have their own licences.
