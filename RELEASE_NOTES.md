# Ambient Granulator for Nintendo 64 v0.11

Version 0.11 turns power-on into a new performance gesture. On every boot the
instrument chooses one of the five embedded piano samples, places the playhead
at a randomized grain position, seeds the opening grain offsets, and begins its
initial burst there.

The startup state advances in one eight-byte block of the cartridge’s
4-kilobit EEPROM. This produces new choices across deterministic emulator
sessions and prevents the immediately previous sample from being selected
again whenever the bank contains alternatives. The ROM advertises its EEPROM
save type through the N64 homebrew header; if EEPROM is unavailable, startup
falls back safely to boot-time entropy.

Display presentation now uses an asynchronous Reality Display Processor
completion callback. The CPU continues to assemble each interface frame in a
private canvas, preserving the stable full-frame presentation introduced in
v0.1, without imposing the per-frame timed RSP wait that could trigger a
`rspq_syncpoint_wait` watchdog crash during sustained emulation.

Controls, navigation, grain generation, stereo audio, all five sample loads,
waveform visuals, full-height live grain markers, sustained display
presentation, EEPROM persistence, and no-repeat randomized startup have been
confirmed in Ares v148. The host DSP, sample-bank, startup-state, selection
bounds, and no-repeat regressions pass.

The five original piano recordings were created by Sebastian Tomczak and are
dedicated to the public domain under CC0 1.0 Universal. The application source
remains MIT licensed and the ROM still runs on a base 4 MiB N64 without an
Expansion Pak.

This release is **emulator-verified**. Physical-console boot, flashcart/EEPROM
compatibility, analogue output, and sustained load remain gated by
`docs/HARDWARE_TEST.md`; v0.11 is not described as hardware-qualified.
