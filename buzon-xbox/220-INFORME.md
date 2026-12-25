# 220 — Chunks que no salen tras teletransportarse y cola de chunks que nunca baja (subagente Claude, 17-12)

## Resumen
- **El servidor sí manda los chunks y el cliente no los tira**: tras cada tp, las 81 columnas que se dibujan estaban
  cargadas en 1-2 s (`net.cols resident=81 missing=0`, `unload near 0`).
- **Lo que fallaba era la malla**. Las columnas llegaban, pero sus secciones tardaban minutos en construirse, o no se
  construían. Había dos causas, y las dos se ven también en el log de la consola del usuario.
  1. **Rejilla que da la vuelta.** En `RenderGlobal::markRenderersInRange` cada sección se busca con un módulo
     (`%`). La rejilla de la Xbox tiene 9 columnas y el servidor manda 13. Por eso cada columna lejana que llegaba,
     se descargaba o se aparcaba/desaparcaba volvía a marcar como sucias hasta 3x3 columnas x 16 secciones del
     terreno **cercano**. Tras un tp quedaban unas 1000 secciones en cola durante minutos.
  2. **Ciclo de la presión de memoria de mallas.** Al llegar a 16 pools (8 MB) se entraba en Soft. Soft echaba todo lo
     que había detrás del jugador a más de 32 bloques (66-96 mallas), con eso se cumplía la salida y en None se
     reconstruía lo mismo. Así cada segundo.
     - Eso da la cola que nunca baja (100-380) y los ~4 ms de construir en cada frame.
     - Además, Soft dejaba sin construir **lo que miras** a más de 48 bloques: a distancia 64 el anillo lejano se
       quedaba como agujero mientras durase Soft.

## Evidencia
### Log de la consola del usuario (`xbox-spike/netlog.txt`, ~línea 896200, 17-12)
- Quieto con el chat abierto, cada ~1 s se repetía:
  - `mesh pressure none->soft ... pools=16 (8192KB)`
  - `soft->none: listsEvicted=60 (1889KB) ... pools=12`
- Al mismo tiempo: `queue=112-385`, `build=3.3-3.6ms` y 150-400 secciones publicadas cada 5 s sin moverse.
- En otros tramos aparece `queue=321 steps=0` durante minutos: la cola estaba entera bloqueada por la distancia de
  Soft.

### xemu, mi servidor 1.6.4 (copia en el puerto 25600), build de prueba con sondas
**Antes del arreglo** (`scratchpad/220/ring-before-fix.txt`)
- **Quieto en -78,72,203**:
  - Soft↔None cada 1-2 s, 66-84 mallas echadas por ciclo.
  - `dirty` llegaba a 586 sin moverse.
  - `park+8 unpark+5` por segundo.
- **tp de 2054 bloques**:
  - `resident=81 missing=0` en 2 s: el servidor manda bien.
  - 2 minutos después seguían `neverBuilt=707-745` de 1296, con la cola en 760-800 y 400-580 publicaciones cada 5 s.
    Reconstruía siempre lo mismo.

**Después del arreglo** (`scratchpad/220/s1..s4.txt` y `.png`)

| Paso | Resultado |
|---|---|
| Quieto en A | `queue=0 steps=0`, build 0,0-0,1 ms, 69 fps |
| tp a A+100 bloques | `neverBuilt (in view 0)`. Soft retiene 515 secciones de detrás sin construir, coste 0 (`skip off=520 steps=0`) |
| tp a -3000,2500 (jungla) | en 45 s, **0 secciones sin construir a la vista**. Va construyendo lo de detrás |
| Vuelta a A | `queue=0` |
| Océano 2400,-1800 | antes del último cambio, ciclo Soft/None con 118-133 mallas echadas. Después: Soft estable, 0 mallas echadas, build 0,2 ms, 65 fps, todo lo que se ve construido |

- `stale=0` y `notQueued=0` en todas las pruebas: no hay secciones sucias que se queden fuera de la cola, ni
  secciones construidas vacías por error.
- `p0local=1`: en solitario, `playerEntities[0]` es el jugador local.

## Arreglo (mismo commit en las tres versiones)
1. **`markRenderersInRange`** (solo Xbox): se salta un renderer cuya posición no es la sección marcada (es decir,
   le tocó por la vuelta del módulo). Cuando la rejilla llegue allí, `setPosition()` ya lo marca.
