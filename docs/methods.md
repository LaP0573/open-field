# Firmware Analysis and Patching Methods

A pack that hooks the stock firmware directly modifies specific firmware addresses and calls firmware functions by address. This guide explains **how to find, verify, and safely patch those addresses** using your own unit's firmware file and the scripts in `tools/`. It is written for both developers and coding assistants.

If your pack only uses the base API via a card, it never references firmware addresses and does not need anything on this page ([the base](base.md)). Start with the base API and use these methods only when a feature must hook stock firmware code directly.

Two deliberate boundaries apply here:

- **No internal firmware documentation.** This repository documents only the interfaces our code hooks or calls and the methods for locating them—not how unrelated parts of the firmware work internally ([CONTRIBUTING.md](../CONTRIBUTING.md), "Writing about the firmware").
- **No firmware content in the repository.** Output from these tools contains stock firmware code and data. Keep it on your screen or in files outside this checkout—never paste listings or bytes into repository files or comments. The pre-commit hook rejects them ([checking](checking.md)).

All addresses on this page refer to OS 1.7.3.

## 1. Your own firmware file

The firmware image is `os.ldr`. Your OP-1 Field stores a copy at `upgrade/firmware/blackfin/bin/os.ldr`. The install helper copies it into your chosen working folder as `os-1.7.3-yours.ldr` ([the guide](guide.md), "The install, once"). Use that copy rather than any `os.ldr` in the root directory, which is left over from previous updates.

Keep this file **outside the repository**. Many scripts read its path from `OPEN_FIELD_STOCK`, so set it in your shell:

```bash
export OPEN_FIELD_STOCK=<the path of your own os.ldr>
```

(In PowerShell: `$env:OPEN_FIELD_STOCK = "<the path of your own os.ldr>"`.)

Verify that your firmware matches the exact OS 1.7.3 image this repository targets by printing its size and SHA-256 and checking every patch site in the profile against it:

```bash
python -I tools/place_sum.py --stock <your own os.ldr> --profile profiles/op1f-1.7.3.json
```

`os.ldr` is unencrypted. It is a sequence of Blackfin boot **records**, each specifying a destination address and payload loaded by the processor at boot. Inspect the record list with:

```bash
python -I tools/ldr_inspect.py <your own os.ldr>
```

Key memory regions relevant to packs:

| Address range | Region |
| --- | --- |
| `0x11a00000`–`0x11a0c000` | *L1 code*: fast on-chip instruction SRAM where audio DSP code runs. The 16 KiB above it (`0x11a0c000`–`0x11a10000`) is the instruction cache; nothing can be placed there. |
| `0x80000000`–`0x90000000` | *DDR*: main memory holding most firmware code and data |
| `0x0800....`, `0x1180....`, `0x1190....`, `0x11b0....` | On-chip data memory |

Addresses not covered by any record in `os.ldr` are runtime-initialized RAM (BSS, heap, or dynamic structures) whose contents only exist on a running unit.

## 2. The records as files

The analysis tools operate on a directory containing each boot record extracted as a separate binary file:

```bash
python -I tools/ldr_dump_records.py <your own os.ldr> --out <a new folder outside the repository>
```

Because this directory is an unpacked copy of the firmware, always keep it outside the repository. The rest of this page refers to it as *the records folder*.

## 3. Reading code

The toolchain includes `bfin-elf-objdump`, which can disassemble a single raw record:

```bash
open-xy/local/toolchain/bin/bfin-elf-objdump -D -b binary -m bfin --adjust-vma=0x<address> <the records folder>/<index>_<address>.bin
```

**Why raw `objdump` fails here.** The OP-1 Field uses a newer Blackfin core than `bfin-elf-objdump` recognizes. Three frequent 8-byte instructions are unknown to it: loading a 32-bit immediate into a register, calling or jumping to an absolute address, and loading/storing a variable at an absolute address. When `objdump` encounters any of them, it misdecodes the bytes, loses instruction alignment, and prints garbage for several following instructions—corrupting the exact instructions you need most.

**Use `bfin_sweep.py` instead.** It steps through memory instruction by instruction, decodes the 8-byte extended forms itself, and delegates standard instructions to `objdump`:

