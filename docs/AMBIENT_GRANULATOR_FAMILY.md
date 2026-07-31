# The Ambient Granulator family

## Purpose

Ambient Granulator is a family of native Nintendo homebrew instruments that
turn a short recorded sound into an open-ended ambient performance. Each
version is an instrument first and a technical demonstration second. It should
invite a player to locate a compelling point in a waveform, loosen that point
into a cloud of grains, and let the cloud become a slowly changing stereo
space.

The family is not defined by identical source code. It is defined by musical
behaviour, parameter meaning, interaction grammar, and a restrained visual
language. A port is successful when a player familiar with one version can
recognise and perform another immediately, even though the audio and hardware
layers may be entirely different.

This definition is derived from the NDS, GBA, and GameCube implementations.
The NDS supplies the clearest original interaction and parameter language; the
GBA demonstrates how to preserve that language under severe CPU, memory, and
screen constraints; the GameCube demonstrates a higher-polyphony television
port with a direct audio thread and two switchable views.

## Platform expressions

| Platform | Audio character | Interface and platform expression |
| --- | --- | --- |
| NDS | 16.384 kHz PCM16, four grain voices, four-line FDN | Dual-screen editor/waveform, touch performance, microphone capture, sample browser, OSC, patchable NitroFS bank |
| GBA | 16.384 kHz PCM8, four grain voices, four-line FDN | 240x160 Performance/Edit views, compact `GBAGRN01` bank, SRAM-varied opening gesture, offline ROM patcher |
| GameCube | 48 kHz PCM16, sixteen grain voices, eight-line diffused FDN | Switchable 320x240 TV views, dual sticks, transient jumps, phasers, embedded bank plus SD2SP2 override |
| N64 | 32 kHz PCM16, eight grain voices, four-line FDN | Switchable 320x240 TV views, analog live pan/pitch, C-direction position/range, ROM sample browser |

The scale changes, but the instrument remains recognizable: position becomes
cloud, a complete burst becomes gesture, and the reverb becomes memory.

## The musical idea

The instrument has three coupled timescales:

1. **Microscopic:** a grain reads one short, enveloped window from a source
   sample. Its position, pitch, fine tune, and pan may differ from its
   neighbours.
2. **Gestural:** a trigger produces a complete burst of grains. Holding the
   performance gate repeats complete bursts without cutting a burst off at
   release.
3. **Atmospheric:** the stereo reverb retains and diffuses the gesture. High
   feedback produces a long but decaying field; Freeze turns that field into a
   non-decaying state and stops new material entering it.

The result should remain musically useful at all parameter extremes. Schedulers
run from the audio clock rather than the display clock. Envelopes prevent
ordinary grains from clicking. Randomness is bounded, deterministic from a
seed, and applied independently to each grain.

The family is also self-auditioning. A clean boot should produce an opening
grain gesture without requiring the player to discover a controller mapping.
The NDS and GBA turn that gesture into an initial frozen atmosphere; the
GameCube performs a simpler automatic audition. Reset remains deterministic
and returns to the canonical factory voice below.

## Family invariants

### Sound engine

- The source is a named sample chosen from an embedded or external bank.
- A visible playhead identifies the centre position.
- Positive Range is bipolar around the centre. Negative Range is
  forward-only. Zero fixes every grain to the centre.
- Pitch has a semitone component and a cent component. Each has independent
  per-grain deviation.
- Timing can be free in milliseconds or synchronized by BPM and note
  denominator.
- Jitter is a percentage of the active interval and works in both timing
  modes.
- A trigger launches a configured multi-grain burst; a gate repeats complete
  bursts.
- Attack and Release are percentages of grain duration.
- Gain changes source/clip level before Volume changes performance output
  level.
- Pan is a centre with independent per-grain divergence.
- Reverb is a dry/wet crossfade, not a send-only control.
- Feedback remains below unity through 99.9%. Freeze alone uses unity
  feedback, blocks new reverb input, and bypasses damping while leaving saved
  values untouched.
