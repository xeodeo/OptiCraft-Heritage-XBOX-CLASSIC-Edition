# 206 — INFORME: 1.6.4 fase 4, correas y etiquetas de nombre (subagente de Claude)

Árbol `wt-164`, rama `port164`. Commit **15321552** ("1.6.4 leads and name tags (phase 4)"), encima de 0ab8fa29
(arreglo de arranque de Claude, sin tocar). Sin push. No se ha tocado wt-agy-164 ni lo de la fase 5.

## Qué hay (Java 1.6.4, solo un jugador)
- **Correa** (`ItemLeash`, id 420, pila 64, pestaña Herramientas):
  - usada en un animal lo ata al jugador; otra vez lo suelta (deja la correa, salvo en creativo);
  - en un animal domado, solo si eres su dueño;
  - no se atan: monstruos (IMob), aldeanos, murciélagos y caballos zombi/esqueleto;
  - clic derecho en una valla (con la correa o con lo que sea) pasa los animales atados a un **nudo**
    (`EntityLeashKnot` + `ModelLeashKnot` + `RenderLeashKnot`, textura `/item/lead_knot.png`). Vale para las vallas
    de madera, de ladrillo del Nether y de NewFeatures (tipo de render 11, como en Java);
  - clic en el nudo: suelta el nudo (los animales dejan caer la correa en el siguiente tick); con correa en mano mueve
    tus animales a ese nudo; en creativo suelta sin soltar correas; golpearlo lo rompe;
  - el animal tira hacia quien lo sujeta (IA `EntityAIMoveTwardsRestriction` + camino + tirón a más de 6 bloques);
    a más de 10 bloques **la correa se rompe** y cae; el animal sentado solo la rompe a 10;
  - las mascotas atadas no se teletransportan a su dueño (`EntityAIFollowOwner`);
  - el caballo deja de comer heno si la correa se estira (`func_142017_o`).
- **Cuerda** dibujada como `RenderLiving.func_110827_b` de 1.6.4 (dos tiras de 24 tramos, dos marrones). Está en
  `RenderLeashKnot::renderLeash`; RenderLiving solo gana una llamada. `RenderGlobal`: un animal atado fuera de
  pantalla se sigue dibujando si quien lo sujeta está en pantalla (como Java).
- **Guardado como Java**: `Leashed` + `Leash` {`UUIDMost`,`UUIDLeast`} (atado a jugador) o {`X`,`Y`,`Z`} (nudo).
  - Para eso **Entity guarda ahora `UUIDMost/UUIDLeast`** (UUID v4 creado al primer uso, sin tocar el Random del
    mundo; la 1.5.2 ignora esas claves).
  - Los nudos **no se guardan** (como `writeToNBTOptional` = false): la clase no está en EntityList y el animal
    rehace el nudo al cargar.
  - Mejora: si el chunk se guarda antes del primer tick, se conserva la etiqueta `Leash` (Java la perdía).
  - El dueño de la correa se guarda por **id de entidad**, no por puntero: el port borra las entidades que salen
    del mundo (en Java las mantenía el GC).
- **Etiqueta de nombre** (`ItemNameTag`, id 421, pestaña Herramientas): renombrada en el yunque y usada en un
  animal/monstruo le pone ese `CustomName` y `PersistenceRequired` (no desaparece). Sin nombre no hace nada; a
  jugadores no. El nombre sale encima al mirarlo (ya existía); ahora, como 1.6.4, no sale si lleva jinete.
  - Creativo: como 1.6.4, el ítem se usa sobre una copia (no se gasta la etiqueta, ni la silla ni el tinte).
- **Yunque** como 1.6.4: borrar el texto quita el nombre (y se paga); cualquier texto distinto del nombre actual
  renombra (la 1.5.2 rechazaba el nombre traducido del ítem y no podía quitar nombres). `ItemStack::func_135074_t`.
- **Receta** de la correa (4 cuerdas + 1 bola de slime → 2) en el mismo sitio que Java, y también en el menú de
  crafteo Legacy (pestaña Herramientas, grupo 13). La etiqueta no se craftea.
- **Botín**: etiqueta en la tabla ponderada de mazmorras, en la posición de Java (tras el disco "cat", peso 10).
- **Iconos** en las celdas vacías **195** (correa) y **196** (etiqueta) de `gui/items.png`; `TexDlTables.h` mapea
  `lead.png`/`name_tag.png` de los packs 1.6 y las celdas están en `kNew152Items` (los packs viejos conservan los
  del juego). Nombres en todos los idiomas: ya estaban (`item.leash.name`, `item.nameTag.name`, merge del 203).
- **Script** `scripts/port164/add_leash_assets.py` (nudo + 2 iconos; repetible). Aplicado al data dir
  `build/port164-data` y al pak.
- **NewFeatures**: no tiene correas ni etiquetas; nada que sacar. No se crea ningún Item para bloques sin registrar
  (los dos nuevos son ítems sueltos, no ItemBlock).

## Ficheros compartidos con la fase 5 (cambios pequeños, para fusionar fácil)
- `EntityLiving.h`: bloque de métodos de correa + campos privados; `EntityLiving.cpp`: 2 llamadas (NBT).
  Todo el código va en el fichero nuevo `EntityLivingLeash.cpp` (también `EntityLiving::onUpdate` y lo de
  `EntityCreature`).
