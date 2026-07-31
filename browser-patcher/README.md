# Nintendo 64 Ambient Granulator standalone sample patcher

This is a single-file, offline browser editor for Ambient Granulator for
Nintendo 64. It does not upload audio, call an API, require an account, or need
a local web server.

Open `standalone/n64-granulator-patcher.html` directly in a current browser.
Load a compatible release `.z64` ROM, edit its embedded sample pool, and
download a patched ROM. The patcher can:

- validate the big-endian N64 header and identify the real DragonFS bank while
  ignoring duplicate signature text in the program code;
- CRC-check all samples before allowing a ROM to be edited;
- decode multiple browser-supported audio files and downmix them to mono;
- peak-normalise imported audio to -0.3 dBFS;
- preview, rename, trim, gain-adjust, reorder, remove, and clear samples;
- convert audio to signed PCM16 mono at 32 kHz with a cached 32-tap
  Blackman-windowed sinc resampler;
- open the family's 16.384 kHz, 32 kHz, and 48 kHz `NDSGRN01` banks and write
  the N64-native 32 kHz format;
- enforce the fixed ROM bank capacity, 64-entry limit, and 24-second
  per-sample limit for an unexpanded 4 MiB console; and
- safely replace the bank in place without resizing the ROM or changing its
  64-byte header or any bytes outside the reserved slot.

The standard libdragon IPL3 used by this project deliberately leaves the
advisory N64 header checksum field at zero. The patcher therefore preserves
the complete header byte-for-byte instead of applying a retail CIC checksum.

## Use

1. Open `standalone/n64-granulator-patcher.html`.
2. Load `ambient-granulator-for-n64-v0.11.z64` or a newer compatible release.
3. Add audio, edit the pool, and preview the prepared samples.
4. Choose **EXPORT PATCHED ROM** and load the resulting `.z64` in Ares or on a
   flashcart.

All source audio and ROM processing remains inside the browser tab.

## Rebuilding and testing

The finished HTML is generated in `standalone/`. Rebuilding and testing the
authoring sources requires only Node.js; there are no packages to install:

```sh
npm test
npm run build
```
