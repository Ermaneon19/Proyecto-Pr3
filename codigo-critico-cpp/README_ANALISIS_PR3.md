# Analisis de requisitos de Programacion 3

## Proposito del documento

Este informe compara los requisitos recibidos del profesor con el estado actual
de **Codigo Critico** y registra como se aplican estructuras de datos de
**DeSiGNAR** en el juego.

El analisis distingue entre:

- **Implementado:** existe en el codigo actual.
- **Parcial:** hay una base util, pero falta que la estructura resuelva la
  operacion solicitada.
- **Propuesto:** es trabajo futuro; todavia no se debe presentar como
  implementado.

Las secciones indican el estado actual de las mecanicas y separan la
implementacion de las comprobaciones funcionales que aun conviene realizar.

## 1. Resumen ejecutivo

| Requisito | Estado actual | Evaluacion |
|---|---|---|
| A. Mejoras excluyentes por sesion | Arbol general de DeSiGNAR con requisitos, penalizaciones y afinidades excluyentes | **Implementado.** Las mejoras base dan aumentos porcentuales con penalizaciones, y elegir una afinidad bloquea las alternativas y sus descendientes durante esa partida. |
| B. Aparicion y escalado de enemigos | `RandomizedTree` guarda desbloqueos y boletos ponderados; los pesos aumentan con el tiempo | **Implementado con boletos ponderados.** El puntaje desbloquea variantes y el tiempo aumenta sus probabilidades cada 30 segundos, hasta los cinco minutos. |
| C. Objetos pasivos por categoria | Catalogo de nueve objetos con tres categorias y rarezas; los elites sueltan objetos acumulables | **Implementado.** `HashMap` indexa el catalogo e inventario, `MTreeNode` organiza categorias y un vector conserva el orden para mostrarlo. |

El proyecto ya utiliza DeSiGNAR en varias tareas reales: `MTreeNode` para el
arbol de mejoras y las categorias de botin, `RandomizedTree` para la distribucion
ponderada de variantes, `QuadTree`
para consultas espaciales, `DynArray` y `merge_sort` para el ranking, y
`HashMap` para el indice de estadisticas de jugadores.

La idea del requisito central no deberia interpretarse como "usar un arbol para
todo". Cada estructura debe corresponder a las operaciones necesarias. Por
ejemplo, las entidades que se actualizan en cada frame se benefician de estar
en arreglos contiguos; convertir cada lista en un arbol no mejoraria
automaticamente el juego ni haria mas correcta la solucion.

## 2. A. Mejoras por sesion con decisiones excluyentes

### Estado actual

El juego construye un arbol general con tres categorias:

- Armamento
- Chasis
- Sistemas

Las mejoras se conectan mediante un identificador de padre. El arbol se
construye con `Designar::MTreeNode<int>` en `Game::build_skill_tree()`. La
interfaz recorre esa estructura para mostrar los nodos y sus relaciones.
`Game::skill_unlocked()` comprueba los requisitos de los padres y
`Game::skill_branch_closed()` determina si una alternativa fue cerrada.

Algunas mejoras forman grupos excluyentes. Si el jugador compra una alternativa
de un grupo, las otras alternativas de ese grupo dejan de estar disponibles.
Las mejoras del arbol pertenecen a la partida actual y no se guardan como
progreso permanente.

### Como funciona actualmente

Las tres categorias tienen mejoras base repetibles con aumentos porcentuales y
un costo en otro atributo. Al completar la base, se abren afinidades que
proponen estilos de juego distintos y se excluyen entre si. Por ejemplo:

- Armamento permite priorizar dano, rafaga o precision, sacrificando cadencia,
  dano por proyectil o vida maxima, segun la ruta.
- Chasis ofrece mas vida y reduccion de dano a cambio de velocidad, o mas
  velocidad a cambio de vida maxima.
