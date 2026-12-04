# fd16 Implementation Plan (code-complete target)

This plan is for building `fd16` as a separate VCV Rack plugin (Warrior Audio Labs). 
Tasks are code-complete when implemented and verified by build/static checks; user runtime testing happens at end of full build cycle.

## Phase 0 - Project scaffold
- [ ] Create separate plugin skeleton in `/Users/studiomac/Documents/open code projects/fd16/`
- [ ] Add `plugin.json`, `Makefile`, `src/plugin.hpp`, `src/plugin.cpp`, `src/Fd16.cpp`, `res/Fd16.svg`
- [ ] Set plugin metadata (slug/name/brand/version/license) and module model `fd16`
- [ ] Add README for humans and memory file

## Phase 1 - Core DSP/data model
- [ ] Define constants: 16 channels, 4 sends/returns, stereo I/O
- [ ] Define params/inputs/outputs/lights enums with contiguous grouping
- [ ] Implement per-channel state (pan, level, mute, solo, sends, smoothing)
- [ ] Implement mono normalled input helper (left/mono behavior)
- [ ] Implement constant-power pan helper
- [ ] Implement click-safe smoothing for mute/solo/level changes

## Phase 2 - Mixing engine
- [ ] Sum 16 channels into master bus with solo-in-place logic
- [ ] Compute 4 post-fader send buses
- [ ] Route send buses to send outputs
- [ ] Mix 4 stereo returns into master (with return mutes/levels)
- [ ] Output master stereo
- [ ] Ensure safe behavior when cables disconnected (no NaNs/crashes)

## Phase 3 - UI / RackAccess layout
- [ ] Create panel layout with contiguous functional groups
- [ ] Place ports/params in code order matching control spec groups
- [ ] Use clear labels for all params/ports
- [ ] Add return mutes in return groups (dry/wet flick)
- [ ] Verify no hidden/mouse-only interactions

## Phase 4 - Config portability
- [ ] JSON save/load (`dataToJson` / `dataFromJson`) for all settings
- [ ] Export mixer config (JSON) menu action
- [ ] Import mixer config (JSON) menu action
- [ ] Versioned JSON format (`fd16-mixer-config`, formatVersion 1)

## Phase 5 - Quality/stability checks (code-side)
- [ ] Build with `RACK_DIR=$HOME/Rack-SDK make -j4`
- [ ] Fix compile warnings/errors introduced by fd16 code
- [ ] Static sanity checks: param/port counts, labels, IDs, JSON keys
- [ ] Confirm no debug logging noise in audio path

## Phase 6 - Packaging / handoff
- [ ] `make dist`
- [ ] Copy test build to Desktop test builds folder (no build number in filename unless user requests otherwise for this project)
- [ ] Update `MemoryWrites.md` with decisions, build, and known issues

## Risks to watch
- Large control count (16 channels x multiple params) can create confusing navigation if grouping/order is not strict.
- Solo/mute clicks if smoothing is not applied.
- CPU use if smoothing/loops are inefficient (keep simple).
- Naming drift (inconsistent labels) hurts RackAccess usability.

## Definition of code-complete (this project cycle)
- Plugin builds and packages successfully.
- All specified controls/ports exist with clear names and contiguous grouping.
- Signal flow matches design (mono normalling, post-fader sends, return mutes, master bus).
- JSON save/load + export/import implemented.
- Docs updated with actual implementation notes and any deviations.
