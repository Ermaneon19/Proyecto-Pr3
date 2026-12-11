# Código Crítico (C++ / GDExtension)

Arena survivor incremental en 3D, estilo Vampire Survivors. Todo el juego está
escrito en **C++ puro** con **godot-cpp** (GDExtension): no hay ni un script GDScript.
Las escenas `.tscn` solo contienen un nodo raíz cuyo tipo es una clase C++.

## Cómo abrirlo

1. Abre **Godot 4.3 o superior** e importa `project/project.godot`.
2. Pulsa **F5**.

Las librerías ya están compiladas en `project/bin/` para Linux y Windows (x86_64).
Los algoritmos y estructuras de datos de DeSiGNAR se incluyen como submódulo:
clona el repositorio con `git clone --recurse-submodules` o ejecuta
`git submodule update --init --recursive` antes de compilar.

## Cómo compilar

Requisitos (ya instalados en este WSL): `scons`, `g++` y `g++-mingw-w64-x86-64-posix`.

```bash
./build.sh            # Linux, debug
./build.sh windows    # Windows .dll, debug
./build.sh all        # Linux + Windows, debug + release
```

`godot-cpp/` es la rama `godot-4.3-stable`; la extensión funciona en Godot 4.3 y posteriores.

## Flujo de pantallas

| Escena | Clase C++ | Qué hace |
|---|---|---|
| `scenes/main_menu.tscn` | `MainMenu` | Inicio: **Crear partida**, **Cargar partida**, ranking |
| `scenes/register.tscn` | `RegisterScreen` | Crea una partida con nombre o alias propio |
| `scenes/load_game.tscn` | `LoadGameScreen` | Carga o elimina una partida guardada |
| `scenes/game.tscn` | `Game` | La partida |
| `scenes/game_over.tscn` | `GameOverScreen` | Fin del juego, puntaje total, **Reintentar** / **Menú Principal** |
| `scenes/ranking.tscn` | `RankingScreen` | Los 10 mejores: nombre + puntaje |

Al morir en la arena, `Game::on_player_died()` llama a `GameData::add_run_result()`, que empareja
el nombre registrado con el puntaje final, lo inserta ordenado en el ranking y lo
guarda en `user://ranking.json`, compartido por todas las partidas. Los récords e
historial personal se guardan por separado en `user://save_slot_<id>.json`;
`user://save_slots.json` mantiene el listado de partidas. Los núcleos solo existen
dentro de la partida: cada partida nueva empieza con cero, las compras usan solo
los núcleos recogidos en esa partida y el saldo sin gastar se pierde al morir.
El campo de núcleos de los archivos de guardado antiguos se ignora y se elimina
cuando el archivo se vuelve a guardar. Las mejoras elegidas al subir de nivel
también pertenecen solo a esa partida y se reinician al morir. Perder contra el
jefe elimina los núcleos reunidos en la partida actual y devuelve al jugador con
la mitad de vida.
El ranking solo conserva la mejor partida de cada jugador; al eliminar una partida
también se elimina su entrada del ranking. Las posiciones mantienen el orden por
puntaje, tiempo, nivel y bajas.
El guardado anterior `user://save.json` se migra automáticamente a una partida.
El ranking usa `merge_sort` de DeSiGNAR al cargar, ordenando por puntaje, tiempo,
nivel y bajas. Las estadísticas históricas por jugador se indexan con
`HashMap<std::string, size_t>` y se muestran en la pantalla de ranking.
Al crear una partida con un nombre ya guardado (sin distinguir mayúsculas),
se pide confirmación antes de reiniciar ese progreso; cancelar conserva la partida
y sobrescribir no elimina sus resultados del ranking compartido.

**Puntaje** = bajas × 10 + élites × 150 + segundos × 2 + (nivel − 1) × 25.

Cada partida nueva comienza pausada con una guía interactiva de controles y
mecánicas; puedes cerrarla con Enter, Esc o el botón **Empezar a jugar**.

## Controles

- **WASD / flechas**: moverse
- **Espacio / Shift**: impulso (invulnerable un instante, 2,5 s de recarga)
- **X**: onda de choque de granada de plasma (3 al iniciar; +1 por cada jefe derrotado); elimina a los enemigos normales en el radio (dan 25% de XP y no sueltan nucleos), deja a los elites con la mitad de su vida actual y los empuja
- **Esc / P**: pausa
- **1–9** o ratón: elegir una mejora al subir de nivel; también se puede omitirla
- Disparo automático al enemigo más cercano

