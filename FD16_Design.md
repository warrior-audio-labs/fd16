# fd16 Design (Warrior Audio Labs)

## Summary
`fd16` is an accessible 16-channel stereo mixer module for VCV Rack, designed for live on-stage gigs and for use with the RackAccess plugin.

Brand: **Warrior Audio Labs**  
Plugin name: **fd16**  
Module name: **fd16**

## Goals
- Fully usable with RackAccess (keyboard + VoiceOver) without mouse-only gestures.
- Clear, predictable layout and naming for blind users.
- Stable, reliable audio mixing with plenty of headroom.
- Compatible with standard VCV Rack modules and workflows.
- Portable mixer configurations across machines.

## Confirmed decisions
- Separate VCV plugin (not inside map23).
- 16 input channels.
- 1 stereo master bus.
- 4 FX sends and 4 FX returns.
- Post-fader sends (v1).
- Per-channel controls: **Level, Pan, Mute, Solo, Send 1-4**.
- Per-return controls include **Mute** for quick dry/wet flick.
- Left input acts as mono when used alone (mono normalled).
- Master section includes **one-knob compressor** and **warmth drive** (both optional/default off).
- All mixer parameters are standard Rack params (MIDI-learnable via VCV MIDI-Map and accessible to RackAccess).
- Configuration portability via patch JSON save/load and export/import JSON.

## Signal flow (v1)
### Input channels (1-16)
- Inputs: stereo pair (`Left/Mono`, `Right`).
- Mono normalling: if only left is connected, left is used for both L/R. (If only right is connected, use right for both as a safe fallback.)
- Per-channel processing order:
  1. Input gain/level control
  2. Pan (constant-power)
  3. Mute/solo logic (click-safe fade)
  4. Channel signal sent to master bus
  5. Post-fader send taps to Send buses 1-4

### FX sends/returns (1-4)
- Send bus sum = post-fader sum of channel sends to that bus.
- Send outputs provide the bus signal to external FX modules.
- Return inputs accept stereo/mono signal from FX modules (left-normalled mono).
- Return level controls how much wet signal is mixed into master.
- Return mute allows instant wet on/off (dry/wet flick) without changing send levels.

### Master
- Master bus sums all active (non-muted/solo-muted) channel outputs plus enabled returns.
- Optional master processing (default off):
  - `Master compressor` (one-knob, ButterComp2-inspired smoothing/leveling, adapted for VCV levels)
  - `Master warmth drive` (simple saturation/character)
- `Master mute` mutes master output (click-safe).
- `Master output protection` (default on) applies gentle soft limiting at the master output to reduce overload spikes.
- Master level controls final stereo output.
- Output is stereo (`Master Left`, `Master Right`).
- No hard clipping in module; use floating-point headroom and sensible gain staging.

## Accessibility and RackAccess design rules
- Standard Rack widgets/params/ports only.
- No hidden mouse-only gestures for any important function.
- Clear, specific names including channel/send/return numbers.
- Contiguous functional groups in panel layout and tab order.
- Keep related controls together (all Channel 1 controls together, all Return 1 controls together, etc.).
- Avoid ambiguous short labels in parameter names (use "Channel 3 Send 2 level", not "S2").

## Live-use reliability choices
- Click-safe mute/solo transitions (short fade) to avoid pops.
- Stable parameter ranges with clear defaults.
- No background threads required for audio path.
- Safe behavior when inputs/outputs are disconnected.
- Export/import JSON for repeatable live setups across machines.

## MIDI learnability / control
- Every mixer control exposed as a standard Rack parameter.
- This makes the module compatible with VCV MIDI-Map and RackAccess parameter workflows.
- No custom hidden MIDI-learn state machine in v1 (reduces complexity and improves compatibility).

## Config portability
- All settings saved in patch JSON automatically.
- Module context menu:
  - `Export mixer config (JSON)...`
  - `Import mixer config (JSON)...`
- JSON format includes version field for future-safe imports.

## Out of scope for v1 (unless requested)
- Per-send pre/post switching
- Per-channel EQ/compressor
- Per-channel direct outputs
- Scene/preset morphing
- Meter-only feedback features that are not accessible
