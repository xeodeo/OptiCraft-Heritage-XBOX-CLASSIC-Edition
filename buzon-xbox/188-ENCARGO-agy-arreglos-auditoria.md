# Encargo 188 (agy) — Arreglar lo que encontraste en la auditoría 187 (Xbox 1.5.2)

Tu informe `187-INFORME-auditoria-152.md` está ACEPTADO (Claude comprobó #2 BlockFlowing y #18 xpBarCap contra
mcp-diff\src152: ciertos). Ahora arréglalo, igual que Java 1.5.2.

## Árbol
`wt-agy-escudo`, rama `agy-arreglos-auditoria` (desde 5b50e659). `git add <fichero>`, un commit por grupo lógico.
Compilar xbox-release y xbox-release-exp con BUILD.lock y la página de códigos del rules.ninja (Set-DepsCodepage).
Código común (sin guardas de plataforma salvo que haga falta). Comentarios WHY citando Java 1.5.2 fichero:línea.

## Qué arreglar (todo menos #12)
Paquete 1: #1 tolva/soltador con cofre doble + vagonetas sin inventario; #17 invisibilidad/sigilo/isEntityAlive;
#18 curva de XP 1.5.2 (OJO: los mundos guardados conservan experienceTotal/nivel; no recalcular niveles viejos);
#2 agua infinita (j-1); #8 manzana encantada; #10 libro y cartel x3; #9 disco "wait" (comprobar que el id no choca
con ítems nuestros/mods, p. ej. ChocoCraft 2156..2177 y los ids de bloques nuevos) + creeper 12 discos; #3 XP de mena
de redstone y generador; #21 títulos de contenedores (soltador) y nombre del yunque en contenedores; #16 cacao en
árboles de jungla.
Paquete 2: #14 libros encantados en cofres de estructuras; #15 vagonetas con cofre en minas; #19 /effect, /testfor
(y /debug si es trivial); #4 hombres-cerdo zombi desde portales; #20 polvo de hueso gradual; #5 dispensador equipa
armadura/calabaza/calavera a mobs elegibles (si sin el equipo de #12 no se puede, solo a jugadores y explícalo);
#6 faro ambient; #7 SkullOwner al romper; #11 caña con zanahoria; #13 brujas solo en cabañas + slime extra en pantano.
NO hagas #12 (equipo/armadura de mobs + CustomName): va con la 1.6.4.

## Cuidado
- Generación: #14/#15/#16 tocan población de chunks; que el TERRENO de una semilla no cambie (nunca /fp:fast).
  Mantén el orden de llamadas a rand de Java para que el botín y las estructuras salgan como en Java.
- No romper la población por partes del Nether/End ni la diferida.
- RAM 64 MB: nada de tablas grandes nuevas.

## Informe y señal
`buzon-xbox\188-INFORME.md`: por cada número, commit y fichero:línea, y cómo probarlo en juego. Lo que no se pudo, por qué.
Al acabar escribe en tu terminal: ARREGLOS 187 LISTOS <hash del último commit>

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece con la marca de preguntas (PREGUNTA y AGY unidas por un guion, y dos puntos), y espera.

## AÑADIDO 14-12 (usuario): #12 TAMBIÉN, pero DESPUÉS del resto
En Java 1.5.2 zombis/esqueletos/hombres-cerdo SÍ salen con armadura y armas (desde 1.4.2). Cuando acabes el paquete 1 y 2,
haz #12 en commits aparte: equipment[5], addRandomArmor, enchantEquipment, dropEquipment, render de armadura en RenderBiped,
casco protege del sol, recoger objetos (canPickUpLoot), CustomName + PersistenceRequired. Cuidar RAM y fps (render de
armadura en mobs: medir). La señal de fin no cambia.

## REVISIÓN DE CLAUDE (14-12) — paquetes 1 y 2
Leídos los 5 commits. ACEPTADOS: agua (j-1) y curva de XP iguales a Java; invisibilidad/sigilo igual que World.java;
tolva con cofre doble con envoltorio RAII (InventoryLargeChest no borra sus mitades: sin doble free); recetas y disco
"wait" (textura y música ya en el pak); cacao con el mismo orden de rand que Java; brujas fuera del spawn general y
slime extra en pantano comprobados contra BiomeGenBase/Swamp.java. Integrados en xbox-igualada (…e36a639c), compilados
y subidos. Falta #12 (en marcha).

## REVISIÓN DE CLAUDE (14-12) — #12
Leído EntityLiving/Render. ACEPTADO: equipo[5] con propiedad clara (setCurrentItemOrArmor borra el anterior),
DataWatcher 5/6 como Java 1.5.2 (sin choque con otros ids; el traductor 340 solo aplica metadatos del mismo tipo),
recogida de objetos igual que Java, PersistenceRequired evita el despawn. Integrado (…25a6c39b), compilado, SUBIDO 14:15.
