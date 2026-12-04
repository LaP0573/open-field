# What is tested and what is not

open-field is for OS 1.7.3. The install page always puts the latest release on your unit; its number is in [builder/base-pack.json](../builder/base-pack.json). Read this before relying on it. Porting to newer firmware versions has not been done yet ([methods.md](methods.md), "Moving the work to another firmware version").

- **Windows + bootloader 1000.1.1**: key-free installation has succeeded on multiple units.
- **Linux / macOS / bootloader 1000.2.0**: one install was reported on Linux with bootloader 1000.1.1 (2026-11-19), and one on macOS with bootloader 1000.2.0 (2026-11-20), both on open-field 0.3 with earlier versions of the helper script. Later releases and the current helper have not been tested on bootloader 1000.2.0, macOS, or Linux, and restoring stock firmware has not been tested on those configurations either. Windows with bootloader 1000.2.0 has not been tested.
- **Bootloader 1000.2.0 placement**: three placement constants come from a contributor's analysis of bootloader 1000.2.0; the rest of the calculation assumes 1000.1.1 behavior. The contributor reported one successful flash. The maintainer has not analyzed bootloader 1000.2.0 or tested it on hardware.
- **Recovery from a failed flash**: an interrupted write can prevent the unit from booting. [The guide](guide.md) explains how to minimize that risk and documents the recovery path, but recovery from a non-booting unit has **not** been tested on hardware.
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
