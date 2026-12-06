# Swirl

**A hunting tracker for Entropia Universe, made for Linux.**

Swirl watches the game's chat log while you hunt and tells you, live, whether you are making or losing PED. It shows:
- what you looted and what the hunt cost you;
- your return, both at TT value and with the markup your loot really sells for;
- which skills you gained and how fast;
- how this week is going against the loss limit you set yourself.

It runs beside the game under Proton, Wine or Lutris, takes its colors from your desktop theme, and keeps everything on your own machine.

![Swirl tracking a made-up two-hour hunt](docs/screenshot.png)

*Every screenshot here uses made-up sample data, not a real avatar.*

## Why another tracker?

The trackers players used for years are either Windows-only, closed source, or no longer maintained, and none of them had been checked against the new Unreal Edition client. Swirl is a small native app that starts instantly, is easy to read mid-fight, and is MIT licensed, so anyone can check how the numbers are worked out. [docs/tracker-landscape.md](docs/tracker-landscape.md) has the full comparison.

## What you get

- **The live session:** return and net (at TT and with markup), cost per hour, hit and crit rate, damage per PEC, and a return-per-kill chart with the break-even line. Below it are your loot per item, your skill gains, and the globals feed, with your own globals picked out.
- **Real costs, without the arithmetic:** pick your weapon, amplifier and healing tool by name. Swirl looks up their decay and ammo burn on [Entropia Nexus](https://entropianexus.com) and works out the cost of every shot and heal.
- **Markup that counts:** type in what your loot sells for, or paste a whole price list. Items you haven't priced count at TT, so your return can only come out too low, never too high.
- **History:** every hunt you have stopped, with totals across all of them. Click one to open it again.
- **Skills over time:** gains per skill for this week and the last 30 days, with a bar for each day.
- **A weekly stop-loss:** set the most you are willing to lose in a week. Swirl shows how close you are and turns red when you reach it.
- **An overlay over the game:** the numbers that matter mid-fight in a corner of the screen. It sits above a fullscreen game, lets your clicks through, and gets out of the way when you switch to Swirl.
- **Mission payouts kept separate:** Universal Ammo from missions is counted as income, not loot, so it doesn't make a hunt look better than it was.
- **Protection from fake globals:** loot lines other players type into chat are ignored. Only the game's own System and Globals lines count.

<p align="center"><img src="docs/screenshot-overlay.png" alt="The overlay" width="300"></p>

Swirl follows your desktop's colors (Omarchy, or Noctalia on PyreOS) and changes with them when you switch themes:

![Swirl in six Omarchy themes](docs/themes.gif)

![Session history](docs/screenshot-history.png)

## Install

Swirl is a Qt 6 app. On Arch, or anything built on it (Omarchy, PyreOS, EndeavourOS, CachyOS…):

```sh
git clone https://github.com/bayrock/swirl.git
cd swirl
bin/install
```

`bin/install` builds a package with `makepkg` and installs it, so Swirl appears in your app launcher, and `swirl` works in a terminal.

**On other distributions,** install Qt 6 (base, declarative and wayland) and, for the overlay, `layer-shell-qt`. Then run `bin/build` and start `build/swirl`.

## Getting started

1. In the game, open **Options > HUD** and turn on **Main Chat Logging**.
2. Start Swirl. It searches for `chat.log` in your Steam (Proton) prefixes, including extra libraries and Flatpak Steam, in `~/.wine`, and in Lutris prefixes.
   If it can't find the log, press **S** and paste the path in.
3. Press **S** and enter your avatar name, so your own globals stand out.
4. In the same window, press **Download list**, then pick your weapon, amplifier and healing tool by name. Scopes, sights and enhancers aren't in the list yet: add their cost to the cost per shot by hand.
5. Press **Space** to start a session. Press it again when you stop hunting.

### Keys

| Key | Action |
|---|---|
| Space | Start or stop a session |
| 1 – 4 | Session, History, Skills, Markup |
| S | Settings: avatar, loadout, stop-loss, overlay, log file |
| O | Show or hide the overlay |
| R | Look for chat.log again |
| ? | Show every shortcut |
| Esc | Close a dialog, or leave a text field |
| Q | Quit |

## The overlay

Press **O**, or switch it on in Settings. Settings also sets its corner and how far it sits from the screen's edges, so you can keep it clear of the game's radar and your own bar.

It repeats what Swirl's window shows, so it hides while that window is in front. When you turn it on or move it, it shows for a moment so you can see where it went.

On Wayland the overlay is a layer-shell surface, which keeps it above fullscreen windows on Hyprland, niri, Sway and KDE. Without `layer-shell-qt` it is an ordinary always-on-top window, and some compositors put a fullscreen game in front of it.

## Pricing your loot

Open the Markup tab (**4**). Items from your current hunt are listed first; type a percent of TT (`104.5`) or, for single items like guns, the PED above TT (`+12.50`).

To enter many at once, paste a list into the box on the right, one item per line:

```
Animal Oil Residue 104.5%
Shrapnel 101
Looted Gun (L) +12.50
```

Your history is always worked out with your latest prices, so old and new hunts are valued the same way.

## Command line

Every view also exists as a command, with no window needed. That's handy for scripts, or for checking an old log:

```sh
swirl replay chat.log --weapon "ArMatrix LR-40, FEN Edition (L)" --amp "Mayhem L-Amplifier Beta (L)"
swirl replay chat.log --cps 6.605 --cph 2.5    # or give cost per shot and per heal in PEC
swirl replay chat.log --json --events           # everything, machine-readable
swirl tail                                      # print events live as the game writes them
swirl locate                                    # list the chat.log files Swirl can find
swirl gear update                               # download the item lists from Entropia Nexus
swirl gear lr-40 fen                            # look up an item and its cost per use
swirl markup set "Animal Oil Residue" 104.5%
swirl markup import prices.txt                  # one "item value" per line; - reads stdin
swirl history                                   # your saved sessions, with markup applied
swirl unmatched chat.log                        # lines Swirl doesn't recognise, grouped by shape
swirl open chat.log                             # show a saved log in the window
```

## Your data

Everything stays on your computer:
- sessions, events and prices in `~/.local/share/swirl/swirl.db` (SQLite);
- settings in `~/.config/swirl/`;
- the item list in `~/.cache/swirl/gear.json`.

Swirl only goes online when you press **Download list**, to fetch item data from the public Entropia Nexus API.

## The Unreal Edition and new log formats

What each log line means lives in a data file, not in code: `src/patterns/classic.json` holds one regular expression per kind of event. Swirl also loads any `*.json` in `~/.config/swirl/patterns/` and tries those first. A new client or another game language can therefore be supported without rebuilding, and logs from both clients are read side by side.

If the Unreal Edition (December 2026) logs differently, Swirl says so in its window, and the fix is a new pattern file:
1. Hunt for a few minutes in the Unreal client with chat logging on.
2. Run `swirl unmatched <its chat.log>`. It lists the lines Swirl doesn't recognise, most common first.
3. Copy `classic.json` to `~/.config/swirl/patterns/unreal.json` and change the patterns whose wording changed.
4. Check the result with `swirl replay <log> --patterns unreal.json`.

If you write one, please open a pull request so everyone gets it.

## Known limits

- **Heal-over-time chips:** Swirl charges one heal for every "You healed yourself" line. If a Restoration chip logs each tick as a separate line, your heal costs will come out too high. Compare one session against the game and lower the cost per heal if they do.
- **Markup is manual:** no public source publishes it, so it only knows what you tell it.
- **Scopes, sights and enhancers** aren't in the gear picker yet.

## Roadmap

- A pattern file for the Unreal client, once its log has been seen.
- Codex progress per mob.
- Scopes, sights and enhancers in the gear picker.
- CSV export.
- An AUR package.

## Building and contributing

```sh
bin/build                       # qmake6 + make into build/swirl
bin/test                        # the Qt Test suite, offscreen
tools/make-demo-log demo.log    # a made-up hunt, to try Swirl without the game
```

The code is C++17 with a Qt Quick interface, kept in `src/`, and the tests replay sample logs in `tests/fixtures/`. Bug reports that include the log lines that went wrong are the most useful kind; remove other players' names first if you like.

## Credits

Swirl is MIT licensed, © 2026 shojo.me.
- Theme following and translation come from Omacut and Monologue (MIT, David Heinemeier Hansson).
- The list of log formats was checked against the open trackers Orion, entropiaorme and Entropia Tally, all MIT.
- Item data comes from the public [Entropia Nexus](https://entropianexus.com) API; no Nexus code is used.

Entropia Universe is a trademark of MindArk PE AB. Swirl is a fan-made tool and is not affiliated with or endorsed by MindArk.