- Sistemas permite especializarse en regeneracion o en obtener mas nucleos,
  ambas con una penalizacion de vida maxima.

Los valores se guardan en `SkillDef` y `skill_levels`; `Game` comprueba
requisitos, costos y exclusiones antes de la compra. Si se elige una afinidad,
`skill_branch_closed()` recorre sus ancestros para cerrar tambien los
descendientes de la alternativa descartada. La interfaz refleja esos estados.
El arbol representa la jerarquia; las reglas de compra viven en `Game`, donde
pueden consultar el estado de la partida.

La implementacion de las tres ramas y sus penalizaciones esta hecha. La
validacion funcional pendiente se limita a probar que los cambios efectivos
coincidan con las descripciones y que los bloqueos se mantengan hasta terminar
la partida.

La mejora base de Chasis aplica el aumento porcentual sobre la vida maxima
actual. La vida actual recibe la misma cantidad que aumento la capacidad maxima,
para que la mejora no deje al jugador con la misma vida absoluta despues de
agrandar su reserva.

### Por que `MTreeNode`

`MTreeNode` es un arbol general: cada nodo puede tener cero, uno o varios hijos.
Eso corresponde naturalmente a ramas con requisitos y bifurcaciones. Permite
recorrer descendientes para construir la interfaz, presentar el progreso y
consultar que nodos siguen dentro de una rama.

Un arbol binario de busqueda no seria una mejor eleccion aqui: no se necesita
ordenar las mejoras por una clave ni buscar rangos numericos. Lo importante es
la relacion padre-hijo y la posibilidad de tener varias alternativas, que es
precisamente lo que expresa un arbol general.

La estructura no reemplaza las reglas del juego: el codigo debe seguir
comprobando los requisitos, el costo, el nivel maximo y los bloqueos antes de
aceptar una compra.

## 3. B. Aparicion y escalado de enemigos

### Estado actual

`spawn_enemy()` elige el tipo base de enemigo y aplica estadisticas que escalan
con el tiempo. Los umbrales de puntaje 250, 500 y 750 desbloquean las variantes
veloz, blindada y demoledora. Por separado, `run_time` aumenta la probabilidad
de aparicion de las variantes ya desbloqueadas.

El `Designar::RandomizedTree<int>` llamado `enemy_spawn_tickets` guarda boletos
unicos. Cada boleto representa un resultado equiprobable; su clave codifica la
variante. `choose_enemy_variant()` elige un indice uniforme y recupera el boleto
con `select()`. Por tanto, una variante con mas boletos tiene mayor probabilidad
de ser seleccionada.

La variante normal empieza con 100 boletos. Al desbloquearse, veloz comienza con
10, blindada con 5 y demoledora con 3. Cada 30 segundos aumentan sus pesos hasta
los cinco minutos, donde llegan a 25, 20 y 20. El arbol solo se reconstruye al
cambiar el tramo de tiempo o la cantidad de variantes desbloqueadas. El puntaje
determina los desbloqueos; el tiempo modifica gradualmente los pesos de las
opciones desbloqueadas.

Las probabilidades se derivan directamente de los boletos. Por ejemplo, si solo
esta desbloqueada la variante veloz al inicio, la normal tiene probabilidad
`100 / (100 + 10)` y la veloz `10 / (100 + 10)`. Con todas las variantes
desbloqueadas a los cinco minutos hay 165 boletos: 100 normales, 25 veloces,
20 blindados y 20 demoledores.

### Por que el arbol de boletos

DeSiGNAR `RandomizedTree` equilibra un arbol binario de busqueda en promedio y
ofrece seleccion por rango `select(i)`. No aleatoriza el rango: el juego sortea
un indice uniforme. La probabilidad se representa mediante la cantidad de
boletos unicos de cada variante.

