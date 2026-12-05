# Memory Writes - fd16

Persistent project memory for the agent across sessions. Update this file when decisions are made, builds are made, issues are found, or important context changes.

## 2026-12-04 - Project setup / design start

### User request
- Build an accessible VCV Rack mixer module for live on-stage gigs, fully compatible with RackAccess and the AGENTS accessibility principles.
- Inspiration: 4MS Drum Bus Mixer (VCV Library).
- Must be clearly laid out for blind RackAccess users and fully usable independently.
- All parameters must be MIDI learnable.
- Mixer configs must be movable across machines.
- Do not gatekeep tasks on user testing/runtime validation; user tests at end of full build cycle.

### Confirmed design decisions
- Brand: Warrior Audio Labs
- Plugin name: `fd16`
- Module name: `fd16`
- Separate VCV plugin (own project folder): `/Users/studiomac/Documents/open code projects/fd16/`
- 16 input channels (required)
- 1 stereo master bus (not 2 masters)
- 4 FX sends / 4 FX returns
- Sends are post-fader (v1)
- Per-channel: level, pan, mute, solo, send 1-4
- Return mutes included for quick dry/wet flick
- Left input acts as mono when used alone
- Standard Rack params/ports only (RackAccess-first; MIDI learnable via VCV MIDI-Map/RackAccess)
- Export/import JSON for config portability (plus normal patch save/load)

### Docs created
- `AGENTS.md`
- `FD16_Design.md`
- `FD16_Control_Spec.md`
- `FD16_Implementation_Plan.md`
- `MemoryWrites.md`

### Next step
- Scaffold the fd16 plugin code (plugin.json/Makefile/src/res) and implement Phase 1/2 core mixing engine with RackAccess-friendly param/port naming and grouping.

### Additional docs (same day)
- Added `FD16 README for humans.md` (plain-language guide; notes project workflow and accessibility goals).
- Added `FD16_Config_and_ID_Conventions.md` (stable ID/order rules, naming, JSON portability/validation, and code-complete checks).

### Reinforced rules captured in docs
- Do not gatekeep task completion with user testing/runtime validation requirements; user tests at end of full build cycle.
- Controls must be in a sensible group order and relevant controls must be grouped together.

### Layout decision
- Confirmed: controls grouped by channel (not by control type). Each channel/return/master is a contiguous block with consistent internal order.

## 2026-12-04 - Scaffold/buildable skeleton

### Repo setup
- Initialized Git repo in `/Users/studiomac/Documents/open code projects/fd16/`
- Initial docs commit: `1d14849` "Initial fd16 design and accessibility docs"

### Scaffold created
- `plugin.json` (slug/name fd16, brand Warrior Audio Labs, version 0.1.0, GPL-3.0-or-later)
- `Makefile` (Rack SDK Makefile framework, `RACK_DIR ?= $(HOME)/Rack-SDK`)
- `src/plugin.hpp`, `src/plugin.cpp`, `src/Fd16.cpp`
- `res/Fd16.svg` (basic panel)
- `.gitignore`

### Build status
- `make -j4 RACK_DIR="$HOME/Rack-SDK"` succeeds (plugin.dylib links).
- `make dist RACK_DIR="$HOME/Rack-SDK"` succeeds (`dist/fd16-0.1.0-mac-arm64.vcvplugin`).
- Known warning only: libc++ platform support warning from SDK/toolchain (same as map23).

### Implementation notes (skeleton)
- Full param/input/output ID scheme added with **contiguous per-channel grouping** (matches accessibility rule).
- Per-channel params (repeated in order for channels 1-16): pan, level, mute, solo, send 1-4.
- Per-return params: level, mute.
- Master: master level.
- Inputs/outputs grouped by channel/return/master with clear names.
- Basic DSP implemented: mono-normalled stereo inputs, constant-power pan, solo-in-place, post-fader sends, return mix with mute, master level, click-safe smoothing.
- Widget/panel are basic placeholders (functional but needs layout refinement for real use).

### Important next fixes/refinements
- Panel/layout needs proper RackAccess-friendly visual grouping and spacing (current placeholder).
- Verify tab/order behavior in Rack/RackAccess after layout refinement.
- Add JSON save/load + export/import config menu.
- Consider DC blocking / anti-pop details only if needed (currently simple smoothing).
- Add README/license decisions as needed.

## 2026-12-04 - Master processing decision

### User decisions
- Add both in master section: **one-knob compressor** and **warmth drive** knob.
- Compressor should be based on Airwindows ButterComp2 feel/approach (adapted for VCV levels), not a complex multi-knob compressor.
- No makeup gain knob needed; master level remains final output control.

