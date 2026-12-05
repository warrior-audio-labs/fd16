# fd16 Control Spec (v1)

This document defines the control names, grouping, and intended tab/navigation order for RackAccess-friendly use.

## Naming rules
- Use explicit names: include `Channel N`, `Send N`, `Return N`, `Master`, `Left/Mono`, `Right`.
- Avoid abbreviations in parameter names where possible.
- Keep names consistent across channels.

## Panel / tab-order groups (contiguous)
1. Channel 1 strip
2. Channel 2 strip
3. ...
4. Channel 16 strip
5. FX Return 1
6. FX Return 2
7. FX Return 3
8. FX Return 4
9. Master / global mixer controls
10. Outputs (master outputs and send outputs)

(Physical panel layout can wrap rows, but the parameter/port ordering in code must remain logically grouped and contiguous.)

## Per-channel controls (repeat for Channel 1–16)
### Inputs
- `Channel N left/mono input` (port)
- `Channel N right input` (port)

### Strip controls
- `Channel N pan` (param, bipolar; center = 0)
- `Channel N level` (param, default unity)
- `Channel N mute` (param/button)
- `Channel N solo` (param/button)

### Sends (post-fader)
- `Channel N send 1 level` (param)
- `Channel N send 2 level` (param)
- `Channel N send 3 level` (param)
- `Channel N send 4 level` (param)

## FX return controls (repeat for Return 1–4)
- `Return N left/mono input` (port)
- `Return N right input` (port)
- `Return N level` (param)
- `Return N mute` (param/button)  *(dry/wet flick for that return)*
- `Return N left/mono output` (port) *(send bus output to FX)*
- `Return N right output` (port) *(send bus output to FX)*

Note: send outputs are named in the return/send bus group because they belong to the FX loop for that send number.

## Master / utility controls
- `Selected channel` (param, Channel 1-16; used by context-menu copy/paste actions)
- `Master compressor` (param, 0-100%, default 0/off; one-knob leveling/comp)
- `Master warmth drive` (param, 0-100%, default 0/off)
- `Master level` (param)
- `Master mute` (param, default off)
- `Master output protection` (param, default on)
- `Master left output` (port)
- `Master right output` (port)

## Suggested parameter defaults/ranges (v1)
- Level params (channel/return/master): `0.0` to `2.0` (0% to 200%), default `1.0` (unity)
- Pan: `-1.0` to `+1.0`, default `0.0` (center)
- Send levels: `0.0` to `2.0`, default `0.0` (off)
- Mute: toggle, default off
- Solo: toggle, default off

(Exact dB mapping can be refined during implementation, but labels/defaults must remain clear and predictable.)

## Solo/mute behavior (v1 spec)
- Mute mutes the channel output to master and to post-fader sends.
- Solo is solo-in-place:
  - If any channel solo is active, only soloed channels feed master/sends.
  - Non-soloed channels are muted from master/sends.
- Return mute affects only that return's wet contribution to master.
- Mute/solo transitions should be smoothed/click-safe.

## Context menu (module menu)
- `Copy selected channel settings`
- `Paste to selected channel settings`
- `Copy selected channel sends`
- `Paste to selected channel sends`
- `Export mixer config (JSON)...`
- `Import mixer config (JSON)...`
- `Reset mixer config`

## Accessibility notes
- No hidden shortcuts required.
- All important actions available via standard params/ports/menu.
- Return mutes are placed in the return group for fast dry/wet flick.
- Keep channel/send/return numbering 1-based in labels.
