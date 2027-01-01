# Changelog

## v1.1.0 — Installation update
- Drag-and-drop ASI installation; first launch prepares the local damage data from the player's own supported game archive.
- A fresh install requires one restart to activate the generated override. Existing verified v1.0.0 data can be reused without the extra restart.
- Prevents overwriting conflicting damage overrides and disables gameplay hooks when setup is incomplete or unsupported.
- Gameplay, KO duration, stock wake-up and flight AI unchanged from v1.0.0.
- No external script, loader modification, spawner, research tool or bundled game data.

v1.0.0 remains available for users who prefer preparing their local override before launch.

## v1.0.0
- Initial release; native bird collision ragdoll and recovery.
- 7.5-second target ragdoll/get-up period.
- Finite native-health injury (30% of maximum per confirmed reaction).
- Fall damage reduced to 35% of stock in the small/medium animal chains.
- No development spawner, observer or periodic tracking.
- Public distribution regenerates the damage override from the player's local stock archive, with exact input/output hashes. Same gameplay payload as the tested local build.
