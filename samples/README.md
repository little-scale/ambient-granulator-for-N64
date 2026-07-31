# Samples

Put playable PCM WAV files in this directory and rebuild. Top-level WAV files
are sorted by filename and converted into the ROM's `NDSGRN01` bank at 32 kHz
mono PCM16.

The five piano WAV files currently bundled here were created by Sebastian
Tomczak and dedicated to the public domain under CC0 1.0 Universal; see
[LICENSE.md](LICENSE.md). When this directory contains no WAVs, the builder
instead generates a short procedural `INIT DRONE` so the ROM remains
immediately playable.

`padding/24-seconds-silence.wav` is a reproducible 24-second digital-silence
source used only to reserve writable cartridge space. It is not entered in the
playable sample table, so randomized startup cannot select silence. Removing
or replacing samples in the offline browser patcher makes this reserve
available for custom audio.

Regenerate the padding source with:

```sh
node tools/generate-padding-sample.mjs
```
