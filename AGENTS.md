# Instructions for coding assistants

You are working in the `open-field` repository: custom firmware extensions for the OP-1 Field, patched onto the firmware image from a user's own device. Read [README.md](README.md) and [CONTRIBUTING.md](CONTRIBUTING.md) first. Direct instructions from the user take precedence over this file, except for rules marked **never**.

## Identify the task first

- **Using open-field on a device**: see [docs/guide.md](docs/guide.md). No repository changes are needed.
- **Writing a pack**: start with [docs/first-pack.md](docs/first-pack.md), then [docs/base.md](docs/base.md), [docs/packs.md](docs/packs.md), and [docs/methods.md](docs/methods.md). Prefer card-based packs that use the base API without referencing firmware addresses. Use the examples in `examples/wink/`, `examples/yoyo/`, `examples/list/`, `examples/sketch/`, `examples/echo/`, `examples/duet/`, `examples/dub/`, `examples/crush/`, `examples/ping/`, `examples/pluck/`, `examples/fold/`, and `examples/thump/` as templates (one or two per base level). For packs that must patch stock firmware directly, use `examples/trampolines/` as a template. Do not modify the loader or base just to make a pack work—treat base/loader changes as separate tasks (below). For larger real-world card-based packs, see [open-field-packs](https://github.com/LaP0573/open-field-packs) (`8 tracks`, `fx train`, `lfo`, `sidechain`), which builds against this repository's tools and headers. To list a pack on the install page, open a PR that only adds or updates `catalog/packs/<id>.json`, validated with `tools/catalog_check.py` ([docs/catalog.md](docs/catalog.md)).
- **Changing `8 tracks`, `fx train`, `lfo`, or `sidechain`**: those packs live in [open-field-packs](https://github.com/LaP0573/open-field-packs), not here. Follow that repository's `BUILDING.md` and submit PRs there. Their entries under `catalog/packs/` track that repo's `main` branch automatically.
- **Changing the base (`base.pack`)**: modify only its source files (`packs/base.json` and the files it lists). Do not bump `version` or `release` in `packs/base.json` or its generated sources, and do not modify `builder/base.pack`, `builder/base-pack.json`, `catalog/packs/base.json`, or the `base.pack` entry in `packs/built.json`. Those are release files managed exclusively by the maintainer in a dedicated release PR after hardware testing. `build_all.py` will report `ahead` for `base.pack`, which is expected; CI rejects fork PRs that touch release files. To test base changes on hardware, copy `out/packs/base.pack` onto a device (no firmware flash needed) and report whether you tested it. Preserve backward compatibility for all existing card fields and symbols; see [docs/base.md](docs/base.md), "A change to the base".
- **Changing the loader**: loader changes require building a new versioned loader binary and manifest, and require users to re-flash their devices. Call this out before starting, and follow [docs/build.md](docs/build.md#a-change-to-the-loader). Write the new binary and manifest under a new version name in `builder/`. Never overwrite an existing published version, and never pass `--current` to `builder/write-manifest.mjs` (promoting a loader version to default is a maintainer-only step after hardware testing).
- **Changing docs, tools, or web pages**: proceed normally and run the verification commands below.

## The three rules

1. **Never put anything of the firmware into this repository.** No firmware image or fragment, no storage dump, no device log, no disassembly listing, no firmware bytes written as hex or data, and no device images, fonts, or sounds—not in source files, comments, tests, or commit messages.
2. **Everything here targets OS 1.7.3** (the original `1.7.3+0` image). All addresses, lengths, and checksums belong to that firmware image. The OS 1.7.0 release is in git history (commit `b6501e4`); do not mix the two.
3. **Report what was actually tested.** A passing build does not prove hardware compatibility. Always state what was built, what was tested on an OP-1 Field, and what was not tested. Never present a computer build or unit test as proof that the device works.

## Writing about the firmware

Follow these rules for comments, documentation, and commit messages:

- **Document the interface boundary**: function addresses, signatures, calling conventions, what hook code must preserve, file formats our code reads or writes, and the list of patched sites.
- **Document methodology**: explain how to discover and verify addresses. Add new reverse-engineering techniques to [docs/methods.md](docs/methods.md).
- **Do not document unrelated firmware internals**: if no code here calls, hooks, or replaces a subsystem, leave its internal implementation out.
- **Use your own words.** Never quote firmware disassembly instructions next to an address. Write "loads the selected track index" rather than quoting the assembly instruction.
- Quoting UI text shown on the device screen or messages printed to the device log is fine.

The inspection tools in `tools/` output stock firmware code and data. Keep their output in memory or in temporary files **outside the repository**. Never paste tool output into repo files, comments, or PR descriptions.

## Where the firmware lives

The user's stock firmware image, dumped records, display assets, and device logs live **outside the repository**. Their locations are configured via the `OPEN_FIELD_STOCK` environment variable and the git config keys `openfield.stock` and `openfield.display` ([docs/checking.md](docs/checking.md)). If you need one and it isn't configured, ask. Never copy any of these files into the repository—not even into gitignored directories—and never commit them.

## Verification commands

Run these before reporting a task complete:

```bash
python -I tools/build_all.py
```

```bash
python -I -m unittest discover -s tools/tests
```

```bash
node builder/validate-devmode.mjs
```

`build_all.py` builds everything into `out/` and verifies sizes and SHA-256 hashes against `packs/built.json`. Because `out/` must be new or empty, remove it before rebuilding or specify another directory with `--out`.

- For non-functional changes, every output must report `the same` (or `ahead` for `base.pack` when base sources are ahead of the last release).
- For intentional changes to packs or examples (other than `base.pack`), bump `version` in the recipe and refresh `packs/built.json` with `python -I tools/build_all.py --out <new-dir> --update`.
- Do not edit `packs/built.json` by hand, and never update recorded hashes just to silence an unexpected mismatch.

Building requires the Blackfin toolchain ([docs/build.md](docs/build.md)). If it is not installed, explicitly report that the build was not run rather than guessing.

When configured ([docs/checking.md](docs/checking.md)), the pre-commit hook checks every commit for firmware material and blocks commits with findings. **Never** bypass it (`--no-verify`), weaken the hook, or try to reword around a finding—remove the offending content. Even without a stock firmware image, run the format-only check:

```bash
python -I tools/publish_check.py --forms-only docs examples module packs profiles tools
```

## Generated files (do not edit by hand)

Edit the source file, then regenerate with the corresponding tool:

| Generated file | Source | Command |
| --- | --- | --- |
| Patch tables (`module/*_table.s`, `examples/*/*_table.s`) | Adjacent profile JSON | `python -I tools/table_build.py --profile <profile> --all` |
| `docs/changes.md` | `profiles/op1f-1.7.3-n2.json` | `python -I tools/change_list.py --profile profiles/op1f-1.7.3-n2.json` |
| `docs/firmware-interfaces.md` | Source bindings and `profiles/op1f-1.7.3-interfaces.json` | `python -I tools/interfaces.py` |
| Pack artwork directories (`module/*_pictures.s`, `examples/*/*_pictures.s`) | Pack recipe | `python -I tools/pack_build.py pictures --recipe <recipe> --out <file>` |
| Pack cards (`examples/*/*_card.s`) | Pack recipe | `python -I tools/pack_build.py card --recipe <recipe> --out <file>` ([docs/base.md](docs/base.md)) |
| Base release string (`module/build_r6d_base_release.s`) | `packs/base.json` | `python -I tools/pack_build.py release --recipe packs/base.json --out module/build_r6d_base_release.s` |
| `packs/built.json` | Build output | `python -I tools/build_all.py --out <new-dir> --update` (base release entries and `builder/base.pack` / `builder/base-pack.json` / `catalog/packs/base.json` are updated only during a maintainer base release; see [docs/build.md](docs/build.md)) |
| Versioned loader binaries and manifests in `builder/` | Build output + stock `os.ldr` | `node builder/write-manifest.mjs ...` ([docs/build.md](docs/build.md#a-change-to-the-loader)) |

## Adding a new firmware patch site

1. Locate and inspect the site in the user's stock firmware image using the tools in [docs/methods.md](docs/methods.md).
2. Compute its CRC-32 checksum with `tools/place_sum.py`, which outputs the JSON lines for the profile. Never copy raw firmware bytes into the profile.
3. Describe in your own words what is at that address and what your hook does there.
4. Explain in the PR description how you verified what is at that address.

An incorrect address won't execute on hardware as long as the OS 1.7.3 checksum is valid—the loader skips any pack whose patch site checksum fails to match. However, calling a firmware function with the wrong signature will crash the device. Always inspect callers before binding a function.

## Constraints for on-device code

- **Freestanding C++**: no standard library (`malloc`, `memcpy`, `printf`), no variable integer division, and no global/static C++ constructors.
- **Audio thread safety**: no logging, file I/O, allocations, or blocking operations. A card's `input` callback can run on the audio/key path—keep it minimal (set flags/counters and handle I/O or logging in the frame callback).
- **Frame callback**: must return promptly every frame because the display waits on it. Restrict file I/O and text operations to the frame callback, and never write files while disk mode is active (`disk` flag in `Op1fFrame`).
- **Hand-written Blackfin assembly**: reserve 12 bytes of outgoing argument space on the stack before every `CALL` and preserve `RETS`. Validate with `tools/stub_calls.py`.
- **No self-modifying firmware writes**: packs never patch firmware code at runtime directly; every patch must be declared in the pack's patch table.
- **No copied device artwork**: packs ship declarative patch instructions so the device constructs modified SVGs from its own built-in assets at runtime ([docs/base.md](docs/base.md)).

## Never

- **Never add a firmware file**, record dump, device log, or device image to the repository, and never write raw firmware bytes into any file.
- **Never push, publish, or open a pull request** unless explicitly asked to do so.
- **Never touch a bootloader**: never build, modify, or flash one, and never suggest steps that do.
- **Never change a unit without its owner.** Do not copy files onto a device, start a flash, or press keys on hardware yourself. Explain what the step does and its risks so the owner performs it. In the bootloader's developer menu, only press the keys listed in the guide—other keys trigger an immediate, unconfirmed factory reset or calibration reset.
- **Never use or ask for Teenage Engineering's signing keys**, and never bypass device security checks.
- **Never weaken a check to make it pass**: not the pre-commit hook, not a recorded SHA-256, and not a unit test.
- **Never commit personal information or device identifiers** (names, addresses, serial numbers, Bluetooth addresses, or local machine paths).

## Documentation style

Write clear, direct technical English. Define project-specific terms (like `pack`, `base`, `card`, or `ask`) the first time they appear. Document current behavior and concrete steps rather than development history (history belongs in git). Provide runnable commands in fenced code blocks.
