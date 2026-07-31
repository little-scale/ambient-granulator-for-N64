#!/usr/bin/env node

import { mkdir, readFile, readdir, writeFile } from "node:fs/promises";
import { basename, extname, resolve } from "node:path";

const ROOT = resolve(import.meta.dirname, "..");
const TARGET_RATE = 32000;
const MAX_SAMPLES = 64;
const MAX_SAMPLE_FRAMES = TARGET_RATE * 24;
const MAX_BANK_BYTES = 60 * 1024 * 1024;
const HEADER_SIZE = 64;
const ENTRY_SIZE = 64;
const DATA_OFFSET = HEADER_SIZE + ENTRY_SIZE * MAX_SAMPLES;
const TARGET_PEAK = 10 ** (-0.3 / 20);

function u16le(bytes, offset) {
  return bytes[offset] | (bytes[offset + 1] << 8);
}

function u32le(bytes, offset) {
  return (bytes[offset] | (bytes[offset + 1] << 8)
    | (bytes[offset + 2] << 16) | (bytes[offset + 3] << 24)) >>> 0;
}

function decodeWav(bytes) {
  if (bytes.toString("ascii", 0, 4) !== "RIFF"
      || bytes.toString("ascii", 8, 12) !== "WAVE")
    throw new Error("not a RIFF/WAVE file");

  let format;
  let data;
  for (let offset = 12; offset + 8 <= bytes.length;) {
    const id = bytes.toString("ascii", offset, offset + 4);
    const length = u32le(bytes, offset + 4);
    const start = offset + 8;
    if (start + length > bytes.length)
      throw new Error(`truncated ${id} chunk`);
    if (id === "fmt ") {
      format = {
        tag: u16le(bytes, start),
        channels: u16le(bytes, start + 2),
        rate: u32le(bytes, start + 4),
        blockAlign: u16le(bytes, start + 12),
        bits: u16le(bytes, start + 14),
      };
    } else if (id === "data") {
      data = bytes.subarray(start, start + length);
    }
    offset = start + length + (length & 1);
  }
  if (!format || !data)
    throw new Error("WAV is missing fmt or data");
  if (format.tag !== 1 || format.channels < 1 || format.channels > 8
      || ![8, 16, 24, 32].includes(format.bits) || format.rate < 1000)
    throw new Error("only 8/16/24/32-bit integer PCM WAV is supported");

  const bytesPerSample = format.bits / 8;
  const frames = Math.floor(data.length / format.blockAlign);
  const mono = new Float64Array(frames);
  for (let frame = 0; frame < frames; frame++) {
    let sum = 0;
    for (let channel = 0; channel < format.channels; channel++) {
      const at = frame * format.blockAlign + channel * bytesPerSample;
      let value;
      if (format.bits === 8)
        value = (data[at] - 128) / 128;
      else if (format.bits === 16)
        value = data.readInt16LE(at) / 32768;
      else if (format.bits === 24) {
        value = data[at] | (data[at + 1] << 8) | (data[at + 2] << 16);
        if (value & 0x800000) value |= 0xff000000;
        value /= 8388608;
      } else {
        value = data.readInt32LE(at) / 2147483648;
      }
      sum += value;
    }
    mono[frame] = sum / format.channels;
  }
  return { rate: format.rate, mono };
}

function resample(data, sourceRate) {
  if (data.length < 2)
    throw new Error("sample must contain at least two frames");
  const length = Math.max(2, Math.round(data.length * TARGET_RATE / sourceRate));
  const output = new Float64Array(length);
  const scale = (data.length - 1) / (length - 1);
  for (let i = 0; i < length; i++) {
    const position = i * scale;
    const first = Math.floor(position);
    const fraction = position - first;
    const second = Math.min(first + 1, data.length - 1);
    output[i] = data[first] + (data[second] - data[first]) * fraction;
  }
  return output;
}

function normalizeAndEncode(data) {
  let peak = 0;
  for (const value of data)
    peak = Math.max(peak, Math.abs(value));
  const gain = peak > 0 ? TARGET_PEAK / peak : 1;
  const output = Buffer.alloc(data.length * 2);
  for (let i = 0; i < data.length; i++) {
    const value = Math.max(-1, Math.min(1, data[i] * gain));
    output.writeInt16LE(Math.max(-32768,
      Math.min(32767, Math.round(value * 32767))), i * 2);
  }
  return output;
}

