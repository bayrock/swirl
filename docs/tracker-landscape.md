# Why Swirl exists: the tracker landscape (2026-12-06)

The open-source Entropia Universe trackers were compared before writing Swirl. None was both maintained and ready for Linux, and none had been updated for the Unreal client, so building a new one was simpler than forking.

| Tool | Stack | License | State | Linux |
|---|---|---|---|---|
| [Orion](https://github.com/Nepherius/orion) | Tauri, Rust, React | MIT | v1.3.3, quiet since 2026-07 | Yes |
| [entropiaorme](https://github.com/entropiaorme/entropiaorme) | Tauri, Rust, Svelte | MIT | Source snapshots only, no builds | Experimental |
| [Entropia Tally](https://github.com/EntropiaTally/entropia-tally-app) | Electron, Go parser | MIT | Abandoned (2022) | Yes |
| [LootNanny](https://github.com/euloggeradmin/LootNanny) (open source) | Python, PyQt5 | MIT | Abandoned (2023), Windows-only | No |
| LootNanny 2.0 | Closed source | Proprietary | Active | No |
| [Entropia Central Tracker](https://www.entropiacentral.com/tracker) | Microsoft Store | Proprietary | Active | No |
| [Entropia Nexus](https://entropianexus.com) client | Python | Source-available, no derivatives | Active | Partly |
| [PEDisplay](https://pedisplay.com) | Web, Chrome | Not published | Active | In Chromium |

## What Swirl takes from them

- **The list of log line formats,** checked against the MIT parsers of Orion, entropiaorme and Tally.
- **The spoofing defence:** only `[System] []` and `[Globals] []` lines count.
- **Replay-test fixtures,** the approach entropiaorme uses.
- **Planned data sources:**
  - Entropia Nexus API (`api.entropianexus.com`: `/weapons`, `/weaponamplifiers`, `/medicaltools`, `/armorsets`, `/mobs`). Cost per shot = `Decay + AmmoBurn / 100` PEC.
  - Entropia Central API (`api.entropiacentral.com/weapons/{slug}`).
  - Neither has markup. Markup will come from pasted in-game market data plus manual overrides.

Swirl copies no code from the Entropia Nexus client, whose license forbids derivatives.

## Open question: the Unreal client's chat.log

On 2026-08-31 MindArk staff said the 19.10 chat rework "shouldn't break" trackers, and Classic logs kept their format. Nothing has been said about the Unreal Edition's log. After launch, check whether it writes `chat.log`, where, and in what line format, then add `src/patterns/unreal.json` if it differs.
