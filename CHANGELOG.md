# Changelog

This project records user-facing changes in this file. Releases begin at
`v0.1` and increase by one hundredth for each subsequent release: `v0.11`,
`v0.12`, `v0.13`, and so on.

## 0.12 — 2026-07-31

- Add a single-file offline browser patcher in the family monochrome interface
  for loading a compatible `.z64`, editing and previewing its sample pool, and
  exporting an in-place patched ROM.
- Add 32 kHz mono PCM16 preparation with peak normalisation, a cached 32-tap
  Blackman-windowed sinc resampler, CRC verification, fixed-capacity and
  64-slot metering, and the base-console 24-second per-sample guard.
- Validate the big-endian N64 header and DragonFS context, ignore duplicate
  program-code signatures, preserve all bytes outside the real bank slot, and
  verify the export path against the current ROM.
- Reserve an additional 24 seconds / 1.46 MiB of zero-filled bank capacity for
  browser-patched audio without adding silence to the playable sample table.
- Turn boot into a generative opening preset: choose a sample and playhead,
  select -7, 0, +7, or +12 semitones, launch the factory eight-grain burst,
  then engage Freeze after the burst has primed the reverb.
- Start in Waveform view with a visible Kiosk Mode that, while the controller
  has remained untouched, evolves to a different sample, random playhead, and
  -12/-7/0/+7/+12 semitone pitch every independently randomized 30–60 seconds,
  injecting eight grains before refreezing the reverb.
- Permanently hand control to the performer for the current boot on the first
  digital, trigger, C/D-pad, or meaningful analog input.
- Keep the frozen reverb playing while Kiosk Mode streams its next sample from
  ROM, using an interrupt-guarded handoff instead of pausing the Audio
  Interface and inserting silence.

## 0.11 — 2026-07-31

- Replace the per-frame timed RSP wait with an RDP completion callback, keeping
  full-frame private-canvas presentation while preventing an RSP watchdog crash
  during sustained emulation.
- Choose a random embedded sample and playhead position at boot, seed the
  opening grain offsets from libdragon's boot entropy, and advance the seed in
  one 4-kilobit EEPROM block so deterministic emulator launches do not repeat
  the previous sample.

## 0.1 — 2026-07-31

- Create the native Nintendo 64 Ambient Granulator with eight PCM16 grain
  voices, sample-accurate free/synchronised timing, stereo effects, Freeze,
  output filters, meters, and DSP diagnostics.
- Port the family Control, Waveform, and sample-browser interface to a
  320x240 monochrome N64 presentation with live full-height grain markers.
- Add a private UI canvas and synchronized Reality Display Processor copy so
  accelerated emulators never scan a partially assembled CPU framebuffer.
- Add a streaming `NDSGRN01` sample-bank reader and reproducible builder for
  the five CC0 piano recordings.
- Add a pinned project-local libdragon/Docker toolchain, host regression suite,
  Ares launcher, architecture notes, and physical-hardware acceptance gate.
