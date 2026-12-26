# Terminal

A modern terminal for the Amiga, over SSH. Good enough for Claude Code and opencode, as well as nano, top and tmux.

![Terminal](../docs/terminal.png)

- UTF-8, 256 colours and true colour (shown in 24 colours), lines and boxes, and the signs Amiga fonts do not have
- Full screen in 80 x 32, or a window on the Workbench. Four letter sizes, or a font of your own
- Looks back 600 lines. Copy and paste with the Amiga's clipboard. Mouse in programs that use it
- Remembers the last nine computers

It needs Workbench 3.0 or newer, a 68020 or better, and an IP stack with bsdsocket.library, such as AmiTCP 3 or
newer. Tested on a THEA1200 with a Pico W ([zorrozero](https://github.com/dylan7474/zorrozero)).

**Install:** take `Terminal.lha` from the [releases](https://github.com/dylan7474/amiga-apps/releases), unpack it anywhere on the Amiga
(`lha x Terminal.lha Work:`), open the drawer and double-click `Terminal`. Then type `name@computer`, or `name@computer:port`.

| Keys | What they do |
|---|---|
| Shift + Up, Down | look back, and forward again |
| Shift + Left, Right | start and end of the line |
| Alt + Up, Down | Page Up, Page Down |
| Shift + Return | a new line in Claude Code |
| Left Alt + a key | the Alt key of a PC |
| Drag, then right Amiga + C | copy. Hold Shift to drag where a program uses the mouse itself |
| Right Amiga + V | paste |
| Right Amiga + F | full screen, or a window |
| Left Amiga + M | to the next screen and back |

## How it works

`terminal.c` is the window, the keys and the connection; `vt.h` is what is on the screen (plain C, tested on Linux with `make test`);
`glyphs.h` is made by `make-glyphs.py`. The SSH program runs behind file handles that lead back to Terminal, which answers its DOS packets
as a console window would. So the program in there can be any AmigaDOS command.

`TermSSH` is [bebbossh](https://franke.ms/git/bebbo/bebbossh) 1.50 by Stefan "Bebbo" Franke, **GPL 3**, with a few changes (`termssh.patch`): all
waiting keys go in one message, no `LANG=C`, new window sizes, bsdsocket.library 3 is enough. Its whole source is in `termssh/`, under its own
licence. The rest of this folder has the licence of this repository.

    make TerminalApp                                                 # the window
    cd termssh && mkdir -p Debug && make CPU=-m68020 Debug/bebbossh  # the SSH program, call it TermSSH
