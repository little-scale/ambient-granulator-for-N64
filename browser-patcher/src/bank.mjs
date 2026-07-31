export const BANK_MAGIC = "NDSGRN01";
export const BANK_VERSION = 1;
export const LEGACY_RATE = 16384;
export const TARGET_RATE = 32000;
export const FAMILY_RATE = 48000;
export const MAX_ENTRIES = 64;
export const HEADER_SIZE = 64;
export const ENTRY_SIZE = 64;
export const ENTRIES_OFFSET = HEADER_SIZE;
export const DATA_OFFSET = ENTRIES_OFFSET + ENTRY_SIZE * MAX_ENTRIES;
export const MAX_SAMPLE_SECONDS = 24;
export const MAX_SAMPLE_FRAMES = TARGET_RATE * MAX_SAMPLE_SECONDS;
export const NORMALIZED_PEAK = Math.pow(10, -0.3 / 20);

const bankEncoder = new TextEncoder();
const bankDecoder = new TextDecoder("utf-8");
const SUPPORTED_BANK_RATES = new Set([LEGACY_RATE, TARGET_RATE, FAMILY_RATE]);
const RESAMPLE_RADIUS = 16;
const RESAMPLE_PHASES = 1024;
const resampleKernelCache = new Map();
let fallbackSampleId = 0;

function bankBytes(input) {
  return input instanceof Uint8Array ? input : new Uint8Array(input);
}

function readBankU32(bytes, offset) {
  if (offset < 0 || offset + 4 > bytes.length)
    throw new Error("The sample-bank header is truncated.");
  return new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength)
    .getUint32(offset, true);
}

function writeBankU32(view, offset, value) {
  view.setUint32(offset, value >>> 0, true);
}

function alignBankData(value) {
  return (value + 3) & ~3;
}

function bankRangeValid(offset, length, limit) {
  return offset >= 0 && length >= 0 && offset <= limit
    && length <= limit - offset;
}

function hasBankMagic(bytes, offset = 0) {
  if (!bankRangeValid(offset, BANK_MAGIC.length, bytes.length)) return false;
  for (let index = 0; index < BANK_MAGIC.length; index += 1) {
    if (bytes[offset + index] !== BANK_MAGIC.charCodeAt(index)) return false;
  }
  return true;
}

function readBankName(bytes, offset) {
  let end = offset;
  while (end < offset + 32 && bytes[end] !== 0) end += 1;
  return bankDecoder.decode(bytes.subarray(offset, end));
}

export function safeSampleName(name) {
  return String(name).replace(/[^\x20-\x7e]/g, " ").trim().slice(0, 31)
    || "UNTITLED";
}

function nextSampleId() {
  if (globalThis.crypto?.randomUUID) return globalThis.crypto.randomUUID();
  fallbackSampleId += 1;
  return `sample-${Date.now()}-${fallbackSampleId}`;
}

const crcTable = new Uint32Array(256);
for (let index = 0; index < 256; index += 1) {
  let value = index;
  for (let bit = 0; bit < 8; bit += 1)
    value = (value >>> 1) ^ ((value & 1) ? 0xedb88320 : 0);
  crcTable[index] = value >>> 0;
}

export function crc32(bytes) {
  let crc = 0xffffffff;
  for (const byte of bytes)
    crc = (crc >>> 8) ^ crcTable[(crc ^ byte) & 0xff];
  return (crc ^ 0xffffffff) >>> 0;
}

export function makeSample({
  name,
  sourceRate,
  data,
  origin = "LOCAL AUDIO",
}) {
  if (!(data instanceof Float32Array) || data.length === 0)
    throw new Error("Decoded audio contains no samples.");
  if (!Number.isFinite(sourceRate) || sourceRate <= 0)
    throw new Error("Decoded audio has an invalid sample rate.");
  return {
    id: nextSampleId(),
    name: safeSampleName(name),
    sourceRate,
    data,
    trimStart: 0,
    trimEnd: data.length,
    gainDb: 0,
    origin,
  };
}

export function normalizeSamples(data) {
  let peak = 0;
  for (const value of data) peak = Math.max(peak, Math.abs(value));
  const output = new Float32Array(data.length);
  if (peak === 0) return output;
  const gain = NORMALIZED_PEAK / peak;
  for (let index = 0; index < data.length; index += 1)
    output[index] = Math.max(-1, Math.min(1, data[index] * gain));
  return output;
}

