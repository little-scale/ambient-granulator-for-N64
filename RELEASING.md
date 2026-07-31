# Releasing Ambient Granulator for Nintendo 64

The release tag must identify the exact clean source commit from which every
published ROM was built. Generated ROMs, sample banks, compiler output, and
emulator captures do not belong in Git; they are release assets.

Use the family’s hundredth-step tags: the first public release is `v0.1`,
followed by `v0.11`, `v0.12`, and so on. Published tags are immutable. If a
release needs a correction, publish the next version rather than moving its
tag.

## Publication gates

- Every embedded recording must have documented redistribution permission.
  The current five piano WAVs are covered by `samples/LICENSE.md` under CC0
  1.0 Universal.
- Build from the base 4 MiB configuration and pass the host regression suite.
- Verify the exact ROM in Ares with audio, navigation, all samples, grain
  markers, and stable display presentation.
- Until `docs/HARDWARE_TEST.md` has a completed physical-console record,
  describe the release as **emulator-verified**, not hardware-qualified.

## Release steps

1. Land all intended work on `main`. Update `VERSION`, `CHANGELOG.md`,
   `RELEASE_NOTES.md`, and the README’s current-release wording.
2. Commit and push those changes, then confirm the working tree is clean.
3. Build, verify, and package that exact commit:

   ```sh
   scripts/release.sh v0.12
   ```

4. Verify the emitted ROM checksum:

   ```sh
   cd build/release
   shasum -a 256 -c SHA256SUMS.txt
   ```

5. Create an annotated tag only after verification succeeds:

   ```sh
   git tag -a v0.12 -m "Ambient Granulator for Nintendo 64 v0.12"
   git push origin v0.12
   ```

6. Create the GitHub Release from that tag and attach:

   - `ambient-granulator-for-n64-v0.12.z64`
   - `ambient-granulator-n64-patcher-v0.12.html`
   - `SHA256SUMS.txt`
   - `LICENSE`
   - `SAMPLE_LICENSE.md`

GitHub provides source archives automatically. Keep release notes concise:
lead with the musical or user-facing change, describe compatibility changes,
state the verification level accurately, and mention the sample licence.

No tag or GitHub Release should be created merely to publish development
source.
