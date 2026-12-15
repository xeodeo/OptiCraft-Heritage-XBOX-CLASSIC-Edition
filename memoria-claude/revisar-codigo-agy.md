---
name: revisar-codigo-agy
description: Leer línea a línea TODO el código que entrega agy antes de darlo por bueno; compilar no basta
metadata:
  node_type: memory
  type: feedback
  originSessionId: 14dd2280-4836-4b22-8a86-ee9f51402bbd
  modified: 2026-12-03T20:19:48.755Z
---

Siempre revisar a fondo el código que entrega agy (leerlo, no solo compilar ni fiarse del informe).

**Why:** 03-12-2026, encargo 157: compilaba en PS2 y Xbox pero había metido `MBEDTLS_NO_DEFAULT_ENTROPY_SOURCES`
sin añadir fuente de entropía → el HTTPS no funcionaría en ninguna consola. El usuario: "recuerda siempre revisar el
código que haga agy, léelo bien".

**How to apply:** tras cada entrega, `git diff <base>..<último>` completo, leído por mí (o como mucho 1 subagente
revisor), antes de copiarlo a la USB o pasar al siguiente encargo. Ver [[usar-agy-no-subagentes]].
