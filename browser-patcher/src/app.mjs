import { DATA_OFFSET, MAX_ENTRIES, MAX_SAMPLE_SECONDS, TARGET_RATE, buildBank, estimatedBankBytes, formatBytes, makeSample, normalizeSamples, overlongSamples, preparedFrameCount, resampleSample } from "./bank.mjs";
import { extractRomBank, patchRomBank } from "./rom.mjs";
import { decodePcmWav } from "./wav.mjs";

const elements = {
  romInput: document.querySelector("#rom-input"),
  audioInput: document.querySelector("#audio-input"),
  romDrop: document.querySelector("#rom-drop"),
  audioDrop: document.querySelector("#audio-drop"),
  romLabel: document.querySelector("#rom-label"),
  audioLabel: document.querySelector("#audio-label"),
  romExportButton: document.querySelector("#rom-export-button"),
  status: document.querySelector("#status"),
  budgetLabel: document.querySelector("#budget-label"),
  budgetFill: document.querySelector("#budget-fill"),
  sampleLimit: document.querySelector("#sample-limit"),
  sampleCount: document.querySelector("#sample-count"),
  poolList: document.querySelector("#pool-list"),
  moveUp: document.querySelector("#move-up"),
  moveDown: document.querySelector("#move-down"),
  remove: document.querySelector("#remove"),
  clearAll: document.querySelector("#clear-all"),
  play: document.querySelector("#play"),
  stop: document.querySelector("#stop"),
  waveform: document.querySelector("#waveform"),
  name: document.querySelector("#sample-name"),
  gain: document.querySelector("#sample-gain"),
  trimStart: document.querySelector("#trim-start"),
  trimEnd: document.querySelector("#trim-end"),
  sourceRate: document.querySelector("#source-rate"),
  preparedDuration: document.querySelector("#prepared-duration"),
  pcmSize: document.querySelector("#pcm-size"),
  origin: document.querySelector("#sample-origin"),
};

let samples = [];
let selectedId = null;
let romBytes = null;
let romName = "";
let romLocation = null;
let patcherAudioContext = null;
let playingSource = null;
let draggingBoundary = null;

function selectedSample() {
  return samples.find(sample => sample.id === selectedId) ?? null;
}

function audioContext() {
  if (!patcherAudioContext) {
    const AudioContextClass = window.AudioContext || window.webkitAudioContext;
    if (!AudioContextClass)
      throw new Error("This browser does not provide Web Audio.");
    patcherAudioContext = new AudioContextClass();
  }
  return patcherAudioContext;
}

function setStatus(message, kind = "") {
  elements.status.textContent = message;
  elements.status.className = `status ${kind}`;
}

function stopPreview() {
  if (playingSource) {
    try { playingSource.stop(); } catch { /* already stopped */ }
  }
  playingSource = null;
  elements.stop.disabled = true;
}

function renderBudget() {
  const estimated = samples.length ? estimatedBankBytes(samples) : DATA_OFFSET;
  const capacity = romLocation?.capacity ?? null;
  const tooLong = overlongSamples(samples);
  const overCapacity = capacity !== null && estimated > capacity;
  const over = overCapacity || samples.length > MAX_ENTRIES
    || tooLong.length > 0;
  const usage = capacity === null ? 0
    : Math.min(100, estimated / capacity * 100);
  const capacityLabel = capacity === null
    ? "load a ROM for its limit" : formatBytes(capacity);
  elements.budgetLabel.textContent = `${formatBytes(estimated)} / ${capacityLabel} · ${samples.length}/${MAX_ENTRIES} slots`;
  elements.budgetFill.style.width = `${usage}%`;
  elements.budgetFill.classList.toggle("over", over);
  if (tooLong.length) {
    const longest = Math.max(...tooLong.map(sample =>
      preparedFrameCount(sample) / TARGET_RATE));
    elements.sampleLimit.textContent = `PER SAMPLE · ${longest.toFixed(3)} S / ${MAX_SAMPLE_SECONDS}.000 S · TRIM REQUIRED`;
  } else {
    elements.sampleLimit.textContent = `PER SAMPLE · ${MAX_SAMPLE_SECONDS}.000 S MAXIMUM`;
  }
  elements.sampleLimit.classList.toggle("over", tooLong.length > 0);
  elements.romExportButton.disabled = over || samples.length === 0
    || romBytes === null;
}