- `RenderLiving.cpp`: 1 include + 1 llamada + la condición de jinete en el nombre.
- Aldeano y murciélago se excluyen dentro de `EntityLiving::allowLeashing` (no en sus ficheros) para no chocar.
- También tocados: `Entity.h/.cpp` (UUID), `EntityCreature.h/.cpp`, `EntityHanging.h` (`onValidSurface` virtual),
  `EntityPlayer.cpp` (`useCurrentItemOnEntity`), `EntityHorse.h`, `EntityAIFollowOwner.cpp`, `BlockFence`,
  `ContainerRepair`, `ItemStack`, `Item`, `CraftingManager`, `CreativeTabs`, `WorldGenDungeons`, `RenderManager`,
  `RenderGlobal`, `LegacyCraftingScreen`, `TexDlTables.h`.

## Pak 1.6.4 rehecho (lanzador)
- Respaldo: `respaldo-paks/20261216-164-206/assets-164-antes-206.pak`, md5 `e1d65e19a92974074c5f69a55d597583`
  (en `MD5.txt`).
- Nuevo `OptiCraft/1.6.4/assets.pak`: md5 **`4191d397c013a77e48f53009f608e5d6`**, 155 100 800 B.
- Comprobación: 2591 entradas (las 2590 de antes + `assets/item/lead_knot.png`), **ChocoCraft 139**,
  **`assets/blocks164.png` sigue dentro**, `items.png` igual al del data dir.

## Compilación
Con `BUILD.lock` y `bx164.ps1`. La primera vez falló: el include de `RenderLeashKnot.h` quedó dentro de un
`#if PLATFORM_OPTIFINE_RANDOM_MOBS`. Arreglado. Después:
- `xbox-release-exp`: **exit 0**
- `xbox-release`: **exit 0**
- Sin avisos en los ficheros tocados (solo los LNK4229 de siempre). Los 4 XBE están en el lanzador.

## Qué subir a la Xbox (`F:\Games\OptiCraft\1.6.4\`)
1. `OptiCraft.xbe`, `OptiCraft_720p.xbe`, `OptiCraft_exp.xbe`, `OptiCraft_exp_720p.xbe`.
2. `assets.pak` (md5 `4191d397…`).

## Probar en la consola (mundo nuevo, un jugador)
1. Creativo, pestaña Herramientas: correa y etiqueta con su icono y su nombre (probar otro idioma).
2. Craftear correas (Java y menú Legacy): 4 cuerdas + slime → 2.
3. Atar una vaca/oveja/caballo: se ve la cuerda hasta la mano, te sigue, si corres tira, a más de 10 bloques se
   rompe y cae la correa. Clic otra vez: suelta y devuelve la correa.
4. Lobo domado: solo el dueño lo ata; atado no se teletransporta. Zombi/aldeano/murciélago: no se atan.
5. Clic derecho en una valla con animales atados: sale el nudo y la cuerda va al poste. Clic en el nudo: se suelta.
   Golpear el nudo: los animales sueltan la correa. Que se pueda seguir poniendo bloques sobre vallas.
6. Guardar y salir con un animal atado al jugador y otro a una valla; volver a entrar: siguen atados.
   Abrir ese mundo en la 1.5.2: carga (sin correas).
7. Yunque: renombrar la etiqueta (y otro ítem), borrar el texto para quitar un nombre. Usar la etiqueta en un mob:
   nombre encima al mirarlo; un zombi con nombre no desaparece al alejarse. En creativo la etiqueta no se gasta.
8. Mazmorras nuevas: a veces sale una etiqueta en el cofre.
9. fps y freeKB con varios animales atados a la vista (la cuerda son 2 tiras por animal).

## Lo que debe añadir la red (fase 9, protocolo 78)
- **Packet39AttachEntity** de 1.6.4 lleva un byte más (`leash`): `1` = correa. En el cliente:
  `EntityLiving::setLeashedToEntity(holder, false)` si hay holder, `clearLeashed(false, false)` si es -1 (como
  `NetClientHandler.handleAttachEntity` de 1.6.4). Hoy la red 61 no lo tiene.
- **Packet23VehicleSpawn tipo 77** = nudo: `new EntityLeashKnot(world, x, y, z)` (coordenadas de bloque).
- Quitar los `worldObj->multiplayerWorld` que ahora bloquean la correa en MP: `EntityLiving::interactFirstLeash`
  (Java también lo hace en el cliente), y revisar `ItemLeash::onItemUse` / `BlockFence::blockActivated`
  (ya devuelven lo que toca en MP) y `EntityLeashKnot::interact`.
- La etiqueta y el nombre: el servidor manda `CustomName` en el metadato 10/11 (ya leído por la fase 1); el uso de
  la etiqueta va por Packet7UseEntity, nada nuevo.
- Los traductores (189/340/PreFlattening) deben mapear los ítems 420/421 (lead / name_tag) y la entidad nudo
  (leash_knot) en vez de descartarlos.

## Pendiente / notas
- Nada probado en xemu ni en consola.
- PC: `texturas/convertir_pack.py` no conoce las celdas 195/196 (no tocado). PS2: sin compilar.
- `TexDlTables.h` dice "generado": las líneas de `lead.png`/`name_tag.png` y 195/196 en `kNew152Items` van a mano.
- Una vaca atada es `EntityAIMoveTwardsRestriction` a velocidad = base del atributo (multiplicador 1.0 de Java en
  la convención 1.5.2 de las tareas del port); el caballo usa sus multiplicadores.
- Ítems 420/421 en un mundo abierto en la 1.5.2: igual que las armaduras de caballo (ids desconocidos allí).
