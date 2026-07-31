# Ambient Granulator for Nintendo 64 v0.1

Version 0.1 is the first public Nintendo 64 release of Ambient Granulator. It
brings the family’s monochrome tracker/waveform interface and performance
grammar to a standard base-memory N64 while rebuilding the synthesis, effects,
storage, controller, and display layers for libdragon.

The instrument provides eight overlapping PCM16 grain voices, sample-accurate
free and tempo-synchronised scheduling, position/pitch/timing/pan divergence,
stereo feedback-delay-network reverb with true Freeze, post-reverb high-pass
and low-pass filters, meters, and audio deadline diagnostics. Control,
Waveform, and sample-browser pages remain active while audio runs.

The release ROM contains five original piano recordings created by Sebastian
Tomczak and dedicated to the public domain under CC0 1.0 Universal. The source
build converts them reproducibly to a streamed 32 kHz `NDSGRN01` bank and runs
without an Expansion Pak.

Controls, navigation, grain generation, stereo audio, sample loading, waveform
visuals, full-height live grain markers, and stable synchronized frame
presentation have been confirmed in Ares v148. The host DSP and sample-bank
regression suite passes, including sanitizer checks performed during
development.

This release is **emulator-verified**. Physical-console boot, flashcart
compatibility, analogue output, and sustained load remain gated by
`docs/HARDWARE_TEST.md`; v0.1 is not described as hardware-qualified.
