# Documentation

## Using open-field

- Install open-field: [the install page](https://lap0573.github.io/open-field/) and [guide.md](guide.md).
- Inspect every firmware patch applied by the loader and base: [changes.md](changes.md). (Individual packs document their own patches in their profiles.)
- Build the loader, base, and examples from source: [build.md](build.md).
- What has been tried, and on which setups: [tested.md](tested.md).

## Writing a pack

1. [A first pack](first-pack.md): build a minimal example pack, install it, inspect its log output, and modify it.
2. [The base](base.md): API reference by level—per-frame callbacks, artwork, custom UI pages, filesystem access, text rendering, custom drawing and stacked pages, custom sequencers, audio hooks and working memory, persistent tape/patch values, custom effects, custom synth engines, live modulated parameter values, held/partial-redraw pages, effect/LFO layers, LFO layer waves, sample dropping, and drum engines.
3. [Packs](packs.md): pack file format and boot-time loader behavior.
4. [Methods](methods.md): how to locate, verify, and hook firmware addresses in your own firmware image.
5. [Firmware interfaces](firmware-interfaces.md): signatures and calling conventions for stock firmware functions called by open-field.
6. [The catalog](catalog.md): how to list your pack on the install page.

**Contributing**: [CONTRIBUTING.md](../CONTRIBUTING.md). **Coding assistants**: [AGENTS.md](../AGENTS.md).

## What is not in this repository

- **No firmware.** No stock firmware images, patched images, or update packages. Every user patches the firmware extracted from their own OP-1 Field.
- **No Teenage Engineering assets.** No stock code, images, fonts, or signing keys. When a pack modifies a built-in screen, the pack ships declarative patch instructions and the device assembles the final SVG from its own built-in assets at runtime.
- **No device storage dumps or logs.**

A pre-commit check rejects any file containing bytes from stock firmware; see [checking.md](checking.md).

## Repository layout

| Folder | Contents |
| --- | --- |
| `builder/` | Browser-based installer, firmware patcher, helper scripts, loader binaries/manifests, and the released `base.pack`. |
| `catalog/` | Pack catalog consumed by the install page. |
| `.github/` | CI workflows, issue/PR templates, and GitHub Pages deployment for the install page. |
| `module/` | Blackfin C++ and assembly source code for the loader and base, plus public headers for pack developers. |
| `packs/` | Build recipe for `base.pack` and expected build sizes/hashes (`packs/built.json`). |
| `examples/` | Reference packs covering every base level (`wink`, `yoyo`, `list`, `sketch`, `echo`, `duet`, `dub`, `crush`, `ping`, `pluck`, `fold`, `thump`) plus `trampolines` for direct firmware hooks. |
| `pictures/` | Declarative SVG patch instructions used by the base to build its UI screens on-device. |
| `profiles/` | Firmware patch maps (addresses, lengths, and CRC-32 checksums—no firmware bytes). |
| `linker/` | Linker scripts. |
| `tools/` | Build scripts, firmware inspection/disassembly tools, and pre-commit verification tools. |
| `hooks/` | Git pre-commit hook enforcing the no-firmware check. |
| `docs/` | User guide, generated patch/interface lists, build instructions, and pack developer documentation. |