function renderPool() {
  elements.poolList.replaceChildren();
  if (!samples.length) {
    const empty = document.createElement("p");
    empty.className = "empty";
    empty.textContent = "No samples loaded.";
    elements.poolList.append(empty);
  }
  samples.forEach((sample, index) => {
    const row = document.createElement("button");
    row.className = `pool-row ${sample.id === selectedId ? "selected" : ""}`;
    row.type = "button";
    const number = document.createElement("span");
    number.textContent = String(index + 1).padStart(2, "0");
    const name = document.createElement("span");
    name.className = "pool-name";
    name.textContent = sample.name;
    const duration = document.createElement("span");
    duration.textContent = `${(preparedFrameCount(sample) / TARGET_RATE).toFixed(2)}s`;
    row.append(number, name, duration);
    row.addEventListener("click", () => {
      stopPreview();
      selectedId = sample.id;
      render();
    });
    elements.poolList.append(row);
  });
  elements.sampleCount.textContent = String(samples.length);

  const selected = selectedSample();
  const index = selected
    ? samples.findIndex(sample => sample.id === selected.id) : -1;
  elements.moveUp.disabled = index <= 0;
  elements.moveDown.disabled = index < 0 || index >= samples.length - 1;
  elements.remove.disabled = !selected;
  elements.clearAll.disabled = samples.length === 0;
}

function drawWaveform() {
  const canvas = elements.waveform;
  const graphics = canvas.getContext("2d");
  const width = canvas.width;
  const height = canvas.height;
  graphics.fillStyle = "#000";
  graphics.fillRect(0, 0, width, height);
  graphics.strokeStyle = "#202020";
  graphics.lineWidth = 1;
  for (let division = 0; division <= 8; division += 1) {
    const x = division * width / 8;
    graphics.beginPath();
    graphics.moveTo(x, 0);
    graphics.lineTo(x, height);
    graphics.stroke();
  }
  graphics.strokeStyle = "#555";
  graphics.beginPath();
  graphics.moveTo(0, height / 2);
  graphics.lineTo(width, height / 2);
  graphics.stroke();

  const sample = selectedSample();
  if (!sample) return;
  const startX = sample.trimStart / sample.data.length * width;
  const endX = sample.trimEnd / sample.data.length * width;
  const samplesPerPixel = sample.data.length / width;
  const displayGain = Math.pow(10, sample.gainDb / 20);
  for (let x = 0; x < width; x += 1) {
    const first = Math.floor(x * samplesPerPixel);
    const last = Math.min(sample.data.length,
      Math.max(first + 1, Math.ceil((x + 1) * samplesPerPixel)));
    let minimum = 1;
    let maximum = -1;
    for (let frame = first; frame < last; frame += 1) {
      const value = Math.max(-1, Math.min(1,
        sample.data[frame] * displayGain));
      minimum = Math.min(minimum, value);
      maximum = Math.max(maximum, value);
    }
    graphics.strokeStyle = x < startX || x > endX ? "#444" : "#fff";
    graphics.beginPath();
    graphics.moveTo(x + .5, height / 2 - maximum * height * .43);
    graphics.lineTo(x + .5, height / 2 - minimum * height * .43);
    graphics.stroke();
  }

  for (const [x, label] of [[startX, "IN"], [endX, "OUT"]]) {
    graphics.strokeStyle = "#fff";
    graphics.lineWidth = 2;
    graphics.beginPath();
    graphics.moveTo(x, 0);
    graphics.lineTo(x, height);
    graphics.stroke();
    graphics.fillStyle = "#fff";
    graphics.fillRect(label === "IN" ? x : x - 34, 0, 34, 18);
    graphics.fillStyle = "#000";
    graphics.font = "12px ui-monospace, monospace";
    graphics.fillText(label, label === "IN" ? x + 7 : x - 29, 13);
  }
}