- HPF and LPF operate after the wet/dry mix, so they also shape a frozen field
  without changing the audio circulating inside the reverb.
- Output meters describe the final post-filter signal.

### Interface

- The palette is strictly monochrome: a white editor and a black performance
  surface.
- Text uses a compact 5x7 tracker-like font in 8-pixel cells.
- The Control view is a spatial two-column grid with section rules.
- The selected value is inverted white-on-black.
- The Waveform view contains a white waveform, solid playhead, dashed Range
  boundaries, and short markers at actual grain starts.
- Plain D-pad input navigates. B-modified D-pad input edits.
- Left/right is the fine edit and down/up is the coarse edit.
- A quick B gesture still triggers a burst.
- L is the immediate Freeze gesture wherever the platform has an L control.
- The display never owns the musical clock. Audio continues through view
  changes, browsing, and ordinary edits.

### Factory voice

The canonical reset is:

| Parameter | Value |
| --- | ---: |
| Range | ±24 display pixels |
| Pitch / Fine | 0 semitones / 0 cents |
| Pitch dev / Fine dev | 0 / 0 |
| Clock | Sync |
| BPM / Division | 98 / 1/8 |
| Free interval / Jitter | 120 ms / 20% |
| Grains | 8 |
| Length | 420 ms |
| Attack / Release | 50% / 50% |
| Gain / Volume | 0 dB / 100% |
| Pan / Pan divergence | 0% / 50% |
| Reverb | 100% wet |
| Feedback | 99.9% |
| Size / Damp | 100% / 10% |
| Freeze | Off |
| HPF / LPF | Off / platform-appropriate default |

The GBA uses a 4 kHz default LPF to soften PCM8 edges. Higher-fidelity PCM16
ports use LPF bypass by default. A port may reduce voice count or simplify the
reverb topology, but it must not silently change what the visible parameters
mean.

## Shared parameter vocabulary

| Group | Parameters |
| --- | --- |
| Position and tuning | Range, Pitch, Fine, Pitch Dev, Fine Dev |
| Timing | Clock, BPM, Division, Interval, Jitter |
| Grain | Grains, Length, Attack, Release, Gain, Volume, Pan, Pan Dev |
| Space | Reverb, Feedback, Size, Damp, Freeze |
| Output | HPF, LPF |

Platform-only parameters may be added after the shared set when hardware makes
them musically meaningful, as the GameCube phaser and polyphony controls do.
They should not displace or rename the shared vocabulary.

## Shared data language

PCM16 platforms use the versioned `NDSGRN01` sample bank:

- 64-byte header;
- up to 64 fixed 64-byte directory entries;
- UTF-8-ish short names stored as bytes;
- little-endian mono PCM16 payloads;
- one bank sample rate;
- per-entry CRC32.

Little-endian storage is deliberate. Big-endian consoles must decode it rather
than cast the payload. A port may use a platform-specific bank when storage
requires it—the GBA's `GBAGRN01` PCM8 bank is the example—but its authoring
workflow and naming rules should remain equivalent.

## What may change

A port should embrace its hardware:

- simultaneous screens may become switchable views;
- touch may become a stick, buttons, mouse, or pointer;
- voice count and DSP topology may scale with available compute;
- sample rate, buffering, storage, and encoding will vary;
- microphone, networking, SD access, or additional effects may be absent;
- a platform-specific filter default may compensate for its PCM path.

These differences should be documented as deliberate adaptations, not hidden
as implementation details.

## Quality bar

Every port should have:

- a reproducible, pinned build;
- host tests for platform-neutral timing, position, pitch, envelope, pan,
  reverb, Freeze, filters, and sample-bank validation;
- an emulator boot and audio regression where practical;
- visible underrun or render-load diagnostics during development;
- a physical-hardware acceptance checklist;
- clear wording that distinguishes emulator verification from console
  qualification.

The final test is experiential: start from a clean reset, touch only position,
Range, Pitch, Freeze, and one timing control, and the instrument should already
make a coherent, evolving ambient performance.
