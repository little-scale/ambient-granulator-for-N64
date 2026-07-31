import test from "node:test";
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { resolve } from "node:path";

const standalone = resolve(import.meta.dirname, "..", "standalone",
  "n64-granulator-patcher.html");

test("standalone patcher contains its complete offline interface", async () => {
  const html = await readFile(standalone, "utf8");
  assert.match(html, /AMBIENT GRANULATOR N64 PATCHER/);
  assert.match(html, /NDSGRN01/);
  assert.match(html, /DragonFS/);
  assert.match(html, /PCM16 · MONO · 32000 HZ/);
  assert.match(html, /function patchRomBank/);
  assert.doesNotMatch(html, /__PATCHER_(CSS|JS)__/);
  assert.doesNotMatch(html, /<script[^>]+src=/i);
  assert.doesNotMatch(html, /<link[^>]+stylesheet/i);
  assert.doesNotMatch(html, /\bhttps?:\/\//i);
  assert.doesNotMatch(html, /^import /m);
});
