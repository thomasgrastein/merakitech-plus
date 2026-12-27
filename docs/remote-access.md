# Remote access: telnet only when you open it

**While Meraki+ runs, the display's root telnet server is closed.** You open it from the screen, under *SYSTEM ›
REMOTE ACCESS*, for 15 minutes when you need it: to install, update or revert from a computer.

**Status:** implemented and covered by the self-test, the launcher tests and the installer tests. **Not yet run on a
machine.** The firmware facts below come from a read-only look at a running display (Gen 1, display build 1.1.1-70).

## 1. What the firmware does

- The display runs a **root shell on TCP port 23 with no password**. It is started twice at every boot:
  - `/etc/init.d/rcS` runs `telnetd -l sh`.
  - The last line of `/etc/profile` runs `busybox telnetd` in the background. That file is read by the shell that init
    keeps on the serial console, the same shell that starts `/customer/demo.sh`. This second copy fails while port 23 is
    already taken.
- **Nothing starts it again** once it stops. The only process init respawns is the console shell.
- **Port 23 is the display's only listening socket.** There are no other TCP or UDP services.
- **There is no firewall.** The kernel has no netfilter, so a port cannot be blocked on the display itself.
- **The root file system is a ramfs**, unpacked from flash at every boot. Nothing written to `/etc` survives a power
  cycle. Changing the boot scripts would mean rewriting the vendor's flash image, which this project does not do.

So the hole cannot be closed for good. A program that runs after boot can only stop the server and keep it stopped.

## 2. What Meraki+ does

