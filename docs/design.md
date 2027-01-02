# Design

## One library, one Win32 app

The app is one Win32 app (`windows/`). The same source code builds for
Windows, and for Linux and macOS over the portable Win32 layer of
clang-retro MFC (refer to "The Windows app on Linux and macOS", below).

All the code that does not draw is in `core/`. `core/` is libdmodemctl, a
small C library with no I/O and no threads ("sans-I/O"). The app opens the
modem. Then it gives the bytes that it reads to `dmc_feed()`, writes the
data that `dmc_output()` gives it, and calls `dmc_poll()` from a 50 ms
timer. Thus the library is easy to call from C and C++. It is also easy to
test (`core/test`, which CI runs with ASan and UBSan).

| Part | What it does |
| --- | --- |
| `dmc_session` | The AT conversation: a queue of commands and their responses, the state of the call from the result codes (RING, CONNECT, NO CARRIER), caller ID, the escape (`+++` with its guard times) and the hang-up, and the byte stream for the terminal. On a COM port, the app gives the DCD (`dmc_carrier`): the DCD tells the end of a call, and a hang-up turns DTR off (`dmc_dtr`) before it uses the escape |
| `dmc_model` | The settings of the modem from AT!M, with the check of each setting and the command that sets it |
| `dmc_path` | The connection path at the top of the Settings page: the terminal, the modem, the line and what the line reaches. For each step, its role, name, state and setting, from the line settings and the state of the session |
| `dmc_diag` | The statistics of the last call from AT#UD, as labelled rows (with the V.58 code tables decoded) |
| `dmc_vt` | The terminal emulator of the D-Modem app (`shared/.../terminal` of D-Modem/app), ported to C: each type of terminal that it emulates (see below). The app draws it from its cells |
| `dmc_net` | Telnet (option negotiation, terminal type, window size) and rlogin (the handshake, and the window size on the urgent request of the server), for the Remote page |
| `dmc_daemon_*` | It reads the text that dmodemd prints when it starts: the device that it made, or its error |

## The start-up splash

`windows/src/splash.cpp` shows the splash. `WinMain` makes the main window
first, but it does not show it. Then it shows the splash. When the splash
closes, `WinMain` shows the main window. Thus the main window is ready when
the splash closes.

- The splash is a `WS_POPUP` window, 480 x 280 pixels, at the center of
  the screen. It stays on top of the other windows. It has the raised 3D
  edge of a Windows 95 window.
- The splash uses the colors of the user's scheme, as the rest of the app
  does: the button face color (`COLOR_BTNFACE`) for the background, and
  the button text color (`COLOR_BTNTEXT`) for the text.
- The logo has the mark of D-Modem/brand, the word "D-Modem" in Source
  Code Pro ExtraBold Italic, and a rainbow pencil line under the word. The
  logo is in two bitmaps, 400 x 120 pixels, 24-bit: the logo on black
  (`windows/res/splash-k.bmp`, `IDB_SPLASH_K`) and the logo on white
  (`windows/res/splash-w.bmp`, `IDB_SPLASH_W`). When the splash opens,
  the app mixes the two bitmaps with the button face color. For each
  channel of each pixel, the result is `k + (w - k) * face / 255`. Thus
  the logo has a transparent background on each color scheme. The app
  does not use an alpha blend function, so this works on Windows 95 and
  on each target of clang-retro MFC.
- The app draws the text at run time: `DMODEM_GUI_VERSION` (`app.h`),
  the date of the build (`__DATE__`) and the copyright. The font is the
  dialog font of the system. The version line is bold.
- A 15 ms timer moves the logo and the text from the right edge to their
  positions in 1.5 s, with an ease-out curve. The app draws each frame in
  a memory bitmap first, and then copies the frame to the window. Thus
  the motion does not flicker.
- The splash closes at 4 s, or when the user clicks it or pushes a key.
- `-nosplash` (or `/nosplash`) on the command line stops the splash. The
  app reads the full command line (`GetCommandLineA`), because the
  picolibc start-up code does not give the command line to `WinMain`.

To make the two bitmaps again after a change to `assets/splash.svg`,
install Source Code Pro (ExtraBold Italic), then do these commands:

    node tools/splash.js && python3 tools/splash.py

## Where the settings come from

The core of dmodemd has one settings model (`Config::model`). This model
also controls its configurators (AT!CF, AT!CT, AT!C). AT!M prints that model
as tab-separated lines. Each line has the key of a setting, its kind (pick,
number or text), value, default, range, AT form, group, label and help, and
then each choice. The Settings page builds its controls from this output.
Thus, if a setting is added to the modem, it shows in the app without a
change here. The library checks a change and sends it as its AT command. The
app keeps the change when the modem says OK.

The page has these buttons for the settings of the modem:

- **Defaults** sends AT&F. The modem sets each setting to its default.
- **Save to NVRAM** sends AT&W. The modem writes the settings to its
  stored profile. The modem uses the stored profile when it starts and
  after ATZ. The built-in modem keeps the stored profile in
  `dmodem0.nvram`, in the folder of `dmodem.ini`. On Windows, `dmodemd`
  uses the same file when it runs alone. If the modem cannot write its
  NVRAM, the status bar tells you.
- **Load from NVRAM** sends ATZ. The modem hangs up a call and sets the
  settings of its stored profile.

The page also shows the init string of AT!R. Its **Keep** button saves the
string in the line settings of the app. The app sends the string each time
that the modem opens. Use the init string for a modem that has no NVRAM
(for example, `dmodem-ari`).

## The pages

The app has seven pages:

| Page | Contents |
| --- | --- |
| Modem | The state ("Idle", "Dialling", "Online") and its detail (the CONNECT line, the caller), Dial, Answer, Hang Up, the line and the device, Start or Stop. The phone book |
| Phone | The state of a voice call, Call and Answer, the keypad (DTMF), Mute and Listen. The answering machine (on or off, rings, the greeting) and its messages. The phone book |
| Terminal | The AT console. The buttons **Full-screen setup** (AT!CF) and **Command-line setup** (AT!CT). The type of terminal |
| Remote | SSH, Telnet or rlogin. The server, its port (empty: the port of the protocol) and the user. The login method of SSH (keys and the agent, the agent only, a key file, the import of a PuTTY key). Connect. A separate terminal, with its type. The terminal sends its size to the server when the size changes |
| Settings | The connection path. Groups of settings as native controls, with the changed settings marked. Defaults (AT&F), Save to NVRAM (AT&W), Load from NVRAM (ATZ), the init string and Keep |
| Call Stats | The rows of AT#UD and the report of ATI11, refreshed after each call |
| Log | The text that dmodemd printed, and the command line that started it |

The terminal sends Backspace as BS (0x08), the S5 of the modem, because the
modem does not accept DEL. The colours are the colours of the brand:
background `#0a0f1c`, text `#e8f0ff`.

## The connection path

The top of the Settings page shows how a call is made, as the "Connection
Overview" of PCOMM draws its link: four steps joined by one line. Each step
has its role above its icon and its setting below.

| Line | Program | Modem (or Port) | Line (or Modem) | Reaches (or Line) |
| --- | --- | --- | --- | --- |
| SIP account | Terminal | D-Modem | SIP: the account, registered when the modem takes calls | The phone network, through the server |
| SIP, anonymous | Terminal | D-Modem | SIP: nothing registered | SIP addresses, dialled directly |
| USB modem | Terminal | D-Modem | The USB modem | Its phone line |
| Codec (Linux) | Terminal | D-Modem | The ALSA device | Its phone line |
| A modem that already runs | Terminal | Its device, TCP address or COM port | The modem | Its phone line |

When idle, each step shows the line settings. A step that is ready is in the
accent colour. A step that you must still set (no SIP account, no device) is
red and its line is dashed, and the text below says what to set. When the
modem starts, dials and is online, the steps light green as the call goes,
and the text below shows the CONNECT line. `dmc_path` of libdmodemctl has the
words. The app draws them in `pathview.cpp` (GDI, with the Wingdings of
Windows 95). The D-Modem app has the same picture at the top of its
Settings, with its own lines (Wi-Fi and Bluetooth to another phone, the
mobile calls of the phone, external modems).

## The terminals

The two terminals (the console of the modem and the terminal of the Remote
page) use `dmc_vt` of libdmodemctl. This is the emulator of the app in C,
with the 29 types of terminal (profiles) of the app. You select the type
next to each terminal, and the app keeps it with the settings of the page:

| Kind | What it is |
| --- | --- |
| xterm (the default) | A VT220 with colours (8, 16, 256, 24-bit), sixel, the mouse, bracketed paste, the alternate screen, titles, OSC 8 links and Tek mode |
| DEC VT52 to VT525 | The answers and sequences of each model: the sequences of the VT52, the levels of the VT100 to VT320, the sixel, ReGIS and Tek mode of the VT340, the rectangles, margins and pages of the VT420, the colours of the VT525. Soft fonts (DECDLD), user-defined keys, the printer port, the status line. The local editing and block transmission of the VT340 (`vt_edit.c`), which an app must permit with `dmc_vt_set_local_editing`. This app does not permit it |
| ANSI-BBS, Avatar, RIPscrip, Amiga ANSI | The BBS terminal of a PC in code page 437 and the font of the VGA (the SyncTERM font switch, CSI SP D, with the fonts of the machines), ANSI music, iCE colours, doorway mode. The codes of Avatar. The graphics and mouse buttons of RIPscrip on 80x43. The Topaz and palette of the Amiga |
| Commodore 64, 128 (40 and 80 col.), Plus/4, VIC-20, PET (40 and 80) | PETSCII, and the screen, colours and ROM font of each machine |
| Atari 8-bit (and international), Atari ST (80 and 40 col.) | ATASCII. The TOS VT52 of the ST with its pens |
| Viewdata, Minitel | The 40x24 of Prestel with its mosaics. The videotex of the Minitel and its Téléinformatique (a VT100) |
| Tektronix 4014 | The storage tube, as a separate type |

The library is sans-I/O, as the remaining parts are. Bytes go in
(`dmc_vt_feed`) and answers come out (`dmc_vt_reply`). The library changes
each typed key or character into the bytes that the type of terminal sends
(`dmc_vt_key_mods`, `dmc_vt_char_bytes`: the PETSCII of a Commodore, the
ATASCII of an Atari). A view draws each cell (`dmc_vt_cell`) with these
items:

- Its character and resolved colours, and its attributes.
- The bitmap of the font of a machine (`dmc_vt_glyph_row`). These are the
  SyncTERM copies of the ROMs, generated into `core/src/vt_data.c` by
  `tools/gen_vt_data.py`.
- The tile of a picture (`dmc_vt_cell_image`: sixel, ReGIS, RIPscrip, the
  Tektronix). The screen and the scrollback keep a maximum of 128 MB of
  pictures. When there are more, the library removes the oldest pictures.

If the screen of a machine has its own size (40x25 for a C64), the library
requests that size (`dmc_vt_requested_cols`). The view stretches its cells
to fill the window, by whole pixels where they fit.

