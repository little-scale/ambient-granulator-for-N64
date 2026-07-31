# Ambient Granulator for Nintendo 64

**Current release: v0.12 — emulator-verified; physical-console acceptance
pending.**

Ambient Granulator for N64 is a native granular performance instrument in the
same family as Ambient Granulator for NDS, GBA, and GameCube. It keeps the
family's monochrome tracker/waveform interface, sample-clock grain scheduler,
stereo reverb and Freeze behaviour, post-reverb filters, `NDSGRN01` sample-bank
compatibility, and B-modified editing grammar while rebuilding the hardware
layer for the Nintendo 64.

The first N64 implementation is deliberately designed for an unexpanded
4 MiB console. It renders eight overlapping PCM16 grain voices at 32 kHz,
feeds a four-line stereo feedback delay network, and keeps only the selected
sample in RAM. The bank remains in the ROM filesystem. An Expansion Pak is not
required.

See [docs/AMBIENT_GRANULATOR_FAMILY.md](docs/AMBIENT_GRANULATOR_FAMILY.md) for
the standalone family definition and [docs/N64_ARCHITECTURE.md](docs/N64_ARCHITECTURE.md)
for N64-specific design decisions.

## Quick start

1. Download the newest `.z64` ROM from [GitHub
   Releases](https://github.com/little-scale/ambient-granulator-for-N64/releases/latest).
2. Open it in Ares or copy it to an N64 flashcart.
3. Let Kiosk Mode evolve unattended, or touch any controller input to take
   over. Hold A for continuous complete grain bursts, tap B for one burst, and
   press Start to switch between the Waveform and Control views.

Each boot chooses a sample and grain playhead position from the embedded bank,
selects a pitch transposition from -7, 0, +7, or +12 semitones, and starts the
factory eight-grain burst there. After that burst has primed the reverb, Freeze
engages automatically so the instrument opens on a randomized sustained
texture. The same startup seed also varies the grain engine's initial position
offsets. One eight-byte block in the cartridge's 4-kilobit EEPROM advances the
seed between boots and remembers the last sample, preventing an immediate
repeat when the bank contains alternatives.

The Waveform view is the default. While no controller input has been observed,
`KIOSK MODE` appears at the bottom of that view. Every independently randomized
30–60 seconds, Kiosk Mode thaws the reverb, loads a different random sample
where possible, chooses a new random playhead and a pitch from -12, -7, 0, +7,
or +12 semitones, launches the current eight-grain preset, and refreezes after
the burst has primed the effect. Any button, D-pad/C-button action, trigger, or
analog movement outside the normal deadzone permanently ends Kiosk Mode for
that boot; the same input is then handled normally.

The v0.12 controls, visuals, randomized startup, Kiosk Mode, seamless
Kiosk sample transitions, EEPROM state, sample loading, stereo audio, and
sustained display presentation are confirmed in Ares v148. Physical-console
qualification remains pending.

## Controls

| N64 control | Action |
| --- | --- |
| Any input during Kiosk Mode | Permanently leave Kiosk Mode for this boot |
| Hold A | Continuously produce complete grain bursts |
| Tap B | Trigger one configured burst |
| D-pad | Navigate the two-column parameter grid |
| B + Left/Right | Fine parameter edit |
| B + Down/Up | Coarse parameter edit |
| L | Toggle reverb Freeze |
| R | Toggle synchronized/free timing |
| Analog stick X/Y | Live pan / pitch offset |
| C-Left / C-Right | Move sample playhead |
| C-Down / C-Up | Decrease / increase grain Range |
| Start | Switch Control / Waveform view |
| Z | Open or close the sample browser |
| A or B in browser | Load selected sample |
| Z + Start | Restore the factory preset |

The edit grammar follows the NDS and GameCube versions: directions alone move
the cursor, B plus a direction edits, and releasing B without an edit triggers
a burst. On the Waveform view, D-pad left/right also moves the playhead when B
is not held.

## Build

Docker Desktop is the only cross-toolchain prerequisite. The setup is
project-local and pins both the stable libdragon source revision and compiler
container digest in `tools/`:

```sh
scripts/setup-toolchain.sh
scripts/build.sh
```

The playable output is `n64_ambient_granulator.z64`. The build creates an
`NDSGRN01` bank from every top-level WAV in `samples/`, sorted by filename.
With no playable WAVs present, it generates a short synthetic `INIT DRONE`, so
a clean checkout always boots into a playable instrument.

The libdragon stable branch is used because its public API is backward
compatible. On Apple Silicon, the current official container is run through
Docker Desktop's x86-64 compatibility layer because its published `latest`
manifest presently lacks an ARM64 runtime. Setup handles that automatically.

## Samples

Drop mono or stereo PCM WAV files in `samples/` and rebuild. The dependency-free
bank builder accepts 8-, 16-, 24-, or 32-bit integer PCM, downmixes channels,
resamples to 32 kHz, peak-normalises non-silent material to -0.3 dBFS, writes
little-endian PCM16, and stores a CRC32 per sample.

To keep the cartridge reliable on the base 4 MiB console, each source is
limited to 24 seconds and the complete bank to 60 MiB.

The bank format is the shared `NDSGRN01` version 1 format. The N64 reader also
accepts the family's 16.384 kHz and 48 kHz PCM16 banks and resamples them at
grain playback time. Only the selected sample is decoded into native-endian
RAM. A separate 24-second digital-silence source pads the embedded bank with
1.46 MiB of non-playable reserve, giving the offline patcher room for custom
audio without letting randomized startup select a silent placeholder.

## Offline sample patcher

Open
`browser-patcher/standalone/n64-granulator-patcher.html` directly in a current
browser. It is a single offline file: there is no upload, account, server, API,
or package installation. Load a compatible release `.z64`, then add audio and
preview, trim, rename, gain-adjust, reorder, remove, or clear samples before
downloading a patched ROM.

The patcher reads and CRC-checks the embedded bank, converts imported audio to
N64-native 32 kHz mono PCM16, and shows the exact fixed bank capacity. It also
enforces 64 sample slots and a 24-second per-sample ceiling for the base 4 MiB
console. Export preserves the ROM size, complete N64 header, DragonFS layout,
and every byte outside the original bank slot.

The dependency-free patcher suite builds the standalone file and checks bank
conversion, WAV decoding, real-ROM discovery, false-signature rejection,
in-place patching, and offline packaging:

```sh
npm run patcher:test
```

## Verification

```sh
npm test
```

The host suite checks parameter movement and clamping, timing and range
semantics, pitch ratios, bank parsing and CRC rejection, grain output, stereo
panning, reverb Freeze, and output-filter behaviour. The browser-patcher suite
checks the editable bank and ROM export path. Both run without the N64
cross-toolchain.

## Running

For emulation, the project runner selects Ares Homebrew Mode, disables the
Expansion Pak, and uses synchronous integer-scaled SD video presentation. The
program assembles the UI in a private canvas and uses the N64 graphics processor
to copy each completed frame into the display queue, avoiding partial-frame
scanout in accelerated emulators:

```sh
scripts/run-emulator.sh
```

For hardware, copy the `.z64` ROM to a 64drive, EverDrive64, or SummerCart64.
Initial releases should be described as emulator-verified until the checklist in
[docs/HARDWARE_TEST.md](docs/HARDWARE_TEST.md) has been completed on a console.

## Releasing

Source publication is separate from a binary release. Generated ROMs remain
ignored by Git. See [RELEASING.md](RELEASING.md) for the family’s clean-commit,
immutable annotated-tag, checksum, asset, sample-licence, and hardware-claim
procedure.

## Current scope

Implemented:

- eight-voice, sample-clock granular engine with synchronized and free timing;
- per-grain position, semitone, cent, timing, and pan divergence;
- independent gain and volume;
- four-line stereo FDN reverb with sub-unity 99.9% feedback and true Freeze;
- stereo post-reverb HPF/LPF and output peak metering;
- live/current worst-case audio render load and buffer-fault diagnostics;
- Control, Waveform, and sample-browser views in the family visual grammar;
- synchronized private-canvas display presentation and full-height live grain
  markers;
- `NDSGRN01` bank generation, parsing, CRC validation, and endian conversion;
- project-local Docker/libdragon toolchain and host regression suite;
- single-file offline browser patcher with sample editing, exact capacity and
  memory guards, and in-place `.z64` export.

Not part of this first N64 port:

- microphone capture or network/OSC control;
- Controller Pak preset storage;
- physical-console qualification.

## Licence

The software is MIT licensed; see [LICENSE](LICENSE). Sebastian Tomczak created
the five bundled piano recordings and dedicated them to the public domain under
CC0 1.0 Universal; see [samples/LICENSE.md](samples/LICENSE.md). Any future
user-supplied samples retain their own licences. The generated `INIT DRONE` is
procedural and may be redistributed with the ROM.
