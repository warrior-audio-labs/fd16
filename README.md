# fd16

This is FD16, a mixer module plugin for VCV Rack. It was in fact, I believe, the first ever plugin I vibe coded for VCV Rack. I needed a live mixer for my VCV rack live sets that I am planning to perform. I looked in VCV Rack for an accessible mixer that would be compatible with the rack access solution and didn't find one. So I made FD16. A thirty two track studio style mixing console that I'm going to use in my live sets. It comes with 16 tracks and a 16 track expander module. To use the expander module, make sure it is placed directly after FD16 in your rack. You may be wondering what the FD in FD16 stands for. The answer is flight desk. Because to me, being in front of a big mixing console is kind of like being in front of a flight desk, flight deck, or control panel of a spaceship. FD16 and its expander are both fully compatible with rack access and should be fully accessible to those blind users using screen readers. These plugins, FD16 and Expander, were vibe coded with AI, Opencode specifically. I am not a software developer and I do not claim to be. If you are a user, then feel free to enjoy this plugin and submit any bug reports or errors that you find. And if you are a developer and feel that you can improve this plugin in a meaningful way, then feel free to submit your contributions for review.

An accessible 16-channel stereo mixer for VCV Rack, built RackAccess-first
for live performance and blind VoiceOver setup: 16 stereo input channels with
level, pan, mute, solo, and four post-fader FX sends each; one stereo master
bus with compressor, warmth drive, level, mute, and output protection; four
FX returns with mutes (fast dry/wet flicks); channel groups with level, mute,
and solo; and a polyphonic recording output. Its FD16 Expander adds channels
17–32, placed immediately right of the main module, for a unified 32-channel
system under the main module’s group/channel assignment.

## Using fd16 with VoiceOver and RackAccess

Tab order is grouped the live-mixer way: each channel complete, then returns,
then master. Per channel (×16, plus ×16 on the Expander):

- **Channel N Left/Mono Input** and **Channel N Right Input** — stereo inputs;
  a cable in Left/Mono alone is treated as mono.
- **Channel N pan**, **Channel N level** (−90 to +90 dB, spoken in dB),
  **Channel N mute**, **Channel N solo**.
- **Channel N send 1–4 level** (−90 to +90 dB) — post-fader sends, so the
  effect follows the channel level.

**Returns (×4):** Return N Level (−90 to +90 dB) and Return N Mute — sums
directly into the master, mute as a quick dry/wet switch.

**Groups (×4):** Group N Level (−90 to +12 dB), Mute, and Solo trim and
switch whole channel groups together. On the unified system, channel-group
assignment for channels 1–32 is set from the main module’s context menu
(nothing assigned by default).

**Master section:** **Master compressor** (percent, default off),
**Master warmth drive** (percent, default off), **Master level**
(−90 to +90 dB), **Master mute**, and **Master output protection**
(tanh limiting, default on), with **Master Left/Right outputs** plus the
**Polyphonic recording mode** output (Off / Stereo Master Mix only /
1–16 stems / Returns only / Master, stems, and returns). A
**Selected channel for copy/paste** selector supports channel copy/paste
workflow from the context menu.

The plain-language companion guide `FD16 README for humans.md` and the full
specs in `FD16_Design.md` / `FD16_Control_Spec.md` ship in this repository.

## Controls reference (per channel unless noted)

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Channel level / send levels / return levels | −90 to +90 dB | 0 dB (sends −90 dB) | dB |
| Channel pan | full L–R | Centre | pan position |
| Channel/return/group mute, solo | Off / On | varies | On/Off |
| Group level | −90 to +12 dB | 0 dB | dB |
| Master compressor / warmth | 0–100% | 0% (off) | percent |
| Master level | −90 to +90 dB | 0 dB | dB |
| Master output protection | Off / On | On | On/Off |

## Ports

Per channel: Left/Mono Input, Right Input. Per return: Left/Mono Input,
Right Input. Outputs: Master Left, Master Right, Polyphonic Recording
Output. The Expander mirrors channels 17–32 with its own inputs and sends,
linked to the main module.

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/fd16-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source. Place FD16 Expander immediately right of FD16.

## Licence and origins

fd16 is free software under the **GNU General Public License v3.0 or later**
(see the `LICENSE` file). The master compressor is adapted from ButterComp2
by Chris Johnson (Airwindows, MIT) — see `THIRD_PARTY_NOTICES.md` for the
full notice.
