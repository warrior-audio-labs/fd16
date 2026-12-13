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

## 2026-12-06 - Direct outs + sweep
- Added per-channel direct outputs (L/R) for all 16 channels.
- Direct outs are post-fader, post-pan, post-mute/solo, pre-master FX (good for stems).
- Output IDs appended after master outputs to preserve existing patch compatibility.
- RackAccess: outputs named clearly (`Channel N direct left/right output`) and added contiguously inside each channel's group (after sends).
- Layout adjusted to one row of 16 channels to fit direct outs; SVG updated.
- Reset now also resets smoothing state.
- Build/dist passed and copied to `/Users/studiomac/Desktop/test builds/mac/fd16/fd16-mac-arm64.vcvplugin`.

## 2026-12-06 - User follow-up
- User chose to keep direct outs as **post-fader** (no pre/post switch for now).
- Recorder discussed for stems: **NYSTHI PolyRecorder** (polyphonic input; use Merge modules to combine FD16 direct outs into one poly cable).
- User will debug FD16 later.

## 2026-12-09 — Feature note: Per-channel phase invert
- User requested per-channel phase invert (polarity invert) for Crossfire mixer.
- Confirmed this would also be useful on FD16 (studio console standard feature).
- To be implemented in FD16 later: add a phase invert toggle per channel (standard param, RackAccess-friendly).
- Reason: useful for multi-mic alignment, signal combining, and creative phase cancellation.

## 2026-12-09 — Tab-order review fixes (docs + Selected channel name + Poly recording mode param)
- Corrected living specs (`FD16_Control_Spec.md`, `FD16_Design.md`) that contradicted shipped code: outputs stay inside channel/FX-loop groups (not a final outputs group), send outputs are named `Send N ...`, level ranges are GainDb −90..+90 dB (sends default −90 dB), processing order is pan before level gain, direct outputs are shipped (removed from out-of-scope), Polyphonic recording out documented.
- Renamed param (ID unchanged, same tab position): `Selected channel` → `Selected channel for copy/paste`.
- Added appended panel param `POLY_RECORD_MODE_PARAM` (after Selected channel, default 1-16 stems) tabbed immediately before the Polyphonic recording out jack (small knob right of the jack) and synced with the context-menu check list and saved JSON both ways; older patches/configs restore their saved JSON mode into the param on load. Reset restores mode 1-16 stems. No existing IDs renumbered.
- SVG: Returns box enlarged to contain both send outputs, Master box shifted down clear of it, `Poly Mode` label added beside the new knob.
- Widget constructor comment now states widget add order is the tab-order authority and IDs must not be renumbered to match it.
- Tab order otherwise unchanged (complete channel strips, returns, master last). Compiles clean with Rack SDK. Not packaged/installed in this pass.
- FD16 Expander added 2026-12-10 at user request: new module (slug Fd16Expander) placed immediately right of FD16, adding channels 17-32 with full strips and true channel names; expander messages (double-buffered, model-checked) carry mix/send sums and solo state between the modules with one-sample latency; combined solo-in-place across 32 channels; FD16 poly recording remains main-only; main module unchanged when no expander is linked; existing patches unaffected. Compiled clean (Rack SDK) and -Wall/-Wextra syntax clean. Not packaged/installed pending user go-ahead.

## 2026-12-11 - Channel renaming (FD16 + FD16 Expander)

- Owner-requested renaming feature mirroring the Quant8/ConFlyp dialogue flow, with focused-port targeting: module context menu gains "Rename currently selected I/O: <focused port description>..." (disabled with "(focus a channel port first)" when no channel port of the module is selected/hovered, detected via APP->event selected/hovered PortWidget).
- One custom name per channel (sanitised, 48-char cap), applied live to all of that channel's ports with the name after the description: e.g. "Channel 29 direct left output: Kick". Returns/sends/master/poly ports unchanged. Names bulk-apply via PortInfo refresh.
- Selecting the item closes the menu and opens a centred dialogue (heading "Rename channel N", focused text field pre-filled with the current custom name, placeholder default, hint, OK/Cancel buttons; Enter confirms, Escape/Cancel/backdrop-click cancels, Tab chains field->OK). Commits are undoable ModuleChanges ("rename channel"); empty commit restores default naming.
- Persistence: FD16 main stores per-channel "name" in its existing channels JSON array; FD16 Expander gained dataToJson/dataFromJson storing a "channelNames" array (channels spoken 17-32). Both clear names on Reset (expander names array added too).
- Built clean, packaged plain-named fd16-mac-arm64.vcvplugin to the fd16 test-build folder and clean-installed (both modules in the one fd16 plugin package). Installed plugin.dylib SHA-256 3432e11ec47f6971f6a45b88648e7dc0071334e7684406e04af2247c2db79808, verified identical to dist. Restart Rack to pick up. Owner runtime testing of focused-port detection pending.