function resampleKernel(sourceRate, targetRate) {
  const key = `${sourceRate}:${targetRate}`;
  if (resampleKernelCache.has(key)) return resampleKernelCache.get(key);
  const taps = RESAMPLE_RADIUS * 2;
  const cutoff = Math.min(1, targetRate / sourceRate);
  const table = Array.from({ length: RESAMPLE_PHASES }, (_, phase) => {
    const fraction = phase / (RESAMPLE_PHASES - 1);
    const weights = new Float64Array(taps);
    let total = 0;
    for (let tap = 0; tap < taps; tap += 1) {
      const distance = tap - (RESAMPLE_RADIUS - 1) - fraction;
      const normalized = distance / RESAMPLE_RADIUS;
      const window = Math.abs(normalized) < 1
        ? .42 + .5 * Math.cos(Math.PI * normalized)
          + .08 * Math.cos(2 * Math.PI * normalized) : 0;
      const argument = Math.PI * distance * cutoff;
      const sinc = argument === 0 ? 1 : Math.sin(argument) / argument;
      weights[tap] = cutoff * sinc * window;
      total += weights[tap];
    }
    for (let tap = 0; tap < taps; tap += 1) weights[tap] /= total;
    return weights;
  });
  resampleKernelCache.set(key, table);
  return table;
}

export function preparedFrameCount(sample, targetRate = TARGET_RATE) {
  const start = Math.max(0, Math.min(sample.data.length - 1,
    Math.round(sample.trimStart)));
  const end = Math.max(start + 1, Math.min(sample.data.length,
    Math.round(sample.trimEnd)));
  return Math.max(1, Math.round((end - start) * targetRate
    / sample.sourceRate));
}

export function resampleSample(sample, targetRate = TARGET_RATE) {
  const start = Math.max(0, Math.min(sample.data.length - 1,
    Math.round(sample.trimStart)));
  const end = Math.max(start + 1, Math.min(sample.data.length,
    Math.round(sample.trimEnd)));
  const inputLength = end - start;
  const outputLength = Math.max(1,
    Math.round(inputLength * targetRate / sample.sourceRate));
  const output = new Float32Array(outputLength);
  const gain = Math.pow(10, sample.gainDb / 20);
  if (sample.sourceRate === targetRate) {
    for (let index = 0; index < outputLength; index += 1) {
      output[index] = Math.max(-1, Math.min(1,
        sample.data[start + index] * gain));
    }
    return output;
  }

  const ratio = sample.sourceRate / targetRate;
  const kernels = resampleKernel(sample.sourceRate, targetRate);
  for (let index = 0; index < outputLength; index += 1) {
    const position = Math.min(inputLength - 1, index * ratio);
    const center = Math.floor(position);
    const phase = Math.min(RESAMPLE_PHASES - 1,
      Math.round((position - center) * (RESAMPLE_PHASES - 1)));
    const weights = kernels[phase];
    let value = 0;
    let usedWeight = 0;
    for (let tap = 0; tap < weights.length; tap += 1) {
      const sourceIndex = center + tap - (RESAMPLE_RADIUS - 1);
      if (sourceIndex < 0 || sourceIndex >= inputLength) continue;
      value += sample.data[start + sourceIndex] * weights[tap];
      usedWeight += weights[tap];
    }
    if (Math.abs(usedWeight) > 1e-12) value /= usedWeight;
    output[index] = Math.max(-1, Math.min(1, value * gain));
  }
  return output;
}

function pcm16Bytes(data) {
  const bytes = new Uint8Array(data.length * 2);
  const view = new DataView(bytes.buffer);
  for (let index = 0; index < data.length; index += 1) {
    const value = Math.max(-1, Math.min(1, data[index]));
    view.setInt16(index * 2,
      Math.round(value < 0 ? value * 32768 : value * 32767), true);
  }
  return bytes;
}

export function estimatedBankBytes(samples, targetRate = TARGET_RATE) {
  let cursor = DATA_OFFSET;
  for (const sample of samples) {
    cursor = alignBankData(cursor);
    cursor += preparedFrameCount(sample, targetRate) * 2;
  }
  return cursor;
}

export function overlongSamples(samples, targetRate = TARGET_RATE) {
  return samples.filter(sample =>
    preparedFrameCount(sample, targetRate) > MAX_SAMPLE_FRAMES);
}

