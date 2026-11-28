# Building from source

Quick definitions: the **loader** is the small custom binary patched into the firmware image that scans and loads packs on boot. The **base** (`base.pack`) is the shared pack every feature pack depends on.

Normal users don't need to build anything—the install page already serves the loader and `base.pack`. This guide is for verifying that released binaries match these sources or for developing changes to the loader, base, or examples. Feature packs (`8 tracks`, `fx train`, `lfo`, `sidechain`) are built in [open-field-packs](https://github.com/LaP0573/open-field-packs) using this repository's tools and headers.

## Build artifacts

| Output | Inputs | Tool |
| --- | --- | --- |
| Base pack (`base.pack`) | `packs/base.json`, sources in `module/`, artwork instructions in `pictures/` | `tools/pack_build.py` |
| Loaders: `build/build_n2_loader.bin` (matches `builder/loader-1.7.3-v2.bin`) and `build/build_m4_loader.bin` (matches `builder/loader-1.7.3-v1.bin`) | Sources listed in `build.json` | `tools/module_build.py` |
| Example packs | Per-example directories in `examples/` | `tools/pack_build.py` |
| Loader manifest (`builder/loader.json`) | Loader binary, linked ELF, profile, and your local `os.ldr` (to compute expected output hash) | `builder/write-manifest.mjs` |
| Patched firmware image | Your stock `os.ldr`, loader binary, and manifest | Web builder or `builder/build-image.mjs` |

A **manifest** tells the builder which loader binary to inject, where to apply the two firmware image edits, and what final image size and SHA-256 to expect.

Only the final two steps read a firmware file, and both run strictly locally using your own `os.ldr`.

## Prerequisites

- **Python 3** (standard library only; invoke tools with `python -I tools/<name>.py`).
- **Blackfin toolchain and `formats.py`** from **open-xy** (MIT license). Clone `open-xy` into `open-xy/` at the repository root and fetch its toolchain:

```bash
git clone https://github.com/etcetc000/open-xy open-xy
```

```bash
python open-xy/sdk.py toolchain fetch
```

  Build tools look for `open-xy/tooling/formats.py` and `open-xy/local/toolchain/bin`. `open-xy/` is gitignored. Current recorded hashes were built with open-xy at commit `f10f6bd`.
- **Node.js** (for installer validation and manifest generation).

## Full build

From the repository root:

```bash
python -I tools/build_all.py
```

This builds everything into `out/` and `build/`, verifies each output against sizes and SHA-256 hashes in `packs/built.json`, and checks that the built loader matches the binary in `builder/`. It exits with code `0` when all outputs match byte-for-byte (builds are deterministic because the toolchain is pinned).