Esta representacion es adecuada para el catalogo actual de cuatro variantes:
hay como maximo 165 boletos y el arbol se reconstruye solo cada 30 segundos o
cuando se desbloquea una variante. La construccion cuesta `O(W log W)` esperado
para `W` boletos y cada seleccion cuesta `O(log W)` esperado. La memoria es
`O(W)`.

El costo en espacio crece con la suma de los pesos. Si el juego llegara a tener
cientos o miles de variantes, seria mejor ampliar DeSiGNAR con un arbol
aleatorizado que mantenga la suma de peso por subarbol; asi la seleccion
ponderada costaria `O(log n)` esperado con `O(n)` nodos, sin crear un nodo por
boleto. Para las cuatro opciones actuales, los boletos son una adaptacion mas
pequena y verificable que modificar las invariantes internas de DeSiGNAR.

La probabilidad y las estadisticas siguen separadas: los boletos deciden que
variante aparece; `spawn_enemy()` aplica su vida, velocidad, dano, escala y tinte.
El puntaje desbloquea variantes, mientras el tiempo eleva la frecuencia de las
opciones desbloqueadas y tambien escala las oleadas.

## 4. C. Objetos de partida con pasivas

### Estado actual

El catalogo tiene nueve objetos organizados en tres categorias (Ataque,
Defensa y Utilidad) y tres rarezas (Comun, Raro y Epico). Cada definicion
`PassiveItemDef` declara su efecto, magnitud, categoria, rareza y limite de
acumulaciones. Los enemigos elite sueltan un objeto si queda al menos una
definicion que el jugador todavia pueda acumular.

Los pesos de rareza comienzan en 70/25/5 para Comun/Raro/Epico y pasan
gradualmente a 50/35/15 durante los primeros cinco minutos. La seleccion
recorre el arbol de categorias de DeSiGNAR, elimina candidatos que alcanzaron
su limite usando el indice del inventario, elige una rareza disponible y luego
elige uniformemente una categoria y un objeto elegible de esa rareza. Si no
quedan objetos elegibles de una rareza, esa rareza no participa y los pesos
restantes se renormalizan.

### Por que estas estructuras

- **Catalogo — `Designar::HashMap<int, PassiveItemDef>`:** una definicion se
  consulta por ID al crear, mostrar o recoger el objeto. La busqueda promedio
  es esperada `O(1)` y el efecto vive en un solo lugar, no duplicado en cada
  condicion de botin.
- **Categorias — `Designar::MTreeNode<int>`:** la raiz contiene los nodos de
  categoria, y cada categoria contiene los IDs de sus objetos. El selector
  recorre esas relaciones reales para formar los grupos elegibles. Un arbol
  general encaja porque cada categoria puede tener cualquier cantidad de
  objetos; no se necesita ordenar por clave.
- **Inventario activo — `Designar::HashMap<int, size_t>` y un vector:** el mapa
  localiza rapidamente el registro de acumulaciones y el vector conserva un
  orden simple para el HUD. No hace falta duplicar los conteos en otra tabla:
  el mapa guarda indices a los registros del vector.
- **Seleccion del botin — pesos de rareza y recorrido del arbol:** existen solo
  tres rarezas, por lo que un sorteo pequeno por pesos es suficiente. El arbol
  y el catalogo filtran categoria y objetos; no se fuerza otro arbol
  aleatorizado para tres opciones.

El inventario pertenece a la sesion y no se serializa. Al recoger, se valida el
limite antes de aplicar el efecto. Los efectos actuales cubren dano,
probabilidad de critico, proyectiles, vida maxima, reduccion de dano, escudo,
radio de recoleccion, multiplicador de nucleos y velocidad. El HUD muestra las
acumulaciones; el color y tamano del pickup comunican su rareza.

