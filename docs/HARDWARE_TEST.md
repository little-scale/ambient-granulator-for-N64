# N64 physical-hardware acceptance

Record console region/revision, video connection, flashcart and firmware, ROM
SHA-256, Expansion Pak presence, and test duration.

## Boot and display

- Boot the ROM from 64drive, EverDrive64, or SummerCart64.
- Cold-boot at least five times and confirm the sample changes on every boot
  when more than one bank entry is present; verify the flashcart has selected
  4-kilobit EEPROM from the ROM's homebrew metadata.
- Confirm Control view is legible inside the television safe area.
- Switch between Control and Waveform repeatedly while audio continues.
- Verify monochrome glyphs, selected-value inversion, waveform, dashed Range
  guides, playhead, full-height grain markers, and stereo meters.
- Leave each view visible for two minutes and confirm there are no partial,
  horizontally split, or flickering frames.
- Repeat on PAL and NTSC hardware when available.

## Audio and controls

- Leave the default patch running for ten minutes.
- Confirm no gaps, repeating clicks, pitch drift, or controller lag.
- Confirm `ERR 0` throughout and record the highest displayed `MAX` DSP load.
- Exercise all eight grains with 500 ms length and minimum interval.
- Test hard-left, centre, and hard-right pan with stereo capture.
- Sweep Pitch, Fine, Range, Jitter, Length, Attack, Release, Gain, and Volume.
- Compare free timing with every synchronized division at 40, 98, and 240 BPM.
- Hold Freeze for 60 seconds at 100% wet, then introduce dry grains below
  100% wet and confirm the frozen field is unchanged.
- Toggle Freeze repeatedly and sweep Damp, Size, HPF, and LPF.
- Load every bank sample and confirm its name and waveform.

## Memory and compatibility

- Boot without an Expansion Pak.
- Test the largest supported sample and confirm a failed oversized load leaves
  the current sample working.
- Cold-boot the ROM at least five times from the flashcart.

## Sign-off

Do not describe a release as hardware-qualified until the checklist is
complete with zero unexplained audio discontinuities. Emulator results alone
support only “emulator-verified” wording.
