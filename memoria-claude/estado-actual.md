---
name: estado-actual
description: Since 04-12-2026 the live status is buzon-xbox/ARRANQUE.md (generated on every session start by a hook) + buzon-xbox/AHORA.md (Claude writes it by hand); keep AHORA.md updated on every task change
metadata:
  node_type: memory
  type: project
  originSessionId: caa1d503-6ba0-4831-8c06-5359542360cb
  modified: 2026-12-04T14:12:37.696Z
---

The status is no longer kept by hand in memory. `scripts-claude\contexto_arranque.py` builds
`buzon-xbox\ARRANQUE.md` from live sources: AHORA.md, the previous chat's last prompts, agy encargos, open
estado/*.json tasks, USB/BUILD.lock/UDP listener, branch commits and the latest NNN-TRASPASO. A SessionStart hook in
`~/.claude/settings.json` (matcher startup|resume|compact|clear, it only acts when cwd is under "Minecraft en xboox
clasico") prints it into the context.

**Why:** 04-12 the user asked for a "contextualizador" so changing chats does not lose the thread. ESTADO-ACTUAL.md,
00-CONTEXTO.md, this memory and the skill's section 13 were all days stale.

**How to apply:** when the task changes, something is left half done, or before the session ends, rewrite
`buzon-xbox\AHORA.md` (3-8 lines: what's on the console/USB, what's half done and where, what comes next). This is the
only part the script cannot work out. Long tasks still get an NNN-TRASPASO. Related: [[anotar-en-buzon]],
[[traspaso-contexto-ia]], [[skill-opticraft]].