```bash
python -I tools/bfin_sweep.py <the records folder> 0x8c053a9c 0x8c053aac
```

Reading sweep output:

- Each line represents one instruction: address, raw bytes, and disassembly.
- Lines containing `||` are multi-issue parallel instructions whose sub-operations execute simultaneously. A parallel instruction can perform loads and stores even when its final slot is `NOP`—never filter lines out by checking only the end of the line.
- `ILLEGAL` indicates a first 16-bit opcode neither the script nor `objdump` recognizes (for example, pointer-register loop setup or a short inverted condition-code register move). One to three lines after `ILLEGAL` may be desynchronized; resume reading from the next known instruction boundary, such as a branch target.
- Blackfin instructions are 2, 4, or 8 bytes long, determined by their first 16-bit word (`instruction_bytes` in `tools/place_sum.py`).
- Standard functions typically begin with `LINK` (allocating a stack frame) and end with `UNLINK` followed by `RTS`.

## 4. Finding a function by a message it logs

The firmware writes diagnostic logs tagged with source filenames ([the log](#11-the-log)). Log strings are the fastest entry point for locating functionality.

Take a string from your unit's log (or a filename, config key, or SVG name) and search for both the string address and every code reference to it:

```bash
python -I tools/ldr_xref.py <your own os.ldr> --string "ignoring screen"
```

Sweep around each referencing address, then walk upward to the nearest `LINK` to locate the enclosing function's entry point.

For format strings containing `%d`, `%s`, etc., inspecting the instructions immediately preceding the logger call shows which registers hold each logged value and what state is available at that point.

## 5. Who refers to an address

Once you have a code or data address, list all cross-references to it across the firmware:

```bash
python -I tools/bfin_callers.py <the records folder> 0x8c0dd488
```

This locates direct calls, jumps, register loads, absolute memory loads/stores, and 32-bit data pointers. For `0x8c0dd488`, it reports a single call during startup—which is why `examples/trampolines/` can hook it and execute once per boot.

Interpreting the results:

- **Multiple calls:** a shared function. Hooking its entry affects all callers.
- **Data word only (no direct calls):** invoked indirectly via a function pointer table. Prefer patching the table entry (`word` form) rather than the function itself ([below](#7-choosing-where-a-change-stands)).
- **No hits:** the address is computed dynamically or constructed from split 16-bit high/low loads, which `bfin_callers.py` does not track. Use `tools/ldr_xref.py --value 0x...` to find split loads.

To inspect data memory as words, bytes, or strings:

```bash
python -I tools/ldrmem.py <the records folder> str 0x848daec0
```

## 6. Reading a caller before you bind a function

Calling a stock firmware function requires both its address and its exact C signature. **Always derive the signature by reading an actual firmware call site**—a wrong prototype causes crashes.

Inspect the instructions leading up to the call and immediately after it:

- Arguments 1–3 are passed in `R0`, `R1`, and `R2`.
- Arguments 4 and onward are passed on the stack at `[SP + 12]`, `[SP + 16]`, etc. Count them at the call site, since the callee may not reveal its full parameter count cleanly.
- **`P0` loaded with a buffer address right before the call** indicates a hidden struct-return pointer (ABI sret). Declare the function in C++ as returning that struct by value so the compiler populates `P0` identically; passing the buffer as an ordinary argument will crash.
- Check how the caller tests `R0` afterward to confirm the return type and error conventions. Do not guess: in this firmware, failed file opens return a negative error code, missing file sizes return `-1`, and one allocator halts the unit on out-of-memory rather than returning null.

Also determine **which thread** invokes the function by tracing callers upward until you reach a thread main loop or registered callback. Only call firmware functions from the same thread context the firmware uses—and never call an unverified function from the audio thread.

Bind the function with an explicit typedef and macro:

```cpp
typedef int (*FileSizeFn)(const char* path);
#define STOCK_FILE_SIZE ((FileSizeFn)0x8c051f9cu)
```

[The firmware's functions our code uses](firmware-interfaces.md) lists all existing bindings. Whenever you add a new binding, document it in `profiles/op1f-1.7.3-interfaces.json` and regenerate the reference doc:

```bash
python -I tools/interfaces.py
```

## 7. Choosing where a change stands

Each firmware hook is one entry in your pack's patch table ([packs](packs.md)). Four hook mechanisms exist—choose the simplest one that meets your need:

**1. Function pointer table entry (`word`).** Many subsystems dispatch through tables (input handlers, screen selectors, etc.). Replacing the 4-byte table entry redirects dispatch without overwriting any instructions. Your handler receives the original arguments and calls the stock function by address for unhandled cases.

**2. Existing 8-byte call site (`call`).** Redirects a single absolute call instruction to your handler, leaving all other callers of the target function untouched. Your handler receives the same arguments, invokes the stock function if needed, and returns what the caller expects.

**3. Function prologue (`jump` with trampoline).** Intercepts all callers of a function. The loader copies the displaced entry instructions into your BSS trampoline buffer (`room`) and appends a jump back to the remainder of the function ([a first pack](first-pack.md), "A pack that changes the firmware"). Your handler runs its logic and jumps to `room`.

**4. Mid-function instructions (`call`, `jump`, or `load`).** Most error-prone. The 8-byte patch must align to whole instructions, your routine must replicate any replaced behavior, and it must preserve every register read by subsequent code.

Safety checklist for any patch site:

- **Live registers.** At a function entry, only the argument registers, `RETS`, and `P0` (for struct returns) are live. Mid-function, every register read before being overwritten downstream is live—sweep to the end of the function to verify.
- **ABI register preservation.** Normal calls may clobber `R0`–`R3`, `P0`–`P2`, and status flags, and must preserve `R4`–`R7`, `P3`–`P5`, `FP`, and `SP`.
- **Trampoline eligibility.** Displaced instructions cannot contain PC-relative branches, calls, or loop setups. `tools/place_sum.py` checks this for you.
- **No interior branch targets or hardware loops.** Ensure nothing jumps into the middle of your 8-byte patch. Never patch inside a hardware loop body—no tool here detects upstream loop setup instructions targeting the site.
- **Exclusive ownership.** Two packs cannot patch overlapping bytes; the loader skips the later pack alphabetically. The base already claims its own patch sites ([the change list](changes.md)), so packs cannot patch those addresses.

## 8. The checksum and the table

Every profile entry requires the target address, byte span, and CRC-32 of the stock bytes at that site. Compute these from your `os.ldr` with:

```bash
python -I tools/place_sum.py --stock <your own os.ldr> 0x8c0dd488 0x8c053a9c
```

For code sites, the script also reports the instruction boundary at or past 8 bytes (`8`, `10`, `12`, or `14` bytes), which is the trampoline copy length (size your BSS buffer to `copied_bytes + 8`). Pass `--word` for 4-byte data pointer sites.

Add the generated fields to your profile JSON along with a plain-English description of what the firmware does at that site and what your hook does (see `examples/trampolines/profile.json`). Then generate the assembly patch table:

```bash
python -I tools/table_build.py --profile examples/trampolines/profile.json --all
```

At boot, the loader recomputes the CRC-32 against live firmware memory and skips the pack if any checksum fails, preventing patches from applying to an incompatible OS version.

## 9. Writing the code

**C++.** Pack code is freestanding with no standard library ([packs](packs.md), "What a pack is, once it runs"). Give every symbol referenced from assembly or the patch table an explicit assembly name:

```cpp
extern "C" void op1f_tramp_seen() asm("op1f_tramp_seen");
```

**Assembly.** Required for non-standard entry points such as trampolined function prologues or mid-function hooks (see `examples/trampolines/trampolines.s`). Follow these rules strictly:

- **Save and restore `RETS` around calls.** `CALL` overwrites `RETS`; push it before calling and pop it after.
- **Allocate the 12-byte outgoing argument scratch area for every call.** The Blackfin ABI allows callees to spill their first three register arguments into `[SP + 0 .. SP + 11]`, and GCC emits stores there. Always surround calls with `SP += -12;` before and `SP += 12;` after—otherwise a callee can overwrite your saved `RETS` on the stack.
- **Account for compiler tail calls.** Even if the function you call does not use those 12 bytes, a tail call inside it reuses *your* 12-byte area. Always reserve the 12 bytes unconditionally.
- **Preserve all live registers** (section 7) across your hook on the stack.
- **Never duplicate stock instructions in your source.** Use a trampoline instead.
- **Declare trampoline buffers in `.bss`:** `.section .bss`, symbol label, and `.space <copied_bytes + 8>`.

Verify every call site in hand-written assembly for the 12-byte stack reservation against the placed disassembly:

```bash
python -I tools/stub_calls.py --listing build/example_trampolines_placed.dis.txt --all examples/trampolines/trampolines.s
```

(Generate the placed disassembly listing with `tools/pack_build.py placed`; see [packs](packs.md), "Reading the placed code".)

**Audio thread constraints.** The audio thread renders 64-sample blocks roughly 690 times per second and must never block. Code executing on it must never log, access files, allocate memory, or wait on locks—increment atomic counters and log them from a frame callback instead. Card `input` callbacks may run on the audio thread for note keys, so they must follow the same restrictions ([the base](base.md), "The threads").

## 10. Code of the firmware is changed through the table only

Packs must never write directly to firmware code memory at runtime. This is a hardware and safety requirement, not merely a convention:

- DDR code sits behind separate data and instruction caches; modifying it requires flushing the data cache and invalidating the instruction cache so the CPU does not execute stale instructions.
- L1 instruction SRAM (`0x11a00000`–`0x11a0c000`) cannot be written by ordinary memory stores at all.
- A partially applied set of hooks leaves the firmware in an inconsistent state.

The loader handles cache maintenance, L1 SRAM writes, read-back verification, and atomic all-or-nothing installation after checking every site's CRC-32. Always declare every firmware modification in the patch table.

## 11. The log

The unit writes logs to `logs/` on internal storage, creating a timestamped file on each boot (and rolling over when full, pruning the oldest files). See [a first pack](first-pack.md), step 4, for pulling logs via disk/drive mode.

Starting in base 34 (release 0.16), USB disk mode also exposes the 64 newest log files in a top-level `logs` folder. The newest file is the active boot session flushed so far. Older logs can be deleted from the host while the active log is protected; copying files into `logs` is rejected. (Deletion and upload rejection have been verified in host tests, not yet on hardware.)

Example log line:

```
   1.089.800: I trampolines[1]: trampolines: the draw of the version text came through its trampoline 1 time(s), and this is call 1 through the second; the rooms' sums are 6dc09fde and 096568b4
```

**How lines reach the file.** The firmware keeps its log in a 64 KiB ring in memory and writes the ring into the file from its background worker, the low-priority task that does its file jobs, only when that task has no other job waiting. At a start its first write comes about 10 s in, after the drum kits load. What is logged beyond 64 KiB before a write is lost in whole laps: the file then begins halfway through a line, several seconds in, without the loader's lines. The base holds its own and the packs' lines while the ring is nearly full and writes them, in order, as soon as it has room (one `log: ... held ...` line says so). The loader's and the firmware's own lines are not held. How it was found: the yaffs write's caller in the logger's path, and an emulator build that printed every write into `logs/`.

Format: uptime since power-on (`seconds.milliseconds.microseconds`), severity (`I` info, `W` warning, `E` error), tag (source filename stem) and line number, followed by the message.

Workflow for diagnosing logs:

1. **Check boot loading first.** `op1f_loader` lines report which `.pack` files were found, load addresses, skipped packs, and reasons ([packs](packs.md)). Base lines (`op1f_cards`, `op1f_folders`, `op1f_text`, etc.) follow ([the base](base.md)).
2. **Search for `: E `.** Stock firmware emits a few benign errors on every boot; compare against a baseline log from before your change to spot new errors.
3. **Inspect crash dumps.** On a CPU exception, the firmware logs the fault type and `RETX` (the faulting instruction address). If `RETX` falls inside a pack, look it up in the placed disassembly ([packs](packs.md), "Reading the placed code").
4. **Diagnosing hangs.** A hard freeze flushes no further log output, and the boot log may be empty. Any files written before the hang are the only persistent clue. The base runs the processor's watchdog (WDOG0) from 15 s after the start: the display thread restarts its 4 s count at every frame, and a display thread that stops drawing for 4 s (stuck in a pack's frame function, say, even with interrupts masked) has the unit reset itself through the same system reset the unit's own restart ends in. It is off while the disk mode is open, the power popup is up or the door is busy. The next start logs `watchdog: the run before ENDED IN A SYSTEM RESET` (`op1f_cards` line 66) when the reset register says so; the unit's own restart says the same. `watchdog: on` and `watchdog: off (...)` (line 67) say when it runs (the on once it has run 1 s, the off only after an on said, so the door's many idle / busy flips while it installs make no lines), and `watchdog: NOT started: ...` why it was refused (the interrupt controller off, a fault active or another source already a fault, the clocks not the ones its count is for). A test build with `-DOP1F_WDOG_TEST_SPIN=1` (or `2`, interrupts masked) hangs the display thread inside a pack's frame call 30 s after the watchdog came on, once per power-up.

Unit logs contain device output and must never be committed to this repository (the pre-commit check rejects them). Quoting a few relevant lines in documentation or a PR description is fine.

When emitting your own log lines, keep messages under ~260 characters (including prefix) and rate-limit periodic logs so you do not flood storage—log only when values change ([the base](base.md), "The lines the base writes into the log").

## 12. Trying a pack safely

1. **Test one change at a time.** Build and inspect the output with `tools/pack_build.py check` to verify its patch sites and symbol imports/exports.
2. **Back up important data from your unit first.** Any pack interacting with tape or files can corrupt storage if buggy.
3. Copy the `.pack` file into `packs`, reboot, check the boot screen, and read the log. `(1 left out)` on the boot screen means the loader rejected the pack safely and none of its code ran—check the log for why.
4. **Recovering from a bad pack:** if the unit hangs or misbehaves, power on while holding the **Help** key to trigger safe start (no packs loaded), then remove the pack in USB disk mode.
5. Safe start does not recover from a broken loader; for loader recovery and returning to stock firmware, see [the guide](guide.md).

When reporting results, state explicitly what was tested on hardware (and alongside which packs) versus what was only built or tested on a host computer. Build-only contributions are welcome as long as they are labeled clearly.

## 13. Moving the work to another firmware version

All patch sites, profiles, and bound firmware functions/variables are tied to exact addresses in a specific OS build. Other firmware versions shift addresses and modify code.

**Only OS 1.7.3 (`1.7.3+0`) is currently supported.** The earlier OS 1.7.0 release remains in git history at commit `b6501e4`. Every source file in `module/` was ported address-by-address from 1.7.0 to 1.7.3 using the workflow below (noted on line 1 of each file). Newer OS versions are not supported yet.

Porting requires stock `os.ldr` files for both the source and target firmware versions, pulled from units running each version. First run a self-check against the source firmware, then search for matching code sequences in the target firmware:

```bash
python -I tools/os_port.py --source <your own os.ldr> --self-check
```

```bash
python -I tools/os_port.py --source <your own os.ldr> --target <the os.ldr of the other version> --out <a new folder outside the repository>
```

The self-check verifies every known site matches uniquely against itself. The port run classifies each site and bound address as *once* (unique byte match), *many* (multiple matches requiring manual selection), *none* (code changed; re-locate using the methods above), or *carry* (runtime RAM address with no bytes in `os.ldr`; re-locate through code that accesses it). Because the generated report includes short stock byte snippets, keep the output folder outside the repository.

Manual steps required after running `os_port.py`:

- Recompute CRC-32 checksums and trampoline copy lengths for every moved site using `tools/place_sum.py` (section 8), since instruction boundaries under a patch may shift.
- Re-audit every mid-function hook against the surrounding disassembly in the target firmware.
- Manually verify struct field offsets read inside firmware objects (for example, the SVG document pointer inside a screen object), as no script validates those.
- Update the target firmware ID in the loader and pack headers, and port `base.pack` alongside the loader.
- Verify bootloader version checks in the web installer pages.

## 14. What never to do

- Never add any firmware material to this repository: no `os.ldr`, extracted records, disassembly listings, firmware bytes in comments, full unit logs, or stock device graphics.
- Never self-patch firmware code from pack runtime code (section 10).
- Never modify or flash the bootloader—it is the safety net when everything else fails.
- In the bootloader's developer menu, press only the specific keys named in the guide: one of the other keys wipes user recordings immediately without confirmation.
- Never install or test a pack on a unit without its owner's informed consent.