2. **Presión de mallas** (`XboxMeshMemoryPolicy.h`, `XboxTuning.h`, `RenderGlobal::trimXboxMeshCache`):
   - Soft **no recorta ni deja de construir nada que esté a la vista** (`SOFT_KEEP_RADIUS = 0`, que significa sin
     límite).
   - Soft solo echa mallas mientras las listas estén a un pool (512 KB) del presupuesto o falte RAM de verdad.
     Si no, solo deja de construir lo de detrás a más de 32 bloques, que estando quieto no cuesta nada.
   - Si vuelve a entrar en presión menos de 15 s después de salir, la estancia mínima se dobla (de 2 s a 64 s).
   - Hard no cambia.
3. **Aparcado de columnas** (1.6.4 y 1.5.2): se centra en `mc->thePlayer` y no en `playerEntities[0]`.
   - Tras reaparecer con más gente en el servidor, `playerEntities[0]` es otro jugador.
   - Entonces las columnas alrededor de uno se aparcaban como si estuvieran lejos y salían agujeros.
4. **Sondas en las builds con log** (para el log de la consola):
   - `net.cols`: columnas cargadas, aparcadas y que faltan en la vista; mapas y descargas recibidos; parks/unparks.
   - `xbox.holes`: secciones sucias, fuera de cola, sin construir (y cuántas a la vista), stale, columnas que
     faltan, presión.
   - `xbox.mesh ... | skip clean/frustum/far/off/pop`: por qué la cola no avanza.
   - Van cada 5 s, y cada 1 s durante 12 s después de un salto de más de 48 bloques.

## Commits (sin push ni FTP)
- 1.6.4 `wt-164` (port164): **`b2812e10`**
- 1.5.2 `wt-xbox-igualada` (xbox-igualada-0612): **`93c34173`**
- 1.2.5 `wt-opti30` (opti30-erluza): **`9677b244`**. No lleva lo de aparcar columnas porque la 1.2.5 no aparca:
  solo los puntos 1, 2 y las sondas de malla.
- Compilado exp + normal en las tres (`bx164.ps1`, `bx.ps1`, `bxopti30.ps1`): exit 0 y la ISO creada. Las XBE
  las deja el preset en su carpeta del ClassicXboxLoader. No he subido nada por FTP.

## Cómo leer el log de la consola ahora
- `xbox.mesh queue=N steps=0 ... skip off=N` con `pressure=soft` es **normal**: son secciones de detrás retenidas
  por el presupuesto de 8 MB. No cuestan nada, y salen al girarte.
- Hay que preocuparse si aparece alguna de estas:
  - `xbox.holes ... (in view N)` con N > 0 durante más de unos segundos;
  - `notQueued` o `stale` > 0;
  - `net.cols missing` > 0 más de 2-3 s después de un tp.

## Qué falta
- **Probar en la consola a 720p**: tp con `/tp` en su servidor 1.6.4 y mandar el log con las líneas `xbox.holes`,
  `net.cols`, `xbox.mesh` y `mesh pressure`. Ahí hay menos RAM libre (7-9 MB) que en xemu (20 MB).
- **Girarse en Soft**: no lo probé con mando. Lo de detrás se construye al entrar en la vista (en Soft no hay límite
  para lo que se ve), pero conviene mirar si al girar se ve aparecer de golpe.
- **Aparcar y desaparcar sin moverse**: hay `unpark+1..5` por segundo, por paquetes que llegan a columnas aparcadas a
  5-6 columnas. Ya no ensucia la malla, pero cuesta zlib (~1-2 ms cada uno). Sin investigar.
- **Sección con lava**: en 2400,-1800 la sección y=0 se reconstruía 10 veces cada 5 s por cambios de lava (id 11)
  que manda el servidor. Es menor; sin tocar.
- **PS2**: tiene la misma vuelta del módulo en `markRenderersInRange` (rama PS2/Wii del mismo bucle). No lo porté
  sin poder probarlo. Anotado en `PLATAFORMAS-QUE-HACER.md`.

## Limpieza
- Mi xemu y mi servidor (`servidor-220-164`, puertos 25600/25601): cerrados.
- `wt-164/bin/xbox-autotest/iso/autoconnect.txt` devuelto a `10.0.2.2 25574 78`. La ISO autotest compilada todavía
  apunta a 25600.
- Script de prueba: `scripts-claude/compilar/t220.ps1`.
- `BUILD.lock`: quitado al acabar.