function syntheticDrone() {
  const length = TARGET_RATE * 6;
  const data = new Float64Array(length);
  let noise = 0x4e363447;
  for (let i = 0; i < length; i++) {
    const time = i / TARGET_RATE;
    noise ^= noise << 13;
    noise ^= noise >>> 17;
    noise ^= noise << 5;
    const air = ((noise >>> 8) / 0xffffff - 0.5) * 0.04;
    const breathe = 0.72 + 0.28 * Math.sin(2 * Math.PI * 0.09 * time);
    data[i] = breathe * (
      0.52 * Math.sin(2 * Math.PI * 55 * time)
      + 0.28 * Math.sin(2 * Math.PI * 82.41 * time + 0.4)
      + 0.16 * Math.sin(2 * Math.PI * 110 * time + 1.1)) + air;
  }
  return { name: "INIT DRONE", pcm: normalizeAndEncode(data) };
}

function crc32(bytes) {
  let crc = 0xffffffff;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++)
      crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
  }
  return (crc ^ 0xffffffff) >>> 0;
}

function safeName(name) {
  const clean = name.replace(/[^\x20-\x7e]/g, "?").trim() || "UNTITLED";
  return clean.slice(0, 31);
}

function buildBank(samples, reserveBytes = 0) {
  let used = DATA_OFFSET;
  const placements = samples.map((sample) => {
    used = (used + 3) & ~3;
    const offset = used;
    used += sample.pcm.length;
    return { ...sample, offset };
  });
  const capacity = ((used + 3) & ~3) + ((reserveBytes + 3) & ~3);
  const bank = Buffer.alloc(capacity);
  bank.write("NDSGRN01", 0, "ascii");
  bank.writeUInt32LE(1, 8);
  bank.writeUInt32LE(bank.length, 12);
  bank.writeUInt32LE(samples.length, 16);
  bank.writeUInt32LE(used, 20);
  bank.writeUInt32LE(TARGET_RATE, 24);
  bank.writeUInt32LE(ENTRY_SIZE, 28);
  bank.writeUInt32LE(MAX_SAMPLES, 32);
  bank.writeUInt32LE(DATA_OFFSET, 36);
  placements.forEach((sample, index) => {
    const at = HEADER_SIZE + index * ENTRY_SIZE;
    bank.write(safeName(sample.name), at, 32, "ascii");
    bank.writeUInt32LE(sample.offset, at + 32);
    bank.writeUInt32LE(sample.pcm.length, at + 36);
    bank.writeUInt32LE(crc32(sample.pcm), at + 40);
    sample.pcm.copy(bank, sample.offset);
  });
  return bank;
}

const sampleDirectory = resolve(ROOT, "samples");
const paddingSource = resolve(sampleDirectory, "padding",
  "24-seconds-silence.wav");
const names = (await readdir(sampleDirectory))
  .filter((name) => extname(name).toLowerCase() === ".wav")
  .sort((a, b) => a.localeCompare(b, "en"));
if (names.length > MAX_SAMPLES)
  throw new Error(`sample bank supports at most ${MAX_SAMPLES} WAVs`);

const samples = [];
for (const name of names) {
  const decoded = decodeWav(await readFile(resolve(sampleDirectory, name)));
  const resampled = resample(decoded.mono, decoded.rate);
  if (resampled.length > MAX_SAMPLE_FRAMES)
    throw new Error(`${name}: samples are limited to 24 seconds on base N64`);
  samples.push({
    name: basename(name, extname(name)),
    pcm: normalizeAndEncode(resampled),
  });
}
if (samples.length === 0)
  samples.push(syntheticDrone());

const padding = decodeWav(await readFile(paddingSource));
const paddingMono = resample(padding.mono, padding.rate);
if (paddingMono.length > MAX_SAMPLE_FRAMES)
  throw new Error("padding sample exceeds the 24-second base-N64 limit");
if (paddingMono.some((value) => value !== 0))
  throw new Error("padding sample must contain digital silence");
const reserveBytes = paddingMono.length * 2;

const outputPath = resolve(ROOT, process.argv[2] ?? "filesystem/sample_bank.bin");
const bank = buildBank(samples, reserveBytes);
if (bank.length > MAX_BANK_BYTES)
  throw new Error("sample bank exceeds the 60 MiB cartridge budget");
await mkdir(resolve(outputPath, ".."), { recursive: true });
await writeFile(outputPath, bank);
const usedBytes = bank.readUInt32LE(20);
console.log(`Wrote ${outputPath} (${samples.length} playable sample(s), `
  + `${usedBytes} used / ${bank.length} capacity bytes at ${TARGET_RATE} Hz; `
  + `${reserveBytes} bytes reserved).`);
