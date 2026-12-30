# Minischild

Use miniagents for menial or simple tasks.

## Workflow

1. Create a git worktree inside .worktrees/ and ensure the directory is gitignored.
2. Create GitHub stack using skill `gh-stack`.
3. Perform the implementation using subagent (latest medium model such as claude sonnet or gpt terra) with `tdd` skill.
4. Run `firmware/scripts/lint.sh` and `pio test -e native`; both must pass. See [Quality gates](#quality-gates).
5. Review the implementation using mini agents (latest light model such as gpt luna or claude haiku from different provider than implementor) with skill `code-review` and following the `CODING_STANDARDS.md`.
6. Commit with `caveman-commit` skill and sync the stack. Use `pr` skill top create the proper PR content.
7. Update all related tickets with comments.

## Development Note

- Commit in small functional change instead of one big change if possible to make review easier.
- When designing UI, ensure to use `impeccable` skill. The approved design in `docs/design/` is the brief; do not redesign it.
- No board is needed to run the firmware: use Espressif's emulator `esp-emu` with the `run-firmware`, `debug-firmware` and `test-with-virtual-parts` skills. Install it from <https://github.com/espressif/esp-emulator>.

## Quality gates

- Lint findings show up in the result of each edit. Fix them before the next step, and fix the code, not the rule: loosening a rule or skipping the commit hook needs the user's approval.
- The commit hook runs the lint and the native tests. CI runs them again and builds the firmware.
- If `git config core.hooksPath` does not print `.githooks`, run `git config core.hooksPath .githooks`.
- Do not call work done on the strength of a passing lint alone: say which behaviour a test covers and what you did not check.

## Agent skills

### Issue tracker

Issues are tracked as GitHub Issues in itsmeyaw/minischild via the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Domain docs

Single-context layout: `GLOSSARY.md` + `docs/adr/` at the repo root. See `docs/agents/domain.md`.
