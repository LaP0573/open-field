## Summary

What this change does and why.

## How to test



## Hardware testing

Specify the device (OS and bootloader versions), installed packs, steps performed, and observed behavior—as well as anything you did not test. "Built only, not tested on hardware" is fine as long as you state it clearly.

## New firmware patch sites

Explain in your own words how you identified what is at each new address. Remove this section if the PR adds no new patch sites.

## Credits / prior art

Mention any project, post, or person this work builds on (tracked in `THIRD-PARTY.md`).

## Checklist

- [ ] `python -I -m unittest discover -s tools/tests` passes.
- [ ] `python -I tools/build_all.py` reports `the same` for every file—or, for intentional changes to an example or non-base pack, its recipe `version` is bumped and `packs/built.json` is updated with `--update`. Changes to the base include source changes only (no version/release bump) and report `ahead` for `base.pack` (`docs/build.md`).
- [ ] `node builder/validate-devmode.mjs` passes.
- [ ] Pre-commit firmware check passed against local stock firmware, or `python -I tools/publish_check.py --forms-only` passed on all modified files.
- [ ] No firmware material is included: no firmware images or fragments, device logs, disassembly listings, or device artwork (`CONTRIBUTING.md`).

Note: CI checks (`.github/workflows/checks.yml`) cannot check for raw stock firmware bytes or assets because CI has no firmware image. The maintainer runs the full firmware check locally before merging (`docs/checking.md`).