function renderEditor() {
  const sample = selectedSample();
  const enabled = Boolean(sample);
  for (const control of [elements.name, elements.gain, elements.trimStart,
    elements.trimEnd, elements.play]) {
    control.disabled = !enabled;
  }
  if (!sample) {
    elements.name.value = "";
    elements.gain.value = "0";
    elements.trimStart.value = "0";
    elements.trimEnd.value = "0";
    elements.sourceRate.textContent = "—";
    elements.preparedDuration.textContent = "—";
    elements.pcmSize.textContent = "—";
    elements.origin.textContent = "—";
    drawWaveform();
    return;
  }

  const preparedFrames = preparedFrameCount(sample);
  elements.name.value = sample.name;
  elements.gain.value = String(sample.gainDb);
  elements.trimStart.value = (sample.trimStart / sample.sourceRate
    * 1000).toFixed(1);
  elements.trimEnd.value = (sample.trimEnd / sample.sourceRate
    * 1000).toFixed(1);
  elements.sourceRate.textContent = `${sample.sourceRate} HZ`;
  elements.preparedDuration.textContent =
    `${(preparedFrames / TARGET_RATE).toFixed(3)} S`;
  elements.pcmSize.textContent = formatBytes(preparedFrames * 2);
  elements.origin.textContent = sample.origin;
  drawWaveform();
}

function render() {
  renderPool();
  renderBudget();
  renderEditor();
}

async function loadRom(file) {
  if (!file) return;
  try {
    stopPreview();
    const input = new Uint8Array(await file.arrayBuffer());
    const embedded = extractRomBank(input);
    const decoded = decodeBank(embedded.bank);
    romBytes = input;
    romName = file.name;
    romLocation = {
      offset: embedded.bankOffset,
      capacity: embedded.bankCapacity,
      used: embedded.bankUsed,
      header: embedded.header,
    };
    samples = decoded.samples;
    for (const sample of samples) sample.origin = `ROM · ${file.name}`;
    selectedId = samples[0]?.id ?? null;
    elements.romLabel.textContent = file.name;
    elements.audioDrop.classList.remove("disabled");
    elements.audioInput.disabled = false;
    elements.audioLabel.textContent = "drop multiple files or click";
    render();
    const conversion = decoded.sampleRate === TARGET_RATE ? ""
      : ` Its ${decoded.sampleRate} Hz bank will be converted to ${TARGET_RATE} Hz on export.`;
    setStatus(`Loaded ${file.name}: ${samples.length} samples, ${formatBytes(decoded.used)} used in a ${formatBytes(embedded.bankCapacity)} ROM slot.${conversion}`, "success");
  } catch (error) {
    setStatus(error instanceof Error ? error.message : String(error), "error");
  }
}

async function decodeAudioFile(file) {
  const encoded = await file.arrayBuffer();
  if (/\.wav$/i.test(file.name) || /^audio\/wav$/i.test(file.type)) {
    try {
      return decodePcmWav(new Uint8Array(encoded));
    } catch {
      // Web Audio handles valid WAV encodings beyond the direct PCM reader.
    }
  }
  const buffer = await audioContext().decodeAudioData(encoded.slice(0));
  const data = new Float32Array(buffer.length);
  for (let channel = 0; channel < buffer.numberOfChannels; channel += 1) {
    const channelData = buffer.getChannelData(channel);
    for (let frame = 0; frame < data.length; frame += 1)
      data[frame] += channelData[frame] / buffer.numberOfChannels;
  }
  return { data, sourceRate: buffer.sampleRate };
}

