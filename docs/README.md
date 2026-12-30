# Documentación técnica de HikariRO BrowEdit Mod

La documentación de esta carpeta reúne criterios aplicables a futuros mapas, resultados de experimentos externos y propuestas de evolución del editor. No sustituye el historial de versiones del [README principal](../README.md).

## Generación de mapas

- [Diseño y acabado de mapas originales](map-generation/generation-guide.md): trazado, relieve, agua, lava, materiales/UV, objetos y colisiones, GND/GAT/RSW y exportación.
- [Arquitectura, accesos y superficies transitables sobre modelos](map-generation/architecture-and-multilevel.md): granjas e interiores, composición de edificios/puertas, puertos y terminales, escaleras y plataformas elevadas, colisiones y sincronización de accesos.
- [Validación, pruebas y hoja de ruta](map-generation/validation-and-roadmap.md): lecciones de las pruebas de campo y criterios de aceptación para incorporar esas técnicas al editor.

- [Motor híbrido experimental C++/Python](map-generation/hybrid-engine.md): arquitectura, pruebas comparativas, distribución y fases pendientes.

## Cómo mantener esta documentación

- Registrar el síntoma, su causa (confirmada o hipótesis), solución, método de reproducción y resultado de las pruebas.
- Distinguir las funciones integradas en BrowEdit Mod de los experimentos en mapas externos y de las propuestas pendientes.
- Mantener las guías independientes de un mapa concreto: aprovechar los modelos, materiales y observaciones de los recursos cargados, sin copiar trazados ni redistribuir recursos del cliente.
- No considerar una previsualización, una comprobación binaria o una prueba sintética como una prueba completa en el cliente real.
- Vincular las incidencias de implementación a estos documentos. Referencia inicial: [incidencia #1](https://github.com/HikariRO/BrowEdit_Mod/issues/1).

Última revisión: 2026-12-30 (región V1–V6.3, granja V0.9, puerto V1–V3 e interior Centro V2; composición arquitectónica, navegación, perfiles GAT elevados y pruebas de regresión).
