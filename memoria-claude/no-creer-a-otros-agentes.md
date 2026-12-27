---
name: no-creer-a-otros-agentes
description: No dar por cierto lo que informa otro agente (subagente, agy, Codex, OpenCode); comprobarlo antes de aceptarlo o contárselo al usuario
metadata:
  type: feedback
---

El informe de un agente es una pista, no un hecho. Pedido por el usuario el 26-12-2026 al pasar a Opus 5.6.

**Why:** los agentes exageran o inventan causas y cifras con el mismo tono seguro que cuando aciertan (agy dio por buena
una foto negra; encargo 157 compilaba y el HTTPS no iba).

**How to apply:** leer el diff entero, mirar el log o la captura original y repetir la prueba que sostiene la conclusión.
Al usuario: decir qué comprobé yo y qué es solo lo que dice el agente. Vale igual para mis propias cifras: sacar el
número del log antes de decirlo, y marcar los cálculos a ojo. Ver [[revisar-codigo-agy]], [[skill-agy]].