| Categoria | Objeto | Rareza | Efecto por acumulacion | Maximo |
|---|---|---|---|---:|
| Ataque | Municion ligera | Comun | +8% dano | 3 |
| Ataque | Lente de rastreo | Raro | +8% probabilidad de critico | 2 |
| Ataque | Cargador expandido | Epico | +1 proyectil | 1 |
| Defensa | Placa medica | Comun | +12% vida maxima | 3 |
| Defensa | Malla reactiva | Raro | +5% reduccion de dano, hasta 50% total | 3 |
| Defensa | Escudo auxiliar | Epico | +20 capacidad de escudo | 2 |
| Utilidad | Bobina magnetica | Comun | +20% radio de recoleccion | 3 |
| Utilidad | Nucleo extractor | Raro | +20% nucleos obtenidos | 2 |
| Utilidad | Servo optimizado | Epico | +10% velocidad | 2 |

Las acumulaciones de reduccion de dano respetan el tope de 50% y las de
probabilidad de critico el tope de 75%. Cuando se llega a uno de esos topes, el
objeto correspondiente deja de ser elegible para evitar ofrecer una mejora sin
efecto.

## 5. Otras mecanicas y estructuras existentes

| Mecanica | Estructura actual | Por que es apropiada |
|---|---|---|
| Buscar enemigos cercanos, apuntar y consultar zonas | `Designar::QuadTree` | Divide el plano en regiones y permite descartar zonas que no intersectan la consulta. Es util para consultas espaciales locales sin comparar siempre contra todos los enemigos. |
| Backend espacial alternativo | Grilla propia | Permite comparar el arbol con una solucion mas simple. Una grilla puede ser mas rapida en distribuciones regulares, pero depende de elegir celdas y mantenerlas. |
| Ranking | `Designar::DynArray` y `merge_sort` | El ranking necesita ordenar resultados completos usando varios criterios. Merge Sort da complejidad `O(n log n)` y permite expresar un comparador personalizado. |
| Estadisticas por jugador | `Designar::HashMap` hacia indices de un vector | La clave es el nombre normalizado y la operacion frecuente es localizar rapidamente su registro. El vector conserva los registros; el HashMap evita recorrerlos para cada consulta. |
| Arbol de mejoras | `Designar::MTreeNode` | Las decisiones tienen padres, descendientes y multiples ramas, no una secuencia lineal. |
| Proyectiles, enemigos, pickups y efectos | `std::vector` | La simulacion recorre estas colecciones continuamente. El almacenamiento contiguo favorece el acceso secuencial y en varios casos se eliminan elementos con compactacion por intercambio. Un arbol no seria mejor para recorrer todos los elementos en cada frame. |
| Guardados y partidas | Vectores y archivos JSON | El numero de perfiles suele ser pequeno y se recorren para mostrar o seleccionar partidas. Un indice adicional podria ser innecesario hasta que el volumen de perfiles lo justifique. |
| Oleadas actuales | Temporizadores y formulas | Hay pocos eventos programados. Una cola de prioridad tendria sentido si se incorporaran muchos eventos futuros independientes que deban ejecutarse en orden de tiempo; no es necesaria solo para un temporizador de oleada. |

El uso de `QuadTree` es especialmente facil de justificar porque el juego realiza
consultas locales: enemigo mas cercano, impactos, explosiones, drones y busqueda
de espacio para la brecha. La estructura identifica candidatos; el codigo aun
comprueba la distancia exacta antes de aplicar el efecto.

El uso de vectores tambien es justificable. En una actualizacion por frame se
debe visitar gran parte de los enemigos o proyectiles, por lo que un indice de
busqueda ordenada no aporta necesariamente una mejora. La estructura correcta
depende de la operacion dominante, no de que sea un arbol.

## 6. Estado de implementacion y validacion

Las tres mecanicas solicitadas estan implementadas. Lo pendiente es reforzar su
validacion funcional y experimental, especialmente las frecuencias observadas
del generador de enemigos y los limites de acumulacion de pasivas.

### A. Mejoras excluyentes — implementado

- Las ramas usan `MTreeNode`, con requisitos, precios y efectos porcentuales
  que incluyen penalizaciones.
