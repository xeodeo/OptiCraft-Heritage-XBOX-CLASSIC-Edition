---
name: port164-reglas
description: Reglas del usuario para la 1.6.4 — sacar de NewFeatures lo que entra de Java, traducciones en todos los idiomas, partidas compartidas
metadata:
  type: feedback
---
En la 1.6.4 (rama port164, wt-164; plan buzon-xbox/196-PLAN-1.6.4.md):
- Lo que se porta de Java y ya existía en NewFeatures se SACA de NewFeatures (sus ids se convierten a los de Java al cargar).
- Nombres nuevos traducidos a TODOS los idiomas (.lang de Java 1.6.4), nunca solo en/es a mano.
- Comparte partidas, opciones y servidores con 1.2.5/1.5.2 (mismo title id 0xFFFF4F43): el usuario se quejó al abrirla sin sus mundos.
- Packs de texturas: la caché de Modrinth (.modrinth-1.6.4.txt) se genera en el PC para no hacer verificar ~1000 packs a la Xbox.

**Why:** el usuario lo pidió el 15-12 al probar la 1.6.4 en la Xbox real.
**How to apply:** en cada fase de la 1.6.4 revisar estos cuatro puntos antes de dar la fase por hecha. Relacionado: [[version-164-carpeta]], [[que-es-de-cada-version]].
