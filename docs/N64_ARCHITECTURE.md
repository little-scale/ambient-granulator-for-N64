# N64 architecture

## Translation of the family

The N64 port uses a 320x240, 32-bit framebuffer and the same logical canvas as
the GameCube version. Control and Waveform are switchable with Start. The
controller mapping preserves A gate, B burst/edit, D-pad navigation, L Freeze,
R clock mode, analog live pan/pitch, and C-direction live playhead/Range.

Z opens a sample browser because the N64 controller has no X/Y face buttons.
Z+Start is the explicit reset chord. There is no exit gesture: cartridge
software has no universal loader-return contract.

Waveform is the default view. Kiosk Mode remains active only while the complete
controller state has stayed neutral since boot. Digital buttons and triggers,
C/D-pad actions, and analog or C-stick movement at or beyond the normal
12-unit deadzone permanently hand control to the performer for that boot.

## Display

The UI is assembled by the CPU in a private 320x240 RGBA8888 canvas. Once the
canvas is complete, the N64 Reality Display Processor copies it to one of three
RGBA8888 Video Interface framebuffers. An RDP completion callback offers the
finished target to libdragon's display queue and releases the private canvas
for the CPU. The CPU never overwrites that canvas while the copy is in flight.
This prevents an accelerated emulator scanout—or physical VI—from observing
CPU writes while a frame is still being assembled, without imposing a timed
RSP wait on every frame.

A 32-bit display surface permits `FILTERS_DISABLED` at 320-pixel width, avoiding
VI resampling of the one-pixel monochrome font. Text drawing is clipped to the
39-cell safe width and box primitives are kept within framebuffer bounds.

The Ares runner enables Homebrew Mode, selects the base 4 MiB console, disables
interframe blending, uses an exact 2x integer output scale, and disables the
threaded Metal presenter for deterministic presentation on variable-refresh
Macs. Normal N64 VI processing and SD internal rendering remain enabled so Ares
follows the cartridge's VI-origin swaps. These are test settings, not
requirements imposed on real hardware.

## Audio

- Output: stereo signed PCM16 through libdragon's Audio Interface support.
- Requested rate: 32 kHz; the actual region-correct rate reported by
  `audio_get_frequency()` drives all scheduler and pitch calculations.
- Buffering: four libdragon buffers filled by its audio callback.
- Startup: one explicit silent queue write primes the first AI DMA after the
  callback is registered; completion interrupts sustain the pull loop.
- Random start: libdragon IPL3 boot entropy and the CPU tick counter select the
  initial bank entry, playhead, and pitch from -7/0/+7/+12 semitones, and seed
  the opening grain offsets. The eight-grain factory burst enters the reverb
  before Freeze is armed, avoiding an empty frozen network. One
  eight-byte EEPROM block advances the seed across deterministic emulator
  launches and records the previous bank entry so it is not immediately
  repeated. If EEPROM is unavailable, startup falls back to boot entropy.
- Kiosk evolution: while no human input has ever been observed, a tick-based
  scheduler independently selects a 30–60 second interval for each cycle. It
  advances a separate seed, avoids the current sample when alternatives
  exist, chooses a new playhead and -12/-7/0/+7/+12 semitone pitch, thaws the
  existing tail, injects the eight-grain preset, and rearms Freeze only after
  all scheduled grains have entered the reverb. Sample file I/O remains in
  the main loop, but does not pause the Audio Interface: while the engine is
  idle, the next entry streams into the reusable sample buffer as the callback
  continues circulating the frozen reverb. A short interrupt guard atomically
  publishes the completed sample, pitch, grain burst, and thaw. The audio
  callback still performs only synthesis, effects, and the final freeze-arm
  decision.
- Synthesis: eight software grain voices with linear source interpolation and
  Q16.16 positions.
- Reverb: four delay lines, Hadamard feedback mixing, stereo orthogonal
  input/output encoding, one-pole damping, and variable tap lengths.
- Filters: independent first-order stereo HPF and LPF after wet/dry mixing.
- Meter: final stereo peak plus a two-second peak hold.
- Diagnostics: current/worst callback deadline percentage and buffer-fault
  count, measured from the hardware tick counter.

All DSP memory is allocated before audio starts. The callback performs no file
I/O or allocation. Parameter integers are snapshotted at the start of a block.

## Memory

The base console has 4 MiB RDRAM. The design budget is:

| Item | Approximate size |
| --- | ---: |
| Three 320x240 RGBA8888 framebuffers | 900 KiB |
| Private 320x240 RGBA8888 UI canvas | 300 KiB |
| Four-line maximum reverb storage | below 256 KiB |
| Engine, audio buffers, UI state | below 100 KiB |
| Selected decoded sample | variable, bounded at load time |
| libdragon, executable, heap margin | remaining memory |

The complete bank stays in ROM through DragonFS. Only the selected entry is
allocated and endian-decoded. A single buffer is sized to the bank's largest
entry before audio starts, then reused for every selection. CRC validation and
endian decoding use a 4 KiB streaming window, so changing samples never keeps
duplicate full-size encoded or decoded copies in RDRAM.

## Sample bank

The port reads `rom://sample_bank.bin`. It accepts `NDSGRN01` version 1 banks
at 16,384, 32,000, or 48,000 Hz. The source rate is part of the Q16 playback
step, so no whole-sample resampling is required at load time.

The repository builder creates 32 kHz banks. Its no-input synthetic sample is
only a reproducible boot/audition fallback; dropping WAVs into `samples/`
replaces it.

## Known limits of the first implementation

- Switching samples briefly pauses and drains audio for pointer safety.
- Grain markers cross the audio/UI boundary through a fixed single-producer,
  single-consumer ring. If the UI falls behind, markers are dropped rather
  than blocking audio.
- Controller Pak preset storage and flashcart SD bank overrides are deferred.
- The software DSP has conservative voice and delay-line counts until measured
  on a physical console.