- Elegir una afinidad bloquea las alternativas y sus descendientes durante esa
  partida.
- La interfaz muestra el estado cerrado de los descendientes de una rama
  excluida.
- Validacion pendiente: recorrer en juego las decisiones, confirmar que los
  cambios de estadisticas coinciden con la descripcion y que no existe una
  ruta para revertir el bloqueo.

### B. Aparicion y escalado de enemigos — implementado

- El puntaje desbloquea variantes; el tiempo modifica los pesos de las opciones
  desbloqueadas y el escalado de las oleadas.
- `RandomizedTree` contiene boletos unicos y la seleccion uniforme de un boleto
  decide la variante.
- Validacion pendiente: observar la progresion en una partida y comparar una
  muestra amplia de resultados con las probabilidades configuradas.

### C. Objetos pasivos — implementado

- El catalogo, arbol de categorias e inventario usan las estructuras descritas
  en la seccion C.
- Los elites pueden soltar objetos de tres categorias y rarezas; los objetos
  aplican efectos acumulables hasta el limite de su definicion.
- La interfaz presenta el inventario agrupado y el aviso de recogida incluye
  categoria, rareza, nombre y acumulacion.
- Validacion pendiente: conseguir drops durante una partida, comprobar cada
  efecto y verificar que ningun objeto exceda su limite ni aparezca como
  recompensa cuando ya no pueda aportar un efecto.

### Validacion general pendiente

- Ejecutar la escena del juego con el codigo actual y revisar errores de
  inicializacion y ejecucion.
- Hacer una partida suficientemente larga para probar oleadas, elite, drops y
  el escalado temporal.
- Si se agregan pruebas automatizadas del dominio, centrar los casos en el
  bloqueo irreversible, los pesos por progreso, las rarezas disponibles y los
  limites/efectos de las pasivas.
- Medir rendimiento solo si el catalogo crece lo suficiente como para comparar
  boletos replicados con un arbol de sumas ponderadas.

## 7. Conclusion

Codigo Critico aplica DeSiGNAR a problemas concretos: `MTreeNode` estructura
las mejoras y las categorias de objetos; `RandomizedTree` representa el sorteo
ponderado de variantes de enemigos mediante boletos; `QuadTree` atiende
consultas espaciales; `DynArray` y Merge Sort se usan para el ranking; y
`HashMap` indexa el catalogo, el inventario y las estadisticas.

Las mejoras excluyentes, la distribucion progresiva de enemigos y el sistema
de objetos pasivos estan implementados. Para el volumen actual, los boletos
replicados aprovechan la seleccion por rango de `RandomizedTree` sin cambiar la
implementacion de DeSiGNAR. Si el conjunto de variantes crece, un arbol
aleatorizado con sumas de pesos por subarbol seria una evolucion razonable, no
un requisito para que el sistema actual funcione.

El trabajo de validacion que queda es comprobar el comportamiento de estas
mecanicas en una ejecucion actual y medir que las frecuencias y efectos
observados concuerden con su configuracion. La meta no es colocar arboles por
todas partes, sino demostrar que cada estructura resuelve una necesidad real y
que su costo y operaciones estan tecnicamente justificados.

## Referencias del proyecto

- [Logica del juego](./src/game.cpp)
- [Tipos, estado y estructuras de la partida](./src/game.h)
- [Datos, ranking e indice de estadisticas](./src/game_data.cpp)
- [Definiciones de datos persistentes](./src/game_data.h)
- [Interfaz del arbol de mejoras](./src/hud.cpp)
- [Implementacion DeSiGNAR de RandomizedTree](./DeSiGNAR/include/randomizedtree.hpp)
- [Implementacion DeSiGNAR de Treap y RankedTreap](./DeSiGNAR/include/treap.hpp)
- [Implementacion DeSiGNAR de MTreeNode](./DeSiGNAR/include/mtreenode.hpp)