async function addAudio(files) {
  if (romBytes === null) {
    setStatus("Load a compatible N64 ROM before adding audio.", "error");
    return;
  }
  const incoming = Array.from(files).filter(file =>
    /\.(wav|aif|aiff|mp3|m4a|ogg|flac)$/i.test(file.name)
    || /^audio\//i.test(file.type));
  if (!incoming.length) {
    setStatus("No browser-decodable audio files were selected.", "error");
    return;
  }
  const room = MAX_ENTRIES - samples.length;
  if (room <= 0) {
    setStatus("The 64 sample slots are already full.", "error");
    return;
  }
  try {
    const accepted = incoming.slice(0, room);
    const added = [];
    for (const file of accepted) {
      const decoded = await decodeAudioFile(file);
      added.push(makeSample({
        name: file.name.replace(/\.[^.]+$/, ""),
        sourceRate: decoded.sourceRate,
        data: normalizeSamples(decoded.data),
        origin: file.name,
      }));
    }
    samples.push(...added);
    selectedId = added[0]?.id ?? selectedId;
    render();
    const skipped = incoming.length - accepted.length;
    const longCount = overlongSamples(added).length;
    const warning = longCount
      ? ` ${longCount} sample${longCount === 1 ? " is" : "s are"} over 24 seconds; trim before export.`
      : "";
    const skippedText = skipped
      ? ` ${skipped} file${skipped === 1 ? " was" : "s were"} skipped because the bank is full.`
      : "";
    setStatus(`Added ${added.length} sample${added.length === 1 ? "" : "s"}. Export is 32 kHz mono PCM16.${warning}${skippedText}`,
      longCount ? "error" : "success");
  } catch (error) {
    setStatus(`Audio decode failed: ${error instanceof Error ? error.message : String(error)}`, "error");
  }
}

function downloadBytes(bytes, filename) {
  const blob = new Blob([bytes], { type: "application/octet-stream" });
  const link = document.createElement("a");
  link.href = URL.createObjectURL(blob);
  link.download = filename;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}

function exportRom() {
  try {
    if (romBytes === null || romLocation === null)
      throw new Error("Load the N64 granulator ROM before exporting.");
    const bank = buildBank(samples, romLocation.capacity);
    const output = patchRomBank(romBytes, bank);
    const stem = romName.replace(/\.z64$/i, "")
      || "n64_ambient_granulator";
    const filename = `${stem}-patched.z64`;
    downloadBytes(output, filename);
    const used = new DataView(bank.buffer, bank.byteOffset,
      bank.byteLength).getUint32(20, true);
    setStatus(`Built ${filename}: ${samples.length} samples, ${formatBytes(used)} used, original ${formatBytes(output.length)} ROM size preserved.`, "success");
  } catch (error) {
    setStatus(error instanceof Error ? error.message : String(error), "error");
  }
}

function preview() {
  const sample = selectedSample();
  if (!sample) return;
  try {
    stopPreview();
    const data = resampleSample(sample);
    const audio = audioContext();
    const buffer = audio.createBuffer(1, data.length, TARGET_RATE);
    buffer.copyToChannel(data, 0);
    const source = audio.createBufferSource();
    source.buffer = buffer;
    source.connect(audio.destination);
    source.onended = () => {
      if (playingSource === source) {
        playingSource = null;
        elements.stop.disabled = true;
      }
    };
    source.start();
    playingSource = source;
    elements.stop.disabled = false;
  } catch (error) {
    setStatus(error instanceof Error ? error.message : String(error), "error");
  }
}

function moveSelected(direction) {
  const sample = selectedSample();
  if (!sample) return;
  const index = samples.findIndex(item => item.id === sample.id);
  const target = index + direction;
  if (target < 0 || target >= samples.length) return;
  [samples[index], samples[target]] = [samples[target], samples[index]];
  render();
}

function removeSelected() {
  const sample = selectedSample();
  if (!sample) return;
  stopPreview();
  const index = samples.findIndex(item => item.id === sample.id);
  samples.splice(index, 1);
  selectedId = samples[Math.min(index, samples.length - 1)]?.id ?? null;
  render();
}

function clearAllSamples() {
  stopPreview();
  samples = [];
  selectedId = null;
  render();
  setStatus("Sample pool cleared. Add audio to build a new ROM bank.");
}

function updateSelected(patch) {
  const sample = selectedSample();
  if (!sample) return;
  Object.assign(sample, patch);
}

function trimFromPointer(event) {
  const sample = selectedSample();
  if (!sample) return 0;
  const rect = elements.waveform.getBoundingClientRect();
  const fraction = Math.max(0, Math.min(1,
    (event.clientX - rect.left) / rect.width));
  return Math.round(fraction * sample.data.length);
}

function updateDraggedBoundary(event) {
  const sample = selectedSample();
  if (!sample || !draggingBoundary) return;
  const position = trimFromPointer(event);
  if (draggingBoundary === "start")
    sample.trimStart = Math.min(position, sample.trimEnd - 1);
  else
    sample.trimEnd = Math.max(position, sample.trimStart + 1);
  renderBudget();
  renderPool();
  renderEditor();
}

function installDropZone(element, enabled, handler) {
  element.addEventListener("dragover", event => {
    if (!enabled()) return;
    event.preventDefault();
    element.classList.add("armed");
  });
  element.addEventListener("dragleave", () =>
    element.classList.remove("armed"));
  element.addEventListener("drop", event => {
    if (!enabled()) return;
    event.preventDefault();
    element.classList.remove("armed");
    handler(event.dataTransfer.files);
  });
}

elements.romInput.addEventListener("change", () =>
  loadRom(elements.romInput.files?.[0]));
elements.audioInput.addEventListener("change", () =>
  addAudio(elements.audioInput.files ?? []));
installDropZone(elements.romDrop, () => true, files => loadRom(files[0]));
installDropZone(elements.audioDrop, () => romBytes !== null, addAudio);
elements.romExportButton.addEventListener("click", exportRom);
elements.moveUp.addEventListener("click", () => moveSelected(-1));
elements.moveDown.addEventListener("click", () => moveSelected(1));
elements.remove.addEventListener("click", removeSelected);
elements.clearAll.addEventListener("click", clearAllSamples);
elements.play.addEventListener("click", preview);
elements.stop.addEventListener("click", stopPreview);

elements.name.addEventListener("input", () => {
  updateSelected({ name: elements.name.value.slice(0, 31) });
  renderPool();
});
elements.gain.addEventListener("input", () => {
  const gainDb = Math.max(-48, Math.min(18,
    Number(elements.gain.value) || 0));
  updateSelected({ gainDb });
  drawWaveform();
});
elements.trimStart.addEventListener("change", () => {
  const sample = selectedSample();
  if (!sample) return;
  sample.trimStart = Math.max(0, Math.min(sample.trimEnd - 1,
    Math.round((Number(elements.trimStart.value) || 0)
      * sample.sourceRate / 1000)));
  render();
});
elements.trimEnd.addEventListener("change", () => {
  const sample = selectedSample();
  if (!sample) return;
  sample.trimEnd = Math.min(sample.data.length,
    Math.max(sample.trimStart + 1,
      Math.round((Number(elements.trimEnd.value) || 0)
        * sample.sourceRate / 1000)));
  render();
});

elements.waveform.addEventListener("pointerdown", event => {
  const sample = selectedSample();
  if (!sample) return;
  elements.waveform.setPointerCapture(event.pointerId);
  const position = trimFromPointer(event);
  draggingBoundary = Math.abs(position - sample.trimStart)
    <= Math.abs(position - sample.trimEnd) ? "start" : "end";
  updateDraggedBoundary(event);
});
elements.waveform.addEventListener("pointermove", updateDraggedBoundary);
elements.waveform.addEventListener("pointerup", () => {
  draggingBoundary = null;
});
elements.waveform.addEventListener("pointercancel", () => {
  draggingBoundary = null;
});

render();
