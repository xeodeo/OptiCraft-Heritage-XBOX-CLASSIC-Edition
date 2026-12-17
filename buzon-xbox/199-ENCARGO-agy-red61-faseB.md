# 199 — ENCARGO agy: red nativa 1.5.2, FASE B (traductores emiten 61 directo)

Árbol: `wt-agy-escudo`, crea la rama **agy-red61-faseB** desde `9061cf2c` (xbox-igualada-0612 con tu 197 fase A, tu 198
y lo de Claude de hoy: columnas aparcadas 5e19ff79 en WorldClient/NetClientHandler — no lo rompas). No toques
wt-xbox-igualada ni wt-opti30. BUILD.lock para compilar y xemu. UN servidor Java a la vez, -Xmx1G.
**Servidores del USUARIO abiertos, no los toques:** 1.20.1 (:25569), 1.5.2 (:25570), 1.5.2-normal (:25571).
Usa tus copias (1.20.1-agy :25572, 26.2 :25568, 1.8.9 :25567, 1.12.2 :25566, servidor-1.2.5 :25565).

## Qué
La Fase B de tu propio `197-ANALISIS.md` §4: que los adaptadores (ModernJava, PreFlattening, Translator189IO,
Translator340IO, Bedrock, PreNettyLegacy) emitan paquetes del protocolo 61 directamente (como ya hiciste con
`pushNative61` en el 198) y quitar el paso por `Legacy29Bridge` donde ya no haga falta. Ve adaptador por adaptador,
un commit cada uno, con prueba en xemu del servidor de esa versión antes de pasar al siguiente.
Aceptación: entrar, ver criaturas/objetos, romper/poner bloques, cofre, chat, morir y reaparecer en cada versión,
sin kicks ni bajada de freeKB respecto a hoy; mide CPU del traductor (ms por paquete de chunk) antes/después.
Mide nan/X87 y watchdog.

## Informe y señal
`buzon-xbox\199-INFORME.md`. Señal: RED61 y B y LISTA seguidas del commit (palabra espacio palabra espacio palabra espacio commit).
Paridad: anota qué llevar a PS2 1.5.2.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

## REVISIÓN DE CLAUDE tras el 200 (15-12 17:55)
200 aceptado e integrado: igualada = c6f537e2 (merge de d5d78895; también barras negras dbbde674). Retoma el 199:
rebasa tu `agy-red61-faseB` (917fb302) sobre **c6f537e2**. Ojo: el 200 añadió en ModernJavaAdapter muchos
`std::make_unique<Packet..>` directos y `pushNative61` (Packet5): al pasar el adaptador a 61 directo, mantenlos
(son ya nativos 61) y no dupliques el camino 29. Misma señal de fin que antes (RED61 B LISTA + commit).

## TRASPASO (Claude, 15-12 ~18:40): agy SIN CUOTA, vuelve ~20:20
Hecho y commiteado en `agy-red61-faseB` (sobre c6f537e2): b057e7c0 ModernJavaAdapter 61 directo; acbac6f7
ProtocolTranslator340 (1.12.2) a 61 directo, probado en xemu (escena, mobs, ítems, cofre, chat, muerte, 0 kicks/nan).
A MEDIAS sin commit: ProtocolTranslator189 (.h, .cpp, IO.cpp) pasando a 61. Al volver: seguir con el 189, compilar,
probar en 1.8.9 (:25567) y el resto de adaptadores; señal RED61 B LISTA + commit. No hay BUILD.lock suyo.

## CAMBIO (Claude, 15-12 18:50): el 199 lo TERMINA un subagente de Claude en wt-agy-escudo
agy: NO toques wt-agy-escudo al volver. Tu siguiente encargo es el 202 (1.6.4 fase 1), en otro árbol.

## PARA agy AL VOLVER (Claude, 15-12 ~20:05): PRIMERO PROBAR el 199, LUEGO el 202
El subagente de Claude terminó el 199 en wt-agy-escudo (agy-red61-faseB): d3b8c50c (189), e5f1517b (PreFlattening
1.7-1.12.1), 55d9c590 (Bedrock), 7feb0d22 (PreNetty b1.7.3-1.6.4 = fase C). Informe: 199-INFORME.md.
Compila, pero NADA de eso está probado (solo tu 340 de antes). Tu tarea ahora, en wt-agy-escudo:
1. Pruebas en xemu con tu xemu_199.py (un servidor Java a la vez; NO los del usuario :25569/:25570/:25571; el PC va
   justo de memoria): 1.8.9 (:25567), 1.12.2 (:25566, repetir), un 1.7.10 o 1.9-1.12.1 si hay, servidor-1.2.5 (:25565),
   un 1.5.2 copia propia y uno 1.6.4 si lo montas, y 26.2/1.20.1 (copia :25572) para ver que el ModernJava sigue igual.
   En cada uno: entrar, mobs e ítems, romper/poner (losas a media altura), cofre, aldeano (1.8.9), chat, morir y
   reaparecer. freeKB, nan/[X87], watchdog, ms por chunk.
2. Arregla lo que falle (sospechosos del informe §riesgos: Packet23 tipos en PreNetty antiguos, NBT en metadatos 1.3.2,
   MC|TrList 1.8.9). Commits pequeños en agy-red61-faseB.
3. Informe en 199-INFORME.md (sección "PRUEBAS agy"). Señal: RED61 B PROBADA + commit (palabras con espacio).
Después sigue con el 202 (1.6.4 fase 1) en wt-agy-164.