## 2026-12-11 - Focused-port detection fix (tracked last port)

- Owner-reported bug in Quant8 (same code pattern): with a port focused, the rename item still appeared disabled "(focus a port first)" because focus moves into the menu before items are built, so live selected-widget checks miss the port.
- Fixed in FD16 and FD16 Expander (and Quant8/Crossfire main+expander in the same pass): widget step() now calls trackFocusedPort() every frame, remembering the last selected/hovered port of this module (cleared when a port of another module is focused); focusedChannelPort() falls back to that tracked port when no live port widget is found at menu-build time. The dynamic menu label still names the exact target port.
- Rebuilt clean, repackaged plain-named, clean-installed. Installed plugin.dylib SHA-256 deb12e5ffb6129a19109cb7b1b97db1ceaf39c517e2840bc382ba070ee3f45e1, verified identical to dist. Restart Rack to pick up. Owner runtime re-test pending (tab to a channel port, open menu, rename item should now be enabled naming that port).

## 2026-12-11 (later) - Rename targeting changed to selector-based (focused-port detection removed)

- Owner re-test showed the focused-port rename item still disabled in Quant8 despite step tracking; root cause verified in RackAccess source: RackAccess tracks keyboard focus internally, captures createContextMenu() into its own native menus, and never sets Rack's selected widget during tab navigation — so no Rack API (selected or hovered, live or tracked) can see the focused port for keyboard users. Mouse hover worked; keyboard could not.
- Fix applied to FD16, FD16 Expander, Crossfire, Crossfire Expander (and Quant8): FD16 main uses its existing Selected Channel parameter ("Rename selected channel: Channel N..."); Crossfire main+expander use their Selected Channel parameters; FD16 Expander (no selector) uses a "Rename channels" submenu with per-channel rows (17-32) opening the same dialogue. All focused-port detection/tracking code removed. Dialogue, colon per-channel naming, persistence, Reset clearing, and undo semantics unchanged.
- Rebuilt clean, repackaged plain-named, clean-installed. Installed plugin.dylib SHA-256 693f07eaca4a8c97f994ad8a52a98a8eb8de6c6ba081ba4c5b5ea6f83f364627, verified identical to dist. Restart Rack to pick up. Owner re-test pending (set channel selector, open menu, item should name that channel and be enabled).

## 2026-12-11 (later) - Rename flow reverted to inline menu fields (RackAccess native prompt)

