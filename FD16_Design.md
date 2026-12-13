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
- Per-channel controls: **Pan, Level, Mute, Solo, Send 1-4**, plus per-channel direct outputs (added after the original v1 design; see Control Spec).
- Per-return controls include **Mute** for quick dry/wet flick.
- Left input acts as mono when used alone (mono normalled).
- Master section includes **one-knob compressor** and **warmth drive** (both optional/default off).
- All mixer parameters are standard Rack params (MIDI-learnable via VCV MIDI-Map and accessible to RackAccess).
- Configuration portability via patch JSON save/load and export/import JSON.

## Signal flow (v1)
### Input channels (1-16)
- Inputs: stereo pair (`Left/Mono`, `Right`).
- Mono normalling: if only left is connected, left is used for both L/R. (If only right is connected, use right for both as a safe fallback.)
- Per-channel processing order (as implemented):
  1. Pan (constant-power direction first in code: `applyPan` runs before the level gain is applied)
  2. Level gain with mute/solo logic in one click-safe smoothed gain state (target 0 when inactive)
  3. Channel direct outputs (post-fader, post-pan, pre-master)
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
- Scene/preset morphing
- Meter-only feedback features that are not accessible

(Per-channel direct outputs were originally out of scope in this design note but were added later and shipped; see `FD16_Control_Spec.md` for their names and placement.)

## Channel groups (added 2026-12-11, owner-requested)

Unified groups across the whole 32-channel mixer (FD16 main channels 1-16 plus
FD16 Expander channels 17-32), controlled from the main module only. The
expander gains no new controls or menus; it obeys group state forwarded from
the main through the expander message link.

- **Groups:** 4 groups. Each channel belongs to at most one group (assignment
  0 = none, 1-4 = Group 1-4). Group controls live on the main module only:
  per group a Level knob (dB, default 0 dB/unity), a Mute switch (default Off)
  and a Solo switch (default Off), as appended parameter IDs after
  `POLY_RECORD_MODE_PARAM` so existing patches keep every ID meaning.
- **Assignment:** main-module context menu "Channel groups" submenus, one per
  group, listing all 32 channels with check marks showing current membership.
  Selecting a channel assigns it to that group (removing it from any other);
  selecting it again unassigns it. Assignments are stored in the main module
  patch JSON (`channelGroups`, 32 integers), default all unassigned. Module
  Reset and the mixer-config reset clear assignments; group Level/Mute/Solo
  parameters reset to their defaults through the normal parameter reset.
- **Semantics (per channel, applied at the post-fader tap so mix sends,
  return sends and direct outputs all follow):**
  - Effective gain = channel level x group level (unity when unassigned).
  - Group mute silences member channels in addition to their own mute.
  - Solo: if any channel-solo or group-solo is active anywhere in the
    32 channels, only channels that are soloed themselves or belong to a
    soloed group are audible. A group solo with no assigned channels has no
    audible effect.
- **Expander forwarding:** `Fd16MainToExpMsg` gains per-expander-channel
  `groupGain[16]`, `groupMuted[16]` and `groupSolo[16]` fields, written by the
  main each block from its assignment/state and applied by the expander in its
  channel gain/mute/solo logic. The existing double-buffered flip pattern and
  one-sample latency are unchanged. `anySolo` in both directions includes
  group solos (main computes the forward value including group solos and the
  expander's reported any-solo; the expander reports any-solo including
  forwarded group solos among its channels).
- **Panel:** the main panel grows taller (128.5 mm -> about 165 mm) with a
  "Channel groups" strip below the existing layout: four group blocks in a
  row, each with Level knob, Mute switch and Solo switch, labelled on the SVG.
  Bottom screws move to the new panel bottom. The expander panel is unchanged.
- **Compatibility:** appended IDs only; old patches load with groups present
  but unassigned and at unity/off defaults, so their sound is unchanged. No
  group sends to returns in this version (group level sits pre-send, so sends
  scale with the group); group-to-return routing can be appended later.
