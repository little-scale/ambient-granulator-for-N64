# Ambient Granulator for Nintendo 64 v0.12

Version 0.12 adds Kiosk Mode: an unattended performance state that begins in
the Waveform view and evolves the texture every randomized 30–60 seconds. Each
transition chooses a different sample where possible, a new playhead position,
and a pitch from -12, -7, 0, +7, or +12 semitones, then launches the current
eight-grain preset and refreezes the reverb. Any controller input permanently
hands control to the performer for the rest of that boot.

Power-on is now generative too. The instrument chooses a sample and playhead,
selects -7, 0, +7, or +12 semitones, plays eight grains, and freezes only after
the opening burst has primed the effect. During Kiosk transitions, the frozen
reverb continues while the next sample streams from ROM, avoiding a silent gap
between textures.

This release also includes a single-file offline browser patcher in the
family's monochrome style. It previews, trims, renames, gains, reorders, removes,
and imports audio; converts it to 32 kHz mono PCM16; validates compatible
big-endian ROMs; and exports an in-place patched `.z64`. The factory ROM
reserves an additional 24 seconds of sample-bank space without exposing its
silent padding as a playable sample.

Controls, navigation, grain generation, stereo audio, all five sample loads,
waveform visuals, full-height live grain markers, randomized startup, Kiosk
Mode and its seamless sample transitions have been confirmed in Ares v148. The
host DSP, sample-bank, startup-state, kiosk-state, selection-bounds, ROM
patching, WAV conversion, resampling, CRC, and standalone-patcher regressions
pass.

The five original piano recordings were created by Sebastian Tomczak and are
dedicated to the public domain under CC0 1.0 Universal. The application source
remains MIT licensed and the ROM still runs on a base 4 MiB N64 without an
Expansion Pak.

This release is **emulator-verified**. Physical-console boot, flashcart/EEPROM
compatibility, analogue output, and sustained load remain gated by
`docs/HARDWARE_TEST.md`; v0.12 is not described as hardware-qualified.
