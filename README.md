# Swirl

Swirl tracks your Entropia Universe hunts live, from the game's own `chat.log`. It shows what you looted, what it cost, your return and your skill gains, while you play. It is a native Qt app for Linux that runs beside the game under Proton, Wine or Lutris and follows your desktop's colors (Omarchy, or Noctalia on PyreOS).

![Swirl showing a made-up two-hour hunt](docs/screenshot.png)

## What it shows

- **Return and net:** TT loot against what the session cost, from your cost per shot and per heal.
- **Loot per item:** each item's share of the total, and loot per kill.
- **Hit and crit rate, and damage per PEC.**
- **Skills and attributes gained** this session.
- **Globals and HoFs** as they happen, with your own highlighted.
- **Return per kill chart,** with the break-even line.
- **Mission payouts kept separate:** Universal Ammo from a completed mission is income, not loot, so it doesn't flatter the hunt.
- **History:** every session and its events go to a local SQLite file, `~/.local/share/swirl/swirl.db`.

Only System and Globals lines are counted. Loot lines that players type into chat to fake a global are ignored.

## Setup

1. In the game, open Options > HUD and turn on **Main Chat Logging**.
2. Start Swirl. It searches Steam (Proton, including extra libraries and Flatpak Steam), `~/.wine` and Lutris prefixes for `Documents/Entropia*/chat.log`.
3. Press **S** and enter your avatar name, your **cost per shot** in PEC (weapon decay + attachment decay + ammo burn ÷ 100) and your cost per heal.
4. Press **Space** to start a session, and Space again to stop it.

## Shortcuts

| Key | Action |
|---|---|
| Space | Start or stop a session |
| S | Settings: costs, avatar, log file |
| R | Look for chat.log again |
| ? | Show every shortcut |
| Esc | Close a dialog |
| Q | Quit |

## Command line

These commands need no window:

```sh
swirl replay chat.log --cps 6.605 --cph 2.5   # summarise a log
swirl replay chat.log --json --events          # everything, machine-readable
swirl tail                                     # print events live as the game writes them
swirl locate                                   # list the chat.log files found
swirl replay chat.log --patterns unreal.json   # try another pattern file
swirl open chat.log                            # show a saved log in the window
```

## Pattern files

What each log line means is data, not code: `src/patterns/classic.json` holds one regular expression per event. The Unreal Edition (December 2026) may write a different log. Supporting it should only need a new pattern file, which you can test with `--patterns` before it is built in.

## Build

```sh
bin/build      # qmake6 + make into build/swirl
bin/test       # Qt Test suite, offscreen
bin/install    # makepkg -fsi: installs the app, its launcher entry and icon
tools/make-demo-log demo.log   # a made-up hunt to try it without the game
```

Swirl needs `qt6-base`, `qt6-declarative` and `qt6-wayland`. It is one plain PKGBUILD, so it builds the same on Omarchy, PyreOS or any Arch system.

## Roadmap

- Loadouts with decay and ammo filled in from the Entropia Nexus API, so you don't type in cost per shot.
- A markup ledger: paste in-game market prices and see return with markup next to TT.
- Session history and a skills-over-time view.
- Codex progress per mob.
- A small always-on-top overlay.
- CSV export.
- A pattern file for the Unreal client.

## Credits

Swirl's own code is MIT, © 2026 shojo.me. Theme following and the translator come from Omacut and Monologue (MIT, David Heinemeier Hansson). The list of log formats was checked against the open trackers Orion, entropiaorme and Entropia Tally, all MIT. Entropia Universe is a trademark of MindArk PE AB; Swirl is not affiliated with MindArk.
