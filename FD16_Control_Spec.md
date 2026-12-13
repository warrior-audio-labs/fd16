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
10. Master outputs and Polyphonic recording out (final stops of the master group)

Channel direct outputs and send outputs are **not** collected in a final outputs group. Each channel's direct outputs are the last stops inside that channel's strip group, and each FX loop's send outputs are the last stops inside that return group (widget order in `Fd16.cpp`, `Fd16Widget`). Do not move them to the end: per-strip completeness is the tested, intended order.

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

### Direct outputs (post-fader, post-pan, pre-master; last stops in the strip)
- `Channel N direct left output` (port)
- `Channel N direct right output` (port)

## FX return controls (repeat for Return 1–4)
- `Return N left/mono input` (port)
- `Return N right input` (port)
- `Return N level` (param)
- `Return N mute` (param/button)  *(dry/wet flick for that return)*
- `Send N left/mono output` (port) *(send bus output to FX)*
- `Send N right output` (port) *(send bus output to FX)*

Note: the outputs are named `Send N ...`, not `Return N ...`, because they carry the send bus signal out to external FX. They sit in the return group because they belong to the FX loop for that send number.

## Master / utility controls
- `Selected channel` (param, Channel 1-16; used by context-menu copy/paste actions)
- `Master compressor` (param, 0-100%, default 0/off; one-knob leveling/comp)
- `Master warmth drive` (param, 0-100%, default 0/off)
- `Master level` (param)
- `Master mute` (param, default off)
- `Master output protection` (param, default on)
- `Master left output` (port)
- `Master right output` (port)
- `Polyphonic recording mode` (param; Off / Stereo Master Mix only / 1-16 stems / Returns only / Master, stems, and returns; default 1-16 stems). Tabbed immediately before the poly output. The context-menu check list stays in sync with this param.
- `Polyphonic recording out` (port; content selected by the Polyphonic recording mode param above)

## Parameter defaults/ranges (as implemented)
- Level params (channel/return/master): `GainDbParamQuantity`, −90 dB to +90 dB, default 0 dB (unity); display is `-inf` below −89.99 dB, otherwise 1-decimal dB. −90 dB maps to 0 linear gain.
- Pan: `-1.0` to `+1.0`, default `0.0` (center)
- Send levels: `GainDbParamQuantity`, −90 dB to +90 dB, default −90 dB (off)
- Mute: toggle Off/On, default Off (channel, return, and master)
- Solo: toggle Off/On, default Off
- Master compressor / warmth drive: 0% to 100%, default 0% (off)
- Polyphonic recording mode: appended param (after Selected channel), default `1-16 stems` (mode 2); older patches without the param restore their saved JSON mode into it
- Master output protection: toggle Off/On, default On

(Ranges above are the implemented ranges in `Fd16.cpp` module construction; do not reintroduce the earlier suggested 0.0–2.0 level mapping.)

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
- `Polyphonic recording out` check list (mode for the Polyphonic recording out port)
- `Import mixer config (JSON)...`
- `Reset mixer config`

## FD16 Expander (added 2026-12-10)
- Separate companion module `Fd16Expander` ("FD16 Expander"), placed immediately right of FD16 in the same row. Rack links adjacent modules automatically; no cables or settings connect them.
- Adds channels 17-32 with full strips (left/mono and right inputs, pan, level, mute, solo, sends 1-4, direct left/right outputs), named with their true channel numbers. No returns, master section, selected-channel editor, or poly mode on the expander.
- The expander hands per-channel mix sums and per-send contributions to FD16 via expander messages (one sample of latency); FD16 folds them into the same send buses, returns, master bus, compressor, warmth, and protection. Solo-in-place is combined across main and expander (one-sample coordination delay).
- FD16 polyphonic recording output stays main-only (existing 16-voice layouts unchanged); expander channels are heard in the master mix and their own direct outputs, and are not added to the poly stems.
- Without a linked expander, FD16 behaves exactly as before. Existing patches are unaffected; the expander is a new module with its own saved parameters.

## Accessibility notes
- No hidden shortcuts required.
- All important actions available via standard params/ports/menu.
- Return mutes are placed in the return group for fast dry/wet flick.
- Keep channel/send/return numbering 1-based in labels.
