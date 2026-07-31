#!/usr/bin/env node

import { mkdir, writeFile } from "node:fs/promises";
import { resolve } from "node:path";

const root = resolve(import.meta.dirname, "..");
const sampleRate = 32000;
const seconds = 24;
const channels = 1;
const bitsPerSample = 16;
const frames = sampleRate * seconds;
const blockAlign = channels * bitsPerSample / 8;
const dataBytes = frames * blockAlign;
const wav = Buffer.alloc(44 + dataBytes);

wav.write("RIFF", 0, "ascii");
wav.writeUInt32LE(wav.length - 8, 4);
wav.write("WAVE", 8, "ascii");
wav.write("fmt ", 12, "ascii");
wav.writeUInt32LE(16, 16);
wav.writeUInt16LE(1, 20);
wav.writeUInt16LE(channels, 22);
wav.writeUInt32LE(sampleRate, 24);
wav.writeUInt32LE(sampleRate * blockAlign, 28);
wav.writeUInt16LE(blockAlign, 32);
wav.writeUInt16LE(bitsPerSample, 34);
wav.write("data", 36, "ascii");
wav.writeUInt32LE(dataBytes, 40);

const output = resolve(root, "samples", "padding",
  "24-seconds-silence.wav");
await mkdir(resolve(output, ".."), { recursive: true });
await writeFile(output, wav);
console.log(`Wrote ${output} (${seconds} seconds, ${sampleRate} Hz mono PCM16).`);
