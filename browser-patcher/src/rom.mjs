import { BANK_VERSION, DATA_OFFSET, ENTRY_SIZE, FAMILY_RATE, LEGACY_RATE, MAX_ENTRIES, TARGET_RATE, decodeBank } from "./bank.mjs";

const N64_HEADER_SIZE = 64;
const N64_MINIMUM_ROM_SIZE = 1024 * 1024;
const N64_BIG_ENDIAN_MAGIC = new Uint8Array([0x80, 0x37, 0x12, 0x40]);
const N64_BANK_MAGIC_BYTES = new TextEncoder().encode("NDSGRN01");
const DRAGONFS_MAGIC_BYTES = new TextEncoder().encode("DragonFS 2.0");
const DRAGONFS_BANK_NAME_BYTES = new TextEncoder().encode("sample_bank.bin");
const N64_TEXT_DECODER = new TextDecoder("ascii");
const N64_BANK_CONTEXT_WINDOW = 64 * 1024;

function n64Bytes(input) {
  return input instanceof Uint8Array ? input : new Uint8Array(input);
}

function readN64U32Le(bytes, offset) {
  if (offset < 0 || offset + 4 > bytes.length)
    throw new Error("The embedded sample-bank header is truncated.");
  return new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength)
    .getUint32(offset, true);
}

function writeN64U32Le(bytes, offset, value) {
  new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength)
    .setUint32(offset, value >>> 0, true);
}

function n64Matches(bytes, needle, offset) {
  if (offset < 0 || offset + needle.length > bytes.length) return false;
  for (let index = 0; index < needle.length; index += 1) {
    if (bytes[offset + index] !== needle[index]) return false;
  }
  return true;
}

function findN64Matches(bytes, needle, start = 0, end = bytes.length) {
  const matches = [];
  const last = Math.min(bytes.length, end) - needle.length;
  for (let offset = Math.max(0, start); offset <= last; offset += 1) {
    if (bytes[offset] === needle[0] && n64Matches(bytes, needle, offset))
      matches.push(offset);
  }
  return matches;
}

function n64ContextHas(bytes, needle, bankOffset) {
  const start = Math.max(N64_HEADER_SIZE,
    bankOffset - N64_BANK_CONTEXT_WINDOW);
  return findN64Matches(bytes, needle, start, bankOffset).length > 0;
}

function embeddedBankHeader(bytes, offset) {
  if (!n64Matches(bytes, N64_BANK_MAGIC_BYTES, offset)
      || offset + DATA_OFFSET > bytes.length) return null;
  const version = readN64U32Le(bytes, offset + 8);
  const capacity = readN64U32Le(bytes, offset + 12);
  const count = readN64U32Le(bytes, offset + 16);
  const used = readN64U32Le(bytes, offset + 20);
  const sampleRate = readN64U32Le(bytes, offset + 24);
  if (version !== BANK_VERSION || capacity < DATA_OFFSET
      || capacity > bytes.length - offset
      || used < DATA_OFFSET || used > capacity
      || count < 1 || count > MAX_ENTRIES
      || ![LEGACY_RATE, TARGET_RATE, FAMILY_RATE].includes(sampleRate)
      || readN64U32Le(bytes, offset + 28) !== ENTRY_SIZE
      || readN64U32Le(bytes, offset + 32) !== MAX_ENTRIES
      || readN64U32Le(bytes, offset + 36) !== DATA_OFFSET) {
    return null;
  }
  return { offset, capacity, count, used, sampleRate };
}

export function validateN64Header(input) {
  const bytes = n64Bytes(input);
  if (bytes.length < N64_MINIMUM_ROM_SIZE)
    throw new Error("This file is too small to be a Nintendo 64 ROM.");
  if (!n64Matches(bytes, N64_BIG_ENDIAN_MAGIC, 0)) {
    throw new Error("Use the big-endian .z64 ROM. Byte-swapped .v64 and .n64 files are not supported.");
  }
  const title = N64_TEXT_DECODER.decode(bytes.subarray(0x20, 0x34))
    .replace(/[\0 ]+$/g, "");
  if (title !== "Ambient Granulator") {
    throw new Error("This is not an Ambient Granulator for N64 ROM.");
  }
  return {
    title,
    mediaCategory: String.fromCharCode(bytes[0x3b]),
    cartridgeId: String.fromCharCode(bytes[0x3c], bytes[0x3d]),
    romVersion: bytes[0x3f] & 0x0f,
  };
}

export function locateRomBank(input) {
  const bytes = n64Bytes(input);
  const header = validateN64Header(bytes);
  const candidates = [];
  for (const offset of findN64Matches(bytes, N64_BANK_MAGIC_BYTES)) {
    const candidate = embeddedBankHeader(bytes, offset);
    if (!candidate) continue;
    if (!n64ContextHas(bytes, DRAGONFS_MAGIC_BYTES, offset)
        || !n64ContextHas(bytes, DRAGONFS_BANK_NAME_BYTES, offset)) {
      continue;
    }
    try {
      decodeBank(bytes.subarray(offset, offset + candidate.capacity));
      candidates.push(candidate);
    } catch {
      // Code and data can contain the eight-byte signature. A patchable bank
      // must also have a valid header, entries, sample ranges, and CRCs.
    }
  }
  if (candidates.length === 0) {
    throw new Error("No valid NDSGRN01 bank was found inside this ROM's DragonFS image.");
  }
  if (candidates.length > 1) {
    throw new Error("The ROM contains multiple valid sample banks and cannot be patched safely.");
  }
  return { bytes, header, ...candidates[0] };
}

export function extractRomBank(input) {
  const located = locateRomBank(input);
  return {
    bank: located.bytes.slice(located.offset,
      located.offset + located.capacity),
    bankOffset: located.offset,
    bankCapacity: located.capacity,
    bankUsed: located.used,
    sampleRate: located.sampleRate,
    header: located.header,
  };
}

export function patchRomBank(input, replacementBank) {
  const located = locateRomBank(input);
  const bank = n64Bytes(replacementBank);
  const decoded = decodeBank(bank);
  if (decoded.used > located.capacity) {
    throw new Error(`The replacement bank needs ${decoded.used} bytes but this ROM reserves only ${located.capacity} bytes.`);
  }

  const originalHeader = located.bytes.slice(0, N64_HEADER_SIZE);
  const output = located.bytes.slice();
  output.fill(0, located.offset, located.offset + located.capacity);
  output.set(bank.subarray(0, decoded.used), located.offset);
  writeN64U32Le(output, located.offset + 12, located.capacity);

  for (let index = 0; index < N64_HEADER_SIZE; index += 1) {
    if (output[index] !== originalHeader[index])
      throw new Error("Patching unexpectedly changed the N64 header.");
  }
  const reopened = locateRomBank(output);
  decodeBank(output.subarray(reopened.offset, reopened.offset + reopened.capacity));
  if (reopened.offset !== located.offset || reopened.capacity !== located.capacity)
    throw new Error("The patched ROM bank did not reopen at its original location.");
  return output;
}
