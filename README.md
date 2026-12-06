# Swirl

Swirl tracks your Entropia Universe hunts live from the game's own `chat.log`. While you play, it shows:
- what you looted and what it cost;
- your return, at TT value and with markup;
- your skill gains;
- how your week is going against the loss limit you set.

It is a native Qt app for Linux that runs beside the game under Proton, Wine or Lutris and follows your desktop's colors (Omarchy, or Noctalia on PyreOS).

![Swirl showing a made-up two-hour hunt](docs/screenshot.png)

## What it shows

- **Session:**
  - Return and net, at TT value and with markup.
  - Cost per hour; hit and crit rate; damage per PEC.
  - A return-per-kill chart with the break-even line.
  - Loot per item, skill and attribute gains, and globals as they happen, with yours highlighted.
  - Mission payouts (Universal Ammo) counted as income, not loot, so they don't flatter the hunt.
- **History:** every session you have stopped, with totals across all of them. Click a session to open it again.
- **Skills:** gains per skill and attribute for this week and the last 30 days, with a bar per day.
- **Markup:** what each looted item sells for above TT. Type it in, or paste a list.
- **Weekly stop-loss:** the header shows this week's net with markup (from Monday) against a limit you set, and turns red when the limit is reached.
- **Overlay:** a small readout of return, net and last loot that sits over a fullscreen game and lets clicks through to it.

Only System and Globals lines are counted. Loot lines that players type into chat to fake a global are ignored. Everything is kept in one local SQLite file, `~/.local/share/swirl/swirl.db`.

![Session history](docs/screenshot-history.png)

## Setup

1. In the game, open Options > HUD and turn on **Main Chat Logging**.
2. Start Swirl. It searches for `Documents/Entropia*/chat.log` in:
   - Steam (Proton), including extra libraries and Flatpak Steam;
   - `~/.wine`;
   - Lutris prefixes.
3. Press **S** and enter your avatar name.
4. Press **Download list** to fetch the weapon, amplifier and healing lists from [Entropia Nexus](https://entropianexus.com).
5. Pick your weapon, amp and heal by name. Swirl fills in cost per shot (decay + ammo burn ÷ 100) and cost per heal.
6. Add scopes, sights and enhancers to the cost per shot by hand.
7. Press **Space** to start a session, and Space again to stop it.

## Shortcuts

| Key | Action |
|---|---|
| Space | Start or stop a session |
| 1 – 4 | Session, History, Skills, Markup |
| S | Settings: loadout, stop-loss, overlay, log file |
| O | Show or hide the overlay |
| R | Look for chat.log again |
| ? | Show every shortcut |
| Esc | Close a dialog, or leave a text field |
| Q | Quit |

## Overlay

![The overlay](docs/screenshot-overlay.png)

On Wayland the overlay is a layer-shell surface on the overlay layer, which compositors put above fullscreen windows. It works on Hyprland, niri, Sway and KDE, needs the `layer-shell-qt` package, and never takes the keyboard.

In Settings, choose its corner and how far it sits from the screen's edges, so it clears the game's own HUD. The overlay repeats what Swirl's window shows, so it steps aside while that window is in front. When you turn it on or move it, it shows for a moment so you can see where it went.

## Command line

These commands need no window:

```sh
swirl replay chat.log --cps 6.605 --cph 2.5    # summarise a log
swirl replay chat.log --weapon "ArMatrix LR-40, FEN Edition (L)" --amp "Mayhem L-Amplifier Beta (L)"
swirl replay chat.log --json --events           # everything, machine-readable
swirl tail                                      # print events live as the game writes them
swirl locate                                    # list the chat.log files found
swirl gear update                               # download the item lists from Entropia Nexus
swirl gear lr-40 fen                            # find an item and its cost per use
swirl markup set "Animal Oil Residue" 104.5%    # or +12.50 for a single item
swirl markup import prices.txt                  # one "item value" per line; - reads stdin
swirl history                                   # saved sessions, with markup applied
swirl unmatched chat.log                        # lines Swirl doesn't count, grouped by shape
swirl open chat.log                             # show a saved log in the window
```

## Pattern files and new clients

What each log line means is data, not code. `src/patterns/classic.json` holds one regular expression per event, and is built in.

Swirl also loads every `*.json` in `~/.config/swirl/patterns/` and tries those first. A second client or another language can therefore be supported without rebuilding, and both clients' logs are read at once.

The Unreal Edition (December 2026) may write its log in a new format. To support it:
1. Hunt for a few minutes in the Unreal client with chat logging on.
2. Run `swirl unmatched <its chat.log>`. It lists the lines Swirl doesn't recognise, grouped by shape and most frequent first.
3. Copy `classic.json` to `~/.config/swirl/patterns/unreal.json` and change the `line` pattern and any rules whose wording changed.
4. Check the file with `swirl replay <log> --patterns unreal.json`.

If no line in a log matches any known format, Swirl says so in the window.

## Build

```sh
bin/build      # qmake6 + make into build/swirl
bin/test       # Qt Test suite, offscreen
bin/install    # makepkg -fsi: installs the app, its launcher entry and icon
tools/make-demo-log demo.log   # a made-up hunt to try it without the game
```

To build Swirl you need `qt6-base`, `qt6-declarative` and `qt6-wayland`. The overlay also needs `layer-shell-qt`; without it, Swirl falls back to an ordinary always-on-top window. The build is one plain PKGBUILD, so it builds the same on Omarchy, PyreOS or any Arch system.

## Known limits

- **Heal-over-time chips:** cost per heal is charged once for every "You healed yourself" line. If a Restoration chip logs each tick as its own line, heals will be counted too high. Check one real session and adjust the cost per heal if it is.
- **Markup:** markup isn't fetched from anywhere. No public source publishes it, so it comes from what you enter. An item without an entry counts at TT, which can only understate your return.

## Roadmap

- A pattern file for the Unreal client, once its log has been seen.
- Codex progress per mob.
- CSV export.

## Credits

Swirl's own code is MIT, © 2026 shojo.me.
- Theme following and the translator come from Omacut and Monologue (MIT, David Heinemeier Hansson).
- The list of log formats was checked against the open trackers Orion, entropiaorme and Entropia Tally, all MIT.
- Item data comes from the public [Entropia Nexus](https://entropianexus.com) API; no Nexus code is used.

Entropia Universe is a trademark of MindArk PE AB; Swirl is not affiliated with MindArk.
