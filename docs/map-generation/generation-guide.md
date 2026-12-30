# Diseño y acabado de mapas originales

**Estado:** guía de desarrollo basada en pruebas externas de generación original y revisión en cliente. Las técnicas nuevas descritas aquí no están integradas automáticamente en BrowEdit Mod. La base documentada del editor es v3.707; consultar [historial de versiones](../../README.md) antes de implementar. [Pruebas, evidencia y hoja de ruta](validation-and-roadmap.md) · [Arquitectura y navegación sobre modelos](architecture-and-multilevel.md).

## 1. Objetivo y límites

Crear mapas originales con aspecto coherente con el cliente, reutilizando exclusivamente modelos, materiales y otros recursos disponibles en las fuentes configuradas. No duplicar la geometría ni los trazados de un mapa de referencia. La referencia sirve para aprender qué recursos utilizar, cómo se orientan sus UV, sus escalas, altura, composición y funciones.

La generación y el remake no son el mismo problema. En un mapa creado de cero, diseñar la estructura desde el principio. En una revisión de acabados, conservar tamaño, distribución, puntos de interés, accesos, posiciones horizontales/rotaciones/escalas de objetos y topología útil, salvo cambio explícito. No sustituir mapas ni editar el original sin confirmación y posibilidad de recuperar la salida.

## 2. Plano de terreno, rutas y biomas

1. Definir dimensiones y una semilla reproducible. Diseñar rutas principales, accesos, espacios abiertos, regiones bloqueadas, puntos de interés y posibles rutas alternativas antes de dispersar decoración.
2. En una región de varios mapas, definir el grafo de conexiones, su orientación y los materiales y alturas de sus salidas. Las conexiones deben ser naturales: p. ej., bosque → llanura → costa, montaña → paso frío → nieve; usar mapas de transición si es necesario. Evitar warps que cambian de bioma sin continuidad visual ni sentido de recorrido.
3. Reservar un área libre alrededor de entradas, pasillos, puentes y plataformas. Comprobar tanto llegada como activación del warp; no poner decoración sólida delante.
4. Generar el relieve con ruido de baja frecuencia y perfiles definidos por cada entorno. La variedad debe surgir de zonas coherentes y elementos de interés, no de aleatoriedad independiente por baldosa. Los senderos deben tener suficiente anchura y pendiente compatible con la navegación.
5. Conservar el diseño y los identificadores al refinar materiales, agua o colisiones. Controlar el porcentaje de superficie transitable y la conectividad respecto de la versión precedente.

### Accesos y uniones entre mapas (V5–V6.2)

Un acceso debe pertenecer al camino que lo precede, no ser un rectángulo de la textura de destino superpuesto alrededor del warp. Extender el material local hasta el borde útil del mapa y construir hombros irregulares con las transiciones nativas disponibles. En el mapa vecino, mantener su propio material: la continuidad del recorrido no exige copiar la textura del otro bioma. Utilizar mapas intermedios para cambios climáticos importantes.

