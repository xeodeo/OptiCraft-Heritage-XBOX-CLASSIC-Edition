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
