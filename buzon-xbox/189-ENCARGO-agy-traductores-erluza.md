# Encargo 189 (agy) — Traductores multi-versión de erluza: medir y portar (primero 1.2.5 Xbox)

## Para qué
erluza añadió en su main (remote `erluza`, commit 8087fd86 y siguientes; ver `buzon-xbox\186-ERLUZA-14-12-protocolos.md`)
una capa de red para entrar a servidores Beta 1.7.3–1.6.4, 1.7.2–1.12.2, 1.13–26.3 y Bedrock, con autodetección.
El usuario la quiere en consola. Su base es 1.2.5, igual que nuestra 1.2.5 Xbox.

## Árbol
`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-125`, rama `agy-125-protocolos` (desde 03f7cec0 = opti30-erluza
+ arreglo de memoria). El código de erluza: `git show erluza/main:<ruta>` o `git checkout erluza/main -- <rutas>` (rutas en
el 186). `git add <fichero>`. Compilar xbox-release y xbox-release-exp con BUILD.lock (este árbol usa UTF-8 en rules.ninja:
NO forzar cp850; ver memoria ninja-deps-codepage / Set-DepsCodepage).

## Fases
1. MEDIR (sin consola): leer su capa entera, decir qué versiones están completas de verdad y cuáles a medias, qué usa
   (memoria, hilos, sockets UDP para Bedrock, cifrado AES/zlib/snappy, DNS SRV) y si cabe en 64 MB Xbox / 32 MB PS2.
   Si tiene pruebas o el script `scripts/protocol_probe.py`, úsalo contra servidores públicos o el local
   (`servidor-1.12.2`, `servidor-1.2.5` en la carpeta raíz) para ver qué conecta.
2. PORTAR a 1.2.5 Xbox: traer la capa con los mínimos cambios, integrada con nuestro login/lista de servidores, guardas
   de plataforma donde haga falta (Winsock Xbox, sin hilos extra si no los soporta). Que el juego nativo 1.2.5 siga
   igual. Log por red `MC_LOG_INFO("proto", ...)` con versión detectada, bytes, fallos.
3. Informe para la 1.5.2: qué haría falta para usarla en la 1.5.2 (su salida es el protocolo 29 de 1.2.5; nuestra 1.5.2
   habla 61 y ya tiene ProtocolTranslator340 para 1.12.2). Recomienda: adaptar o quedarnos con el 340 + añadir versiones.
NO toques la 1.5.2 en este encargo.

## Aceptación
Compila 1.2.5 (normal+exp) sin errores; en servidor local 1.2.5 sigue entrando; informe con una tabla versión → estado
(probado / compila sin probar / no funciona). Cuidado con la RAM: medir free KB antes/después de conectar.

## Informe y señal
`buzon-xbox\189-INFORME.md`. Al acabar escribe en tu terminal: TRADUCTORES LISTOS <hash>

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece con la marca de preguntas (PREGUNTA y AGY unidas por un guion, y dos puntos), y espera.

## REVISIÓN DE CLAUDE (14-12)
ACEPTADO. Integración en NetworkManager revisada: nativo 29 directo, 340 conserva Translator340Connection, resto por
adaptadores de erluza con escritor bloqueado (lector/escritor). Rebase sobre opti30-erluza (3925a4e9, que ahora incluye
el trabajo sin commitear de 23-11..03-12) sin conflictos -> opti30-erluza a9007656. Compilado, subido a la Xbox 14:45
con las 27 tablas .ocproto en F:\Games\OptiCraft\1.2.5\data\resources\proto. Falta prueba en consola.
