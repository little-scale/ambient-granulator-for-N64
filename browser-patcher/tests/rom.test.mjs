import test from "node:test";
import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";
import { resolve } from "node:path";
import {
  TARGET_RATE,
  buildBank,
  decodeBank,
  makeSample,
} from "../src/bank.mjs";
import {
  extractRomBank,
  locateRomBank,
  patchRomBank,
  validateN64Header,
} from "../src/rom.mjs";

const encoder = new TextEncoder();
const FIXTURE_SIZE = 1024 * 1024;
const BANK_OFFSET = 0x21000;
const BANK_CAPACITY = 0x20000;

function sample(name, value = .25) {
  return makeSample({
    name,
    sourceRate: TARGET_RATE,
    data: new Float32Array(1600).fill(value),
    origin: "TEST",
  });
}

function writeText(bytes, offset, text) {
  bytes.set(encoder.encode(text), offset);
}

function fixtureRom(bank = buildBank([sample("ORIGINAL")], BANK_CAPACITY)) {
  const rom = new Uint8Array(FIXTURE_SIZE).fill(0xff);
  rom.set([0x80, 0x37, 0x12, 0x40], 0);
  rom.fill(0, 0x04, 0x40);
  writeText(rom, 0x20, "Ambient Granulator");
  rom[0x3b] = "N".charCodeAt(0);
  rom[0x3c] = "E".charCodeAt(0);
  rom[0x3d] = "D".charCodeAt(0);
  writeText(rom, 0x10000, "NDSGRN01");
  writeText(rom, 0x20008, "DragonFS 2.0");
  writeText(rom, 0x20800, "sample_bank.bin");
  rom.set(bank, BANK_OFFSET);
  return rom;
}

test("validates the .z64 header and locates the real DragonFS bank", () => {
  const rom = fixtureRom();
  assert.equal(validateN64Header(rom).title, "Ambient Granulator");
  const located = locateRomBank(rom);
  assert.equal(located.offset, BANK_OFFSET);
  assert.equal(located.capacity, BANK_CAPACITY);
  assert.equal(located.count, 1);
  assert.equal(extractRomBank(rom).bank.length, BANK_CAPACITY);
});

test("rejects byte-swapped and unrelated ROMs", () => {
  const rom = fixtureRom();
  const swapped = rom.slice();
  swapped.set([0x37, 0x80, 0x40, 0x12], 0);
  assert.throws(() => validateN64Header(swapped), /big-endian \.z64/);
  const unrelated = rom.slice();
  unrelated.fill(0x20, 0x20, 0x34);
  assert.throws(() => validateN64Header(unrelated), /not an Ambient Granulator/);
});

test("patches only the fixed bank slot and preserves ROM size and header", () => {
  const rom = fixtureRom();
  const replacement = buildBank([sample("NEW ONE", -.5), sample("NEW TWO", .5)],
    BANK_CAPACITY);
  const patched = patchRomBank(rom, replacement);
  assert.equal(patched.length, rom.length);
  assert.deepEqual(patched.subarray(0, 64), rom.subarray(0, 64));
  assert.deepEqual(patched.subarray(0, BANK_OFFSET),
    rom.subarray(0, BANK_OFFSET));
  assert.deepEqual(patched.subarray(BANK_OFFSET + BANK_CAPACITY),
    rom.subarray(BANK_OFFSET + BANK_CAPACITY));
  const opened = decodeBank(extractRomBank(patched).bank);
  assert.deepEqual(opened.samples.map(item => item.name),
    ["NEW ONE", "NEW TWO"]);
});

test("refuses ambiguous or CRC-invalid embedded banks", () => {
  const ambiguous = fixtureRom();
  const secondOffset = 0x51000;
  writeText(ambiguous, 0x50008, "DragonFS 2.0");
  writeText(ambiguous, 0x50800, "sample_bank.bin");
  ambiguous.set(buildBank([sample("SECOND")], BANK_CAPACITY), secondOffset);
  assert.throws(() => locateRomBank(ambiguous), /multiple valid sample banks/);

  const corrupt = fixtureRom();
  const pcmOffset = new DataView(corrupt.buffer)
    .getUint32(BANK_OFFSET + 64 + 32, true);
  corrupt[BANK_OFFSET + pcmOffset] ^= 1;
  assert.throws(() => locateRomBank(corrupt), /No valid NDSGRN01 bank/);
});

const currentRom = resolve(import.meta.dirname, "..", "..",
  "n64_ambient_granulator.z64");
test("opens and safely patches the current project ROM", {
  skip: !existsSync(currentRom),
}, () => {
  const rom = new Uint8Array(readFileSync(currentRom));
  const embedded = extractRomBank(rom);
  const original = decodeBank(embedded.bank);
  assert.ok(embedded.bankOffset > 0x1000);
  assert.ok(embedded.bankOffset + embedded.bankCapacity <= rom.length);
  assert.equal(original.sampleRate, TARGET_RATE);
  assert.equal(original.samples.length, 5);
  assert.equal(embedded.bankCapacity - original.used,
    TARGET_RATE * 24 * 2);
  const replacement = buildBank([original.samples[0]], embedded.bankCapacity);
  const patched = patchRomBank(rom, replacement);
  assert.deepEqual(patched.subarray(0, embedded.bankOffset),
    rom.subarray(0, embedded.bankOffset));
  assert.deepEqual(patched.subarray(embedded.bankOffset + embedded.bankCapacity),
    rom.subarray(embedded.bankOffset + embedded.bankCapacity));
});
