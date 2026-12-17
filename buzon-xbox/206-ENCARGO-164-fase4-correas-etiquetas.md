# 206 — 1.6.4 FASE 4: correas y etiquetas de nombre

Plan: 196-PLAN-1.6.4.md punto 4 + reglas del usuario. Árbol wt-164 (port164, ya con fase 1 atributos y caballos 2fa54385).
agy hace en paralelo la fase 5 (zombis, arañas, pociones, corazones de absorción) en wt-agy-164: no tocar eso.

- ItemLeash (420), EntityLeashKnot + ModelLeashKnot + RenderLeashKnot (nudo en vallas), atar mobs/caballos con la correa,
  dibujar la cuerda (RenderLiving 1.6.4 func_110827_b), romperse por distancia, guardar en NBT (Leash, Leashed) como Java.
- ItemNameTag (421): nombrar con yunque y usar en mobs (CustomName, CustomNameVisible, no desaparecen), nombre visible
  sobre el mob como 1.6.4. El yunque ya existe: asegurar que renombra la etiqueta.
- Recetas/botín como 1.6.4 (la correa se fabrica; la etiqueta solo en cofres de mazmorra: añadirla a la tabla ponderada
  que dejó la parte B de caballos).
- Iconos, nombres en todos los idiomas, creativo.
- Si NewFeatures tiene correas/etiquetas, sacarlas de NewFeatures sin romper mundos.
- Red 61: no tiene esto; un jugador basta; anotar lo que necesita la fase 9.
Informe 206-INFORME.md.