Because base source changes can merge to `main` before a new `base.pack` release is cut ([below](#a-change-to-the-base-and-its-release)), `packs/built.json` tracks the **released** `base.pack` along with an `inputs` SHA-256 covering all files read during its build (recipe, sources, included headers, artwork instructions, profile, linker script, and build tools). `build_all.py` reports one of three statuses for `base.pack`:

- `the same`: built `base.pack` matches the released binary byte-for-byte.
- `ahead`: built `base.pack` differs and its `inputs` hash also changed (sources are ahead of the last release). Exits `0`.
- `DIFFERS`: built `base.pack` differs even though `inputs` matches the release—indicates a build reproducibility error.

Release artifacts (`builder/base.pack`, `builder/base-pack.json`, and `catalog/packs/base.json`) are always verified against the released `base.pack` entry.

Built packs land in `out/packs/` (`base.pack`) and `out/examples/`. Because `out/` must be new or empty, remove it before rebuilding or pass `--out <dir>`.

## Building individual components

```bash
python -I tools/table_build.py --profile profiles/op1f-1.7.3.json --check
```

```bash
python -I tools/pack_build.py build3 --recipe packs/base.json --profile profiles/op1f-1.7.3.json --out-dir out/packs
```

```bash
python -I tools/module_build.py --name build_m4_loader --out build --linker linker/op1f-1.7.3-base.ld --include module module/build_j_boot.s module/build_j_base.s module/build_m4_loader.cpp module/build_k6_base_disk.s module/build_m1_loader_disk.cpp module/build_l1_base_table.s module/build_j5b_base.s module/build_l1_base_text_table.s
```

```bash
python -I tools/pack_build.py build3 --recipe examples/wink/recipe.json --profile profiles/op1f-1.7.3.json --out out/wink.pack
```

`build/build_m4_loader.bin` is the compiled loader binary (`build_all.py` copies it to `out/` under the filename specified in `build.json`). Other card-based examples build the same way as `wink`; `trampolines` uses its own profile (`examples/trampolines/profile.json`). Tools refuse to overwrite existing output files.

## Building and validating a firmware image locally

```bash
node builder/validate-builder.mjs --stock <your os.ldr>
```

```bash
node builder/build-image.mjs <your os.ldr> <output file>
```

`validate-builder.mjs` patches your stock `os.ldr` in memory and verifies the output SHA-256 matches `builder/loader.json`. `build-image.mjs` writes the patched image to disk. Keep all `.ldr` files outside the repository (`.gitignore` ignores them and the pre-commit hook blocks them).

To verify that the checked-in loader binary and manifest in `builder/` match a local build:

```bash
node builder/write-manifest.mjs --check --loader out/loader-1.7.3-v2.bin --elf build/build_n2_loader.elf --version v2 --profile profiles/op1f-1.7.3-n2.json --stock <your os.ldr>
```

This writes nothing and exits `0` when both files match byte-for-byte.

## Regenerating derived files after edits

- **Firmware patch sites (loader/base)**: edit `profiles/op1f-1.7.3.json`, then regenerate patch tables and `docs/changes.md`:

```bash
python -I tools/table_build.py --profile profiles/op1f-1.7.3.json --all
```

```bash
python -I tools/change_list.py --profile profiles/op1f-1.7.3-n2.json
```

  Compute site CRC-32 checksums from your stock `os.ldr` (never put firmware bytes in the profile):

```bash
python -I tools/place_sum.py --stock <your os.ldr> 0x8c0dd488
```

- **Pack artwork directories**: `python -I tools/pack_build.py pictures --recipe <recipe> --out <pictures.s>`
- **Pack cards and base release string**: `python -I tools/pack_build.py card --recipe <recipe> --out <card.s>` generates a pack card. `python -I tools/pack_build.py release --recipe packs/base.json --out module/build_r6d_base_release.s` generates the boot screen release string (updated only during a base release; see below).
- **Bound firmware functions**: add descriptions to `profiles/op1f-1.7.3-interfaces.json` and regenerate `docs/firmware-interfaces.md` with `python -I tools/interfaces.py`.
- **Example or non-base pack changes**: bump `version` in the pack's recipe, rebuild, and update `packs/built.json`:

```bash
python -I tools/build_all.py --out out-new --update
```

  `--update` refreshes non-base pack and example hashes. Loader binaries are updated separately (see [A change to the loader](#a-change-to-the-loader)).
- **Base source changes**: edit sources and run `build_all.py`, which will report `ahead` for `base.pack` (see next section).

## A change to the base, and its release

Base source changes and base releases are intentionally split into two separate PRs: anyone can contribute base source changes, while only the maintainer cuts a release.

**Contributing a base change:** modify only `packs/base.json` and the source files it references. Do **not** touch `builder/base.pack`, `builder/base-pack.json`, `catalog/packs/base.json`, the `base.pack` entry in `packs/built.json`, the base `version`/`release` numbers (in `packs/base.json`, `module/build_r6d_door_base.s`, `module/build_r6d_base_release.s`, or `module/build_r6d_base_pictures.s`), or the `about` changelog in `packs/base.json`. `build_all.py` reports `ahead` for `base.pack`, and the PR can merge as-is. To test on hardware, copy `out/packs/base.pack` to `user/pk/` (no firmware flash needed). Until a release is cut, the install page continues serving the previous released `base.pack`.

**CI enforcement (`.github/workflows/checks.yml`):**
- On `main`: runs `python -I tools/build_all.py` (`ahead` is permitted).
- On fork PRs: passes `--pull-request <base-commit>`, which fails if any release file was modified relative to the merge base. You can run this locally:

```bash
python -I tools/build_all.py --pull-request <main-commit>
```

- On in-repo maintainer branches: passes `--pull-request` and `--release-allowed`, permitting release file updates and verifying full consistency (built `base.pack` matches `packs/built.json`, `builder/base.pack`, `builder/base-pack.json`, and `catalog/packs/base.json`, `inputs` matches current sources, and version/release incremented).

Because fork PRs execute their own workflow files, a separate **guard workflow** (`.github/workflows/guard.yml`) runs via `pull_request_target` using `main`'s code and checks the PR strictly through the GitHub API without checking out or executing fork code:

```bash
python -I tools/build_all.py --guard <pr-number> --repository <owner/name>
```

It needs only `gh` and `GH_TOKEN` (no compiler), automatically passes in-repo branches, logs any modified CI/tooling files (`.github/`, `hooks/`, `tools/`, `builder/*.mjs`) as JSON for reviewers, verifies the exact triggering `--head` commit, and rejects PRs exceeding GitHub's 3,000-file API limit. It posts the status `open-field/guard` on that commit (which fork tokens cannot forge), configured as a required branch protection check.

Note: because `ahead` allows base output changes whenever inputs change—including unintentional changes from tooling or shared headers—hardware testing during the base release acts as the final gate.

**Cutting a base release (maintainer only):** from an in-repo branch, run:

```bash
python -I tools/build_all.py --out out-release --update --base-version <N> --release <X.Y>
```

This writes the new version `N` and release string `X.Y` into `packs/base.json` and the three generated assembly files, builds `base.pack`, and updates `packs/built.json`, `builder/base.pack`, `builder/base-pack.json`, and `catalog/packs/base.json`. Version `N` must increase (published versions are immutable). If the build fails, the tool reverts the version edits.

In the same release PR, manually update release/version references in `README.md`, `docs/guide.md`, `docs/base.md`, `docs/packs.md`, `docs/first-pack.md`, and `packs/base.json`'s `about` field. Test the new `base.pack` on hardware, then merge to publish it on the install page.

## A change to the loader

Unlike packs (which are just files on storage), the loader is patched directly into the firmware image. Loader changes therefore have stricter requirements:

1. **Requires re-flashing.** Users must build and flash a new firmware image to receive loader updates.
2. **Immutable versions.** Any loader version users may have installed keeps its bytes permanently. New builds take the next free version name (currently `v3`, producing `loader-1.7.3-v3.bin`).
3. **Dedicated manifest.** Each loader binary requires a matching manifest containing the expected patched firmware SHA-256.

Most features belong in `base.pack`, not the loader. Only modify the loader when changing core boot-time pack loading, relocation, boot screen text, or `packs/` folder handling. When packs depend on newer loader capabilities, they import a loader marker symbol (currently `op1f_loader_1`) so older loaders skip them cleanly.

Two loader versions currently coexist from shared sources:
- **`v2` (N2)**: default loader served by the install page (larger pack count and memory pool, built from `loader_2` in `build.json` using `profiles/op1f-1.7.3-n2.json`).
- **`v1` (N1)**: kept for rollback via `?loader=1.7.3-v1` (built from `loader` in `build.json`).

Two thin wrapper files set `OP1F_LOADER_GENERATION` to `2` for N2 builds; generation-specific code is guarded with `#if OP1F_LOADER_GENERATION`.

Open an issue to align on loader changes before implementing them. You will need the toolchain, Node.js, and your stock OS 1.7.3 `os.ldr`.

### The steps

**1. Edit loader sources** (listed under `loader` or `loader_2` in `build.json`). Modify only one loader generation at a time—the build assigns the new version name to whichever generation changed and aborts if both changed.

**2. Build under a new version name:**

```bash
python -I tools/build_all.py --out out-new --update --loader-version v3
```

This updates `build.json` to `loader-1.7.3-v3.bin`, builds it, and updates `packs/built.json`. It exits `1` because the new binary and manifest haven't been written into `builder/` yet; the final output lines print the exact command for step 3.

**3. Generate the loader binary and manifest in `builder/`:**

```bash
node builder/write-manifest.mjs --loader out-new/loader-1.7.3-v3.bin --elf build/build_m4_loader.elf --version v3 --stock <your os.ldr>
```

For changes to `v2` (the default loader), use `--elf build/build_n2_loader.elf` and `--profile profiles/op1f-1.7.3-n2.json` as printed in step 2.

This copies the binary into `builder/` and writes its manifest (`loader-1.7.3-v3.json`) alongside it. The linked `.elf` provides the loader entry address, and your stock `os.ldr` is read solely to compute the patched image's size and SHA-256 (nothing from stock firmware is written out, and non-1.7.3 files are rejected).

**4. Verify the build and patcher:**

```bash
python -I tools/build_all.py --out out-check
```

```bash
node builder/validate-builder.mjs --loader 1.7.3-v3 --stock <your os.ldr>
```

`build_all.py` should now exit `0`, and `validate-builder.mjs` confirms the manifest matches the patched firmware image.

**5. Run tests and open a PR** including the source changes, `build.json`, `packs/built.json`, and the two new files in `builder/`. State whether you tested on hardware and what you observed.

### What an owner gets, and what stays with the maintainer

New loader versions sit **side-by-side** with `builder/loader.json`. Because `loader.json` is untouched, default users continue receiving the existing loader. Anyone can opt in to test your version via `?loader=1.7.3-v3`, where the page displays `not run on a unit yet`.

Two maintainer steps remain before promotion:
- **Hardware testing**: a passing build only proves structural validity, not that an OP-1 Field boots cleanly. Both the contributor (if willing to accept the flashing risk) and the maintainer test on hardware.
- **Promoting to default**: after hardware verification, the maintainer promotes the version to `builder/loader.json` (while preserving the old manifest under its versioned filename for rollback):

```bash
node builder/write-manifest.mjs --loader out-check/loader-1.7.3-v3.bin --elf build/build_m4_loader.elf --version v3 --current --status "ran on a unit (2026-11-20)" --stock <your os.ldr>
```

### If you build the loader again

While a new loader version is unreleased (no external users have flashed it), you can iterate under the same version name by re-running step 2 with the same `--loader-version` and passing `--replace` to step 3. Never overwrite a loader version that others may have installed—assign a new version name instead.

## The tools

Every script documents its CLI options in its module docstring.

| Tool | Purpose |
| --- | --- |
| `build_all.py` | Build all artifacts and verify sizes/hashes against `packs/built.json`. |
| `pack_build.py` | Build `.pack` files from recipes; generate cards, artwork directories, and release stubs; inspect packs (`check`); link packs at runtime addresses for disassembly (`placed`). |
| `module_build.py` | Compile and link loader binaries. |
| `table_build.py`, `change_list.py`, `interfaces.py` | Generate patch tables, `docs/changes.md`, and `docs/firmware-interfaces.md`. |
| `place_sum.py` | Compute site CRC-32 checksums and trampoline copy lengths from local stock `os.ldr`. |
| `ldr_inspect.py`, `ldr_dump_records.py` | List `.ldr` records and unpack them into a directory for analysis tools. |
| `bfin_sweep.py`, `bfin_callers.py`, `ldr_xref.py`, `ldrmem.py` | Blackfin disassembler, cross-reference finder, string reference lookup, and memory reader ([docs/methods.md](methods.md)). |
| `stub_calls.py` | Verify the 12-byte stack space rule on calls in hand-written assembly stubs. |
| `os_port.py` | Locate profile patch sites and source addresses in another firmware version's image. |
| `picture_make.py`, `picture_map.py`, `picture_delta.py`, `picture_take.py`, `picture_provenance.py` | Build, inspect, compute deltas for, and verify provenance of SVG artwork instructions ([docs/base.md](base.md)). |
| `publish_check.py`, `stock_search.py`, `commit_check.py` | Pre-commit firmware-leakage scanner ([docs/checking.md](checking.md)). |

Keep all output from firmware-inspection tools outside the repository.

## The tests

```bash
python -I -m unittest discover -s tools/tests
```

Repository integrity tests run without a firmware image. Tests that verify profile checksums against actual firmware bytes require `OPEN_FIELD_STOCK` to be set to your local `os.ldr` path (skipped otherwise).

## Naming conventions in `module/`

Source filenames in `module/` retain chronological prefixes from initial bring-up (`build_b_…`, `build_k_…`, `build_m4_…`) so existing recipes, comments, and git history stay consistent—for example, the loader's patch table is still named `build_l1_base_table.s` from when the loader was called the base. Some comments reference private working notes not stored in this repository.