### Code changes
- Added `Master compressor` param (0-100%, default 0/off).
- Added `Master warmth drive` param (0-100%, default 0/off).
- Compressor DSP adapted from Airwindows ButterComp2 (Chris Johnson, MIT license, source: https://github.com/airwindows/airwindows). Dither removed; VCV level scaling added (±5V -> ±1V for comp, then back).
- Warmth is simple tanh saturation with light makeup.
- Signal order: mix -> compressor (optional) -> warmth (optional) -> master level -> outputs.
- Build verified after changes.

## 2026-12-04 - Config portability and copy/paste

### Added
- `dataToJson()` / `dataFromJson()` for full mixer state (channels, returns, master, selected channel).
- Module menu: Export mixer config (JSON)... / Import mixer config (JSON)... (format `fd16-mixer-config` style wrapper with plugin/module/formatVersion/data).
- Selected channel param (`Selected channel`, 1-16) for accessible copy/paste targeting.
- Module menu copy/paste actions:
  - Copy selected channel settings
  - Paste to selected channel settings
  - Copy selected channel sends
  - Paste to selected channel sends
- Undo history pushed for paste/import menu actions.

### Notes
- JSON import clamps ranges and ignores missing/unknown fields.
- Copy/paste uses selected channel param because there is no per-channel "focus" state in Rack params; this is RackAccess-friendly and explicit.

## 2026-12-04 - Master mute + layout/sanity pass

### Added
- `Master mute` param (default off), included in JSON save/load/export/import and panel.
- Master mute is click-safe (smoothed via master gain ramp).

### Sanity pass notes
- Param/port IDs remain contiguous by group (channels 1-16, returns 1-4, master, selected channel).
- Widget add order follows grouped channel/return/master order.
- Names are explicit (channel/return/master numbered).
- Panel is still a functional placeholder (visual refinement can follow after user testing), but controls are grouped and standard Rack widgets.

## 2026-12-04 - Master overload protection

### Added
- `Master output protection` param (default on).
- Gentle soft-limit on master outputs using `10 * tanh(x/10)` when enabled.
- Saved in patch JSON and export/import config.

## 2026-12-04 - Reset action and layout polish

### Added
- Module menu: `Reset mixer config` (resets channels/returns/master/selected channel to defaults, with undo history).
- Panel/layout polished (clearer grouped sections and aligned control positions; still simple/functional).

### Current code status
- Core mixer + FX sends/returns + master compressor/warmth/mute/protection implemented.
- JSON save/load + export/import + copy/paste/reset implemented.
- Builds and dist succeed.
- Not runtime-tested by user yet (end-of-cycle testing).

## 2026-12-04 - Bug sweep / reliability pass

### Fixes made
- Import/export menu: no undo history entry pushed when import is canceled/invalid.
- Copy/paste menu: no undo history entry pushed when there is no clipboard data to paste.
- Added NaN/Inf sanitization for audio inputs and final master outputs.
- Added compressor state sanity reset if non-finite values are detected.
- Added sample-rate guard in compressor (fallback to 44100 if invalid).
- Reset mixer config now also resets compressor internal state.

### Checks performed
- Param/port IDs are contiguous and grouped (channels 1-16, returns 1-4, master, selected channel).
- All user-facing controls are standard Rack params/ports/menu items with explicit names.
- Mute/solo logic: mute wins; solo-in-place when any solo active.
- Post-fader sends verified in code path.
- Return mutes affect wet return only.
- Master protection default on.
- Build passes after sweep.

## 2026-12-05 - Test build handoff

### Test build
- Dist: `/Users/studiomac/Documents/open code projects/fd16/dist/fd16-0.1.0-mac-arm64.vcvplugin`
- Copied to: `/Users/studiomac/Desktop/test builds/mac/fd16/fd16-mac-arm64.vcvplugin` (no build number in filename, per user request)
- Updated build copied after dB display fix (2026-12-05).
- No clean install performed (per user request).

### Project status
- fd16 considered code-complete for agreed v1 scope pending end-of-cycle user RackAccess testing.
- Features: 16 stereo/mono-normalled channels, pan/level/mute/solo, 4 post-fader sends, 4 stereo returns with mute, master compressor (ButterComp2-adapted), master warmth, master level, master mute, master output protection, selected channel copy/paste, JSON save/load + export/import/reset.
- Key reliability fixes in place (NaN/Inf sanitization, no-op undo prevention, compressor state reset guards).

### Next user focus
- User will return to MIDI discussions after test build.

## 2026-12-05 - Plugin load bug fix

### Issue
- VCV Rack did not load fd16. Rack log showed: `Plugin version 0.1.0 does not match Rack ABI version 2`.

### Fix
- Changed `plugin.json` version from `0.1.0` to `2.0.0` (Rack 2 ABI-compatible).
- Rebuilt dist and copied fixed package to `/Users/studiomac/Desktop/test builds/mac/fd16/fd16-mac-arm64.vcvplugin`.

## 2026-12-05 - Level display fix

### Issue
- Channel/return/master/send levels displayed as percent-style scaling (0-200%), which was confusing.

### Fix
- Added `GainDbParamQuantity` for level params (channel level, send levels, return level, master level).
- Internal values remain linear gain (0..2) so patch compatibility is preserved.
- Display now shows dB (e.g. 0.0 dB at unity, -inf at zero).

## 2026-12-05 - Headroom range change

### User request
- Channel levels need 90 dB of headroom either way (+90 dB / -90 dB).

### Change
- Channel/return/master level ranges set to -90 dB .. +90 dB (linear gain min/max updated).
- Send level ranges set to 0 (silence) .. +90 dB.
- JSON/import clamps updated to match new ranges.
- Display remains dB.
