---
name: traspaso-contexto-ia
description: "Keep buzon-xbox/00-CONTEXTO.md as the handoff doc for other chats/AIs, in sync with these memories"
metadata:
  node_type: memory
  type: feedback
  originSessionId: 7b5211e6-8642-449a-b2fa-52a40e1b3a14
  modified: 2026-12-04T15:00:36.382Z
---

`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\00-CONTEXTO.md` is the handoff document (Spanish) that any other Claude chat or AI (agy/Gemini) reads to continue the Xbox port: state, paths, the two builds (test `xbox-release` with UDP listener vs public `xbox-public`), release steps, user rules and non-obvious technical facts. Rewritten 2026-09-24.

**Why:** the user asked that the context be written so it can be passed between chats and other AIs ("contextos para pasar de chats ... que otro claude otra IA use"); other AIs can't read Claude's memory.

**How to apply:** whenever a memory here changes (new rule, new build/release step, version), update 00-CONTEXTO.md too, and vice versa. Related: [[xbox-builds-prueba-publica]], [[xbox-plan-optimizacion]].

04-12-2026: the live handoff is now generated. `scripts-claude\contexto_arranque.py` writes `buzon-xbox\ARRANQUE.md`;
Claude gets it through a SessionStart hook, and agy/Codex are told to run it by their global rule files
`~/.gemini/GEMINI.md` and `~/.codex/AGENTS.md` (project-only section with the fixed rules). Keep those two files in
step when a project rule changes. See [[estado-actual]].
