# Encargo 185 (agy) — Los mobs y objetos cruzan el portal del Nether (Xbox 1.5.2)

## Para qué
El usuario (14-12): "los mobs no cruzan el portal del Nether, hacerlo ya". En Java 1.5.2 TODA entidad (mobs, objetos,
flechas, carros) que está en el portal el tiempo suficiente pasa a la otra dimensión. En nuestro port solo pasa el jugador.

## Tu árbol
- Worktree `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`, rama `agy-mobs-portal` (desde defbbad2).
- NO tocar otros worktrees. Commits con `git add <fichero>` (nunca -a). No push.
- Compilar con el candado `buzon-xbox\BUILD.lock` (léelo en REGLA-BUILD-LOCK.md), presets xbox-release y xbox-release-exp.
  Antes de compilar, la consola debe estar en la página de códigos del rules.ninja del árbol (Set-DepsCodepage, ver
  memoria ninja-deps-codepage / scratchpad depsfix.ps1); si dudas, `--clean-first`.

## Cómo es en Java 1.5.2 (verificado en mcp-diff\src152)
- `Entity.onEntityUpdate`: `inPortal` + `field_82153_h` (tiempo en portal) >= `getMaxInPortalTime()` y
  `timeUntilPortal` == 0 -> `travelToDimension(dim)` (`Entity.travelToDimension`), cooldown `getPortalCooldown()`.
- `Entity.travelToDimension` (servidor): crea la entidad nueva en el otro mundo con `copyDataFrom`, la coloca con
  `Teleporter.placeInPortal`, y la vieja muere (`isDead`). Coordenadas x/8 y x*8.
- Lee `Entity.java`, `Teleporter.java` y `ServerConfigurationManager.transferEntityToWorld` en mcp-diff\src152.

## Cómo es nuestro port (la dificultad)
- Solo hay UNA dimensión cargada a la vez (cliente+servidor integrados). El jugador cambia con
  `Minecraft::usePortal` (src/client/Minecraft.cpp:2834) y `EntityPlayerSP.cpp:155`. `Teleporter` existe.
- Por eso un mob no puede "aparecer" en un mundo no cargado. Propuesta (decide tú si hay algo mejor y explícalo):
  1. Cuando un mob/objeto cumple las condiciones de Java en el portal: guardar su NBT (`writeToNBT` / `EntityList`) en una
     cola de traspasos de la dimensión destino, con las coordenadas destino (x/8 o x*8), y quitarlo del mundo actual.
  2. Persistir la cola (p. ej. en level.dat o un fichero por dimensión en la carpeta del mundo) para que sobreviva
     a salir del juego.
  3. Al cargar la dimensión destino (o al cargarse el chunk de destino), sacar las entradas: buscar el portal destino
     con el `Teleporter` (o crear uno como Java) y colocar la entidad allí (`placeInPortal`). Si el jugador ya está en
     esa dimensión y el chunk destino está cargado, crearla al momento.
  4. Si el jugador cruza el portal LLEVANDO mobs cerca (caso típico: el mob le sigue), deben salir en el destino cuando
     llegue el jugador.
- Respetar: el jugador NO usa este camino (ya tiene el suyo); jinetes/monturas (cerdo con silla, chocobo con jinete):
  en Java la montura pasa sola sin jinete; no romper que el jugador montado cruce con su montura si ya funciona.
- Cuidado RAM (64 MB): la cola guarda NBT, no entidades vivas. Límite razonable (p. ej. 64 entradas por dimensión) y
  log si se descarta algo.
- Guardas `#if PLATFORM_XBOX` solo donde haga falta; lo ideal es que valga para PS2 y PC igual (mismo código común).
- Comentarios WHY en el código (por qué existe la cola, qué difiere de Java).

## Aceptación
- Un cerdo/zombi/objeto metido en el portal desaparece a los ~4 s (tiempo Java) y aparece junto al portal del otro lado
  cuando el jugador va allí; con su vida, nombre, color (ovejas), collar/dueño (lobos), inventario (chocobo) intactos.
- Sobrevive a guardar y salir.
- Sin bajada de fps ni RAM medible (log por red: `MC_LOG_INFO("portal", ...)` al encolar y al sacar).
- Compila xbox-release y xbox-release-exp sin errores.

## Informe y señal
- Informe: `buzon-xbox\185-INFORME.md` (causa, diseño, ficheros:línea, pruebas, lo que NO cubre).
- Al acabar escribe en tu terminal: MOBS PORTAL LISTA <hash del commit>

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece con la marca de preguntas (PREGUNTA y AGY unidas por un guion, y dos puntos), y espera.

## REVISIÓN DE CLAUDE (14-12)
Diff leído entero (3fe401ce). ACEPTADO: lógica de Entity igual a Java 1.5.2 (setInPortal/onEntityUpdate, maxInPortalTime 0,
cooldown 900), cola NBT en MapStorage (data/portal_queue.dat) traspasada en memoria al crear el mundo destino, la entidad
se marca muerta (no se duplica al guardar el chunk), búsqueda de portal solo en chunks cargados (sin generar), carros con
cofre no sueltan la carga al cruzar, proyectiles entran al portal. Excluye jinetes/monturas y dragón (hasParts).
Integrado como 5b50e659 en xbox-igualada; compilado. Falta prueba en consola.
