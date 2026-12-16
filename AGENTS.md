# Ashbound — Shared Agent Collaboration Rules (Antigravity + OpenCode)

This file is read by both **Google Antigravity** and **OpenCode** so they can work together seamlessly on `c:\Dev\Ashbound`.

## Handoff State File: `.handoff.md`
Both agents use `.handoff.md` at the repository root to pass work back and forth without losing context.

### When OpenCode takes over from Antigravity (Mode 2: Zero-Quota Relay)
1. Read `.handoff.md`, `git status`, and `git diff` before making changes.
2. Complete the items listed under **Remaining**.
3. Before finishing, update `.handoff.md` with:
   - **Last Agent**: `OpenCode (<model>)`
   - **Completed**: Files changed and what was implemented/fixed.
   - **Remaining**: Any unfinished work or follow-up checks.
   - **Verification**: What was built/tested or still needs verification in Unreal/IDE.

### When Antigravity takes over from OpenCode
1. Read `.handoff.md`, `git status`, and `git diff` to review OpenCode's changes.
2. Verify correctness, fix any gaps, and run relevant checks/builds.
3. Update `.handoff.md` before handing back to OpenCode.

### When Antigravity delegates a subtask directly (Mode 1: Direct Delegation)
- Antigravity can invoke `opencode run -m nvidia/moonshotai/kimi-k3.1-pro "<task>"` in `c:\Dev\Ashbound` (or ask the user to run it in PowerShell), then review `git diff` before continuing.