The view is `termview.cpp`. It draws with GDI, one row at a time, into a
DIB section (text by `ExtTextOutW`, glyphs and pictures by pixel). The
view copies the section to the window (or stretches it, for the double
width and height of DEC).

### Copy, capture and print

The terminal control (`termview.cpp`) keeps a selection. The
selection uses the rows of `dmc_vt_cell` (a row below 0 is in the
scrollback). The selection moves up with its text when new lines push the
text into the scrollback.

- Drag with the left mouse button to select. Double-click to select a word.
  When the remote side uses the mouse, hold Shift.
- Copy (Ctrl+Insert, or the Edit menu, or the menu of the right mouse
  button) puts the text on the clipboard. The text comes from
  `dmc_vt_text_range`. The app removes the blanks at the end of each line.
  The clipboard gets Unicode text and the text of the ANSI code page.
- Paste to Host (Shift+Insert) types the clipboard text. The app removes
  the bracketed paste markers (`ESC [ 200 ~`, `ESC [ 201 ~`) and the
  control characters from the text. Only text, TAB and line ends go to the
  remote side.

`ascii.cpp` has the ASCII Setup dialog (Modem menu). `dmodem.ini` keeps
the settings in the `[ascii]` section: `send_lf`, `echo`, `line_delay`,
`char_delay`, `add_lf`, `seven_bit` and `wrap`. The app applies them to
the two terminals:

- `send_lf` sets Enter to CR LF (`dmc_vt_set_enter`).
- `echo` shows the characters that you type on the terminal. The app does
  not show the escape sequences of the keys (for example, the arrow keys).
- `add_lf`, `seven_bit` and `wrap` go to `dmc_vt_set_ascii`. With
  `DMC_VT_ASCII_ADD_LF`, the terminal adds an LF after each CR that it
  receives. When an LF follows the CR, the terminal does not use that LF,
  thus a CR LF does not give two lines. `DMC_VT_ASCII_7BIT` removes bit 8
  of each byte. `DMC_VT_ASCII_NO_WRAP` stops the wrap at the right margin:
  the terminal writes each new character in the last column.

`termset.cpp` has the Terminal Settings dialog (Modem menu). It applies
to the terminal of the page that shows: the Remote page's, else the
modem's. `dmodem.ini` keeps the settings in `[terminal]` (the modem) and
`[remote_terminal]` (Remote). `termview_set_options` applies them:

- `backspace`: 0 sends Ctrl+H, 1 sends Del, 2 sends Ctrl+H, Space,
  Ctrl+H. The default of the modem is 0 (the configurator of the modem
  uses Ctrl+H). The default of Remote is 1.
- `windows_keys`: Ctrl+C copies, Ctrl+V pastes, Ctrl+A selects all. The
  arrow keys, Page Up and Page Down scroll the backscroll. The function
  keys go to the window (F10 opens the menu). The terminal does not send
  these keys.
- `backscroll`: the lines that the terminal keeps
  (`dmc_vt_set_scrollback`). When the number is smaller, the terminal
  keeps the newest lines.
- `font` and `font_size`: a fixed-pitch font. When the name is empty, the
  terminal uses the font of the app.
- `cursor` (0 block, 1 underline) and `cursor_blink`. A DECSCUSR from the
  remote side has priority.
- `telnet_id` (Remote only): the TERMINAL-TYPE that Telnet sends. When it
  is empty, Telnet sends the name of the terminal type.
- `exit_on_disconnect` (modem only): the app closes when a call ends.

The status bar has two parts:

- The left part shows the call stage. When there is no call, it shows
  "Ready", or "Not ready" and the reason. The reason comes from the
  connection path of the Settings page (for example, "Not ready: SIP (no
  account set up)"). During a call, it shows "Dialling 5551234",
  "Ringing: 5551234 NAME (ring 2)", "Answering", "Connected at 50666 bps
  V92/LAPM/V44", "Hanging up" or "Voice call". A message (for example,
  "BUSY" or "NO CARRIER") replaces the stage for 5 seconds.
- The right part shows the timer of the stage ("0:01:05"). The timer
  starts when the modem dials or answers. It starts again from zero when
  the call connects.

The app puts an icon in the notification area (`tray.cpp`). The icons
are pixel art in the 16-colour VGA palette. A computer in an icon is a
CRT monitor on a desktop case.

- When there is no call, the icon is the app icon.
- When a call starts (dialling, ringing or answering), the icon is a
  computer with signal arcs, in an animation.
- When a call is connected, the icon is two computers and a cable. The
  screen of the back computer lights when data goes out. The screen of
  the front computer lights when data comes in.
- When a call fails (for example, BUSY or NO CARRIER), the icon is the
  two computers and a red disc with a cross, for 5 seconds.

The tip of the icon shows the call stage. Click the icon to show the main
window. `tools/tray_icons.py` makes the icon files
(`windows/res/tray-*.ico`). The winport build has no notification area.
Send Break (Call menu, or Ctrl+Break in a terminal) sends a break. On a
COM port, the app holds the line at space for 250 ms (`SetCommBreak`). On
Telnet, the app sends IAC BRK (`dmc_net_break`). TCP to dmodemd, rlogin
and SSH cannot send a break, and the status bar tells you.

`phonebook.cpp` has the phone book. An entry is a name and a number (or a
SIP address). `dmodem.ini` keeps the entries in the `[sessions]` section
(`count`, `name1`, `number1` ...). The Modem page and the Phone page show
the phone book with the buttons **New**, **Edit** and **Remove**. Click an
entry to put its number in the Number box. Double-click an entry, or
push Enter, to dial it: a data call (ATD) on the Modem page, a voice call
on the Phone page. A change on one page shows on the other page and in
the Call dialog.

