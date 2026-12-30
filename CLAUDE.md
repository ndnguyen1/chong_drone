# CLAUDE.md

Entry point for Claude Code in this repository. **Read `AGENTS.md` first**, then
`OBJECTIVE.md`, `PROGRESS.md`, and `DECISIONS.md` before editing anything.

Quick facts:
- Firmware lives in `controller/` (bare-metal C11, CMSIS, STM32F405RGT6 on SpeedyBee F405 V4).
- Build: `make -C controller`; flash via USB DFU: `make -C controller flash`.
- Hardware docs are in `documentation/` (indexed in `research/README.md`).
- Current next action is always at the top of `PROGRESS.md`.
- Keep `PROGRESS.md`, `DECISIONS.md`, and `controller/updates.md` updated as work completes.