- Revisar cada acceso en ambos sentidos, desde su llegada hasta el portal, y comparar con el camino inmediatamente anterior. Una unión ya coherente no necesita modificación.
- Para eliminar un parche antiguo, revisar conjuntamente material, UV y tinte RGB de la baldosa: sustituir la textura puede dejar una silueta oscura causada por su color previo. Ajustar solo los tintes incongruentes, preservando las sombras reales y lightmaps.
- Si se añade un destino, crear una bifurcación y una entrada reales; no colocar un warp en medio de un camino sin conexión visual. Abrir únicamente el área GAT imprescindible, conservar la conexión con la componente transitable y retirar solo los modelos que interfieran con la nueva ruta.
- Utilizar los mismos metadatos de accesos para el plano regional, los puntos del minimapa y los carteles. Comprobar el área entera del trigger y el retorno fuera de ella; para servicios futuros y entradas por puerta/ferry/instancia, ver la [guía de arquitectura y accesos](architecture-and-multilevel.md#4-warps-señales-y-minimapas-como-datos-de-una-misma-ruta). Diferenciar salidas que comparten un lateral (p. ej., noreste y sureste) e informar del camino real que debe recorrerse en una bifurcación o un ramal sin salida.

## 3. Geometría GND, GAT y RSW

- En las muestras GND 1.7 analizadas, una celda de terreno GND (10 unidades) corresponde a 2 × 2 celdas GAT (5 unidades). Verificar escala, orientación y versión del formato en lugar de suponer que todas las coordenadas del renderizador, archivos y servidor usan el mismo origen.
- Crear alturas de vértices compartidos para superficies continuas (incluidas las laderas). Para un desnivel deliberado, asignar una cara vertical donde las esquinas de las celdas adyacentes realmente difieran. No cubrir con caras redundantes una ladera continua.
- En la escritura binaria GND 1.7 probada: tras el índice superior, la primera cara vertical corresponde a +Y de la rejilla, y la segunda a +X. Confirmar la transformación al sistema interno de BrowEdit y la orientación de sus UV. Intercambiarlas produjo superficies negras y cortes en el cliente.
- Orden: diseñar terreno y reservas → terminar plataformas, bordes y pendientes → construir caras verticales y asignar materiales/UV/lightmaps → interpolar las alturas GAT desde las esquinas finales GND → ajustar modelos/luces y comprobar colisiones.
- La altura de una celda GAT debe evaluarse sobre la superficie GND que la contiene (interpolación bilineal para el perfil de las muestras). Verificar las cuatro esquinas, no solo el centro. Mantener la navegación de rAthena y distinguir suelo visible de GAT transitable: puentes de modelos, niveles y pasos excepcionales requieren evidencia específica. La igualdad GND/GAT no es una regla universal: en una escalera o plataforma de modelo la superficie de marcha puede estar elevada respecto al terreno, y debe registrarse y validarse su perfil local, con bordes continuos y límites sólidos. Véase [reparar escalones y plataformas](architecture-and-multilevel.md#3-reparar-escalones-y-plataformas-de-modelos).
- Ajustar la altura del contacto real de cada modelo, no su pivote abstracto; no trasladar una estructura compuesta pieza a pieza si debe mantener su forma o su plataforma.

## 4. Materiales y coordenadas UV

### Clasificación por función

Aprender de superficies observadas en los recursos cargados: suelo seco repetible, césped, tierra, camino, roca, pie de ladera, pendiente, pared por orientación, transición, ribera húmeda, fondo sumergido, nieve/hielo y roca volcánica. Un material apropiado para un muro o borde puede ser incorrecto para un suelo plano incluso si el archivo pertenece al mismo bioma. La clasificación debe considerar geometría, contexto y evidencia de uso, no solo el nombre del archivo ni su frecuencia.

**Hallazgo V4:** una textura usada en el suelo de las cuevas llevaba una sombra oscura pintada en un lado. Al repetir un atlas 4 × 4 por todo el suelo aparecían franjas diagonales negras (no era un error de iluminación). Se sustituyó por un material de suelo rocoso repetible, dejando los materiales de borde para su función. El catálogo local de esa prueba identificaba el suelo correcto como `mjo_dun01_5` y los candidatos problemáticos como `mjo_dun01_4` y `mjo_dun01_6`. Esos identificadores son índices de la muestra externa, **no identificadores universales de texturas**. Generalizar la detección en vez de codificar esa lista para todos los mapas.

### Selección y transición

- Conservar la relación entre material, UV, orientación y color de vértice observada. No expandir automáticamente una subtesela de atlas a toda la textura.
- Para un atlas periódico, exigir evidencia de una cuadrícula completa compatible. Para un atlas de transición, seleccionar la subtesela y orientación según las superficies vecinas y el borde que se necesita; no repetir una pieza con sombra o borde como si fuese un suelo.
- Para cada variante UV válida, muestrear los colores/píxeles de los cuatro bordes. Buscar coincidencia con los materiales vecinos y con la forma de la región de transición (p. ej., cobertura césped/tierra). Un coste orientativo es la suma ponderada del error de color de bordes compartidos más penalizaciones de incompatibilidad semántica y de orientación. Optimizar localmente con orden y desempates deterministas; acotar el trabajo. Comparar con el coste de la selección inicial.
- Generar máscaras continuas con franjas de ancho y forma variable; no elegir material por casilla al azar. Reutilizar transiciones nativas disponibles, color de vértice con cambios graduales y texturas compatibles. Si no hay atlas o muestras fiables, usar un material continuo de respaldo y reportar la limitación.
- Analizar bordes oscuros repetidos y alta periodicidad; advertir ante patrones incompatibles con un suelo. Una métrica de error RGB ayuda a comparar bordes, pero no sustituye un render.
- Las sombras de contacto, lightmaps, color y luz RSW deben complementar el relieve; no simular sombras repetidas usando texturas de borde como suelo. No generar archivos nuevos de texturas como requisito.

### Iluminación y diferenciación de roca volcánica (V6.3)

Un bioma cálido no debe quedar teñido de rojo por completo. En Scorched Volcano, el material de roca rugosa, el tinte rojizo de superficies GND y los colores direccional/ambiental RSW se acumulaban y hacían poco legible el suelo. Las capturas de referencia mostraron que la lava puede llevar el color intenso mientras las plataformas secas mantienen tonos de roca y ceniza.

Para revisar acabados:

1. Diagnosticar por separado la textura base/UV, el color RGB de la baldosa, los lightmaps y la iluminación RSW. Comparar capas antes de modificar la geometría.
2. Elegir roca meteorizada repetible para la plataforma seca; conservar basalto más rugoso en laderas, márgenes y roca cercana a lava. Seleccionar por relieve y distancia a la orilla, no por una cuadrícula aleatoria.
3. Variar la luminosidad del sendero de manera suave dentro de la misma familia de piedra. No dibujar una carretera gris rectangular sobre la roca; la transición puede apoyarse en diferencias de color moderadas y materiales de borde compatibles.
4. Moderar los colores direccional y ambiental RSW, conservando el ángulo de luz, las sombras horneadas, los objetos y los parámetros de agua/lava si el problema es visual. Leer y escribir esos campos según la versión RSW, no por desplazamientos binarios universales.
5. Previsualizar el acceso, las zonas abiertas y la orilla; confirmar en el cliente que la lava sigue animada y destaca frente al suelo sin provocar zonas saturadas, negras o cortes rectos. Una vista cenital aproximada no reproduce el render 3D del cliente.

En la revisión externa V6.3 se añadió únicamente una referencia de suelo existente del catálogo (etiquetada localmente `mjo_dun01_5`), no un archivo de textura. Se conservaron las alturas y todos los registros de objetos. La prueba visual definitiva sigue pendiente.

## 5. Integración de agua y lava

### Perfil de alturas continuo

Usar una máscara de cuenca/borde y un campo de distancia firmado (distancia negativa en un lado y positiva en el otro, con convención explícita). Suavizarlo de forma determinista, respetando canales, caminos, accesos y plataformas reservados. Evaluar el mismo campo en los vértices GND compartidos; interpolar el perfil seco hacia la cota del agua y de ahí al fondo, con pendiente continua y profundidad variable apropiada.

El plano de agua RSW debe cortar el **interior** de caras inclinadas: no dibujar la silueta como una sucesión de cuadrados ni fijar todas las esquinas mixtas en una sola altura. Evitar un resalte seco artificial, una banda vertical de piedra o un desnivel brusco separando orilla y suelo. Un perfil cúbico suave y monotónico en la transición permite reducir el salto de pendiente; el ancho se ajusta al bioma y a la escala del mapa. Mantener la cota, tipo y parámetros de animación de agua/lava RSW coherentes.

### Materiales por entorno

| Entorno | Acabado recomendado |
|---|---|
| Pradera | Césped, tierra húmeda y guijarros en transición gradual. |
| Bosque | Suelo húmedo y vegetación baja compatible con la navegación. No alternar texturas de pared inconexas. |
| Costa | Pendiente ancha de arena continua, tanto antes como después de la línea de agua. |
| Volcán | Basalto/roca volcánica continua hacia lava, sin cambio aleatorio de cara rocosa. |
| Hielo | Transiciones compatibles entre roca, nieve, hielo y agua, según el perfil. |

Evitar una única receta de orilla para todos los biomas. Una pendiente medida en una referencia oficial no es un umbral general: la V3 elevó el desnivel para acercarse a una referencia y aun así las pruebas visuales mostraron un borde artificial. V4 redujo la pendiente y eliminó el mosaico de materiales de orilla. Evaluar la silueta, continuidad del terreno, textura y navegación conjuntamente.

Recalcular estado GAT sobre el terreno final y la intersección con el nivel RSW. No abrir zonas sumergidas por defecto ni cerrar innecesariamente la orilla seca. Mantener excepciones para puentes o zonas acuáticas navegables solo cuando se justifiquen. Regenerar el minimapa desde las alturas finales y el contorno efectivo de agua, no la máscara rectangular inicial.

## 6. Huellas de contacto de modelos y movilidad

Separar dos conceptos:

- **Envolvente visual/de colocación:** volumen completo (p. ej., la copa de un árbol), útil para evitar solapamientos indeseados, decidir densidad y acomodar objetos.
- **Huella sólida de contacto:** geometría que realmente impide el paso a nivel del suelo, utilizada para el GAT.

Para medir la huella, aprovechar las caras RSM transformadas por las matrices de renderizado, incluyendo jerarquía, pivote, escala, rotación y traslación. Intersectar la geometría con una banda de contacto inferior, proyectarla a XZ y rasterizar el polígono o unión de polígonos a GAT; añadir solo un margen pequeño de seguridad.

- Árboles/palmeras: usar tronco y raíces, no la copa. Una fracción inferior del 7,5 % de altura funcionó como punto de partida experimental; adaptar a escala, geometría, raíces y evidencia del original. Bloquear al menos el contacto más cercano si el tronco es subcelda.
- Rocas, cristales, barriles, cajas y estructuras: usar la banda inferior adecuada y la huella de la parte sólida. En conjuntos unir huellas por pieza; preservar los huecos transitables entre ellas.
- Vegetación baja y accesorios: permitir el paso solo cuando la evidencia geométrica o GAT observado lo avale. No desbloquear indiscriminadamente objetos sólidos.
- Estructuras elevadas, puentes y raíles: distinguir apoyos, plataforma transitable y espacio inferior. No confundir caja envolvente con colisión; las estructuras complejas y animadas sin geometría fiable requieren reserva conservadora o intervención manual. En una aeronave elevada no bloquear todo el suelo por la proyección; una estructura de acceso puede aportar un perfil de GAT transitable con alturas independientes del GND. La reserva de colocación no se exporta como colisión por defecto.

Comprobar presupuesto de bloqueo, corredores, anillo de paso y acceso a los warps después de aceptar cada composición. Ajustar la densidad al área útil; no rellenar el mapa solo para imitar una cantidad de objetos. La colocación horizontal y la huella sólida son independientes de la altura final de apoyo.

**Diagnóstico propuesto:** superposición de GAT, envolvente visual y huella sólida por modelo; contadores de modelos analizados, huellas aproximadas, recursos faltantes, celdas bloqueadas/recuperadas y rechazos por acceso. Una huella inferida no es la colisión exacta del motor.

## 7. Minimapas con salidas reales

Generar el minimapa desde las superficies GND finales, las huellas visuales RSW y la intersección real de agua/lava. Los puntos rojos son una capa de navegación separada: construirla a partir de las coordenadas de **activación** de portales, no de las coordenadas de llegada del mapa destino ni de huecos supuestos en la geometría.

- Admitir metadatos de accesos suministrados por el diseñador o importados de la configuración del servidor. Incluir warps normales y puertas de instancia controladas por scripts (por ejemplo, entrada/salida de granja y establo). No inferir un destino de un píxel rojo ni generar automáticamente un script de servidor.
- Comprobar dimensiones, orientación, escala y rectángulo útil del BMP. En las muestras externas, GAT tiene origen sur, +Y hacia el norte y el BMP origen superior; el mapa completo se representa en 256 × 256 sin márgenes. En este caso concreto, para una celda GAT `(x,y)` y rejilla `W × H`:
  - `px = floor((x + 0.5) * bmpWidth / W)`
  - `py = floor((H - y - 0.5) * bmpHeight / H)`
  - Si hay márgenes, giro, recorte o conservación de aspecto, aplicar la transformación real del renderizador sobre el rectángulo útil. No presuponer la fórmula anterior para otros formatos.
- Validar que el centro del portal esté dentro del mapa y que la activación/llegada sea alcanzable por GAT. Dibujar un punto rojo pequeño, legible a escala reducida, con contorno oscuro cuando sea necesario sobre lava o terrenos rojizos. En V6.3 se usó núcleo de 5 píxeles y contorno de un píxel en BMP de 256 × 256.
- No desplazar el marcador para que quede más bonito: si se acerca al borde, recortar el símbolo sin mover su centro. No añadir puntos falsos en carteles o bifurcaciones sin warp.
- Si solo cambian los marcadores, partir del minimapa aprobado más reciente y preservar los píxeles fuera de las áreas de marcación. Si cambia un acabado, actualizar el minimapa correspondiente sin perder las siluetas de los modelos ni mejoras previas.

## 8. Exportación y compatibilidad cliente/servidor

Entregar, para un mapa dependiente de recursos existentes, únicamente los archivos propios del mapa (`GND`, `GAT`, `RSW` y BMP de minimapa en su ruta efectiva). Validar que referencias de texturas/modelos, sonidos e índices de lightmap se resuelvan con el orden y encoding de las fuentes activas. Mantener nombres binarios correctos (incluidas rutas no ASCII). Para edificios con puertas, escaleras y conjuntos de embarque, comprobar las transformaciones y el perfil local en el [procedimiento de arquitectura](architecture-and-multilevel.md).

Al exportar bajo un nombre que ya existía, comprobar posibles alias activos de mapas/minimapas en `resnametable.txt`: un archivo generado correcto puede seguir mostrándose como un mapa antiguo si el cliente redirige el recurso. Mostrar destino esperado y destino resuelto; advertir sin modificar automáticamente la tabla de nombres.

Tras modificar GAT, es necesario regenerar el mapcache del emulador para que la navegación del servidor coincida con el mapa del cliente. Si GAT permanece idéntico, una revisión únicamente de materiales GND, iluminación RSW o minimapa no requiere regenerar el mapcache. Las modificaciones de scripts/warps se prueban independientemente en el emulador. El editor no debe modificar ni desplegar el servidor automáticamente. Guardar de forma transaccional y verificar los archivos exportados antes de aceptar la salida. No redistribuir modelos ni texturas existentes en el paquete.

### Agua localizada y artefactos al acercar la cámara (Puerto V4, prueba externa)

Ante una lámina azul traslúcida que aparece sobre terreno seco únicamente al acercar la cámara, revisar primero el nivel de agua global, la versión GND/RSW y la máscara efectiva de agua. No atribuir automáticamente el síntoma al motor o a un fog sin reproducirlo. Se ha preparado una corrección experimental de Greenleaf Harbor con el mismo terreno y referencias: GND 1.9 / RSW 2.6 build 197, par existente en mapas del cliente (por ejemplo `jor_back1`). La rejilla de agua 1.9 contiene parámetros globales de 24 bytes, dos enteros de dimensiones y registros de 24 bytes por zona; RSW 2.6 ya no contiene el bloque antiguo de agua global y, a partir de build 186, cada objeto modelo añade un byte antes de la ruta RSM. Validar estos campos con el lector/exportador de BrowEdit y conservar el árbol espacial y los objetos no afectados. En zonas sin agua utilizar altura hundida y amplitud cero; mantener el nivel y la animación del mar en las zonas costeras. Evitar rejillas innecesariamente finas: el ensayo utiliza 24×20 sectores exactos de 4×4 celdas GND.

Para un pozo con fondo negro opaco (RSM con BLACK.BMP), no basta con activar el agua global: crear una cuenca local dentro de su huella, bajar ligeramente el modelo para que la superficie quede por encima del fondo y por debajo del pavimento, usar amplitud reducida y sincronizar las alturas GAT sin cambiar tipos de colisión. Revisar la superficie máxima de agua con ambas triangulaciones posibles, la visibilidad desde ángulos distintos y los accesos cercanos. El experimento del puerto conserva todos los modelos/texturas, minimapa, cache, celdas transitables y rutas; la validación del cliente real con diferentes niveles de zoom sigue pendiente. No es una función nueva integrada en el editor todavía.

**Seguimiento de la prueba V4:** el jugador confirmó que la lámina azul sigue apareciendo según el zoom. La sectorización no puede darse por solución. Como prueba de aislamiento reversible, conservar GND 1.9 y RSW 2.6, modificar exclusivamente los parámetros de agua globales y de los 480 sectores a altura hundida 1000 (máximo de terreno 22) y amplitud cero, sin alterar ningún byte anterior al bloque de agua. La regla de selección de teselas de BrowEdit deja cero teselas elegibles. Mantener el resto de recursos y comprobar desde las mismas coordenadas y ángulos; el mar y el pozo quedan secos deliberadamente. Si el artefacto desaparece, investigar el camino de renderizado de agua; si persiste, revisar los recursos efectivos, otras geometrías y el comportamiento de cámara/profundidad antes de modificar el mapa nuevamente. Restaurar el GND V4 al terminar. No declarar resuelto el problema ni incorporar esta prueba seca al mapa final; el resultado de cliente real está pendiente.

**Resultado confirmado por el jugador:** con la prueba completamente seca desaparece la lámina azul al acercar la cámara, por lo que el síntoma depende del agua. Para preservar el caso que funciona y separar variables, V5 del puerto conserva el nivel global hundido (1000 y amplitud cero), y reactiva exclusivamente los registros sectoriales originales (161 sectores de mar y uno de pozo; 2.319 y 4 teselas elegibles respectivamente). V5B conserva exactamente esos parámetros salvo el sector del pozo, que permanece seco. Las dos variantes modifican solo el bloque de agua GND, sin cambios de geometría, GAT, RSW, minimapa ni cache. Verificar en cliente real el mar visible, el pozo y el zoom de la plaza; si reaparece, aislar el pozo con V5B, y si no se ve agua en las zonas activas, comprobar si el cliente respeta los parámetros por sector. No asumir que una validación de teselas en el editor demuestra la compatibilidad del renderizador del cliente. V5 sigue siendo una reparación candidata, pendiente de esa prueba.

### 9. Árbol espacial RSW correcto y artefactos dependientes de cámara

Ambas variantes V5 del puerto reprodujeron el efecto azul según zoom y posición, incluso sin agua en el pozo. Se detectó un defecto objetivo en el árbol espacial de los mapas generados: la tercera tripleta de cada nodo RSW contenía la extensión completa `max-min`, en lugar de la semiextensión. Los RSW nativos de Alberta/Hugel y `Rsw::recalculateQuadtree` de BrowEdit usan `range[0]=(max-min)/2` y `range[1]=max-range[0]`. Esto debe verificarse también cuando un mapa aparentemente se muestra bien. Para una raíz de 96×80 celdas, usar X `[-480,479]` y Z `[-400,399]` (dimensiones en unidades del terreno menos uno), división en cuatro hijos en el orden nativo hasta profundidad 5 (1.365 nodos, 65.520 bytes), y recalcular los límites Y de cada hoja con los vértices GND, los cuatro GAT asociados, el agua realmente elegible y los límites de los modelos RSM transformados. Propagar los límites Y de los hijos a sus padres. Las semiextensiones y centros se derivan siempre de los límites finales. Validar finitud, orden de límites, contención, cobertura y tamaño del bloque, preservando las partes no afectadas del RSW. No usar volúmenes Y arbitrarios idénticos en todos los nodos. V6 corrige esta estructura sin cambiar el agua V5 ni la geometría/celdas, pero falta comprobar si elimina el efecto en el cliente real. No atribuir el fallo con certeza al árbol espacial hasta realizar esa comprobación.

Como alternativa explícita, no como solución de agua animada, si el cliente continúa dibujando artefactos con agua dinámica, puede simularse la superficie marina mediante geometría GND normal, referenciando una textura de agua ya existente (`water000.jpg`). Mantener inactivos todos los parámetros dinámicos como en el ensayo seco que funcionó; recortar las alturas sumergidas al nivel anterior del mar, evitar pintar celdas transitables, sincronizar alturas GAT sin cambiar tipos y recalcular el árbol espacial. Comprobar especialmente el borde costero y los muelles: se pierde la animación/transparencia y el pozo de la alternativa permanece seco. La V6B de Greenleaf Harbor usa 2.280 teselas de material marino, y conserva las 17.432 celdas transitables. Validación estática realizada; verificación visual pendiente.

**Validación en cliente (V6):** el jugador probó la variante con el Quadtree RSW corregido y confirmó que funciona. Se considera resuelto el artefacto azul dependiente de la cámara en Greenleaf Harbor con el agua animada de V5 conservada. La variante estática V6B queda descartada para el mapa aprobado. El GND de V6 es el mismo que el de V5, y el GAT no cambia: la reparación efectiva está en la reconstrucción del árbol espacial RSW. Adoptar la comprobación de semiextensiones, centros, límites y jerarquía del árbol como requisito de validación para futuras exportaciones, especialmente en mapas con agua. No generalizar a otros fallos de renderizado sin reproducirlos.