`calls.cpp` has the Call menu, as HyperTerminal has it:

- Call opens the Call dialog. A session is an entry of the phone book.
  Save adds or changes a session, and Delete removes it. Call dials the number (ATD) and shows the Terminal
  page.
- Wait for a Call sends ATS0=1: the modem answers at the first ring. The
  app sends ATS0=1 again each time the modem opens. When you clear the
  check mark, the app sends ATS0=0.
- Disconnect hangs up the call (`dmc_hangup`), or closes the Remote
  connection when the Remote page shows.

The Line Settings dialog has the settings of a COM port, as the Configure
dialog of HyperTerminal: bits per second (110 to 921,600), data bits (5 to
8), parity (none, odd, even, mark, space), stop bits (1, 1.5, 2) and flow
control (none, Xon/Xoff, hardware). `dmodem.ini` keeps them as `com-bps`,
`com-data-bits`, `com-parity`, `com-stop-bits` and `com-flow`. The default
is 115,200 bps, 8 data bits, no parity, 1 stop bit and hardware flow
control.

`capture.cpp` has the captures. Each capture is of one line (the modem or
the Remote login). The capture does not get the bytes of a file transfer.

- Capture Text writes the bytes from the line to a file, as they come
  (with the escape sequences). The app adds the bytes to the end of a file
  that exists, as HyperTerminal does. `dmodem.ini` keeps the folder in the
  `[capture]` section.
- Capture to Printer keeps the text from the line. The app removes the
  escape sequences and the control characters (but not tabs, line ends and
  form feeds). When you stop the capture, the app prints the text on the
  default printer.
- Print (Modem menu) prints the screen or the selection, with the print
  dialog.
- When the remote side prints (`CSI 5 i`, `dmc_vt_printed`), the app prints
  the text on the default printer after the remote side stops for 3
  seconds. During Capture to Printer, this text goes into the capture.

The app prints with GDI: Courier New at 10 points, with margins of half an
inch. The app wraps long lines, and a form feed starts a new page.

## File transfers

The file transfer protocols are in libdmodemctl (`core/src/xfer*.c`). They
are a C port of the protocols of the D-Modem app (`ZModem.kt`,
`XYModem.kt`, `Kermit.kt`, `HexRecords.kt` and `TextTransfer.kt`). The
protocols are:

- ZMODEM: CRC-16 and CRC-32 headers, ZDLE escapes, streaming data (ZCRCG)
  with a ZCRCQ each 16 KB, and recovery from errors with ZRPOS.
