# Save The Birds

**[Watch the gameplay promo](https://github.com/Whoudiny/save-the-birds/releases/tag/v1.0.0#gameplay-preview)**

**The birds deserve a second chance.**

A lightweight GTA VI story-mode mod that helps birds survive accidental collisions instead of instantly dying. A bird can crash, ragdoll, recover, and fly again — without changing its natural flight path.

**[Download the latest release](https://github.com/Whoudiny/save-the-birds/releases/latest)** · [Installation](#installation) · [Report a bug](https://github.com/Whoudiny/save-the-birds/issues/new/choose)

## What it does

- Replaces qualifying world/object collision deaths with native ragdoll reactions.
- Targets a 7.5-second recovery period before the bird gets up.
- Uses the existing health pool: each confirmed crash costs 30% of maximum health. Healthy birds generally get about three second chances.
- Reduces ordinary fall damage by 65% for birds using the stock small/medium animal damage rules.
- Uses the game's own bird classification, not a hard-coded list of species.

No flight-path changes, spawn menus, persistent tracking or required controls. Birds can still die from injuries and other damage.

## Installation

Requires **game build 1.0.2.1**, VODKA and a compatible VISE plugin loader (hook ABI 1.6+ with VFS loose-file overrides). Intended for story mode/offline play.

1. Close the game and runner. Download the release ZIP (not GitHub's automatic source archive), then extract it.
2. Run `Prepare-Local-Data.ps1` and enter the path to your game's `common.rpf` when prompted. It generates the required modified damage file from your local copy, without editing the archive.
3. Merge the ZIP's `plugins` and generated `mods` folders into your VODKA runner folder. If that damage file already belongs to another mod, stop rather than overwrite it.
4. Launch the game. Save The Birds activates automatically.

See the release README for exact paths, troubleshooting and uninstall instructions.

## Testing & feedback

Repeated ragdolls, recoveries and cumulative injuries were observed during in-game testing. Exact 7.5-second timing, moderate-fall survivability and every individual bird species have not yet been independently verified in-game. If you find a bird that dies unexpectedly or behaves oddly, [open an issue](https://github.com/Whoudiny/save-the-birds/issues/new/choose) with your game build, loader version, location, what happened and a clip if possible. Please share only relevant, redacted `vise.log` lines.

## For developers

Original mod source and loader mock tests are included. See [BUILD.md](BUILD.md) for build instructions. The stock game data is not distributed; the release tool generates the same verified patch locally.

MIT license for the original mod code. Unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive.
