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