- ZMODEM crash recovery (`dmc_xfer_options.resume`, "ZMODEM with Crash
  Recovery" in the dialogs). The receiver continues a part of a file that
  is in the folder: it opens the file to add to it, and it sends ZRPOS with
  the length of the part. If the file is there whole, the receiver sends
  ZSKIP. When a transfer stops, the receiver keeps the part that it
  received. The sender with this option sets ZF0 to ZCRECOV.
  When only the sender sets ZF0 to ZCRECOV (`sz -r`), the receiver
  continues only a part that a transfer kept while the app runs. For a
  different file of that name in the folder, the receiver makes a new
  file ("name (2).ext") and does not change the file that is there.
- Received file names (`xfer_safe_name`): the receiver removes the path,
  the dots and spaces at the start and at the end, and the characters that
  Windows does not accept. A DOS device name (`CON`, `PRN`, `AUX`, `NUL`,
  `COM1` to `COM9`, `LPT1` to `LPT9`, with or without an extension) gets a
  `_` at the start (`_COM1.txt`).
- ZMODEM with zstd (the specification is `docs/zmodem-zstd.md` in the
  D-Modem repository). The D-Modem BBS, GUI and app use this mode. The
  receiver sets `CANZSTD` (0x40) in ZF1 of its ZRINIT. The sender sets
  `ZTZSTD` (8) in ZF2 of the ZFILE for each file that it compresses. Then
  the sender sends the file as independent zstd frames, one frame for each
  chunk of 64 KB. After a ZRPOS, the chunk is half as large (minimum 1 KB).
  After an ACK, the chunk is two times as large (maximum 64 KB). The
  receiver writes only complete frames. All positions are file offsets,
  thus ZRPOS and crash recovery operate as without zstd. The sender does
  not compress a file of 0 bytes, a file with a compressed extension (for
  example `.zip`, `.gz` or `.jpg`), or a file whose first 64 KB do not
  become 5% smaller. When the other side does not use this mode, the
  transfer is normal ZMODEM. To stop zstd, set `dmc_xfer_options.no_zstd`
  (in the app: Transfer, ZMODEM Compression (zstd)).
  `dmc_xfer_zstd` tells if the file now goes with zstd. The zstd encoder
  and decoder are in `core/src/zstd_codec.c`. They are a C port of the
  codec of the D-Modem app (`Zstd.kt`), and they do not use libzstd.
- YMODEM, XMODEM and XMODEM-1K.
- YMODEM-G: the receiver asks with G. The sender sends the blocks and does
  not wait for an ACK. Use it only on a line that corrects its errors (V.42).
  An error stops the transfer, because a block cannot come again. The
  sender does plain YMODEM when the receiver asks with C (lrzsz's `rb`).
  lrzsz's `sb` sends no empty block 0 at the end in YMODEM-G, thus the
  receiver ends the batch when no block 0 comes after a file.
- Kermit: long packets, block checks 1 to 3, attribute packets,
  repeat counts and 8-bit prefixes.
- Intel HEX and Motorola S-records: the app sends a file of records as it
  is, and it encodes other files as records. When it receives, it decodes
  the records to a binary image.
- Plain text: the app sends the bytes of the file as they are. With
  `line_delay_ms` and `char_delay_ms`, the app waits after each line end
  and after each character (as the ASCII Setup of HyperTerminal). When it
  receives, it keeps the text until the line is quiet. A cancel keeps the
  text that came.

`dmc_xfer_skip` skips the file that the app receives now. ZMODEM sends
ZSKIP. Kermit puts X in the ACK of a data packet, and the sender ends the
file with Z and D. The progress dialog has a Skip file button for these
two protocols.

Each transfer runs on its thread (CreateThread on Windows, pthreads on
other systems). The thread and the app use two queues with a lock:

1. The app gives the bytes from the line to `dmc_xfer_feed`.
2. The app gets the bytes for the line from `dmc_xfer_output`. The app
   gets only as much as the line can send now. The queue holds 32 KB
   maximum, thus the thread waits when the line is slow.
3. The notify function of `dmc_xfer_set_notify` tells the app when there
   are bytes to send. The app posts `WM_APP_XFER` to the window.
4. `dmc_xfer_get_status` gives the file, the bytes, the size, the retries
   and the result.

The protocol code reads files only through `xfer_src_read`, and writes
files only through `xfer_dst_write`. The positions in the protocols are
file offsets. When a transfer fails or you cancel it, the app deletes the
part of the file that it received (but not for plain text).
`dmc_xfer_cancel` sends the cancel sequence of the protocol: 10 CAN and
10 BS for ZMODEM, an E packet for Kermit.

`dmc_xfer_detect` finds the start of a transfer in the received data: the
ZRQINIT of sz, the ZRINIT of rz, and the Send-Init of kermit -s. When
Automatic Receive is on, the app starts a receive, or it opens the Send
File dialog for rz.

The app (`windows/src/xfer.cpp`) has these parts:

- The Transfer menu: Send File, Receive File, Automatic Receive and
  Cancel Transfer. The Terminal page also has Send and Receive buttons.
- The Send File and Receive File dialogs, and a progress dialog as in
  HyperTerminal. The progress dialog shows the file, the protocol, the
  retries, the throughput, the time and the bytes.
- The transfer uses the line of the page that you see: the modem on the
  Terminal page, or the login on the Remote page (`struct XferLine`).
- `dmodem.ini` keeps the folder, the protocols and Automatic Receive in
  the `[transfer]` section. The default folder is `Received` in the data
  folder of the app.

`core/test/xfer_test.c` tests each protocol on a clean line and on a line
with noise. It also does a test with `sz` and `rz` (lrzsz) and with
C-Kermit on a pty, when they are installed. Set `DMODEM_XFER_INTEROP=1` to
make these tests mandatory.

## How the app starts dmodemd

The app starts dmodemd with `CreateProcess`. The DTE of dmodemd is a TCP
socket (`--tcp 127.0.0.1:port`). The app keeps its settings in
`dmodem.ini`: `%APPDATA%\D-Modem\dmodem.ini` on Windows,
`~/.config/D-Modem/dmodem.ini` on Linux and
`~/Library/Application Support/D-Modem/dmodem.ini` on macOS.

On Windows 2000 and later, `dmodem.ini` keeps the SIP password protected
with DPAPI (`CryptProtectData`, for the current user), as hex in the key
`sip-password-protected`. Other users cannot read it, and the file does
not open on another computer: then you must type the password again. The
first start of this version moves a plain `sip-password` of an older
version to `sip-password-protected` and removes the plain key. Windows 95,
98, ME and NT 4.0 have no DPAPI, and the app on Linux and macOS has none:
there `dmodem.ini` keeps the password in plain text in `sip-password`.

The app gives the SIP account to dmodemd in its environment (`SIP_LOGIN`,
`SIP_T38`, `SIP_V152`, `SIP_V150`, `SIP_SRTP`, `SIP_ACCEPT_FROM`). It gives
the country, the USB modem and the debug level as flags.

**Hosts that can call** in the Line Settings dialog is `SIP_ACCEPT_FROM`
(`accept-from` in `dmodem.ini`). With an account, the modem accepts calls
only from the registrar of the account. Some providers send calls from
other hosts. For such a provider, type the hosts: addresses
(`192.0.2.10`), networks (`198.51.100.0/24`) or host names, separated by
commas or spaces. `any` accepts calls from all hosts. Without an account,
the modem accepts calls from all hosts, unless you type hosts. The app
gives the same setting to the built-in modem (`sip_accept_from`).

The app can also use a modem that already runs: a TCP address or a COM
port. On Linux and macOS, it can also be a device path (`/dev/ttyUSB0`,
`/dev/cu.usbmodem1`), or a COM port name that the layer changes to a
device (refer to "The Windows app on Linux and macOS", below).

The app does not start dmodemd by default. It runs the modem in a thread
(`libdmodem_embed`), and its DTE is a socket. Refer to
[The built-in modem](embedded-modem.md).

## Hardware modems: the MultiTech MT9234MU

The COM port line can also open a hardware modem. The app sends AT commands
to it and read its result codes, as they do with dmodemd. The Settings page
needs `AT!M`, thus it operates only with dmodemd.

The MultiTech MultiMobile MT9234MU (USB 06E0:F114) and the MT9234ZBA-USB
(06E0:F115, 06E0:0319) are V.92 data and fax modems. They have a TI TUSB3410
USB UART. The TUSB3410 has no firmware of its own. The host downloads the
firmware into the chip each time you connect the modem.

| | Linux | macOS | Windows |
| --- | --- | --- | --- |
| Driver | `ti_usb_3410_5052` (in the kernel) | we do not know a driver for the MT9234MU. The CDC-ACM models (MT9234MU-CDC) use the driver of the system | the driver of MultiTech |
| Firmware | `mts_mt9234mu.fw` in `/lib/firmware` | not applicable | the driver of MultiTech has it |
| The port | `/dev/ttyUSB0` | `/dev/cu.usbmodem*` (CDC-ACM models) | a COM port |

Linux does not include `mts_mt9234mu.fw` after June 2026. MultiTech gave no
license that lets other persons distribute it, thus linux-firmware removed
it. This repository includes the file, with a notice
(`firmware/README.md`). The AGPL-3.0 license does not apply to it.
`cmake --install` puts it in `share/dmodem-gui/firmware`, and
`-DDMODEM_GUI_INSTALL_FIRMWARE=ON` also puts it in `/lib/firmware`. Else,
copy it to `/lib/firmware` (for the MT9234ZBA-USB, as `mts_mt9234zba.fw`),
then disconnect the modem and connect it again.

### Look for a modem

The Line Settings dialog finds the modem (`windows/src/ports.cpp`). When
the dialog opens, it searches the ports. If it finds a modem on a port
that is not selected, it shows the modem below the settings of the serial
port. Click **Look for a modem** to search again. If the app finds a
modem, it selects "A modem on a serial port", the port of the modem and
hardware flow control (RTS/CTS). The modem uses `&K3` from the factory.
The Port box lists all the ports that the app found, with the modems
first. When you select a port, the dialog shows what is on it.

| | Where the app looks | What is a modem |
| --- | --- | --- |
| Windows | The modems that Windows knows: the Modem class in the registry (`AttachedTo`, and `FriendlyName` or `DriverDesc`), for Windows 95, 98 and ME and for NT. The MultiTech modems in `Enum\USB` (NT). The ports of `HARDWARE\DEVICEMAP\SERIALCOMM`. If that key has no ports, the app tries `COM1` to `COM16` | An installed modem, or a MultiTech MT9234MU or MT9234ZBA-USB |
| Linux | `/sys/class/tty`: each `ttyUSB` and `ttyACM`, with the maker and the product of its USB device | A MultiTech MT9234MU or MT9234ZBA-USB, or a USB device whose name has "modem" in it |
| macOS | Each `/dev/cu.*` device, but not the Bluetooth devices | A `cu.usbmodem` device (CDC-ACM, for example the MT9234MU-CDC) |

On Linux, if a MultiTech modem is connected but has no port, the dialog
tells you why. With no firmware (one USB configuration, the boot ROM of
the TUSB3410), it shows the command that copies the file. If the
firmware is there, it tells you to load the `ti_usb_3410_5052` driver.

Set the country of the line with `AT%T19,0,<code>` and `AT&F&W` in the
"Commands when the modem opens" field one time, or in the Terminal page.
`AT%T19,0,34` is the default (North America and Europe).

`ATI11` on these modems (and on other Agere modems) shows its report on two
pages. After each page, the modem waits for a key ("Press any key"). The
library sends a space when a command of the app gets this prompt, thus the
Call Stats page gets the full report. It does this for 8 pages at most. In
the Terminal page, you push the key.

We did not test this yet with a real MT9234MU.

## Remote logins

The Remote page logs in to a server, next to the modem, in a separate
terminal. Telnet and rlogin are a TCP connection that the app makes with
Winsock. The app uses `dmc_net` of libdmodemctl for the protocol (sans-I/O,
as the session). SSH is libdmodemssh (`ssh/`), the client of D-Modem on
libssh 0.11. The Android and iOS apps use the same engine. Thus SSH is the
same on all platforms, and you do not need to install anything:

- One thread for each connection calls `dmc_ssh_poll()` and gives each event
  to the thread of the UI. The UI sends typed text, the window size and the
  answers directly to the connection (it locks).
- The app checks the key of the host against `known_hosts` of OpenSSH. If
  the key is known, the login continues. If the key is new, the app shows it
  (its SHA256 fingerprint) and adds it if the user accepts it. If the key
  changed, the app refuses it with a warning.
- The login uses the order of OpenSSH: first the agent and the keys of
  `~/.ssh`, then keyboard-interactive or a password (three tries), in the
  dialogs of the app. The app reads `~/.ssh/config` (host aliases, users,
  ports).
- Alternatively, you can select with Login... next to the server one of
  these: the keys of
  the agent only, or a key file. The key file can be in the format of
  OpenSSH, PEM or the `.ppk` of PuTTY (versions 2 and 3). `ssh/src/ppk.c`
  reads `.ppk` files, with Argon2, the same with each libssh build. The app
  asks for the passphrase in its dialog. You can also import a `.ppk`. The
  app writes it to `.ssh` in the OpenSSH format with the same passphrase,
  and selects it.
- On Linux and macOS, the agent is the socket of an ssh-agent
  (`SSH_AUTH_SOCK`, or a socket that you give, as `IdentityAgent`). On
  Windows, it is the Pageant of PuTTY (the app asks it by WM_COPYDATA, as the
  tools of PuTTY do). If Pageant is not available, it is the agent of OpenSSH
  (`\\.\pipe\openssh-ssh-agent`), or a named pipe that you give.
  `ssh/src/agent.c` connects libssh to those two agents with a pair of
  loopback sockets and a thread.
- Ed25519, ECDSA and RSA keys. A shell on a pty with TERM `xterm-256color`.
  The app sends the size of the pty when it changes. The engine also has
  commands, direct channels (`-L`, `-D`), remote listens (`-R`), agent
  channels (`-A`), and it can make keys or encrypt them again. The mobile
  apps use these functions.

If the system has libssh 0.11 or later (Linux), libssh and mbedTLS come from
the system. If not, the build makes them from their release tarballs, and
checks them by hash (`ssh/cmake/BundledLibssh.cmake`). The configure step
downloads the tarballs. If a download fails, it tries again up to four
times. If `DMODEM_DOWNLOAD_CACHE` names a directory that has the tarballs,
the configure step uses them and does not download. This always occurs on
Windows and macOS. A build with no libssh (`-DDMODEM_GUI_SSH=OFF`) runs the
`ssh.exe` of Windows (Windows 10 1809 and later) in a pseudo console, if it
finds it.

The Windows 95 build also has libssh. libssh and mbedTLS use some functions
that Windows 95 does not have. Thus the build changes them as follows
(`ssh/cmake/PatchMbedtls.cmake` and `PatchLibssh.cmake`, only for targets
before Windows Vista):

| Function | Windows that have it | In the Windows 95 build |
| --- | --- | --- |
| `BCryptGenRandom` (mbedTLS, the random numbers) | Vista and later | `CryptGenRandom` of CryptoAPI, found at run time. CryptoAPI is in Windows 95 OSR2, 98, NT 4.0 and later, and Internet Explorer 3 and later installs it. If CryptoAPI is not there, SSH cannot connect. The other pages operate |
| `SHGetSpecialFolderPathA` (libssh, the home folder) | 98, 2000, and 95 and NT 4.0 with the shell of Internet Explorer 4 | found at run time, else `USERPROFILE` |
| `if_nametoindex` (libssh, IPv6 link-local addresses) | Vista and later | found at run time, else no interface names |
| `WSAStringToAddressA` (libssh, the address check) | 98, and 95 with Winsock 2 | found at run time, else IPv4 with `inet_addr` of Winsock 1.1 |
| `gai_strerrorA` of mingw-w64 (it calls `FormatMessageW`) | NT | `ssh/src/gai_strerror.c`, with `FormatMessageA` |

Thus the app imports only DLLs that each Windows 95 has, as before. libssh
uses Winsock 1.1 (`wsock32`) for its sockets. `getaddrinfo` is the
`WspiapiGetAddrInfo` of mingw-w64, which uses `gethostbyname` if Winsock 2
is not there.

| | How the app does it |
| --- | --- |
| Telnet and rlogin | Winsock 1.1, `WSAAsyncSelect` (FD_OOB for rlogin), on all Windows versions from 95 |
| SSH | libdmodemssh on a thread, posted events (`WM_APP_SSH`), the `.ssh` of the profile |
| Kept in | `dmodem.ini`, `[remote]` |

The TERM of SSH and the terminal of rlogin come from the type of terminal
(`xterm-256color`, `vt220`, `ansi`, `petscii` ...). The TERMINAL-TYPE of
Telnet is a separate value
(`XTERM-256COLOR`, `DEC-VT220`, `ANSI` ...: `dmc_vt_profile_term`,
`dmc_vt_profile_telnet`).

Telnet tells the server the terminal type and the window size (NAWS). It
sends a typed CR as CR NUL. rlogin sends the user as the local name and as
the remote name. Some servers accept only a client port below 1024 (classic
BSD `rlogind`). These servers do not accept an unprivileged app, but BBSes
and most rlogin services accept it. Backspace sends DEL, as a host expects
(the console of the modem sends BS).

## Voice calls and the answering machine

Voice uses the V.253 voice mode of dmodemd: `AT+FCLASS=8`, `AT+VSM=4` (G.711
μ-law at 8 kHz), then `ATD` or `AT+VLS=1`, and `AT+VTR` for the full-duplex
stream. libdmodemctl does all of this work. It does the DLE framing and its
events (hangup, busy, dial tone, digits, caller ID), μ-law, the pacing of
the stream by the clock that the app gives to `dmc_poll`, DTMF, and the
answering machine. The app only moves 8 kHz 16-bit samples between the
library and the sound card (`dmc_voice_read`, `dmc_voice_write`):

| | How the app does it |
| --- | --- |
| Sound | `waveOut` and `waveIn` with window callbacks (Windows 95 has them). On Linux and macOS, the layer supplies them |
| Settings | `dmodem.ini`, `[voice]` |
| Messages | `Voicemail` in the settings folder (for example `%APPDATA%\D-Modem\Voicemail`), or next to the exe |
| Greeting files beyond the library's | the ACM codecs: MP3 and compressed WAVs (GSM 6.10 and the other installed codecs) |

The answering machine is disabled until you enable it. When it is enabled,
it answers after the selected number of rings (4 by default). It plays the
greeting (or no greeting) and a beep. Then it records until one of these
conditions occurs: the caller hangs up, 7 s of silence, or 2 minutes. Each
message is a WAV file. Its name is its time and the number of the caller.
The app deletes a message that is shorter than one second.

You can record a greeting from the microphone, or select a sound file. The
app converts the file to 8 kHz mono. The library itself reads WAV (8 to
32-bit PCM, floats, A-law, μ-law, IMA and Microsoft ADPCM), AIFF and AIFF-C,
and Sun/NeXT `.au` (`dmc_audio_decode`). The app gives all other files to
the ACM codecs, as the table shows. Pick Up changes a message
into a call while the caller leaves it. Listen plays the message while the
caller leaves it. Messages stay on this computer.

## Windows 95 and later

The Windows app is plain Win32 in C++98. Thus one binary runs from
Windows 95 to Windows 11:

- ANSI APIs. The app converts the UTF-8 from the library with its own code
  (9x has no `CP_UTF8`). The terminal draws with `ExtTextOutW`, which 9x has.
- The Windows 95 common controls (tabs, list views, the status bar),
  Winsock 1.1 (`wsock32`, `WSAAsyncSelect`) and the 4.0 `OPENFILENAME`.
- No `SetHandleInformation` (NT only). The app uses `DuplicateHandle` to
  make the pipe from dmodemd non-inheritable.
- clang-retro builds the app (`cmake/clang-retro.cmake`, a CMake toolchain
  file), as CI does. Its toolchain package comes from the
  `clang-retro/toolchain/.github/actions/setup-toolchain` action, or from
  `packaging/get-toolchain.sh` in that repository. `CLANG_RETRO` is the
  directory of the package. `CLANG_RETRO_CONFIG` is the `--config` file:
  - `win32-picolibc` (the default): Windows 95, 98, ME, NT 4.0 and later.
    picolibc is the C library, and it is linked into the app. Thus the app
    needs no `msvcrt.dll`, which some installations of Windows 95 do not
    have. This build has libssh too (see "Remote logins", above).
  - `win7`: Windows 7 and later. This is the minimum Windows version of
    dmodemd too.
- CI examines the imports of the Windows 95 build with `check-imports.py`
  of clang-retro, for Windows 9x and for NT 4.0. The build fails if the app
  uses a function that these versions do not have. CI also runs the tests
  of the two builds in Wine.
- picolibc has no `_snprintf`, `_stricmp` or `_strnicmp`. `app.h` gives
  these names to `snprintf`, `strcasecmp` and `strncasecmp`.
- MinGW and MSVC also build the same code with CMake.

The app has the modem built in on each Windows (refer to
[The built-in modem](embedded-modem.md)). It can also use a COM port, or
connect to a dmodemd on another machine through TCP.

## The Windows app on Linux and macOS

The Windows app also builds for Linux and macOS. clang-retro MFC has a
portable Win32 layer (`port/`, `libwinport.a`). The layer supplies the
Win32 API on X11, Wayland and Cocoa: windows and controls, Winsock,
files, COM ports, processes and pipes, and sound (`waveOut`, `waveIn`
and ACM). The app links with this layer and not with Windows. Its source
code is the same as on Windows.

- Use `-DDMODEM_GUI_WINPORT=ON` and set `CLANG_RETRO_MFC` to a checkout of
  clang-retro MFC. Use clang. `winport/CMakeLists.txt` builds
  `libwinport.a` with the Makefile of MFC. It converts `app.rc` to C++
  with `port/tools/res2cpp.py` (this needs `llvm-rc`). The app is
  `winport/dmodem-win32` in the build directory. On macOS and on Mac OS
  X 10.4, the app is the application bundle `winport/D-Modem.app`, with
  the program `Contents/MacOS/D-Modem`. `windows/sources.cmake` is the
  list of sources for the two builds.
- `DMODEM_WINPORT` is defined for this build. The app uses it in these
  locations only:
  - The settings file is in the `CSIDL_APPDATA` folder of the layer
    (`~/.config/D-Modem` on Linux, `~/Library/Application Support/D-Modem`
    on macOS). On Windows, the app uses `APPDATA`, because Windows 95 has
    no `SHGetFolderPath`.
  - The line is dmodemd by default. The layer tells the app that Windows
    is version 5, and on Windows the app then uses a COM port by default.
  - dmodemd is `dmodemd` next to the app, or else on the `PATH`. The app
    starts dmodemd only when the built-in modem is off (`builtin=0`).
    The macOS bundle has `dmodemd` in `Contents/MacOS`, next to the app
    (`DMODEM_GUI_BUNDLE_DMODEMD`).
- With the D-Modem submodule, the app has the built-in modem
  (`DMODEM_GUI_EMBED`), as the Windows app on Windows has it. The layer's
  `SOCKET` is a POSIX file descriptor, so `WSAAsyncSelect` works with the
  socket that `libdmodem_embed` gives. The data file of the line is
  `dmodem0.data` in the settings folder.
  - SSH uses `~/.ssh` and `/` in paths, because libssh uses POSIX paths
    on these systems.
- The layer changes a COM port name to a device. On Linux, `COM1` is
  `/dev/ttyS0`. On macOS, `COM1` is the first `/dev/cu.*` device (in
  alphabetical order, with no Bluetooth devices). To use another device,
  set the environment variable `WINPORT_COMn`. For example, with
  `WINPORT_COM5=/dev/ttyUSB0`, `COM5` is `/dev/ttyUSB0`.
- CI builds the app on Linux, on macOS for arm64 and x86_64, and on Linux for Mac OS X 10.4 (PowerPC and i386, `cmake/macosx-legacy.cmake`) and for Mac OS 9 (PowerPC, `cmake/macos9.cmake`). On Linux, `winport/test/smoke.sh`
  starts the app in Xvfb three times: with a TCP line, with a dmodemd
  that the app starts (`winport/test/dmodemd`, a test dmodemd), and with
  the built-in modem on a SIP line with no account. For the first two,
  the test makes sure that the app stays up and sends AT commands to a
  test modem. For the third, the test makes sure that the app stays up
  and that the built-in modem writes its data file. On Linux and macOS,
  CI also makes sure that the built-in modem is in the app.
