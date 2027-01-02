# The real game under Wine, without psycho.rez

The 1.0 files, the 1.13 files and Ringmaster in one folder start under Wine and reach the menus even without the 450 MB of data: `feed.py` runs
the game, reads from Wine's file trace what it couldn't find, and makes plain stand-ins (grey PCX pictures, fonts in the game's `.pcf` format).
About ten rounds from an empty folder to "Choose A User Profile". Levels don't load.

- `run.sh`: starts it (folder `/tmp/wp/drive_c/KPC`, Xvfb on :98). `T` seconds, `DBG` = WINEDEBUG. `drive.sh <s>`: also skips the movies with Escape.
- `art.py`: labelled stand-ins for every menu picture, so all pages can be read and worked with the arrow keys. `visit.sh <name> <keys...>`: starts the game with a known
  autoexec.cfg and profile (`AE`, `PF`; profile "Player"), presses the keys (`snapN` = picture), quits by the menu and shows which saved settings changed. Scratch paths in /tmp.
- For sound: PulseAudio with a null sink and `PULSE_SERVER`. Without it neither sound nor music starts, which hides what they do.
- `.pcf`: 0x51c bytes: picture name (256), widths (256 shorts), x positions (256 shorts), 4 unused, the see-through colour (3 ints), width of a space.
- `../heapguard`: every block of memory against a page that can't be touched.