export function buildBank(samples, capacity, targetRate = TARGET_RATE) {
  if (!samples.length) throw new Error("Add at least one sample.");
  if (samples.length > MAX_ENTRIES)
    throw new Error(`A bank can contain at most ${MAX_ENTRIES} samples.`);
  if (!Number.isInteger(capacity) || capacity < DATA_OFFSET)
    throw new Error("The ROM sample-bank capacity is invalid.");
  if (!SUPPORTED_BANK_RATES.has(targetRate))
    throw new Error(`Unsupported bank sample rate ${targetRate}.`);

  const prepared = samples.map((sample, index) => {
    const frames = preparedFrameCount(sample, targetRate);
    if (frames > MAX_SAMPLE_FRAMES) {
      throw new Error(`Sample ${index + 1} exceeds the ${MAX_SAMPLE_SECONDS}-second N64 memory limit.`);
    }
    return pcm16Bytes(resampleSample(sample, targetRate));
  });

  const offsets = [];
  let cursor = DATA_OFFSET;
  for (const bytes of prepared) {
    cursor = alignBankData(cursor);
    offsets.push(cursor);
    cursor += bytes.length;
  }
  if (cursor > capacity) {
    throw new Error(`Bank exceeds ROM capacity by ${formatBytes(cursor - capacity)}.`);
  }

  const output = new Uint8Array(capacity);
  const view = new DataView(output.buffer);
  output.set(bankEncoder.encode(BANK_MAGIC), 0);
  writeBankU32(view, 8, BANK_VERSION);
  writeBankU32(view, 12, capacity);
  writeBankU32(view, 16, samples.length);
  writeBankU32(view, 20, cursor);
  writeBankU32(view, 24, targetRate);
  writeBankU32(view, 28, ENTRY_SIZE);
  writeBankU32(view, 32, MAX_ENTRIES);
  writeBankU32(view, 36, DATA_OFFSET);

  prepared.forEach((bytes, index) => {
    const entry = ENTRIES_OFFSET + index * ENTRY_SIZE;
    output.set(bankEncoder.encode(safeSampleName(samples[index].name)), entry);
    writeBankU32(view, entry + 32, offsets[index]);
    writeBankU32(view, entry + 36, bytes.length);
    writeBankU32(view, entry + 40, crc32(bytes));
    output.set(bytes, offsets[index]);
  });
  return output;
}

export function decodeBank(input) {
  const bytes = bankBytes(input);
  if (bytes.length < DATA_OFFSET)
    throw new Error("File is too small to be an NDSGRN01 sample bank.");
  if (!hasBankMagic(bytes))
    throw new Error("No NDSGRN01 sample-bank signature was found.");

  const version = readBankU32(bytes, 8);
  const capacity = readBankU32(bytes, 12);
  const count = readBankU32(bytes, 16);
  const used = readBankU32(bytes, 20);
  const sampleRate = readBankU32(bytes, 24);
  if (version !== BANK_VERSION)
    throw new Error(`Unsupported sample-bank version ${version}.`);
  if (capacity < DATA_OFFSET || capacity > bytes.length
      || used < DATA_OFFSET || used > capacity
      || count < 1 || count > MAX_ENTRIES
      || !SUPPORTED_BANK_RATES.has(sampleRate)
      || readBankU32(bytes, 28) !== ENTRY_SIZE
      || readBankU32(bytes, 32) !== MAX_ENTRIES
      || readBankU32(bytes, 36) !== DATA_OFFSET) {
    throw new Error("The sample-bank header is invalid.");
  }

  const samples = [];
  for (let index = 0; index < count; index += 1) {
    const entry = ENTRIES_OFFSET + index * ENTRY_SIZE;
    const offset = readBankU32(bytes, entry + 32);
    const length = readBankU32(bytes, entry + 36);
    const expectedCrc = readBankU32(bytes, entry + 40);
    if (length < 2 || (length & 1) !== 0 || (offset & 3) !== 0
        || !bankRangeValid(offset, length, used)) {
      throw new Error(`Sample ${index + 1} has an invalid bank entry.`);
    }
    const pcm = bytes.subarray(offset, offset + length);
    if (crc32(pcm) !== expectedCrc)
      throw new Error(`Sample ${index + 1} failed its CRC check.`);
    const pcmView = new DataView(pcm.buffer, pcm.byteOffset, pcm.byteLength);
    const data = new Float32Array(length / 2);
    for (let frame = 0; frame < data.length; frame += 1) {
      const value = pcmView.getInt16(frame * 2, true);
      data[frame] = value < 0 ? value / 32768 : value / 32767;
    }
    samples.push(makeSample({
      name: readBankName(bytes, entry) || `SAMPLE ${index + 1}`,
      sourceRate: sampleRate,
      data,
      origin: "ROM BANK",
    }));
  }
  return { samples, capacity, used, sampleRate };
}

export function formatBytes(bytes) {
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
  return `${(bytes / 1024 / 1024).toFixed(2)} MB`;
}
