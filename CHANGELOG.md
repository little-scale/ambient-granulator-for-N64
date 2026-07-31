# Changelog

This project records user-facing changes in this file. Releases begin at
`v0.1` and increase by one hundredth for each subsequent release: `v0.11`,
`v0.12`, `v0.13`, and so on.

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
