# Encargo 190 (agy) — Traductores multi-versión en la 1.5.2 Xbox

Tu 189 está ACEPTADO (1.2.5 = opti30-erluza a9007656, subido). Haz tu recomendación de la Fase 3.

## Árbol
`wt-agy-escudo`, rama `agy-152-protocolos` (desde 25a6c39b = rama buena 1.5.2 xbox-igualada-0612, NO wt-build-152 que es
vieja). Compilar xbox-release y xbox-release-exp con BUILD.lock (este árbol: cp850, Set-DepsCodepage).

## Qué
1. Portar tus 3 commits de 1.2.5 (`git -C ..\wt-opti30 log` -> 439fe5f4/56785144/b24711a2 rebasados como
   a9007656 y sus dos padres) a la 1.5.2, manteniendo Translator340Connection para 340.
2. Passthrough de ids 1.5.2 (bloques 123..158, ítems hasta 409, y bloques nuevos 512..875 si existen en este árbol)
   en PreNettyLegacyAdapter (39/51/61/78), PreFlatteningMappings y ProtocolTranslator189, condicionado a que el
   bloque/ítem exista en el cliente, como ya hace ProtocolTranslator340 (`g_nativeBlockExists`).
3. Que el modo admin (AdminModeMod) y lo de SMP que ya va con 1.12.2 sigan igual.
4. Las .ocproto: que acaben en el iso y en el assets.pak o data/ de 1.5.2 (di cuál y cómo se suben).
5. PS2: NO en este encargo (solo dejar los topes #if PLATFORM_PS2 que ya pusiste).

## Aceptación
Compila normal+exp; servidor local 1.2.5 y Paper 1.12.2 (carpetas servidor-1.2.5 / servidor-1.12.2) siguen entrando con
el probe; tamaño del .xbe y free KB en el informe.

## Informe y señal
`buzon-xbox\190-INFORME.md`. Al acabar escribe en tu terminal: TRADUCTORES 152 LISTOS <hash>

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece con la marca de preguntas (PREGUNTA y AGY unidas por un guion, y dos puntos), y espera.

## REVISIÓN DE CLAUDE (14-12)
ACEPTADO. Passthrough de ids 1.5.2 vía g_nativeBlockExists y degradado seguro de ids de erluza que no existen aquí.
xbox-igualada fast-forward a 17fcf639, compilado y SUBIDO 15:03 con las 27 .ocproto en 1.5.2/data/resources/proto.
