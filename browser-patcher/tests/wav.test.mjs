import test from "node:test";
import assert from "node:assert/strict";
import { decodePcmWav } from "../src/wav.mjs";

function pcmWav({ bits = 16, channels = 2, rate = 44100 } = {}) {
  const frames = 3;
  const bytesPerSample = bits / 8;
  const blockAlign = channels * bytesPerSample;
  const dataLength = frames * blockAlign;
  const bytes = new Uint8Array(44 + dataLength);
  const view = new DataView(bytes.buffer);
  bytes.set(new TextEncoder().encode("RIFF"), 0);
  view.setUint32(4, bytes.length - 8, true);
  bytes.set(new TextEncoder().encode("WAVEfmt "), 8);
  view.setUint32(16, 16, true);
  view.setUint16(20, 1, true);
  view.setUint16(22, channels, true);
  view.setUint32(24, rate, true);
  view.setUint32(28, rate * blockAlign, true);
  view.setUint16(32, blockAlign, true);
  view.setUint16(34, bits, true);
  bytes.set(new TextEncoder().encode("data"), 36);
  view.setUint32(40, dataLength, true);
  for (let frame = 0; frame < frames; frame += 1) {
    for (let channel = 0; channel < channels; channel += 1) {
      const offset = 44 + frame * blockAlign + channel * bytesPerSample;
      const value = frame === 0 ? -.5 : frame === 1 ? 0 : .5;
      if (bits === 8) view.setUint8(offset, Math.round(value * 128 + 128));
      else if (bits === 16) view.setInt16(offset, Math.round(value * 32768), true);
      else if (bits === 24) {
        const integer = Math.round(value * 8388608);
        view.setUint8(offset, integer & 0xff);
        view.setUint8(offset + 1, (integer >>> 8) & 0xff);
        view.setUint8(offset + 2, (integer >>> 16) & 0xff);
      } else {
        view.setInt32(offset, Math.round(value * 2147483647), true);
      }
    }
  }
  return bytes;
}

for (const bits of [8, 16, 24, 32]) {
  test(`decodes and downmixes ${bits}-bit integer PCM WAV`, () => {
    const decoded = decodePcmWav(pcmWav({ bits }));
    assert.equal(decoded.sourceRate, 44100);
    assert.equal(decoded.channels, 2);
    assert.equal(decoded.bitsPerSample, bits);
    assert.equal(decoded.data.length, 3);
    assert.ok(Math.abs(decoded.data[0] + .5) < .01);
    assert.ok(Math.abs(decoded.data[2] - .5) < .01);
  });
}

test("rejects malformed WAV data", () => {
  assert.throws(() => decodePcmWav(new Uint8Array(44)), /not a RIFF\/WAVE/);
  const truncated = pcmWav();
  new DataView(truncated.buffer).setUint32(40, 9999, true);
  assert.throws(() => decodePcmWav(truncated), /extends beyond the file/);
});
