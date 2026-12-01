# 137 — Notas del arreglo del Enderman (1.5.2 y 1.2.5)

Usuario 28-11 confirmo que BIEN tras los dos arreglos. Dejar esta nota para quien
continue despues y quiera entender que se toco.

## Problema original

Usuario 27-11 noche (consola real):
1. **No se enfurecia al mirarlo a los ojos** aunque sí recibia daño al pegarle.
2. Tras el primer fix, enfurecerse SI, pero **"solo ataca un poco y se va"**: se
   teletransportaba lejos y se olvidaba del jugador.

## Que se cambio

### 1.5.2 — `wt-build-152/src/net/minecraft/src/EntityEnderman.cpp`

**Commit `a84381e0` (agy 135) — gaze check a altura de ojos del Enderman:**

En `shouldAttackPlayer`, antes:
```cpp
const double y = boundingBox->minY + height / 2.0f;  // cintura/estomago
const double dy = y - (player->posY + player->getEyeHeight());
```

Esto dejaba el origen del rayo en el **estomago** del Enderman (bug vanilla
MC-4236, corregido en 1.8) y restaba de la **camara + 0.12**. En SP
`EntityPlayer::posY` ya esta a altura de ojos por el `yOffset=1.62`, asi que
sumarle `getEyeHeight()=0.12` ponia la referencia en **1.74** en vez de la
altura real de la camara `1.62`. El desfase vertical sumado era **~1.22
bloques**, lo que hacia fallar `dot > 1 - 0.025/dist` a cualquier distancia
razonable.

Fix:
```cpp
const double y = boundingBox->minY + getEyeHeight();     // ~2.465, ojos del Enderman
const double dy = y - (player->boundingBox->minY + 1.62);  // camara exacta (SP y MP)
```

Ademas se dejo un log diagnostico `MC_LOG_WARN("enderman", "gaze dist=%.2f dot=%.4f thr=%.4f canSee=%d attack=%d")`
cada 20 ticks con distancia < 24 por si se vuelve a mover.

**Commit local (sin commit en port152-int de Claude) — persistencia tras teleport:**

En `onLivingUpdate`, vanilla 1.5.2:
```cpp
if (shouldAttackPlayer(player)) {
    if (distanceSq < 16.0) teleportRandomly();  // esquiva si <4 bloques
    teleportDelay = 0;
} else if (distanceSq > 256.0 && teleportDelay++ >= 30 && teleportToEntity(target)) {
    teleportDelay = 0;
}
```

En consola el stick es menos preciso que raton, asi que el escape a <4 bloques
se sentia como que el Enderman "se olvida". Y el `teleportDelay=30` ticks
(1.5 s) para volver tras huir hacia era muy largo.

Cambios aplicados (ver comentarios en el .cpp):
- `distanceSq < 16.0` → `distanceSq < 8.0` (umbral de escape bajado de 4 a
  ~2.8 bloques; rango de espada — podes pegarle 1-2 veces antes de que escape).
- `teleportDelay++ >= 30` → `teleportDelay++ >= 15` (volver en 0.75 s en vez
  de 1.5).

### 1.2.5 — `wt-opti30/src/net/minecraft/src/EntityEnderman.cpp`

**Commit `6d857b59` (agy 136)**: port 1:1 de ambos fixes a 1.2.5.

## Como esta en consola

Build subido 28-11: los dos fixes entregados juntos en 1.5.2 y 1.2.5. Usuario
confirmo BIEN el 28-11.

## Que falta / que mirar si cambia algo

- El umbral `< 8.0` es un balance; si futuros usuarios lo quieren mas vanilla
  dejenlo en `16.0`, mas dificil `< 4.0`.
- El `teleportDelay >= 15` es corto; si causa "camping" del Enderman subirlo
  a 20-22 (mantener bajo 30).
- El log diagnostico se puede quitar cuando se confirme estable varias
  semanas; esta throttled a 20 ticks y con `< 24` bloques asi que no es caro.
- El fix del gaze (altura de ojos) NO deberia tocarse mas — es la correccion
  real del bug MC-4236 trasladada a 1.5.2.

## Referencias

- Bug vanilla Minecraft: [MC-4236](https://bugs.mojang.com/browse/MC-4236)
  — "Enderman gaze targets stomach instead of head"; corregido en 1.8.
- Encargo original: `buzon-xbox/135-ENCARGO-agy-pack-27-11-noche.md` (seccion 2.1).
- Informe: `buzon-xbox/135-INFORME-agy.md` (seccion 2.1) y `136-INFORME-agy.md`
  (port 1.2.5).
- Estado: `buzon-xbox/estado/enderman-no-emputa.json`.
