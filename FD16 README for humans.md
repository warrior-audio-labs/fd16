# fd16 (Warrior Audio Labs) — README for humans

This is a plain-language guide to **fd16**, a 16-channel mixer module for VCV Rack.

fd16 is being designed for live on-stage use and for blind VoiceOver users working with the **RackAccess** plugin. The goal is a mixer you can understand, navigate, and set up independently using standard Rack controls.

## What fd16 is

fd16 is a stereo mixer with:
- **16 input channels**
- **1 stereo master bus**
- **4 FX sends**
- **4 FX returns**

It is meant to be practical for live gigs, with clear control names and a predictable layout.

## What you can do with each channel

Each of the 16 channels has:
- **Level** (volume)
- **Pan** (left/right position)
- **Mute**
- **Solo**
- **Send 1 to Send 4 levels** (post-fader)

Each channel has stereo inputs:
- **Left/Mono input**
- **Right input**

If you plug a cable into the **Left/Mono** input only, fd16 will treat it as a mono signal.

## FX sends and returns (dry/wet setup)

fd16 has 4 FX loops.

- **Sends** are post-fader. That means the send follows the channel level. If you lower the channel, the effect send lowers too. This is useful for effects like reverb and delay.
- **Returns** bring the effect signal back into the mixer.
- Each return has a **mute** so you can quickly switch the effect return on or off (a fast dry/wet flick).

## Master output

fd16 has one stereo master bus:
- **Master compressor** (one knob, default off) to even out/smooth the mix
- **Master warmth drive** (default off) to add gentle character
- **Master level**
- **Master mute**
- **Master output protection** (default on, gentle overload safety)
- **Master left output**
- **Master right output**

The mixer is designed to have plenty of headroom and to work well with other VCV Rack modules.

## Accessibility and RackAccess

fd16 is being built with RackAccess-first rules:
- Standard Rack controls and ports (no hidden mouse-only gestures)
- Clear, specific names (including channel and send/return numbers)
- Controls grouped in a sensible order
- Related controls kept together (for example, all Channel 1 controls together, all Return 1 controls together)

## MIDI learn

All mixer parameters are planned as standard Rack parameters. That means they can be MIDI learned/mapped using normal VCV/RackAccess workflows.

## Saving and moving mixer setups

fd16 supports:
- Normal VCV Rack patch save/load
- Export/import of mixer configuration (JSON) so setups can be moved across machines

## Copying channel settings

The module menu includes copy/paste actions for the **Selected channel**:
- Copy selected channel settings
- Paste to selected channel settings
- Copy selected channel sends
- Paste to selected channel sends

Use the **Selected channel** control to choose which channel to copy from or paste to.

## Build and testing note (project workflow)

This project is built in stages. Tasks are not blocked waiting for runtime testing during development. The user (blind VoiceOver + RackAccess user) will test at the end of the full build cycle.