| When | What happens |
|---|---|
| **Meraki+ starts** | Once a second it looks for `telnetd` processes it did not start itself and stops them (SIGTERM). **It never stops one while a session is connected** to port 23. The installer that has just started Meraki+ is usually still connected; its telnet closes as soon as it disconnects. |
| **Slot-B boot (`--persist`)** | Meraki+ brings up Wi-Fi itself in this case, and its first check runs before Wi-Fi is up. Port 23 is closed before the display is on the network. |
| **OPEN** (*SYSTEM › REMOTE ACCESS*) | Meraki+ starts its own `telnetd` (the same busybox server and shell as the vendor's) for **15 minutes**. It closes the server at the deadline. If a session is connected then, the window is extended a minute at a time, up to **1 hour** after OPEN. |
| **The installer finishes** | `tools/merakiplus.py install` leaves `/tmp/merakiplus_remote.close` behind. Meraki+ closes the window as soon as no session is connected. |
| **CLOSE NOW** | Every telnet server is stopped at once, including any session in progress. |
| **A new release starts, or Meraki+ is restarted** | The window is kept in `/tmp/merakiplus_remote`: the pid, the deadline and the 1-hour cap. An update that reloads into a new release, or a restart by the watchdog, keeps an open window open and a closed one closed. |
| **Meraki+ stops being the UI** | On *SWITCH TO ORIGINAL NOW*, on *REMOVE MERAKI+*, in run.sh mode, or on the watchdog's `kill -TERM`, Meraki+ starts the vendor's `telnetd -l sh` if none is running. The launcher does the same before it falls back to the stock UI. |
| **Read-only mode, a test root, or `MERAKIPLUS_NOREMOTE=1`** | Telnet is left alone. The row reads *AS STOCK* and cannot be opened. |

Remote access only sends signals to processes whose command line is `telnetd …` or `busybox telnetd …`. (The only other
signal Meraki+ sends is a SIGTERM to its own gesture switcher in *REMOVE MERAKI+*.) Each event is written
to the network log (`/tmp/merakiplus_net.log`) as a line starting with `REMOTE`.

### 2.1 The screen

*SYSTEM › REMOTE ACCESS* is the last row of SYSTEM, below CLEANING. Its value is *CLOSED*, *OPEN 12 MIN* (amber),
*IN USE* (amber) or *AS STOCK*.

| State | Screen | Buttons |
|---|---|---|
| **Closed** | *CLOSED* · *NO ONE CAN CONNECT FROM THE NETWORK* · *FOR THE INSTALLER ON A COMPUTER* | BACK · **OPEN** |
| **Open** | *OPEN* (amber) · *CLOSES IN 14:32*, or *1 CONNECTED · 14:32 LEFT* · *ANYONE ON YOUR NETWORK HAS FULL ACCESS* | BACK · **CLOSE NOW** |
| **In use** | *OPEN* (amber) · *IN USE · CLOSES WHEN THE SESSION ENDS*. This is the vendor's telnet, still held by the session that installed Meraki+. | BACK · **CLOSE NOW** |
| **As stock** | *NOT MANAGED* · *READ-ONLY MODE · TELNET IS LEFT ALONE* | BACK |

OPEN shows the toast *REMOTE ACCESS OPEN · 15 MIN*. Every string exists in English and Danish.

### 2.2 The installer

- If port 23 refuses the connection, `install.sh` and `tools/merakiplus.py` say that Meraki+ is probably running with
  telnet closed. They then tell you to open *SYSTEM › REMOTE ACCESS* and try again. `--scan` says the same when it finds
  nothing.
- After an install (not a dry run), the installer asks Meraki+ to close the window once the installer has disconnected.
  It also prints a note saying so.
- `revert.sh` needs the window open, the same as an install. The reverted display then boots the stock UI, which opens
  telnet again.

## 3. What this protects, and what it does not

**It protects:** while Meraki+ is the UI, no one else on your network can get a root shell on the display. That
includes another device on the same Wi-Fi, a compromised phone, or a guest. It also covers the time after an install:
the installer's own session is the last one.

**It does not protect:**

- **The stock UI.** Whenever the stock UI runs, telnet is open, exactly as without Meraki+. That covers:
  - every boot without `--persist`, before you start Meraki+ with the gesture;
  - every boot after `./revert.sh`, *REMOVE MERAKI+*, *SWITCH TO ORIGINAL NOW* or *BOOT UI → STOCK*;
  - the launcher's fallback to the stock UI.

  The hole is closed **while Meraki+ runs**. With `--persist` that is all the time, apart from the first seconds of a
  boot, before Wi-Fi is up.
- **An open window.** For up to 15 minutes (an hour while a session is connected) after you tap OPEN, anyone on your
  network has the same access you do. The screen says so.
- **The vendor's OTA.** Updates are still unsigned ([Security and OTA](../README.md#security-and-ota)). An update that
  replaces Meraki+ brings the stock behaviour back.
- **The serial console.** Someone with the device opened up still has a root shell.
- **A Meraki+ that freezes without crashing.** Telnet stays closed, and the screen cannot open it. Up to v6.30 this was
  the one recovery case that got worse: with `--persist`, a Meraki+ that froze on every boot left no way in over the
  network. Since the hang watchdog, a freeze is turned into the case below: when the main loop has not run for 20 s
  (plus 5 s of grace), Meraki+ ends itself, the vendor watchdog starts the launcher again, and the launcher counts a
  failed start. A build that freezes at every start is therefore replaced after three starts by the previous release,
  and after three more by the stock UI, which opens telnet again — about a minute and a half per step, no power cycle
  needed. `/tmp/merakiplus_hang.log` gets one line each time. Not covered: a freeze that only happens after Meraki+
  has run healthy for a minute restarts Meraki+ each time but does not fall back (the screen and REMOTE ACCESS work in
  between), and a freeze inside the kernel that no signal can end. Unplugging the machine for 10 s still helps as
  before: without `--persist` the stock UI starts, and telnet is back.

  Crashes are not affected. A Meraki+ that exits or crashes is handled by the launcher (rollback, then the stock UI),
  and the stock UI opens telnet again.

The advice in the README still holds: put the machine on its own IoT network or VLAN, and do not allow inbound
connections from outside.

## 4. Tests

- **UI self-test, section *remote access*** (models the processes; nothing is spawned):
  - stopping the vendor's telnetd at start, and the second copy from `/etc/profile` that comes later;
  - a connected session is never cut;
  - the row, the view and OPEN;
  - the deadline, the 1-minute extensions and the 1-hour cap;
  - the installer's close request;
  - keeping the window across a reload;
  - CLOSE NOW and IN USE;
  - the restore at exit;
  - *AS STOCK*;
  - the layout in both languages.
- **Previews** 176–179: the row, closed, open, in use.
- **`tests/test_launcher.py`, section *remote access*:** the stock fallback starts `telnetd -l sh` only when none runs
  (`telnetd`, `busybox telnetd`, an unrelated `sh -c telnetd`). `--dry` starts nothing.
- **`tests/test_installer.py`, scenario `remote_access`:** the close request after an install, none after a dry run,
  and the message for a refused port.
- **`tests/test_hang.py`** (the hang watchdog, SIM build with `MERAKIPLUS_SIM_HANG_S`): a running loop is never ended;
  a short stall, a stall that ends inside the grace period and SIGSTOP → SIGCONT are survived; a stall for good ends
  the process with SIGALRM and writes the log line. What the launcher does with a build that is killed before it was
  healthy is `tests/launcher_watchdog.sh`, *hang*.

**Still to do on a machine:**

- port 23 closes after an install, once the installer disconnects;
- OPEN works, then closes at the deadline;
- a slot-B boot never shows port 23 open on Wi-Fi;
- *SWITCH TO ORIGINAL NOW* brings telnet back;
- the launcher's stock fallback brings telnet back.
