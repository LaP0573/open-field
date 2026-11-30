# Third-Party Credits

## Reused code

open-field reuses MIT-licensed code from two projects, and, for a test on the computer, Doug Lea's public-domain allocator as Emscripten ships it, with Emscripten's changes in it. Each project's license file is included alongside the code.

| Project | Reused components | Location in this repo | License |
| --- | --- | --- | --- |
| **Ferret**, by Bag of Waffles (https://github.com/bagofwaffles/ferret) | USB MIDI bootloader protocol for toggling the developer menu (via open-xy's adaptation) | `builder/ferret.mjs` | `builder/ferret.LICENSE` |
| **open-xy**, by the Open-XY contributors (https://github.com/etcetc000/open-xy) | `.ldr` firmware image parser/writer ported to JavaScript, plus Blackfin compiler flags | `builder/ldr.mjs`, parts of `builder/patch.mjs`, compiler flags in `tools/module_build.py` | `builder/open-xy.LICENSE` |
| **open-xy**, by the Open-XY contributors (https://github.com/etcetc000/open-xy) | USB MTP transport over libusb for the macOS/Linux helper (ported from `tooling/usbmtp.py` at commit `f10f6bd`) and its mock device test harness (from `tests/test_usbmtp.py` at the same commit) | `builder/open-field-helper.py` ("The unit over USB" section), `tools/tests/test_linux_helper_usb.py` | `builder/open-xy.LICENSE` |
| **dlmalloc 2.8.6**, by Doug Lea (https://gee.cs.oswego.edu/dl/html/malloc.html), as Emscripten ships it (`system/lib/dlmalloc.c`, https://github.com/emscripten-core/emscripten) | The memory allocator the OS heap test runs the base's heap unit against: the firmware's OS heap is a dlmalloc 2.8.6 space | `tools/tests/host/dlmalloc-2.8.6.c` (built only for `tools/tests/test_heap.py`, never into a pack) | Doug Lea's code: public domain (CC0), as its header says. Emscripten's changes in it (most under `__EMSCRIPTEN__`, which the test's build leaves out; a few, such as the three empty `#define` lines at its head and the reworked `USE_LOCKS` block, built with it): Emscripten's MIT license (offered with the University of Illinois/NCSA license), `tools/tests/host/emscripten.LICENSE` |

The build tools also depend on—without vendoring—`tooling/formats.py` and the Blackfin compiler toolchain provided by open-xy. See [docs/build.md](docs/build.md) for setup instructions.

Modifications made in `builder/ferret.mjs`: uses the OP-1 Field message header, validates device responses, and computes a lookup table at runtime rather than hardcoding it.

## Prior art and design inspiration

No code was copied for the following, but open-field adopted these core techniques from them:

- **open-xy**: local browser-side patching of user-extracted firmware (avoiding firmware redistribution), separating patch site profiles from source code, and key-free installation via the bootloader menu.
- **Ferret**: enabling the bootloader's developer menu over USB MIDI.

If your work contributed to this project and isn't credited here, please open an issue so we can add it.
