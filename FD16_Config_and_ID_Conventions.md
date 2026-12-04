# fd16 Config and ID Conventions

This document defines rules for stable IDs, naming, grouping, and config portability. It exists to protect RackAccess usability and long-term patch compatibility.

## 1) Non-negotiable workflow rules
- Do not gatekeep task completion on user testing/runtime validation requirements.
- The user is the tester and will test at the end of the full build cycle.
- Controls must be in a sensible group order, and relevant controls must be grouped together.
- RackAccess compatibility, accessibility, stability, reliability, and cross-machine compatibility come first.

## 2) Stable ID rules (critical)
- Param/Input/Output/Light IDs are part of compatibility. Once released/tested, do not renumber or repurpose IDs.
- Append new IDs at the end of their enum groups (or use reserved gaps if planned in advance).
- Never insert new IDs in the middle of existing enums.
- Keep enum order aligned with control-spec group order.
- If a control is removed in future, keep its ID reserved/deprecated in code comments/docs (do not reuse for a different meaning).

## 3) Naming conventions (RackAccess-facing)
Use explicit, consistent, 1-based names.

### Channels (1-16)
- `Channel N left/mono input`
- `Channel N right input`
- `Channel N pan`
- `Channel N level`
- `Channel N mute`
- `Channel N solo`
- `Channel N send 1 level` ... `Channel N send 4 level`

### Returns (1-4)
- `Return N left/mono input`
- `Return N right input`
- `Return N level`
- `Return N mute`
- `Send N left/mono output`
- `Send N right output` (if stereo send outputs are used)

### Master
- `Master level`
- `Master left output`
- `Master right output`

Avoid ambiguous labels like `Vol`, `S1`, or `L/R` without context in parameter names.

## 4) Group order (panel + code + RackAccess navigation)
Controls/ports must be grouped contiguously in this order:
1. Channel 1 (all controls/ports for channel 1)
2. Channel 2
3. ...
4. Channel 16
5. Return/FX loop 1
6. Return/FX loop 2
7. Return/FX loop 3
8. Return/FX loop 4
9. Master

Within each group, keep the same internal order for every repeated channel/return.
Do not scatter related controls across distant panel areas.

## 5) JSON config portability

### Patch JSON (automatic)
- All mixer settings are saved in VCV patch JSON via module `dataToJson()` / `dataFromJson()`.
- Use clear JSON keys and versioned structure.

### Export/import JSON (manual portability)
- Context menu actions:
  - `Export mixer config (JSON)...`
  - `Import mixer config (JSON)...`
- Suggested format:
  - `plugin`: `"fd16"`
  - `module`: `"fd16"`
  - `formatVersion`: `1`
  - `channels`: array (16 entries)
  - `returns`: array (4 entries)
  - `master`: object

### Import safety rules
- Validate types/ranges before applying values.
- Clamp out-of-range values (do not crash on bad files).
- If a field is missing, keep current/default value (backward-compatible import).
- Ignore unknown fields (forward-compatible).
- Do not load unrelated module/plugin configs.

## 6) MIDI learnability expectation
- All user-facing mixer parameters must be standard Rack params so they are MIDI-learnable through VCV MIDI-Map and usable with RackAccess.
- No hidden/custom-only mapping system for core mixer controls in v1.

## 7) Code-complete checks (no user runtime required)
Before calling a build task code-complete:
- Code compiles and packages.
- Param/port names match this spec.
- Group order is contiguous in code and panel.
- JSON export/import round-trip logic is implemented and range-checked.
- No mouse-only required actions were introduced.
