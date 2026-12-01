# open-field

Custom firmware extensions for the Teenage Engineering OP-1 Field, patched onto the firmware image from your own device.

## Install

**[Open the install page: lap0573.github.io/open-field](https://lap0573.github.io/open-field/)**

The install page runs locally in your browser and walks you through installation step by step. Once installed, you can use the same page to add and remove packs. Connect your OP-1 Field over USB and click **connect**. Use Chrome (or Edge on Windows); see [What you need](#what-you-need) for platform requirements. Read [the guide](docs/guide.md) before installing so you know the risks and how to restore stock firmware.

Want to write a pack? Start with [A first pack](docs/first-pack.md).

**Unofficial.** This project is not created, endorsed, or supported by Teenage Engineering, and is not affiliated with them.

**At your own risk.** Installing open-field modifies your device's firmware. Firmware flashing carries real risk: an interrupted or failed write can permanently brick the device, and installing custom firmware voids your warranty. Read [NOTICE.md](NOTICE.md) before proceeding.

**Status: for OS 1.7.3.** The install page always puts the latest release on your unit; its number is in [builder/base-pack.json](builder/base-pack.json). See [What is tested and what is not](#what-is-tested-and-what-is-not) below before relying on this.

## How it works

- **Loader.** A small piece of custom code patched once into the firmware image dumped from your OP-1 Field. The browser-based builder applies the patch locally—nothing is uploaded. On every boot, the loader scans and loads pack files from the device's storage.
- **Base (`base.pack`).** A shared pack required by all other packs. It exposes the common API that packs build on: per-frame callbacks, custom SVG artwork, UI pages with key/knob input, disk folders and files, audio hooks, synths, effects, and settings.
- **Packs.** Individual features packaged as standalone `.pack` files that you copy onto the device like samples. Add a pack to enable the feature on next boot; delete it to remove the feature.

When open-field is active, the boot screen displays the OS version followed by the release of your `base.pack`, for example `1.7.3 - open-field 0.33`. On a device running `1.7.3+1`, it displays `1.7.3+1 - open-field 0.33`.

The initial install puts two things on your OP-1 Field: the patched firmware image and `base.pack` (copied from `builder/base.pack`). Feature packs are installed afterward. They are not hosted in this repository—authors publish them in their own repositories, and once open-field is installed, you can install or remove listed packs directly from the install page's packs section ([the catalog](docs/catalog.md)), or load local `.pack` files using the **+** button. You can also copy `.pack` files manually in disk mode ([the guide](docs/guide.md#adding-a-feature)). **Packs execute native code with full access to your device's storage—only install packs from authors you trust.** Holding the **help** key while powering on boots the device without loading any packs.

## What is not in this repository

- **No firmware.** No stock firmware images, patched images, or update packages. Every user patches the firmware extracted from their own OP-1 Field.
- **No Teenage Engineering assets.** No stock code, images, fonts, or signing keys. When a pack modifies a built-in screen, the pack ships declarative patch instructions and the device assembles the final SVG from its own built-in assets at runtime.
- **No device storage dumps or logs.**

A pre-commit check rejects any file containing bytes from stock firmware; see [docs/checking.md](docs/checking.md).

## Documentation

**Users**

- Install open-field: [the install page](https://lap0573.github.io/open-field/) and [docs/guide.md](docs/guide.md).
- Inspect every firmware patch applied by the loader and base: [docs/changes.md](docs/changes.md). (Individual packs document their own patches in their profiles.)
- Build the loader, base, and examples from source: [docs/build.md](docs/build.md).

**Pack developers**

1. [A first pack](docs/first-pack.md): build a minimal example pack, install it, inspect its log output, and modify it.
2. [The base](docs/base.md): API reference by level—per-frame callbacks, artwork, custom UI pages, filesystem access, text rendering, custom drawing and stacked pages, custom sequencers, audio hooks and working memory, persistent tape/patch values, custom effects, custom synth engines, live modulated parameter values, held/partial-redraw pages, effect/LFO layers, LFO layer waves, sample dropping, and drum engines.
3. [Packs](docs/packs.md): pack file format and boot-time loader behavior.
4. [Methods](docs/methods.md): how to locate, verify, and hook firmware addresses in your own firmware image.
5. [Firmware interfaces](docs/firmware-interfaces.md): signatures and calling conventions for stock firmware functions called by open-field.
6. [The catalog](docs/catalog.md): how to list your pack on the install page.

**Contributing**: [CONTRIBUTING.md](CONTRIBUTING.md). **Coding assistants**: [AGENTS.md](AGENTS.md).

## What you need

- An OP-1 Field running stock **OS 1.7.3** with bootloader **1000.1.1**, or **1000.2.0** (one install reported; see below). Other OS versions are rejected because all firmware addresses in this project target OS 1.7.3. The boot screen shows `1.7.3`, or `1.7.3+1` on units updated to that version; both are accepted because the installer verifies the SHA-256 of your extracted firmware image rather than relying on the version string.
- A data-capable USB cable and a computer: Windows with Chrome or Edge, macOS with Chrome, or Linux with a Chromium-based browser supporting the File System Access API. macOS and Linux require a few additional tools ([the guide](docs/guide.md#what-you-need)).

**Units still on OS 1.7.0** must first be updated to OS 1.7.3 or `1.7.3+1` using Teenage Engineering's official update, and then patched via the install page. Note that `1.7.3+1` ships with bootloader 1000.2.0, which is more restrictive and prevents downgrading to older OS versions; updating to it is at your own risk ([the guide](docs/guide.md#a-unit-on-os-170)).

**Units on a later OS version than 1.7.3 are not supported yet** (`1.7.3+1` is an exception and is supported, as noted above). The builder only accepts the OS 1.7.3 firmware image, and it is unknown whether newer OS versions can be downgraded to 1.7.3. Do not upgrade expecting to downgrade later. Porting to newer firmware versions has not been done yet ([docs/methods.md](docs/methods.md), "Moving the work to another firmware version").

**Installing an official update overwrites open-field.** Official firmware updates replace the patched firmware with stock firmware, removing the loader. Any `.pack` files remaining on disk become inert without the loader. Do not run official updates if you want to keep open-field.

## What is tested and what is not

- **Windows + bootloader 1000.1.1**: key-free installation has succeeded on multiple units.
- **Linux / macOS / bootloader 1000.2.0**: one install was reported on Linux with bootloader 1000.1.1 (2026-11-19), and one on macOS with bootloader 1000.2.0 (2026-11-20), both on open-field 0.3 with earlier versions of the helper script. Later releases and the current helper have not been tested on bootloader 1000.2.0, macOS, or Linux, and restoring stock firmware has not been tested on those configurations either. Windows with bootloader 1000.2.0 has not been tested.
- **Bootloader 1000.2.0 placement**: three placement constants come from a contributor's analysis of bootloader 1000.2.0; the rest of the calculation assumes 1000.1.1 behavior. The contributor reported one successful flash. The maintainer has not analyzed bootloader 1000.2.0 or tested it on hardware.
- **Recovery from a failed flash**: an interrupted write can prevent the unit from booting. [The guide](docs/guide.md) explains how to minimize that risk and documents the recovery path, but recovery from a non-booting unit has **not** been tested on hardware.
- **Loader N2 (current default)**: tested on the maintainer's unit since 2026-11-26, flashed via the bootloader menu after a fresh disk scan. Verified with 48 pack files totaling 7.9 MB, freeing 1,920 KiB more firmware RAM than N1, with help-key safe boot working and no errors in the log, followed by base 42 with seven packs. So far, N2 has only been tested on that single unit.
- **Loader N1 and the base**: N1 and earlier base versions have run on multiple units (and on the maintainer's unit for weeks). All example packs have been tested on the maintainer's unit (`crush`, `ping`, `pluck`, and `fold` in their v1 releases, before live modulated parameter display was added).
- **Recent base releases (maintainer's unit)**, newest first:
  - **Base 51 (release 0.33)**: tested with 19 packs and a test pack that starts every note 50 cents flat with `op1f_note_on_at`: three notes played, and the test pack's log counted all three at -50 cents, clean logs.
  - **Base 50 (release 0.32)**: tested with 15 packs, among them a drum test pack for a contributor's drum kit fix, then with a test pack that uses up the OS heap: the base topped the heap up from spare memory, and the low-memory warning showed and went away. Clean logs. Changing the kit by a MIDI program change was not checked.
  - **Base 49 (release 0.31)**: tested with test packs offering 144 effects: 128 registered and the rest left aside, test effects ran on a synth sound and on the master, clean logs.
  - **Base 48 (release 0.30)**: tested on a unit holding more than 500 user sounds: with `more sounds` on, engine packs added their own sounds; with it off, the stock limit held. Clean logs.
  - **Base 47 (release 0.29)**: tested with test packs offering 144 drum engines: 128 registered and the rest left aside, two drum sounds each on its own pack engine with its own page, kept across a reboot, clean logs.
  - **Base 46 (release 0.28)**: tested with test packs adding 136 synth engines to the other packs' own: 128 registered and the rest left aside, the last one picked, played and kept across a reboot, clean logs.
  - **Base 45 (release 0.27)**: tested with 13 packs: a pack effect's page opened from a tap on the master's `fx train`, clean logs.
  - **Base 44 (release 0.26)**: tested with 13 packs: `crush` on an `fx train` wagon showed its own page, clean logs.
  - **Base 43**: tested under N2 alongside seven packs and a drum-engine test pack (nine packs total). Confirmed drum engine selection in the drum list, custom T1 page, lifting a tape clip into the drum sound's sample, persistence across reboot, and clean logs.
  - **Base 42**: tested under N2 with seven packs; opened an `fx train` synth page and played notes across two boots with clean logs.
  - **Base 41**: tested with two memory-allocation test packs (31 allocations from spare memory including a 32 MiB block, one heap allocation, zero-initialization and readback verified, and intentional refusal case confirmed).
  - **Base 40**: verified `hello 04` reporting N1 limits.
  - **Base 39**: tested lifting tape clips into a custom synth engine's sample (including track 5 with `8 tracks` active and while playing), verified stock sampler drop still worked, and verified persistence across reboot.
  - **Base 38**: verified install confirmation popup remained intact over custom-painted pages, and CPU-throttled effects resumed playing after reselection (on sounds and `fx train` wagons).
  - **Base 37**: tested `lfo` 12 LFO layers on synth and drum sounds.
  - **Bases 32–36**: held pages, partial redraws, disk-mode log access, layers, and custom settings (KEYBOARD, SYSTEM, MIDI, and PACKS menus, knob edits, and persistence across reboot) were each verified on the maintainer's unit with test packs where needed.

## Repository layout

| Folder | Contents |
| --- | --- |
| `builder/` | Browser-based installer, firmware patcher, helper scripts, loader binaries/manifests, and the released `base.pack`. |
| `catalog/` | Pack catalog consumed by the install page. |
| `.github/` | CI workflows, issue/PR templates, and GitHub Pages deployment for the install page. |
| `module/` | Blackfin C++ and assembly source code for the loader and base, plus public headers for pack developers. |
| `packs/` | Build recipe for `base.pack` and expected build sizes/hashes (`packs/built.json`). |
| `examples/` | Reference packs covering every base level (`wink`, `yoyo`, `list`, `sketch`, `echo`, `dub`, `crush`, `ping`, `pluck`, `fold`) plus `trampolines` for direct firmware hooks. |
| `pictures/` | Declarative SVG patch instructions used by the base to build its UI screens on-device. |
| `profiles/` | Firmware patch maps (addresses, lengths, and CRC-32 checksums—no firmware bytes). |
| `linker/` | Linker scripts. |
| `tools/` | Build scripts, firmware inspection/disassembly tools, and pre-commit verification tools. |
| `hooks/` | Git pre-commit hook enforcing the no-firmware check. |
| `docs/` | User guide, generated patch/interface lists, build instructions, and pack developer documentation. |

## License

MIT: [LICENSE](LICENSE).

## Credits

This project reuses MIT-licensed code and builds on ideas from two other projects. See [THIRD-PARTY.md](THIRD-PARTY.md) for details.