## Árboles de mejoras (al subir de nivel)

Cada subida muestra las ramas **Armamento**, **Chasis** y **Sistemas**. Todas las
mejoras, incluidas las base y los desbloqueos, dan una ventaja y aplican una
penalización leve a otro atributo. Por ejemplo, aumentar el daño puede reducir la
vida máxima, y reforzar el chasis puede reducir la velocidad. La descripción de cada
nodo aparece al pasar el cursor e incluye el nombre, los efectos, el precio y el nivel
actual. Las mejoras base dan aumentos porcentuales y una penalizacion: calibrar
el rifle aumenta el dano y reduce la vida maxima, reforzar el chasis aumenta la
vida maxima un 20% por nivel y reduce la velocidad un 4% por nivel, y mejorar la
recoleccion aumenta su radio y reduce el dano. Al completar las mejoras base se
abren afinidades excluyentes; al elegir una, tambien quedan marcados como cerrados
sus nodos descendientes y no se pueden comprar durante esa partida. Se ampliaron
las ramas con afinidad de precisión y munición especializada en Armamento, armadura
reactiva y placas de absorción en Chasis, y una red de misiles con carga mejorada
en Sistemas. Cada nodo aplica su ventaja y penalización al jugador. Las compras
cuestan núcleos de la partida; se pueden comprar varias mejoras seguidas y pulsar
**Terminar compras** para cerrar el árbol. Si no alcanza el saldo, las compras
quedan deshabilitadas y se puede terminar la selección. Cada núcleo recogido
muestra un aviso; el HUD enseña solo el saldo disponible de la partida. El árbol
se muestra como nodos conectados por sus requisitos; conserva los colores de estado,
los costos, las descripciones emergentes y los atajos del 1 al 9.

## Enemigos

Insecto (básico), **avispa** (rápida y frágil), **escarabajo** (lento y blindado),
**escupidor** (dispara ácido a distancia) e insecto **élite** cada minuto.
El puntaje desbloquea variantes adicionales en 250, 500 y 750 puntos: veloz,
blindada y demoledora. DeSiGNAR `RandomizedTree` guarda boletos unicos de aparicion:
cada boleto representa una oportunidad de seleccionar una variante. Se elige una
posicion uniforme con `select()`, por lo que la probabilidad depende de cuantos
boletos tiene cada variante, no de la forma del arbol. La variante normal tiene
100 boletos; al desbloquearse, veloz comienza con 10, blindada con 5 y demoledora
con 3. Sus pesos aumentan cada 30 segundos y llegan a 25, 20 y 20, respectivamente,
a los cinco minutos. Los desbloqueos siguen dependiendo del puntaje, mientras la
probabilidad de las variantes desbloqueadas crece con el tiempo. Las variantes
modifican estadisticas, escala y tinte del modelo existente, tambien para elites
y el jefe. Cada variante usa un color brillante distinto —cian para la veloz,
dorado para la blindada y magenta para la demoledora— y marcadores luminosos
flotantes para reconocerla claramente entre las especies.
Los jarrones de curacion se abren al quedarse quieto junto a ellos durante 2
segundos; disparos, drones y explosiones ya no los abren. Una barra indica el
progreso y se reinicia si el jugador se mueve o se aleja. Hay un 20% de
probabilidad de que aparezca un cristal-trampa evitable: al tocarlo puede causar
10 de dano, reducir la velocidad un 30% durante 4 segundos o quitar hasta 3
nucleos. El juego avisa cuando aparece y al aplicar el perjuicio.
Al llegar a 1000 puntos se abre una brecha en una zona sin enemigos cercana durante
15 segundos. Un indicador en pantalla apunta hacia ella aunque quede fuera de
encuadre. Entrar teletransporta al jugador a un duelo aislado contra el jefe y detiene las oleadas.
El duelo ocurre dentro de una arena cuadrada de aproximadamente 38 x 38 unidades
jugables, rodeada por muros luminosos. Los limites restringen el movimiento del
jugador y del jefe, incluido el impulso, para evitar que salgan del area. La
arena contiene ocho pozos de lava grandes que dañan al jugador y estrechan las rutas
seguras para esquivar. El jefe se desplaza y dispara salvas de proyectiles con mayor
rapidez, ademas de atacar cuerpo a cuerpo. Cada partida comienza con tres granadas de plasma:
X elimina a los enemigos normales en el radio, que sueltan 25% de XP y ningun nucleo;
los elites y el jefe quedan con la mitad de su vida actual. La victoria del jefe
entrega 12 nucleos
y una granada adicional y, antes de continuar, pausa el juego para ofrecer un
objeto pasivo con su descripcion. Se pueden equipar hasta tres objetos distintos;
si ya hay tres, se puede reemplazar uno. Rechazar la oferta descarta el objeto.
Al volver a la arena, el jugador recupera toda la vida, una onda empuja a los
enemigos cercanos y obtiene un escudo temporal de 3 segundos.

