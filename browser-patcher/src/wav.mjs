function wavFourCc(bytes, offset) {
  return String.fromCharCode(bytes[offset], bytes[offset + 1],
    bytes[offset + 2], bytes[offset + 3]);
}

function readWavInt24(view, offset) {
  let value = view.getUint8(offset)
    | (view.getUint8(offset + 1) << 8)
    | (view.getUint8(offset + 2) << 16);
  if (value & 0x800000) value -= 0x1000000;
  return value;
}

function readWavSample(view, offset, encoding, bitsPerSample) {
  if (encoding === 3 && bitsPerSample === 32)
    return view.getFloat32(offset, true);
  if (bitsPerSample === 8) return (view.getUint8(offset) - 128) / 128;
  if (bitsPerSample === 16) return view.getInt16(offset, true) / 32768;
  if (bitsPerSample === 24) return readWavInt24(view, offset) / 8388608;
  return view.getInt32(offset, true) / 2147483648;
}

export function decodePcmWav(input) {
  const bytes = input instanceof Uint8Array ? input : new Uint8Array(input);
  if (bytes.length < 44 || wavFourCc(bytes, 0) !== "RIFF"
      || wavFourCc(bytes, 8) !== "WAVE") {
    throw new Error("File is not a RIFF/WAVE audio file.");
  }

  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let format = null;
  let dataOffset = -1;
  let dataLength = 0;
  for (let offset = 12; offset + 8 <= bytes.length;) {
    const id = wavFourCc(bytes, offset);
    const length = view.getUint32(offset + 4, true);
    const payload = offset + 8;
    if (payload + length > bytes.length)
      throw new Error(`WAV ${id} chunk extends beyond the file.`);
    if (id === "fmt ") {
      if (length < 16) throw new Error("WAV format chunk is incomplete.");
      let encoding = view.getUint16(payload, true);
      const channels = view.getUint16(payload + 2, true);
      const sampleRate = view.getUint32(payload + 4, true);
      const blockAlign = view.getUint16(payload + 12, true);
      const bitsPerSample = view.getUint16(payload + 14, true);
      if (encoding === 0xfffe && length >= 40)
        encoding = view.getUint16(payload + 24, true);
      format = { encoding, channels, sampleRate, blockAlign, bitsPerSample };
    } else if (id === "data") {
      dataOffset = payload;
      dataLength = length;
    }
    offset = payload + length + (length & 1);
  }

  if (!format || dataOffset < 0)
    throw new Error("WAV file has no usable format or data chunk.");
  const integerPcm = format.encoding === 1
    && [8, 16, 24, 32].includes(format.bitsPerSample);
  const floatPcm = format.encoding === 3 && format.bitsPerSample === 32;
  if ((!integerPcm && !floatPcm)
      || format.channels < 1 || format.channels > 8
      || format.sampleRate < 8000 || format.sampleRate > 192000) {
    throw new Error("Only 8-, 16-, 24-, or 32-bit PCM WAV audio is supported directly.");
  }
  const bytesPerSample = format.bitsPerSample / 8;
  if (format.blockAlign < format.channels * bytesPerSample)
    throw new Error("WAV block alignment is invalid.");

  const frames = Math.floor(dataLength / format.blockAlign);
  if (frames < 1) throw new Error("WAV file contains no complete audio frames.");
  const data = new Float32Array(frames);
  for (let frame = 0; frame < frames; frame += 1) {
    const base = dataOffset + frame * format.blockAlign;
    let sum = 0;
    for (let channel = 0; channel < format.channels; channel += 1) {
      const offset = base + channel * bytesPerSample;
      sum += readWavSample(view, offset, format.encoding,
        format.bitsPerSample);
    }
    data[frame] = Math.max(-1, Math.min(1, sum / format.channels));
  }
  return {
    data,
    sourceRate: format.sampleRate,
    channels: format.channels,
    bitsPerSample: format.bitsPerSample,
  };
}