- Owner re-test: custom dialogue overlay never appeared under RackAccess (menu item activated, nothing happened). Root cause verified in RackAccess source (Access.cpp/platform_mac.mm): RackAccess captures plugin menus into its own native macOS menus and tracks keyboard focus internally (never sets Rack's selected widget during tab navigation); its supported text-entry path is converting menu TextFields into "Edit ..." items opening its own native prompt dialog (platformPromptValue, with OK/Cancel). Custom Rack-widget dialogues are invisible to its focus system.
- Fix across FD16, FD16 Expander, Quant8, Crossfire, Crossfire Expander, ConFlyp, Librarian Legend: removed all custom rename dialogue overlays; renaming now uses inline labelled text fields in the context menu (Quant8/FD16 main/Crossfire main+expander: single field for the selector-chosen voice/channel, pre-filled at menu build; FD16 Expander: submenu with labelled field per channel 17-32; ConFlyp/Librarian: restored their original inline fields exactly). With a mouse these behave as classic type+Enter menu fields; under RackAccess each becomes its native Edit dialogue — the dialogue-with-OK experience requested, delivered by RackAccess itself.
- Targeting unchanged from the selector-based design (Quant8 Voice selector; FD16 Selected Channel; Crossfire Selected Channel; expander submenu rows); colon per-channel naming, persistence, Reset clearing, and undo semantics unchanged.
- All rebuilt clean, repackaged plain-named, clean-installed with hash verification (fd16 plugin.dylib SHA-256 c1f1eab74636ad0a52daf70cef46ffecf7219594d56e503018cb23e74df7d1ca). Restart Rack to pick up. Owner re-test pending (menu field should appear as an Edit item opening the native dialogue).

## 2026-12-11 (later) - Rename menu label removed (dimmed-label trap)

- Owner re-test: the inline rename field's preceding MenuLabel ("... (type then Enter):") appears in RackAccess menus as a dimmed, non-selectable line (RackAccess renders all MenuLabels disabled), and owners reasonably mistook it for the rename option itself. The actual enabled entry is the converted "Edit ..." item below it (RackAccess derives that item's label from the text field's placeholder via textFieldLabel(), not from the preceding label widget).
- Fix applied across FD16, FD16 Expander, Quant8, Crossfire, Crossfire Expander, ConFlyp, Librarian Legend: removed all rename MenuLabels; each field now carries its description as its placeholder instead ("Rename Channel N" / "Rename Voice N" / "Rename selected context" / "Rename selected mapping" / "Recording name/prefix"), so the converted Edit item is the only rename entry and reads e.g. "Edit Rename Voice 3: Kick...". Mouse users see the same text as the field's grey placeholder.
- Rebuilt clean, repackaged plain-named, clean-installed. Installed fd16 plugin.dylib SHA-256 b1c9f9d43d9f573aac1a27c7b34144c269151adf2fabd6945183bfdab924f2e2, verified identical to dist. Restart Rack to pick up. Owner re-test pending (menu should show a single enabled Edit item per rename field, no dimmed label line).

## 2026-12-11 (later) - Rename commit deferred for RackAccess native prompt path

- Owner re-test: menu Edit item opened the native dialogue, name typed, Enter/OK confirmed, but nothing took effect. Root cause: RackAccess applies its native prompt result by calling TextField::setText(), which fires ChangeEvent/onChange — it never synthesises the Enter key our onSelectKey commit relied on. Mouse/Rack-native Enter worked; RackAccess path silently dropped the edit.
- Fix (FD16, FD16 Expander, Quant8, Crossfire, Crossfire Expander; same pattern in ConFlyp + Librarian Legend): rename fields record pending text on every onChange (module-side pending state + WeakPtr to the field); the module widget step() commits the pending rename once the field is gone (WeakPtr null after menu teardown). Enter in the field commits immediately and clears pending; Escape clears pending without committing. No dangling-pointer access: pending data lives in the module, field lifetime is tested via WeakPtr.
- Rebuilt clean, repackaged plain-named, clean-installed. Installed fd16 plugin.dylib SHA-256 b7d7eb09c11c3ad2413d1d26368c687e0c64570a328fd6f311ee8f331ca0a2d6, verified identical to dist. Restart Rack to pick up. Owner re-test pending (Edit item -> native dialogue -> type -> Enter/OK should now rename the channel).

## 2026-12-11 (later) - Channel groups (unified, main-module controls)

- Owner-requested feature, designed and confirmed in discussion: 4 unified groups across all 32 channels (main 1-16 + expander 17-32), controlled only on the FD16 main. Defaults: nothing assigned, group levels unity, mutes/solos off — old patches unchanged.
- Main: appended params Group1-4 Level (GainDb -90..+12 dB, default 0), Mute, Solo (IDs after POLY_RECORD_MODE_PARAM, NUM_PARAMS extended). Assignment stored in main patch JSON as channelGroups[32] (0 none, 1-4); assigned via context-menu "Channel groups" submenus (per group, 32 check items, click toggles membership and removes from other groups; undoable ModuleChanges). Module onReset (new override) and resetMixerConfig clear assignments + group params.
- Semantics at the post-fader tap (mix, sends and direct outs all follow): effective gain = channel level x group level; group mute silences members additionally; solo-in-place if any channel-solo or any group-solo (with at least one member among 32) is active anywhere — only channel-soloed channels and members of soloed groups pass.
- Expander forwarding: Fd16MainToExpMsg gained groupGain[16] (default 1s), groupMuted[16], groupSolo[16]; main writes them per block from assignment/state; expander applies gain/mute/group-solo audibility to its channels and reports any-solo including forwarded group solos. Standalone expander unaffected (neutral defaults, never flipped without a main).
- Panel: main panel height 128.5mm -> 168mm with a Channel groups strip (4 blocks: Level knob, Mute, Solo) below the master row; SVG labels updated; bottom screws now sized from box height. Expander panel unchanged.
- Built clean, packaged plain-named, clean-installed. Installed fd16 plugin.dylib SHA-256 eca298d170ecdf97ab314b299a94384f6c7d3699666528c1a731fdc5360e38dc, verified identical to dist. Restart Rack to pick up. Owner runtime testing pending (group assignment via menu, combined mute/solo/level by ear across main+expander).
