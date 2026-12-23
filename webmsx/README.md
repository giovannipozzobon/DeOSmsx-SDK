# DeOSmsx on a disk

`DEOSMSX.DSK` is a 720 KB disk that boots DeOSmsx by itself (`AUTOEXEC.BAT` starts `DEOS`).

**In your browser:** [open it in WebMSX](https://webmsx.org/?MACHINE=MSX2E&PRESETS=HARDDISKC,RAM512&MOUSE_MODE=1&DISKA_URL=https://raw.githubusercontent.com/giovannipozzobon/DeOSmsx-SDK/main/webmsx/DEOSMSX.DSK).
The link asks WebMSX for a European MSX2 (`MACHINE=MSX2E`), the Nextor kernel and 512 KB of
memory (`PRESETS=HARDDISKC,RAM512`), the mouse in port 1 (`MOUSE_MODE=1`), and puts this
disk in drive A: (`DISKA_URL`). Click the emulator's screen to give it the mouse.

**In openMSX or on a real MSX2:** it needs Nextor (a Nextor cartridge or kernel) and a memory
mapper of 256 KB or more; with 128 KB DeOSmsx starts but no application fits.

On the disk:

| File | What it is |
|---|---|
| `README.MD` | a short guide (double-click it in DeOSmsx) |
| `DEOS.COM`, `DEOS.SYS`, `*.DXA`, `TYPES.CFG` | DeOSmsx and its applications |
| `LICENSE.TXT` | the licence of the DeOSmsx binaries |
| `NEXTOR.SYS`, `COMMAND2.COM`, `NEXTOR.TXT` | Nextor 2.1 and its licence |
| `DEMO\` | files to try: a text, a BASIC program, a `.COM` and a `.BAT` |

**Licences.** The DeOSmsx binaries are free to use and to redistribute unmodified, at no cost
(`LICENSE.TXT`). Nextor is by Konamiman, under its own licence (`NEXTOR.TXT`, or
[LICENSE.md](https://github.com/Konamiman/Nextor/blob/v2.1.0/LICENSE.md)): free to
redistribute with its notice, not for commercial use. The MIT licence of the SDK does not
cover this folder.
