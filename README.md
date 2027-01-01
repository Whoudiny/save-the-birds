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

## Installation (v1.1.0)

Requires **game build 1.0.2.1**, VODKA and a compatible VISE plugin loader (hook ABI 1.6+ with VFS loose-file overrides). Intended for story mode/offline play.

1. Close the game and runner. Download the release ZIP (not GitHub's automatic source archive).
2. Extract the ZIP and merge its `plugins` folder into the VODKA runner folder. No external preparation script or VISE changes are required.
3. Launch normally. On a fresh install, approve the setup prompt and select your own game `common.rpf` if prompted. The mod generates the required local damage file without editing the game archive or overwriting conflicting files.
4. When setup confirms completion, close and restart the game once. The mod activates after VISE discovers the generated file.

**The only change in v1.1.0 is the installation method. Gameplay and behavior are unchanged.** Players who prefer to avoid the first-launch restart can use [v1.0.0](https://github.com/Whoudiny/save-the-birds/releases/tag/v1.0.0), which generates the same local data before launch using its preparation script. Upgrading with an existing, verified v1.0.0 damage file does not require the additional restart.

See the release README for troubleshooting and uninstall instructions.

## Testing & feedback

Repeated ragdolls, recoveries and cumulative injuries were observed during in-game testing. Exact 7.5-second timing, moderate-fall survivability and every individual bird species have not yet been independently verified in-game. If you find a bird that dies unexpectedly or behaves oddly, [open an issue](https://github.com/Whoudiny/save-the-birds/issues/new/choose) with your game build, loader version, location, what happened and a clip if possible. Please share only relevant, redacted `vise.log` lines.

## For developers

Original mod source and loader mock tests are included. See [BUILD.md](BUILD.md) for build instructions. Stock game data is not distributed. The v1.1.0 ASI generates the verified local damage file from a local game archive; the legacy v1.0.0 preparation script remains available.

MIT license for the original mod code. Unofficial fan project, not affiliated with Rockstar Games or Take-Two Interactive.
