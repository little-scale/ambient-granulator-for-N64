import test from "node:test";
import assert from "node:assert/strict";
import {
  DATA_OFFSET,
  FAMILY_RATE,
  MAX_SAMPLE_FRAMES,
  TARGET_RATE,
  buildBank,
  crc32,
  decodeBank,
  estimatedBankBytes,
  makeSample,
  normalizeSamples,
  preparedFrameCount,
  resampleSample,
} from "../src/bank.mjs";

function tone(name = "TEST TONE", rate = 48000, frames = 4800) {
  const data = new Float32Array(frames);
  for (let index = 0; index < frames; index += 1)
    data[index] = Math.sin(index * Math.PI * 2 * 440 / rate) * .5;
  return makeSample({ name, sourceRate: rate, data, origin: "TEST" });
}

test("builds and decodes a fixed-capacity N64 bank", () => {
  const samples = [tone("ONE"), tone("TWO", 32000, 1600)];
  const capacity = 128 * 1024;
  const bank = buildBank(samples, capacity);
  assert.equal(bank.length, capacity);
  const decoded = decodeBank(bank);
  assert.equal(decoded.capacity, capacity);
  assert.equal(decoded.sampleRate, TARGET_RATE);
  assert.equal(decoded.samples.length, 2);
  assert.deepEqual(decoded.samples.map(sample => sample.name), ["ONE", "TWO"]);
  assert.ok(decoded.used < capacity);
  assert.equal(preparedFrameCount(samples[0]), 3200);
  assert.equal(estimatedBankBytes(samples), decoded.used);
  assert.ok(bank.subarray(decoded.used).every(byte => byte === 0));
});

test("opens a family 48 kHz bank and converts it to N64-native 32 kHz", () => {
  const source = buildBank([tone()], 64 * 1024, FAMILY_RATE);
  const opened = decodeBank(source);
  assert.equal(opened.sampleRate, FAMILY_RATE);
  const converted = buildBank(opened.samples, 64 * 1024);
  assert.equal(decodeBank(converted).sampleRate, TARGET_RATE);
});

test("normalises imported audio to the family -0.3 dB peak", () => {
  const normalized = normalizeSamples(new Float32Array([-.25, 0, .5]));
  const peak = Math.max(...normalized.map(Math.abs));
  assert.ok(Math.abs(peak - Math.pow(10, -0.3 / 20)) < 1e-6);
});

test("resampler produces finite bounded PCM and rejects overlong samples", () => {
  const sample = tone("RESAMPLE", 44100, 4410);
  const output = resampleSample(sample);
  assert.equal(output.length, 3200);
  assert.ok(output.every(value => Number.isFinite(value)
    && value >= -1 && value <= 1));

  const overlong = makeSample({
    name: "TOO LONG",
    sourceRate: TARGET_RATE,
    data: new Float32Array(MAX_SAMPLE_FRAMES + 1),
  });
  assert.throws(() => buildBank([overlong], (MAX_SAMPLE_FRAMES + DATA_OFFSET) * 2),
    /24-second N64 memory limit/);
});

test("CRC32 matches the standard check value and corruption is rejected", () => {
  assert.equal(crc32(new TextEncoder().encode("123456789")), 0xcbf43926);
  const bank = buildBank([tone()], 64 * 1024);
  const corrupted = bank.slice();
  const view = new DataView(corrupted.buffer);
  const pcmOffset = view.getUint32(64 + 32, true);
  corrupted[pcmOffset] ^= 0x01;
  assert.throws(() => decodeBank(corrupted), /failed its CRC check/);
});
