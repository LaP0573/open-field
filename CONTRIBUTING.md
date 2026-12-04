# Contributing

open-field is maintained by one person in their spare time. Contributions are welcome—bug fixes, documentation improvements, or hardware test reports. This page outlines the rules for contributing and what happens after you open a pull request.

## Three rules

1. **Never commit firmware material.** No stock or patched firmware files, storage dumps, device logs, disassembly listings, or device images, fonts, or audio assets. Describe firmware locations in your own words. Code copied from stock firmware or translated line-by-line from a disassembly will not be accepted, nor will anything that requires Teenage Engineering's signing keys or bypasses device security checks.
2. **Everything here targets OS 1.7.3** (the original `1.7.3+0` image). All addresses, lengths, and checksums belong to that specific firmware build. The older OS 1.7.0 release remains in git history (commit `b6501e4`).
3. **Report what you tested.** Code changes that have only been compiled are welcome as long as you state that clearly. Compiling cleanly does not guarantee the device will boot.

## Writing about the firmware

Comments and documentation may describe the exact boundary where open-field interacts with stock firmware: function addresses, parameter/return types, calling conventions, and what hook code must preserve.

Documentation may also explain **how** to find things in your own firmware dump—extracting `os.ldr`, disassembling it, locating functions from log strings, and verifying patch sites. Documenting methodology helps both human contributors and coding assistants.

Do not document internal firmware behavior that open-field does not call, hook, or replace. If no code in this repository depends on an internal detail, leave it out.

Quoting strings shown on the device screen or written to its log is fine ([docs/checking.md](docs/checking.md)).

## Small changes

Typo fixes, clearer documentation, and hardware test reports don't require a device or toolchain—just open an issue or pull request.

## Requirements for code changes

- An OP-1 Field running OS 1.7.3 for hardware testing.
- Python 3, Node.js, and the Blackfin toolchain. [docs/build.md](docs/build.md) lists the two commands to fetch the toolchain.
- For the full pre-commit check: your own unit's firmware image, bootloader image, and display artwork folder stored **outside** this repository. [docs/checking.md](docs/checking.md) explains the one-time setup.

## Checking for firmware leakage

`tools/publish_check.py` scans files for stock firmware material: raw bytes, artwork, disassembly listings, and bulk string dumps. Contributors can run the same tool the maintainer uses.

- **With your own firmware configured** (see [docs/checking.md](docs/checking.md)), the Git pre-commit hook runs it automatically before every commit and blocks the commit if anything matches, reporting the file and offset.
- **Without a firmware image**, you can run the format-only checks:

```bash
python -I tools/publish_check.py --forms-only <files you changed>
```

  This catches forbidden filenames, device logs, disassembly listings, and quoted instructions beside addresses. Because it cannot compare against stock firmware bytes or artwork, the maintainer runs the full check before merging.

This tool only checks for firmware leakage. Correctness and hardware safety are verified separately via builds, unit tests, and device testing.

## Before opening a pull request

Run the test suite, build, and dev-mode validation:

```bash
python -I -m unittest discover -s tools/tests
```

```bash
python -I tools/build_all.py
```

```bash
node builder/validate-devmode.mjs
```

`build_all.py` builds all artifacts into `out/` and compares their sizes and SHA-256 hashes against `packs/built.json`. It refuses to overwrite existing output, so remove `out/` between runs or pass a different directory with `--out`.

- If your change should not alter compiled output, every artifact must report `the same` (except `base.pack`, which may report `ahead` as explained below).
- If your change intentionally modifies an example or non-base pack, bump its `version` in its recipe and update `packs/built.json` in the same commit:

```bash
python -I tools/build_all.py --out out-new --update
```

**Changes to the base (`base.pack`)** modify source files only: `packs/base.json` and the source files it references. Do not modify `builder/base.pack`, `builder/base-pack.json`, `catalog/packs/base.json`, the `base.pack` entry in `packs/built.json`, the base's `version` or `release` fields (in `packs/base.json` or the generated assembly files), or the release history in `packs/base.json`'s `about` field. Those are updated only when cutting a release. `build_all.py` will report `ahead` for `base.pack`, which is expected and accepted by CI. Pull requests from forks that modify release files are rejected by CI and by the required check, the status `open-field/guard` ([docs/build.md](docs/build.md)). To test your base changes on hardware, copy the built `out/packs/base.pack` onto your unit—no firmware re-flash is required.

After a base change merges, the install page continues serving the last released `base.pack` until the maintainer cuts a base release (bumping the version, updating release files, testing on hardware, and merging a release PR). Because third-party packs depend on the base card ABI, existing fields and symbols must keep their layout and semantics; new functionality belongs in a new level or opt-in capability mark ([docs/base.md](docs/base.md), "A change to the base").

