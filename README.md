# HikariRO BrowEdit Mod

Versión personalizada de [BrowEdit3](https://github.com/Borf/BrowEdit3) para crear mapas de HikariRO.

## Documentación técnica

Consulta [docs/](docs/README.md) para los criterios de generación de mapas originales, acabados de terreno, agua y lava, colisiones de modelos, pruebas de regresión y mejoras pendientes. Se distinguen las técnicas probadas externamente de las funciones ya integradas en el editor.

**Motor híbrido local en main (v3.711):** consulta el [motor contextual C++/Python](docs/map-generation/hybrid-engine.md), incluidos los resultados de microbenchmarks y los límites actuales. Python se incluye en ambos ZIP; no requiere servicios externos. La rama experimental se conserva como referencia.

## Generador procedural

Esta versión añade una plantilla **Procedural** en `File > New` con:

- perfiles de dungeon, field y pueblo;
- semilla reproducible;
- selección de texturas desde un mapa de referencia;
- generación automática de terreno, paredes y GAT;
- rutas conectadas y zonas bloqueadas coherentes.
- habitaciones separadas y totalmente conectadas;
- caminos alternativos, separación y altura de pared configurables;
- UV de suelo y pared tomados del tipo de superficie correcto.
- selector visual con miniaturas y búsqueda para las texturas de suelo y pared.
- plano de agua desactivado por defecto para evitar solapamientos con el suelo.
- tercera textura visual para crear un borde superior de roca alrededor de las galerías, sin cubrir el mapa completo.
- semilla aleatoria nueva en cada creación, con opción de fijarla para reproducir un diseño.
- refresco completo del renderizador y ocultación inicial de celdas vacías para mostrar únicamente el terreno generado.

La compilación se genera automáticamente desde BrowEdit3 v3.639 aplicando los parches de `patches/`.

El ejecutable compilado se publica como artefacto **HikariRO-BrowEdit-Mod** en GitHub Actions.

El ejecutable incluye la versión en su propio nombre y en `BUILD_INFO.txt` para
evitar confundirlo con instalaciones anteriores de BrowEdit3.

## Remake current map

`File > Remake current map...` crea un mapa nuevo usando el mapa abierto como
plantilla completa. Reorganiza bloques de terreno junto con su GAT y traslada
los objetos contenidos en cada bloque. Conserva las texturas, UV, modelos,
iluminación y agua del original. La semilla permite repetir el resultado y el
mapa fuente nunca se sobrescribe.

Desde v3.650, la selección del nuevo diseño compara primero los bordes de los
bloques y solo valida la conectividad de los mejores candidatos. Esto evita que
la interfaz quede bloqueada durante cientos de análisis completos. El quadtree
se recalcula al guardar el resultado, no durante su previsualización.

Desde v3.651, la selección también compara las alturas GND y la presencia de
superficie a ambos lados de cada unión. El control `Remake strength` permite
limitar el porcentaje de bloques desplazados; el valor inicial del 30 % conserva
gran parte de la estructura original y reduce paredes y desniveles incompatibles.

Desde v3.652, las uniones modificadas se reparan después de reorganizar el mapa:
los caminos compatibles comparten exactamente la misma altura GND/GAT, se
elimina la pared que los separaba y las salidas incompatibles se cierran con
pared y colisión. Las uniones originales que no se desplazan no se modifican.

Desde v3.653, una unión con suelo y GAT transitables en ambos lados siempre se
conserva, aunque exista una diferencia de altura, creando una transición en vez
de cerrarla. La búsqueda evalúa 256 distribuciones de bordes y comprueba la
conectividad completa de las 8 mejores.

Desde v3.654, cuando dos bloques afectados no tienen ninguna unión directa pero
sus aperturas están separadas por un máximo de 8 celdas, se crea una transición
corta de dos celdas de anchura. La transición interpola el terreno, conserva una
textura de suelo válida, elimina las paredes interiores y abre el GAT necesario.

Desde v3.655, `Remake strength` se calcula únicamente sobre bloques que contienen
una cantidad significativa de terreno visible. Los bloques negros o casi vacíos
no se seleccionan para el intercambio, por lo que el resultado siempre modifica
zonas construidas del mapa y no una porción invisible del rectángulo exterior.

Desde v3.656, todos los bloques con terreno visible participan en la
reconstrucción y `Remake strength` controla cuántas posiciones anteriormente
vacías se incorporan al nuevo trazado. De este modo también cambia la silueta
general del mapa y se evita generar una copia apenas modificada del original.

Desde v3.657, los bloques trasladados se normalizan a una altura común antes de
reparar sus uniones. El mismo desplazamiento vertical se aplica al terreno GND,
las colisiones GAT y los objetos RSW, evitando fragmentos suspendidos, raíles
enterrados y desniveles heredados de la posición original.

Desde v3.658, la distribución deja de ser una permutación aleatoria simple. El
mapa se ensambla progresivamente comparando los bordes de cada fragmento: suelo,
GAT transitable, paredes y alturas. Se generan 256 trazados compatibles y se
evalúa la conectividad de los 32 mejores antes de elegir el resultado final.

Desde v3.659, la interfaz dispone de localización centralizada, arranca en
castellano de forma predeterminada y permite cambiar entre `Español` y `English`
desde Configuración. La elección queda guardada en `config.json`; nombres de
archivos, mapas, texturas y modelos no se traducen.

Desde v3.660, el resultado se valida por regiones transitables después de
ensamblar y reparar los fragmentos. Las zonas útiles que hayan quedado aisladas
se conectan con transiciones de tres celdas GAT: se crea al mismo tiempo el
suelo GND, se interpolan las alturas, se abren las paredes interiores y se
sincroniza la colisión. La creación se cancela si no es posible obtener un
trazado conectado, evitando guardar remakes con sectores inaccesibles.

Desde v3.661, la conectividad exige que cada celda tenga simultáneamente GAT
transitable y superficie GND visible; de este modo los huecos negros ya no
pueden contar como caminos. Las transiciones automáticas son más anchas. La
ventana inicial de Configuración tiene un tamaño mínimo práctico, recupera el
foco al cerrar los selectores de carpetas/GRF y no se muestran paneles de
edición antes de abrir o crear un mapa.

Desde v3.662, una fase conservadora cierra únicamente huecos de una celda
rodeados por al menos tres superficies visibles, redondeando bordes de bloques
sin rellenar fosos o salas grandes. La búsqueda de conexiones penaliza además
las diferencias de altura para preferir galerías próximas y pendientes suaves.
La ventana de remake explica la semilla de generación y permite obtener otra
semilla mediante un botón dedicado.

Desde v3.663, los bloques con terreno se colocan una única vez dentro de una
huella nueva, compacta, contigua e irregular. Los bloques vacíos ocupan el resto
mediante una permutación completa, eliminando restos del trazado original y
evitando habitaciones duplicadas. La intensidad controla la variación del
crecimiento de la nueva silueta. El historial de cambios permanece cerrado al
iniciar y puede abrirse manualmente desde el menú.

Desde v3.664, las vistas de mapa y sus framebuffer validan el área disponible
antes de redimensionarse o renderizarse. Esto evita enviar dimensiones negativas
a `glTexImage2D` y `glViewport` durante la restauración del diseño de ventanas,
eliminando los errores `GL_INVALID_VALUE` al abrir mapas en paneles pequeños.

Desde v3.665, el remake incorpora una fase final orientada a mapas jugables:
elimina restos de bloques descartados y del borde no cubierto, rellena cavidades
interiores compactas conservando textura y suavizando alturas, descarta objetos
que quedarían flotando en fragmentos eliminados y garantiza una única región
GAT accesible. Los grandes vacíos conectados con el exterior se conservan como
límites naturales de la dungeon.

Desde v3.666, el generador evalúa 512 distribuciones completas, coloca los
bloques más densos en el interior de la nueva silueta y penaliza huecos negros
encerrados, trazados fragmentados y resultados visualmente peores que el mapa
original. Si ningún candidato alcanza el umbral, cancela y elimina los archivos
temporales. El panel `Editar alturas` permanece cerrado al cargar un mapa y se
abre únicamente al seleccionar expresamente el modo de alturas.

Desde v3.667, ningún bloque que contenga suelo visible se descarta como vacío:
esto conserva pasillos estrechos, raíles y puentes que antes podían quedar
cortados. La selección del resultado penaliza también las islas independientes
de suelo y bloquea cualquier celda GAT transitable situada sobre terreno negro.
Si el nombre de salida ya existe, el programa permite sobrescribirlo mediante
una confirmación explícita; conserva temporalmente los archivos RSW, GND y GAT
anteriores y los restaura automáticamente si la generación no termina bien.

Desde v3.668, el remake deja de recolocar cuadrados independientes. Primero
detecta regiones de terreno unidas por superficies anchas y desplaza cada sala,
plataforma o conjunto estructural como una sola unidad. Las alturas relativas y
las paredes internas de cada región se conservan; solamente se reconstruyen las
conexiones estrechas entre regiones. Si las regiones no caben sin solaparse, la
generación se cancela y el mapa anterior permanece intacto.

Desde v3.669, la detección de regiones ajusta automáticamente su umbral para
mapas que inicialmente forman una única superficie conectada. Si el empaquetado
completo no encuentra una distribución válida, usa una reconstrucción
conservadora moviendo una región completa a terreno vacío. La ventana informa
del resultado o del motivo del fallo y limpia también los archivos auxiliares
`.rsw.extra.json` cuando una operación se cancela.

## Descargas verificadas

Las versiones para Windows se publican en **GitHub Releases** como un ZIP
estable acompañado de su suma `SHA-256`. El artefacto de GitHub Actions se
mantiene como resultado técnico de la compilación; para el uso normal se
recomienda descargar siempre la versión publicada en Releases.

Desde v3.670, los mapas densos que no contienen un espacio vacío suficientemente
grande para trasladar una región completa utilizan una reconstrucción mínima de
respaldo. Se intercambian dos fragmentos de terreno con densidad compatible y
el resultado pasa por las mismas reparaciones de uniones y validaciones de
conectividad antes de aceptarse. Así se evita cancelar o duplicar el mapa cuando
el empaquetado por regiones no dispone de espacio libre.

Desde v3.671, el intercambio de fragmentos de emergencia queda eliminado porque
podía producir cortes rectos en mapas densos. En estos casos se amplía únicamente
el mapa de salida con un borde bloqueado y alineado al tamaño de fragmento. Ese
espacio permite recolocar regiones completas conservando su geometría interna,
paredes, alturas, objetos y rutas; el mapa fuente mantiene sus dimensiones.

Desde v3.672, los mapas densos conservan conjuntos mayores: las regiones pequeñas
se fusionan con el vecino con el que compartían la conexión más fuerte en el mapa
original y se limita el ensamblaje a ocho conjuntos. La salida dispone de tres
bloques de margen por lado y se descarta si no conserva al menos el 92 % de la
componente transitable original antes de reparar conexiones. Esto evita aceptar
reconstrucciones fragmentadas con paredes, raíles o caminos abiertos al vacío.


## Validador de mapas (v3.673)

Con un mapa abierto, pulsa **Validar mapa...** en la barra superior. El análisis
es de solo lectura y funciona con mapas manuales, procedurales y remodelados.
Comprueba las rejillas GND/GAT, referencias de baldosas, texturas y lightmaps,
alturas no finitas, tipos GAT, regiones transitables, huecos, paredes con
colisión sospechosa y recursos de modelos/texturas en las fuentes cargadas.
Muestra estadísticas, categorías de error y aviso, coordenadas de ejemplo
(en la rejilla GAT del editor), y permite copiar el informe.

La conectividad usa los tipos transitables de rAthena (0, 2, 3, 4 y 6) y excluye
la última fila/columna reservada por el servidor. Se calcula sobre suelo GND
visible, por lo que un puente hecho con modelos puede aparecer como aviso.
Las alturas, paredes y orígenes de modelos se evalúan heurísticamente: no se
reparan automáticamente ni se consideran errores definitivos. El análisis es
una instantánea de los componentes cargados, no una auditoría binaria de
archivos ni una prueba de navegación dentro del juego.

El núcleo de navegación tiene pruebas C++ independientes ejecutadas antes de
la compilación de Windows. La capa de validación se añade después del parche
histórico para mantener intactos los generadores existentes.


## Remodelacion estructural (v3.674)

La intensidad exige una diferencia real entre regiones, ponderada por la
superficie visible. Traslaciones globales y permutaciones de bloques vacios no
cuentan; el umbral varia del 14 al 35 %. Se elimina el respaldo que solo movia
una region pequena. El ensamblaje explora ordenes y posiciones reproducibles
con la semilla, compara aperturas GAT enfrentadas y descarta candidatos
duplicados. La conectividad previa a reparaciones se ajusta a la intensidad;
se conserva la validacion de conectividad final y se exige retener al menos
el 90 % del numero original de celdas tipo 0 sobre suelo visible.

Los margenes se alinean sin descartar los restos de dimensiones no multiples
del bloque. Se conservan las alturas originales de las regiones; solo las
uniones nuevas se reparan. Se protege el nombre del mapa fuente. Si no hay
una distribucion suficientemente distinta y viable, se cancela y se restaura
la salida anterior. No se garantiza una reconstruccion para todas las semillas.
Las pruebas de diversidad y aperturas se ejecutan antes de compilar Windows.


## Proteccion de estructuras y validacion final (v3.675)

La deteccion de regiones utiliza continuidad geometrica del suelo y protege
uniones atravesadas por las huellas de modelos largos que tengan su geometria
renderizada disponible (por ejemplo, piezas de puentes, vias y edificios).
El empaquetado exige contacto real de suelo y aperturas compatibles para
anexar regiones transitables; ya no acepta el mero contacto entre bloques.
Sigue siendo una aproximacion por regiones sobre una rejilla: no identifica
semanticamente todos los modelos ni garantiza reconstruir una red ferroviaria.

Las conexiones automaticas se limitan a 12 celdas GAT y a un desnivel local
acotado. No se rellenan grandes cavidades encerradas; se evita aplanar el
suelo existente durante las conexiones. Se corrige el desfase de una celda
en la asignacion de modelos y se invalida su cache de transformacion.
Al terminar se oculta el panel de alturas.

Antes de presentar el mapa se reutiliza el validador para comprobar errores,
desniveles y navegacion con los tipos de rAthena. La superficie no puede perder
mas del 3 %, crear nuevas islas visibles grandes o reducir significativamente
la proporcion de su componente principal. Se exige conservar el 95 % de
las celdas transitables visibles y no aumentar las regiones separadas ni las
celdas sobre vacio respecto del original. Si no se alcanza la calidad exigida,
se cancela y se restaura la salida anterior. No se promete generar un mapa
para cualquier semilla o referencia. Pruebas independientes cubren los
criterios de superficie, conectividad y uniones locales.


## Busqueda acotada y regiones equilibradas (v3.676)

Corrige la sobreagrupacion de v3.675. Las huellas de modelos alargados siguen
siendo uniones obligatorias; las de modelos anchos son evidencia ponderada,
no una union incondicional. Las uniones flexibles no pueden formar regiones
mayores al 45 % del suelo visible. Se informa inmediatamente si las uniones
obligatorias impiden alcanzar la diferencia requerida. La busqueda acepta
aperturas desplazadas hasta cuatro celdas GAT como candidatas, sin eliminar
la validacion final de v3.675.

Las comparaciones de bordes se reutilizan; la exploracion tiene un maximo
de 96 intentos, 24 candidatos y tres millones de operaciones de colocacion,
con una comprobacion de plazo de cuatro segundos durante esa fase. La
reparacion local busca vecinos mediante un indice espacial y se limita a
24 conexiones. El plazo no incluye carga, guardado, validacion ni renderizado:
el proceso sigue siendo sincrono y no se garantiza una duracion total fija.
Si no encuentra una solucion, conserva el mapa anterior. Las pruebas cubren
el particionado, el limite de trabajo y la compatibilidad de aperturas.


## Cruces reales de modelos y modo adaptable (v3.678)

En vez de proteger todo el rectangulo envolvente de un modelo, se intersectan
sus triangulos proyectados con los bordes de la rejilla. El modo estricto
continua siendo el predeterminado. La opcion "Adaptar vias y decoracion"
permite tratar como flexibles las uniones de modelos largos sobre terreno
sin huecos ni desniveles fuertes; las uniones de posibles puentes siguen
siendo obligatorias. Se penaliza separar los modelos flexibles al ordenar los
candidatos. Se mantienen los requisitos de diversidad y validacion final.
El modo adaptable no reconstruye automaticamente redes ferroviarias: es
necesario revisar visualmente sus uniones y puede seguir sin encontrar una
solucion. No se modifican los archivos del mapa original.


## v3.679: reintentos de reparacion y carpeta fija

El generador prueba hasta seis candidatos elegibles con restauracion de las
alturas y referencias GND/GAT entre intentos. Se comprueba superficie y
navegacion antes de trasladar objetos, y se conserva la validacion final.
Las conexiones locales pueden unir dos regiones secundarias, no solo unir
cada region directamente a la principal. No se amplian los limites de
distancia ni desnivel de los corredores. Los intentos se acotan entre
candidatos; no constituyen una garantia de tiempo total ni de exito.

El ZIP completo contiene HRO_BrowEdit/HRO_BrowEdit.exe, con carpeta y
ejecutable estables. El ZIP terminado en -update.zip contiene solamente
el ejecutable y BUILD_INFO.txt. Extraerlo en la carpeta padre de HRO_BrowEdit
y sustituir los archivos. No contiene config.json ni imgui.ini. El layout
inicial se copia desde imgui.default.ini solo si no existe imgui.ini.
Para migrar desde versiones anteriores, copiar config.json e imgui.ini a
HRO_BrowEdit una sola vez. Cerrar el editor antes de actualizar.


## v3.680: conservar la topologia GAT del original

La reparacion ya no exige que todos los suelos visibles pertenezcan a una
sola region. Se compara la conectividad GAT real con la del original,
incluidos los tipos transitables de rAthena y celdas sobre puentes de
modelos. Se protegen las uniones originales sobre huecos incluso si no
hay cache de modelos. Se conservan las celdas GAT preexistentes sobre
huecos, sin permitir que aumente su cantidad. Se evita cerrar una celda
transitable solo porque la enfrentada este bloqueada. No se eliminan
automaticamente pequenas regiones preexistentes.

El resultado debe conservar al menos el 95 % de la navegacion original
y de su componente principal, sin aumentar las regiones GAT de cuatro
o mas celdas. Se conserva la validacion de superficie y desniveles.
La comprobacion usa conteos y no identifica semanticamente cada puente;
no garantiza que toda semilla produzca una remodelacion.


## v3.681: terreno negro y conexiones locales

Se distingue BLACK.BMP de suelo real, sin borrar pasos GAT existentes
sobre fondo negro. La muestra derivada de ein_dun02 del repositorio cliente
comprueba las 9.236 celdas negras, las 13.354 celdas GND significativas y
las 24.971 celdas GAT transitables de una sola region. Las 599 celdas GAT
del borde reservado no se introducen como rutas al ampliar el mapa.
Los bloques con objetos se conservan aunque el suelo sea negro.

Los candidatos elegibles se ordenan por conectividad antes de repararlos.
Se eliminan los corredores que aplanaban franjas y se sustituye la
reparacion global por una busqueda local sobre suelo no negro,
a una distancia acotada de una union nueva, sin abrir paredes originales
ni crear suelo sobre huecos. El diagnostico muestra la mejor conectividad
reparada y el numero de regiones grandes. La prueba real verifica mascaras
derivadas, no ejecuta la remodelacion completa con modelos ni renderizado.
Se mantiene la instalacion fija HRO_BrowEdit y el paquete update.


## v3.682: remodelacion progresiva

La busqueda comienza desde la distribucion original y traslada o intercambia grupos rigidos sin romper las uniones protegidas. Cada movimiento debe conservar la topologia GAT, simulando el cierre de uniones nuevas incompatibles. Los movimientos rechazados no alteran el candidato. Se permite una diferencia menor que la solicitada hasta el minimo de intensidad 10, nunca una copia ni una relajacion de la validacion de navegacion. La busqueda por macro-regiones sigue disponible y los candidatos pasan las comprobaciones GND/GAT y RSW existentes antes de publicar archivos. La busqueda progresiva tiene presupuesto y limite temporal propios; el diagnostico de fallo incluye movimientos seguros y diferencia alcanzada.

La prueba automatica utiliza rejillas sinteticas y la mascara GAT de ein_dun02; no sustituye una prueba completa en Windows con los modelos y alturas originales. Se conserva el paquete update dentro de HRO_BrowEdit.


## v3.683: acumulacion de movimientos y modo conservador

La v3.682 podia encontrar movimientos seguros (7% en la prueba de ein_dun02) y descartarlos antes de la validacion real por exigir 14%. La nueva busqueda conserva el mejor estado entre rondas, permite avances de masa exacta inferiores a un punto porcentual y dispone de 2400 propuestas y un limite temporal de 8 segundos. El modo conservador es visible y se puede desactivar; permite probar candidatos con al menos 5% de diferencia real. No cambia ninguna regla de conectividad, superficie, desniveles o modelos. El cuadro muestra la diferencia real de la ultima remodelacion completada en la sesion. No se guarda una copia sin cambios. Las pruebas incluyen rechazo en modo estricto, aceptacion conservadora y una comprobacion no vacia sobre la mascara GAT de la mina; esta ultima no reproduce las alturas y modelos RSW originales.


## v3.684: comprobacion de suelo antes de reconstruir

En la prueba de v3.683 cuatro de seis candidatos superaron la reparacion de conexiones pero fallaron en calidad. La busqueda progresiva comprueba ahora tambien la mascara GND visible permutada, con la misma regla de superficie que la validacion final. Se conservan candidatos intermedios de distinta intensidad (hasta ocho), y se permiten hasta doce intentos de reparacion dentro del limite temporal existente. El mensaje de error separa los motivos de rechazo por suelo, pasos, topologia, suelo transitable, vacio y desniveles, y cuenta los rechazos de suelo durante la busqueda. Los umbrales de validacion se mantienen. La prueba incluye un caso de suelo fragmentado con igual superficie total y la mascara visible de ein_dun02 con relleno. No equivale a una prueba de la geometria y modelos originales en Windows.


## v3.685: limpieza visual de uniones y fragmentos aislados

La v3.684 llego a generar ein_dun02, pero la captura muestra piezas separadas y paredes artificiales. Las uniones nuevas no crean caras de pared entre dos celdas negras/vacias ni sobre una diferencia de altura despreciable. Se reutiliza la textura local de pared cuando es visible; las uniones originales y las reglas de colision GAT no cambian. La comprobacion de superficie rechaza un aumento del numero de componentes visibles o de la masa de suelo fuera del componente mayor, incluso para islas por debajo del umbral anterior de 16 celdas. Se conservan las islas originales en el conteo. No se eliminan modelos RSW automaticamente y la comprobacion no garantiza ausencia de piezas de modelo aisladas ni de defectos visuales. Se incluyen pruebas de caras nuevas y una isla de una sola celda.


## v3.686: fondo negro de mapas completamente revestidos

La captura de v3.685 muestra huecos transparentes al desplazar bloques entre BLACK.BMP y el relleno sin textura. Se restaura exclusivamente el fondo negro de mapas originales con todas las caras superiores revestidas y al menos 10% de BLACK.BMP. Dentro del rectangulo de terreno/estructuras existente, se reutiliza una baldosa negra de la copia en celdas sin cara superior que no tengan ninguna celda GAT transitable. No se modifican alturas, caras laterales, GAT, modelos ni el mapa original. Los mapas con huecos reales en origen no se rellenan. Se conserva la validacion final y se informa el numero de celdas de fondo restauradas. Esta mejora no cambia la intensidad ni garantiza que todos los bordes y modelos tengan una apariencia natural. Pruebas: deteccion de estilo, hueco interior, puente y relleno exterior intactos.


## v3.687: profundidad y uniones del fondo negro

El GND original de ein_dun02 (blob 3cce8b71fd793bfced4308d55eacaf93a99d86c7) tiene 22500 celdas, todas con cara superior, y 9236 con BLACK.BMP. El fondo no es plano: 4600 celdas negras planas a -85, 1807 a 80 y 922 a -40. La nueva restauracion utiliza la mediana de las alturas negras del perimetro original para las celdas de relleno nuevas y bloqueadas que no tienen paredes. Cierra ademas las caras verticales ausentes entre dos celdas negras bloqueadas cuando existe una diferencia de altura en una union nueva o restaurada. No modifica alturas existentes, GAT, paredes originales ni modelos. La comprobacion de calidad final se mantiene; el resumen indica cuantas uniones negras se han cerrado. Es una correccion geometrica del fondo, no un algoritmo de remodelacion profunda, y no garantiza que todos los huecos visibles sean de esta causa. Incluye pruebas unitarias para alturas, paredes y proteccion de pasos.


## v3.688: exportar minimapa BMP y plano tecnico

Archivo > Generar minimapa BMP crea un BMP indexado de 8 bits, 256 colores, BI_RGB sin compresion. Resoluciones 128, 256 y 512 (predeterminada), relacion de aspecto conservada con margen magenta, suelo transitable gris 25 y bloqueado gris 153, agua azul opcional y marcadores rojos manuales en coordenadas GAT. La ultima fila y columna reservadas no se muestran como transitables. Archivo > Exportar plano tecnico crea un BMP de resolucion GAT nativa, una celda por pixel, paleta exacta de tipos 0 blanco, 1 negro, 2 gris, 3 azul, 4 amarillo, 5 morado, 6 verde y naranja para desconocido; incluye la fila y columna reservadas. Eje Y invertido al mostrar, filas BMP almacenadas de abajo hacia arriba. No contiene alturas, modelos, texturas o scripts. El nombre por defecto es nombre.bmp o nombre_plan.bmp; se puede escribir una ruta a una carpeta existente y confirmar reemplazo explicito. No modifica mapas ni instala archivos automaticamente en el cliente. La importacion de planos y los estilos visuales de campo/ciudad son fases futuras. Se conserva el exportador anterior de BrowEdit. Pruebas binarias de cabecera, paleta, padding de filas, orientacion y mapa real ein_dun02.


## v3.689: Nuevo desde minimapa

Archivo > Nuevo desde minimapa funciona sin abrir previamente otro mapa. Carga BMP, PNG o JPG local, clasifica minimapa oscuro, plano de suelo claro o paleta tecnica GAT, muestra una previsualizacion y el numero de regiones. Permite indicar dimensiones GND, umbral y altura de pared, y seleccionar texturas disponibles en los GRF/directorios. Crea un mapa nuevo en memoria con terreno, paredes y colisiones GAT, sin sobrescribir archivos. Requiere una unica region transitable y cero colores desconocidos en modo tecnico. Guardar con el editor. No interpreta automaticamente planos artisticos, no crea modelos, portales, agua fisica ni desniveles complejos; los tipos GAT se conservan en el plano tecnico a escala nativa salvo el borde reservado. El menu Archivo conserva visibles sus acciones dependientes del mapa, deshabilitadas si no hay mapa abierto. La reconstruccion conservadora se mantiene independiente.


## v3.690: selector de archivos de Windows

Nuevo desde minimapa dispone de Examinar con dialogo nativo Unicode y carga automatica tras seleccionar BMP/PNG/JPG. Se mantiene la ruta manual y el boton Cargar imagen; admite rutas copiadas entre comillas. Se separan errores de archivo vacio, tamano, formato, WebP no admitido, lectura y decodificacion. Si la carga falla, se invalida la imagen anterior para no generar accidentalmente otro mapa. Cancelar el dialogo no cambia la seleccion. Los exportadores BMP y plano tecnico tambien disponen de Examinar, con seleccion de destino y confirmacion explicita antes de sobrescribir. Los dialogos no cambian el directorio de trabajo. No se modifica la remodelacion conservadora ni se incorpora un decodificador WebP.


## v3.691: importacion directa de WebP

Nuevo desde minimapa admite WebP estatico ademas de BMP, PNG y JPG. Se usa libwebp 1.6.0, fijado al commit 4fa21912338357f89e4fd51cf2368325b59e9bd9, compilado como biblioteca estatica de decodificacion en Windows (/MT). No requiere instalar codecs ni DLL adicionales. Se incluyen LICENSE y PATENTS en ambos paquetes. Se mantienen los limites de 32 MB y 4096 pixeles por lado, se comprueban dimensiones antes de decodificar y las zonas transparentes se tratan como bloqueadas igual que en PNG. WebP animado se rechaza con un mensaje claro. Prueba de imagen real lossless con RGBA, orientacion, transparencia y datos invalidos. El cambio no interpreta artisticamente un plano complejo ni altera el algoritmo de remodelacion conservadora.


## v3.692: planos ilustrados asistidos y nuevo diseno de dungeon

La importacion sugiere suelo claro para imagenes predominantemente claras. El modo Ilustrado clasifica por muestras RGB de suelo, acantilado, agua, arbol, edificio y escalera, con una paleta aproximada de nieve y muestras adicionales mediante clic en la imagen original. Se muestran original y plano interpretado lado a lado. El pincel permite corregir celdas y eliminar explicitamente regiones de hasta 16 celdas. Se mantiene la exigencia de una region transitable conectada y no se abren pasos automaticamente. Las clases son anotaciones; solo suelo/escalera se construyen como piso plano transitable; no hay modelos, agua fisica ni escaleras 3D automaticas. No es segmentacion semantica. El nuevo menu Nuevo diseno de dungeon genera una distribucion independiente de salas y pasillos con semilla, conectividad por arbol de expansion y conexiones adicionales. Utiliza las texturas dominantes de suelo/pared del mapa activo cuando existe; no copia geometria ni modelos. Mide la diferencia de mascaras transitables normalizadas (diferencia simetrica/union), y exige 35% frente a la referencia activa. No equivale aun a reconstruccion arquitectonica 3D completa. Se renombra el antiguo reconstructor a Remodelacion conservadora, sin modificarlo. Pruebas de roles, correccion, limpieza, determinismo y conectividad de nuevas distribuciones.


## Seguridad de las descargas

Se ha comunicado un bloqueo de Chrome para v3.692. Consulta [Seguridad de las descargas](SECURITY.md) antes de utilizar el archivo bloqueado. Las futuras publicaciones exigen una comprobacion de integridad y un analisis ClamAV satisfactorio. El informe y los hashes se conservan; las versiones existentes no se reemplazan automaticamente. La firma digital sigue pendiente.


## v3.693: generar mapa nuevo desde abierto

El menu Generar mapa nuevo desde abierto requiere una referencia activa y usa una nueva distribucion irregular de salas (particion espacial aleatoria y corredores), sin trasladar fragmentos. Selecciona entre 16 candidatos reproducibles por semilla. Diferencia de mascara transitable minima configurable 55-80% (65% inicial), cobertura transitable dentro de 15 puntos porcentuales respecto a la referencia, una region conectada. La diferencia es geometrica de mascara, no una medida completa del grafo de recorridos. Reutiliza hasta cuatro materiales predominantes de suelo y pared, el fondo negro si existe, la iluminacion global/niebla y una altura representativa de paredes. No copia modelos, luces locales, puentes ni relieve complejo; no es todavia un mapa terminado de estilo equivalente. La remodelacion conservadora permanece separada. Importacion: sugerencia de modo ilustrado para imagenes coloreadas, votacion local por celda y reparacion opcional de cortes cortos entre regiones (maximo 64 celdas, no atraviesa clases detectadas de agua, arbol, edificio). Puede abrir acantilados, requiere revision; no interpreta semanticamente edificios ni niveles. Los ZIP e informes de la nueva version se publican juntos solo tras superar los controles de seguridad existentes; el ZIP v3.692 bloqueado no se modifica.


## v3.694: ambientacion inicial del mapa nuevo

Generar mapa nuevo desde abierto conserva la geometria independiente de v3.693 y puede reutilizar modelos pequenos no animados del mapa visible, con dimensiones conocidas, apoyados en suelo; se conservan escala y rotacion, no coordenadas. Se reservan colisiones GAT con anillo transitable, presupuesto maximo de 4% de superficie y comprobacion final de conectividad y diferencia. Si la comprobacion falla se omiten los modelos. Los modelos grandes, alargados, suspendidos o de tamano no comprobado se excluyen. Se generan luces puntuales en la nueva distribucion; usan muestras de luces originales o color extraido de lightmaps existentes (fallback neutro calido). Lightmaps iniciales de iluminacion radial con oclusion horizontal de paredes, sin sombras 3D de objetos ni bake completo; se pueden recalcular en el editor. Controles de densidad y activacion independientes. No genera aun vias, puentes, relieve, edificios ni ambientacion semantica de imagenes. Los ZIP e informes se publican juntos despues de los controles existentes. Pruebas del anillo de colision, presupuesto, conectividad y campo de luz.


## v3.695: cavernas, relieve e iluminacion

Se retira del menu Archivo la remodelacion conservadora. El parche historico y las pruebas compartidas se conservan para no romper la compilacion ni la validacion; no se ofrece su accion. Generar mapa nuevo desde abierto incorpora cavernas redondeadas asimetricas, pasillos con varios tramos, relieve suave determinista con esquinas GND compartidas y alturas GAT interpoladas, y controles de relieve y brillo de lightmaps. Los modelos pequenos se colocan en zonas de pendiente limitada y se ajustan junto con las luces al terreno generado; se mantiene comprobacion de conectividad y cobertura. No se generan puentes, vias ni grandes estructuras, ni se promete igualdad visual con una mina original. No cambia la importacion de imagenes. Pruebas de conectividad, determinismo, continuidad y altura de GAT. Los paquetes y sus informes siguen publicandose juntos tras el control de seguridad.


## v3.696: terreno visible independiente del GAT

El generador organico usa corredores de anchura variable y conexiones adicionales, prioriza cobertura cercana a referencia (tolerancia 6 puntos porcentuales) sin rebajar la diferencia minima. Las laderas rocosas se crean con vertices GND compartidos y texturas extraidas de superficies no transitables del mapa abierto, sin copiar su geometria. El GAT no abre las laderas; sus alturas siguen el GND. Anchura y altura configurables; el modo de paredes rectas sigue disponible para otras ambientaciones. Se iluminan las laderas mediante muestras de luz cercanas, sin iluminar el fondo negro. La prueba usa la mascara real de ein_dun02 ya incluida en tests/fixtures. No genera aun vias ni puentes, ni modifica el importador de imagen. Los ZIP e informes mantienen la publicacion conjunta tras controles de seguridad.


## v3.697: materiales por funcion y tramos lineales experimentales

Las laderas priorizan una textura observada en superficies bloqueadas inclinadas y continuas de referencia, con seleccion manual entre texturas y fallback a la mas frecuente si no hay muestras suficientes. La clasificacion geometrica es heuristica, no semantica. Se desactiva por defecto la mezcla aleatoria de materiales secundarios en el generador de mapa nuevo. Las laderas tienen detalle de relieve continuo, sin cambiar alturas de suelo transitable. La biblioteca de estructuras lineales admite modelos estaticos bajos, alargados, alineados a ejes, de dimensiones conocidas y sobre GAT transitable original. Los nombres de via solo sugieren un candidato; se puede seleccionar otro o ninguno. Se colocan tiras de 3-4 copias con cajas contiguas en suelo despejado y casi plano, sin modificar GAT, con exclusion de decoracion superpuesta. No se garantiza continuidad visual de la malla, no se crean curvas, cruces, puentes o vias elevadas; la cantidad puede ser cero si no hay modelos o zonas compatibles. La distribucion y el importador no cambian. Pruebas de seleccion de materiales, limites de huella, no modificacion GAT y continuidad de laderas. Se conserva la publicacion conjunta de ZIP e informes de seguridad.


## v3.698: conjuntos locales de modelos

Extrae conjuntos de 3-10 modelos estaticos cercanos, apoyados en terreno de referencia aproximadamente nivelado, con dimensiones medidas y caja de conjunto de hasta 75 unidades por eje. Admite estructuras medianas hasta 55 unidades horizontales por eje y 100 de altura. Conserva posiciones relativas, escalas y rotaciones del conjunto, no su posicion absoluta ni la geometria original. Solo se coloca un conjunto cuando cabe en una zona transitable nivelada, con un anillo de paso y sin solapar las tiras lineales. Reserva conservadora de la caja GAT completa, con presupuesto combinado del 8% y verificacion de conectividad/diferencia. Si falla la validacion se omiten los conjuntos; los objetos individuales no pueden invalidar los conjuntos ya aceptados. La deteccion por proximidad no es semantica y puede encontrar cero conjuntos adecuados. Los modelos bajos alargados ya no se colocan como accesorios bloqueantes aleatorios. Contador de conjuntos detectados en el dialogo y diagnostico de conjuntos/tiras/modelos colocados en consola. No genera puentes, curvas ferroviarias o cruces ni modifica la importacion de imagen. Publicacion conjunta de ZIP e informes de seguridad sin cambios.


## v3.699: vias originales y diagnostico de generacion

Auditoria de data/ein_dun02.rsw del cliente (blob a3d0a9e50463f6ef13e3ea4c5dba0b3302cd26cb): 1445 modelos, 156 luces y 13 sonidos; 497 instancias de tres nombres ferroviarios. Se reconocen nombres CP949, Latin-1 expandido a UTF-8 y Unicode; se preserva el nombre original al cargar. La seleccion automatica exige un modelo recto identificado y evidencia de separacion repetida en el origen, misma escala y orientacion. Se reutilizan ambas orientaciones existentes cuando son compatibles, sin inventar giros; se prueban tramos de 2-6 piezas, con huella despejada y terreno casi nivelado. No se garantiza una red conectada, curvas, cruces ni puentes. Se priorizan conjuntos con soportes reconocidos y se admite una huella mayor, sin eliminar los limites de colision ni conectividad. El informe de generacion muestra candidatos, conjuntos, tramos, piezas, modelos y luces realmente colocados; puede copiarse desde el dialogo. No se modifica la distribucion, el importador ni las publicaciones de seguridad. Las pruebas nuevas verifican nombres y separacion con muestras sinteticas representativas, no mallas RSM reales.


## v3.700: densidad y estructura de referencia

Busca tiras rectas largas (hasta 18 piezas) en centros GAT, con huella medida y suelo libre nivelado, antes de intentar tramos cortos. No crea curvas, cruces ni puentes suspendidos. Los conjuntos admiten hasta 18 piezas y se priorizan estructuras. Los accesorios individuales usan sus cajas medidas y desplazamientos de pivote; solo son transitables si toda su huella era GAT 0 en origen. El objetivo de accesorios y luces depende de la densidad por celda transitable de referencia (limites de 1200 accesorios y 180 luces), no de una cantidad fija por mapa. Se mantiene el presupuesto de bloqueo del 8%, el anillo de paso y la validacion final de conectividad y diferencia. Las luces priorizan zonas abiertas cercanas a estructuras y accesorios colocados. El diagnostico muestra accesorios aprendidos, colocados, transitables y luces cercanas a estructuras. No modifica la distribucion del mapa ni el importador de imagen. La densidad alcanzable depende de las huellas y el suelo disponibles; no es una garantia de reproducir el numero de modelos original.


## v3.701: recorridos y asociaciones ferroviarias

Evalua hasta 12 variantes reales del mismo modelo ferroviario con separacion aprendida, hasta 20000 centros GAT por variante, descubre los tramos rectos disponibles de hasta 18 piezas y prioriza los mas largos. Cada pieza se comprueba sobre su huella local y el desnivel entre piezas consecutivas no puede superar una unidad. No se altera el terreno ni el GAT de las vias. Aprende desplazamientos de vagonetas y soportes reconocidos con respecto a vias cercanas del mismo modelo, escala y orientacion; exige evidencia de GAT transitable en origen y destino, evita solapamiento entre accesorios y conserva las rotaciones originales. Si esta activo un ferrocarril reconocido, no dispersa estos accesorios ni conjuntos que los contengan como decoracion aleatoria. El informe muestra variantes, longitud maxima y asociaciones aprendidas y colocadas. No se crean curvas, cruces ni puentes suspendidos: requieren identificar mallas y conexiones reales. No cambia la distribucion ni el importador. Pruebas sinteticas de nombres, variantes y continuidad de altura.


## v3.702: planificacion estructural antes del relieve

Los tramos rectos y conjuntos se reservan sobre el nuevo plano GAT antes de construir el relieve GND. Las plataformas nivelan los vertices compartidos, con transicion de ocho celdas y correccion maxima de 14 unidades en el nucleo, sin copiar alturas ni posiciones originales. Se conservan las laderas, el presupuesto de bloqueo del 8%, el anillo de paso y las comprobaciones de diferencia y conectividad. Se recuperan los conjuntos descartados por incluir accesorios ferroviarios; los accesorios independientes solo se suprimen si se ha colocado realmente su rol asociado. Las asociaciones comparan centros medidos, no pivotes, y mantienen la exigencia de transitabilidad para los accesorios que se superponen a vias. El informe distingue el tramo maximo antes del relieve, plataformas reservadas, comprobaciones rechazadas por espacio/relieve/colision y modelos ferroviarios reconocidos y aptos. No cambia la mascara inicial de caminos ni genera curvas, cruces, puentes o sombras de mallas. No modifica la importacion de imagen. Pruebas sinteticas de plataformas, continuidad de vertices y sincronizacion GAT.


## v3.703: extremos de mallas y asociaciones ferroviarias

Mide vertices de caras RSM transformados por matrixCache y la matriz por malla del renderizador original. Para vias rectas exige evidencia de repeticion en origen y perfiles transversales compatibles en ambos extremos; corrige discrepancias pequenas de paso (maximo 3 unidades y 12% de la longitud), sin inventar escala, curvas ni giros. Es una comprobacion aproximada de extremos, no una prueba topologica de contacto de todas las caras. Las variantes sin evidencia geometrica no se usan como vias rectas. Captura accesorios ferroviarios en una biblioteca separada, con huellas y alturas medidas; aprende respecto de instancias de vias observadas, no cajas trasladadas desde una plantilla. Los accesorios bloqueantes pueden aprenderse, pero su colocacion exige presupuesto, anillo transitable y validacion de conectividad y diferencia. Conserva plataformas previas al relieve, conjuntos y alternativa de decoracion. Diagnostico separado de mallas, variantes, correcciones de paso y rechazos de asociaciones. No genera puentes, curvas, cruces ni escenas complejas completas; no altera el plano ni el importador. Pruebas sinteticas de perfiles compatibles e incompatibles y correccion acotada de paso.


## v3.704: recuperacion de vias y composiciones locales

Recupera la envolvente de planificacion de v3.702 para vias y conserva las mediciones de vertices de v3.703. Aprende el paso de vecinos renderizados del mismo modelo, escala y orientacion; usa las posiciones originales como alternativa. El perfil geometrico es un criterio de calidad y no un veto: las variantes con evidencia de repeticion pero sin perfil compatible se etiquetan como recuperadas. No se garantiza contacto geometrico para estas variantes. Las asociaciones de accesorios se aprenden independientemente de la verificacion de extremos y se priorizan accesorios del mismo padre observado. Los conjuntos locales aprenden tambien luces puntuales cercanas y las trasladan con sus desplazamientos relativos, altura, color y rango, dentro del presupuesto de luces. Conserva plataformas y presupuesto de bloqueo, validaciones de GAT y distribucion nueva. El informe separa variantes por vecinos, recuperadas, piezas verificadas/recuperadas y luces aprendidas/colocadas. No genera aun curvas, cruces, puentes ni sombras de mallas. No modifica importacion de imagen. Pruebas de regresion para evidencia de repeticion sin perfil compatible y vecinos reales.


## v3.705

Vista previa al seleccionar un mapa: BMP del cliente si existe, plano GAT de lectura acotada si falta. No abre mapas completos, conserva proporciones y libera la textura al cerrar; seleccion de recientes con doble clic para abrir. No es un render 3D ni una cache persistente. El generador ajusta pasos de vias rectas a la extension renderizada cuando el hueco es positivo y acotado, manteniendo la envolvente de reserva y el aprendizaje original. No garantiza contacto de extremos ni aprende aun secuencias mixtas. Prioriza accesorios pequenos de borde en la primera pasada, activa mezcla de materiales de referencia si hay variedad y aproxima sombras mediante huellas GAT bloqueadas, no raytracing de mallas. Conserva validacion de conectividad y presupuesto de bloqueo. Nuevos contadores y pruebas sinteticas de paso y parser GAT.


## v3.706: conexiones locales y estructuras con huellas parciales

Captura candidatos a curvas/cruces con brazos rectos perpendiculares observados y proximidad de huellas y suelo en el original; conserva modelos, giros y offsets del conjunto. Reserva unas pocas composiciones sobre plataformas antes de los tramos rectos, sin cambiar caminos ni inventar rotaciones. Son conexiones locales experimentales, no una red global ni una prueba de contacto de mallas. Los conjuntos decorativos crecen por proximidad de huellas hasta 26 modelos y 125 unidades; se admiten piezas mayores si tienen suelo compatible. Bloquea solo la union de huellas que no eran transitables en origen, conserva anillo exterior y valida regiones y diferencia antes de aceptar. Conserva el presupuesto original. Las texturas de roca secundarias requieren evidencia de uso continuo en pendientes; aumenta la variedad fina del relieve rocoso sin modificar los bordes transitables. Nuevos contadores y pruebas sinteticas de conexiones, materiales y colision parcial. Mantiene vista previa y ajuste de paso de v3.705. No genera aun puentes suspendidos, rutas ferroviarias globales, plataformas multinivel conectadas ni sombras de malla.

## v3.707: terreno, paredes y acabados contextuales

El generador de mapas nuevos distingue suelos interiores y de borde, pie de roca, pendientes y caras verticales segun su orientacion. Aprende frecuencias de materiales, coordenadas UV y colores de cada uso; utiliza el UV dominante o un atlas periodico solo si se observaron todas las teselas de una cuadricula regular de origen. Mezcla materiales por zonas continuas en vez de bloques de 4x4. Las laderas tienen una opcion de paredes escalonadas con altura regulable: conserva los vertices de los caminos y plataformas, combina pie inclinado y desnivel vertical mediante caras GND reales, y calcula dichas caras despues de aplicar las correcciones de relieve. La altura del escalon se limita al 60% de la elevacion configurada. Sin escalones se conserva el modo de ladera continua anterior. Se aplican lightmaps a las caras verticales, con atenuacion por altura y sombra de contacto aproximada cerca de la roca. Se aprenden sonidos ambientales del mapa abierto y se colocan en el nuevo espacio transitable con separacion y presupuesto de densidad; no se copian posiciones ni se cambian GAT. Las opciones de acabado, escalones y sonidos se pueden desactivar. El informe muestra caras verticales origen/nuevas, superficies de roca, materiales usados realmente, muestras UV/acabados/atlas, sonidos y paredes iluminadas. No se modifican las reglas ferroviarias ni la importacion desde imagen. No reconstruye atlas incompletos, muros de varias plantas, puentes ni sombras de mallas. Pruebas sinteticas de UV, orientacion de paredes, atlas, discontinuidades, plataformas y vertices transitables.


## v3.710 — Generador unificado

Archivo > Generar mapa nuevo: Exacto (respeta tipos GAT del plano interpretado), Adaptativo (reparaciones explícitas y decoración con colisión limitada) o Libre (distribución original incluso sin imagen ni mapa abierto). Estilo manual, mapa abierto o un perfil de conocimiento guardado. La biblioteca local se crea en HRO_BrowEdit/knowledge, no viaja en el ZIP de actualización. Véase [arquitectura y límites](docs/map-generation/hybrid-engine.md#generador-unificado-y-biblioteca-local-v3710).

## v3.711 — Planificador semántico

Distribuciones naturales orgánicas, urbanas con plazas/avenidas, interiores con salón y alas, zonas de vegetación/liquido/solares, reserva de modelos grandes y perfiles HROKN2 compatibles con HROKN1. Mantiene Exacto, Adaptativo y Libre. El líquido es estático y los warps se configuran aparte. Consulta [planificación semántica](docs/map-generation/hybrid-engine.md#planificador-semántico-v3711). No se usan APIs ni modelos remotos.