## Objetos pasivos

Al derrotar al jefe se ofrece un objeto pasivo cuando todavia queda algun objeto
acumulable en el catalogo. Los objetos se organizan en tres categorias:
**Ataque**, **Defensa** y **Utilidad**, con rarezas **Comun**, **Raro** y
**Epico**. El catalogo se indexa por ID con `Designar::HashMap`; un
`Designar::MTreeNode` organiza las categorias y los objetos elegibles; el
inventario mantiene las acumulaciones en una secuencia y un `HashMap` de DeSiGNAR
indexa cada objeto para consultas rapidas. Los objetos no se guardan entre
partidas.

La probabilidad inicial de rareza es 70% Comun, 25% Raro y 5% Epico. A los cinco
minutos pasa gradualmente a 50%, 35% y 15%. Dentro de la rareza elegida, se
selecciona uniformemente una categoria y un objeto que aun no haya alcanzado su
limite de acumulaciones.

| Categoria | Comun | Raro | Epico |
|---|---|---|---|
| Ataque | Municion ligera: +8% dano por acumulacion, max. 3 | Lente de rastreo: +8% critico por acumulacion, max. 2 | Cargador expandido: +1 proyectil, max. 1 |
| Defensa | Placa medica: +12% vida maxima por acumulacion, max. 3 | Malla reactiva: +5% reduccion de dano por acumulacion, max. 3 | Escudo auxiliar: +20 capacidad de escudo por acumulacion, max. 2 |
| Utilidad | Bobina magnetica: +20% radio de recoleccion por acumulacion, max. 3 | Nucleo extractor: +20% nucleos obtenidos por acumulacion, max. 2 | Servo optimizado: +10% velocidad por acumulacion, max. 2 |

## Código (`src/`)

| Archivo | Contenido |
|---|---|
| `register_types.cpp` | Punto de entrada: registra las clases en Godot |
| `game.h/.cpp` | Mundo, oleadas, arboles de mejoras y botin pasivo, variantes, brecha/jefe, armas y render |
| `batch.h/.cpp` | Dibujo por lotes con MultiMesh |
| `player.h/.cpp` | Soldado: modelo, animación, vida, escudo, impulso |
| `hud.h/.cpp` | Interfaz en partida, subida de nivel y pausa |
| `screens.h/.cpp` | Menú, creación/carga de partidas, game over y ranking |
| `game_data.h/.cpp` | Guardado, núcleos, ranking y teclas |
| `ui_util.h/.cpp` | Tema y piezas de interfaz compartidas |
| `mesh_util.h/.cpp` | Primitivas y materiales |

## Rendimiento

En la versión GDScript cada enemigo era un nodo con ~20 `MeshInstance3D`.
Ahora enemigos, balas, cristales y efectos son structs en vectores contiguos y se
dibujan con 7 MultiMesh (una llamada de dibujo cada uno), con un grid espacial
reconstruido cada frame para las colisiones. El límite subió de 180 a 320 enemigos.
La búsqueda espacial usa el `QuadTree` de DeSiGNAR. Para comparar la grilla de
referencia con el árbol, inicia el juego con `CC_SPATIAL_INDEX=grid`; el valor
predeterminado es `quadtree`. Usa el profiler de Godot bajo la misma escena y
duración para comparar ambos backends.

## Balance rápido

- Oleadas, variantes y jefe: `Game::update_spawning()`, `Game::spawn_enemy()` y `Game::update_breach()`
- Mejoras: `Game::SKILLS` y `Game::apply_skill()`

## Modo demo (para pruebas)

`CC_AUTOPLAY=1 godot --path project res://scenes/game.tscn` hace que el soldado
camine solo, compre las mejoras que puede pagar, omita las que no y entre
automáticamente a la brecha; con `CC_AUTOPLAY=god` además no muere.
