# 194 — ENCARGO agy: llevar el 193 a la 1.2.5 + ítems tirados con su ítem real (las dos versiones)

## Parte A — 1.2.5
Árbol: `wt-agy-125`, rama **agy-125-paquetes** (ya creada desde db53bceb = opti30-erluza actual).
OJO: wt-agy-125 compila con MC_LOG_LEVEL=0 y sin IP de log: sirve para comprobar que compila, NO se sube nada
desde aquí (Claude cherry-pickea a wt-opti30 y compila allí).
1. Porta tu 7e3cff60 (ModernJavaAdapter: entidades no atacables + spawn nativo de ítem/flecha/orbe, skipLpVec3
   773+, container_click VarInt 768+ / HashedStack 770+ / stateId, cbSetCursorItem, carriedItem de SetContent,
   desplazamiento de menús 767+, stateLock_). Ojo: en 1.2.5 los formatos nativos (Packet21/23/26, Packet102/103)
   pueden diferir de 1.5.2: compruébalos en los readPacketData de ESTE árbol.
2. Porta 28900bab (NetworkManager/Minecraft: limpieza al desconectar) adaptándolo a este árbol.
3. NO toques las tablas .ocproto de este árbol (1.2.5 no tiene los bloques 1.5.2/NewFeatures).
   Packet52 de 12 bits: mira si aquí también se trunca; en 1.2.5 los ids son < 256, así que solo cámbialo si es inocuo.
4. Compila xbox-release y exp (candado BUILD.lock; Set-DepsCodepage según rules.ninja de este árbol).

## Parte B — ítems tirados (1.5.2 en wt-agy-escudo, rama nueva agy-items-tirados desde ccdd6aae; y luego lo mismo en Parte A)
Ahora un ItemEntity de servidor 1.13+ se crea como Packet21 con piedra de marcador: todos los ítems del suelo se ven
como piedra. El ítem real llega en el SetEntityData (metadata) del ItemEntity (índice 8 en 1.17+, mira los
anteriores en minecraft-data `protocol.json`/entity metadata y en el jar 26.2: `ItemEntity.DATA_ITEM`).
Tradúcelo (con la tabla de ítems del .ocproto) a lo que el cliente nativo entienda para cambiar el ítem de ese
EntityItem (Packet40 metadata nativo con el ItemStack, o retrasar el Packet21 hasta tener el ítem). Lo mismo, si es
fácil, con el número de XP del orbe.
Prueba: servidor-26.2 (puerto 25568, Java 25) con tu cliente TCP de prueba o xemu: tira varios ítems distintos y
comprueba lo que recibe el cliente nativo. Apaga el servidor al acabar.

## Trampas
No /fp:fast, no firewall, BUILD.lock, git add por fichero (nunca -a), comentarios WHY, no tocar wt-opti30 ni wt-xbox-igualada.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

## Al acabar
Informe `buzon-xbox\194-INFORME.md` (commits de cada rama, qué difería en 1.2.5, prueba) y en la terminal:
`PAQUETES125 LISTOS <commit>`.

## REVISIÓN DE CLAUDE (15-12)
Parte B (1.5.2, 25a63a18) ACEPTADA e integrada: diff leído (pendingObjects_ hasta SetEntityData, metadata con LONG desde 761, PlatformMutex). Parte A (1.2.5) APARCADA por decisión del usuario: la 1.2.5 se queda como está.