**Changes to the loader** carry higher risk because the loader is patched directly into the firmware image and requires users to re-flash their devices. You can prepare a loader change locally by producing a new versioned loader binary and manifest using your own firmware image (see [docs/build.md](docs/build.md#a-change-to-the-loader)). The new version sits alongside the default version so users are unaffected until the maintainer tests it on hardware and promotes it to the default. Open an issue before starting work on a loader change.

## Repository map

| Area | Location |
| --- | --- |
| Firmware patch profiles | `profiles/op1f-1.7.3.json` (N1/base) and `profiles/op1f-1.7.3-n2.json` (N2 loader). Patch tables in `module/` are generated from the first; `docs/changes.md` is generated from the second. Do not edit generated files by hand. Packs maintain their own profiles. |
| Loader and base sources | `module/`, built from `build.json` and `packs/base.json`. |
| First-party feature packs (`8 tracks`, `fx train`, `lfo`, `sidechain`) | Maintained separately in [open-field-packs](https://github.com/LaP0573/open-field-packs). Send pull requests for those packs there. |
| Example packs | `examples/wink/`, `examples/yoyo/`, `examples/list/`, `examples/sketch/`, `examples/echo/`, `examples/dub/`, `examples/crush/`, `examples/ping/`, `examples/pluck/`, and `examples/fold/` (card-based examples for each base level), plus `examples/trampolines/` (direct firmware hooks). |
| Base pack API | `module/build_r6e_card.h`, documented in [docs/base.md](docs/base.md) and the level 4–10 / base 33–43 guides. |
| Stock firmware function bindings | Bound in the calling source files and indexed in `docs/firmware-interfaces.md` (generated from sources and `profiles/op1f-1.7.3-interfaces.json`). |
| Base UI artwork | Declarative instructions in `pictures/`. Packs ship instructions only, never copied device images. |
| Firmware analysis and build tools | `tools/`, documented in [docs/methods.md](docs/methods.md) and [docs/build.md](docs/build.md). |
| Web installer and patcher | `builder/`. |
| Pack catalog | `catalog/listing.json`, per-pack entries in `catalog/packs/<id>.json` and open-field's own release notes in `catalog/changes.json`, validated by `tools/catalog_check.py` ([docs/catalog.md](docs/catalog.md)). |
| Documentation | `docs/` and top-level Markdown files. |

## Developer documentation

- [A first pack](docs/first-pack.md): step-by-step walkthrough of building and running an example pack.
- [The base](docs/base.md): API reference for levels 1–3 (card format, frame callbacks, artwork, custom UI pages, input routing, disk folders/files, and text), followed by [level 4](docs/level-4.md) (direct painting, stacked pages), [level 5](docs/level-5.md) (custom sequencers, note monitoring), [level 6](docs/level-6.md) (audio hooks, working memory, settings), [level 7](docs/level-7.md) (persistent tape/patch metadata), [level 8](docs/level-8.md) (custom effects), [level 9](docs/level-9.md) (custom synth engines), and [level 10](docs/level-10.md) (live modulated parameter values). Post-level-10 additions: [held pages and partial redraws](docs/held-page.md), [effect and LFO layers](docs/layers.md), [engine sample dropping](docs/sample.md), and [drum engines](docs/drum-engine.md).
- [Packs](docs/packs.md): pack binary format, recipe schema, and loader log messages.
- [Methods](docs/methods.md): locating, verifying, and hooking firmware addresses, reading logs, and testing packs safely.
- [Firmware interfaces](docs/firmware-interfaces.md): stock firmware functions called by open-field.
- [The catalog](docs/catalog.md): listing your pack on the install page via a PR adding `catalog/packs/<id>.json`.
- [AGENTS.md](AGENTS.md): repository rules for coding assistants.

## Opening a pull request

Keep pull requests focused on one change at a time. In the PR description, include:

- What changed and why.
- How to test it.
- What you tested on hardware (including which packs were installed) and what you did not test.
- For any new firmware patch site: how you identified what is at that address, in your own words.
- Attribution for any external work, projects, or posts you built on (tracked in [THIRD-PARTY.md](THIRD-PARTY.md)).

## Review process

1. The maintainer reviews the change and runs the full firmware-leakage check locally against stock firmware.
2. The change is built and tested on the maintainer's OP-1 Field (changes that cannot be verified on hardware may take longer).
3. The PR is merged, returned with feedback, or closed with an explanation.

Because this is a spare-time project maintained by one person, reviews may take a while.

## Developing your own pack

You don't need to submit anything to this repository to build and run a pack on your own device—follow [A first pack](docs/first-pack.md). Host your pack in your own repository, and submit a catalog entry ([docs/catalog.md](docs/catalog.md)) when you want to make it available on the install page. A notes file in your repository tells people what each version brings ([What's new](docs/catalog.md#whats-new)); once your entry names it, you change it without a pull request here. A manual in your repository works the same way, and owners read it on the install page ([A manual](docs/catalog.md#a-manual)). If your pack needs new base APIs, open an issue first to discuss the proposed base changes ([docs/base.md](docs/base.md)).

## License

open-field is licensed under the MIT License ([LICENSE](LICENSE)). By submitting a contribution, you agree to license your work under the same terms and confirm you have the right to contribute it.
