# Let's Sing 2026: canción aleatoria, saltar el intro y saltar el final

Mod para **Let's Sing 2026** (Nintendo Switch, Atmosphère). Añade tres cosas al juego, todas con **ZL y ZR**, sube
el límite de micrófonos USB de 2 a 4 y, desde la v8, permite usar el **celular como micrófono** con la app CantaMic y
**cantar a distancia** con amigos, cada uno con su copia del juego:

| Qué | Dónde | Cómo |
|---|---|---|
| **Canción aleatoria** | En la lista de canciones | Pulsar **ZL y ZR a la vez** |
| **Saltar el intro** | Durante el intro de una canción | **Pulsar** ZR o ZL (SL/SR en un Joy-Con suelto) |
| **Saltar el final** | Cuando ya no quedan notas y el video sigue | **Mantener** ZR o ZL 1,5 segundos |
| **Hasta 4 micrófonos USB** | Selección de jugadores | Conectarlos (el juego solo admite 2) |
| **Celular como micrófono** (v8) | Menú principal, arriba a la derecha | El código "Code appli" lo da la consola; CantaMic se conecta sola |
| **Salas a distancia** (v8) | App CantaMic, pestaña Sala | Crear o unirse con un código; la canción empieza a la vez en todas las casas |
| **Amigos dentro del juego** (v9) | Selección de jugadores | Tus amigos de la sala entran solos como un jugador más y su puntaje real se ve en vivo y en los resultados |
| **Sin conexión** (v11) | Al arrancar y en la zona karaoke | Sin internet, o en una red local sin salida a internet, el juego no pide vincular la cuenta Nintendo ni avisa de la conexión |

Funciona en la partida normal (**Classic**) y en **Feat**, con las canciones oficiales, las de los DLC y las añadidas
con [Let's Sing UltraStar Converter](https://github.com/leleletus/ultrastar2singIt). Nunca en los modos online (Fest)
ni en Carrera. No cambia canciones, puntuaciones ni partidas guardadas.

## Canción aleatoria

En la lista de canciones, **ZL y ZR a la vez** empiezan una canción al azar, igual que si se hubiera elegido con A:
el juego pasa a la selección de jugadores con esa canción. Si no es la que apetece, **B** vuelve a la lista y ZL+ZR
saca otra.

**Modo barajar (v11).** Mientras buscas canción, ZL+ZR no repite ninguna hasta que hayan salido todas las de la
fila (o de toda la lista); en cuanto **empiezas a cantar** una, la cuenta vuelve a cero y el siguiente ZL+ZR es otra
vez entre todas. Así, con 10 favoritas, en 10 intentos salen las 10 (antes, al ser un sorteo puro, unas salían varias
veces y otras casi nunca).

De dónde sale la canción depende de cómo esté ordenada la lista:

| Orden de la lista | La canción sale de |
|---|---|
| Recomendadas | la fila donde está el cursor: «Para ti», «Canciones desafiantes», «Top 10», «Todas las canciones»... |
| Idioma, Año, Tema, Género | la fila donde está el cursor: ese idioma, ese año, ese género... |
| Título, Artista, Favoritas | todas las canciones de la lista (ahí las filas son solo letras) |

- **Se queda en la misma fila al repetir.** Al volver con B, el juego deja el cursor sobre esa canción en la primera
  fila que la tiene, que puede ser otra (por ejemplo «Todas las canciones»). Mientras el cursor siga sobre la canción
  que sacó el mod, el siguiente ZL+ZR elige de la fila de la que salió; si mueves el cursor, de la fila donde lo
  pongas.
- No hace falta pulsar los dos botones exactamente a la vez: la fila se lee cuando baja el primero, antes de que el
  juego reaccione a ese botón.
- Nunca elige una canción bloqueada ni una cuyos datos no estén en la consola.
- También funciona con el detalle de una canción abierto. Mientras se edita una lista de reproducción no hace nada.
- Las filas de Recomendadas («Para ti», los tops) las rehace el juego según se juega: la canción sale de lo que haya
  en la fila en ese momento.

## Saltar el intro

Durante el intro de una canción, **pulsar** ZR o ZL salta a 3 s antes de la primera nota.

- Solo si faltan más de 3,5 s para la primera nota, es decir, si el salto adelanta al menos medio segundo (en canciones
  con intro muy corto no hace nada).
- Se puede volver a usar al reintentar la canción. Un botón que ya estaba pulsado al empezar la canción no cuenta.

## Saltar el final

Cuando ya no quedan notas y el video sigue, **mantener** ZR o ZL 1,5 s salta a 1 s antes del final. La canción termina
como siempre: pantalla de resultados y puntuación guardada.

- Solo después de la última nota de todas las voces y si quedan más de 2 s de canción. A mitad de canción, mantener
  el botón no hace nada.
- Basta uno de los dos botones, ZL o ZR. Hay que mantenerlo 1,5 s seguidos, para que no pase sin querer; al soltarlo,
  la cuenta empieza de nuevo. Se cuenta con el reloj de la canción y no hay aviso en pantalla.
- La cuenta empieza medio segundo después de la última nota: mantener el botón antes de que termine la letra no hace
  nada.

## Hasta 4 micrófonos USB

El juego crea como mucho 2 micrófonos aunque haya más conectados. El mod sube ese límite a 4, los mismos huecos que
tiene la selección de jugadores: con 3 o 4 micrófonos USB (o un hub con varios) cada uno puede ser un jugador. Los
jugadores se asignan como siempre: el primero que canta es el jugador 1.

- Un adaptador SingStar con dos micrófonos cuenta como **un** micrófono: la propia consola mezcla sus dos entradas
  antes de que lleguen al juego (probado en la v5), así que los dos cantantes suman como un solo jugador. Para dos
  jugadores hacen falta dos micrófonos o adaptadores USB.
- Con 1 o 2 micrófonos no cambia nada.

## Cómo funcionan los saltos

Los saltos usan la función del propio juego para moverse en la canción (`InGameSimple.SetTime`): audio, video y
letra saltan juntos. La canción aleatoria hace lo mismo que el juego al elegir una portada con A.

## Compatibilidad

**El mod solo funciona con una versión exacta del juego.** Llama a funciones del juego por su dirección dentro del
ejecutable, y esas direcciones cambian con cada actualización.

| | Compatible |
|---|---|
| Juego | Let's Sing 2026 (Nintendo Switch), title ID `0100EE4020D18000` |
| Actualización | **v131072** (versión 0.2.0, title ID `0100EE4020D18800`), y ninguna otra |
| Build ID del ejecutable (`main`) | `1C344DD17322D4FA3E8F50063340C7D0` |
| Juego base sin actualizar (v0) | No |
| DLC | No hace falta. Funciona con y sin DLC, con canciones añadidas o sin ellas |
| Firmware personalizado | Atmosphère (carga `atmosphere/contents/<title ID>/exefs/`) |
| Emuladores | Citron (nightly `308bc267c`): carga el mod y el juego arranca hasta el menú. El salto en una canción no está probado en el emulador |
| Otras ediciones (2018 a 2025) | No: son otros juegos, con otro ejecutable |

Probado en una consola real con Atmosphère:

| Versión | Fecha | Qué se probó |
|---|---|---|
| v1 | 2026-11-01 | saltar el intro en Classic |
| v2 | 2026-11-12 | saltar el intro y el final, en Classic y en Feat; mantener el botón a mitad de canción no hace nada |
| v3 | 2026-11-15 | canción aleatoria en Favoritas |
| v4 | 2026-11-15 | canción aleatoria repetida muchas veces desde la misma fila: no se sale de la fila. Sin confirmar todavía: la canción aleatoria en Feat (por el código del juego, es el mismo camino que en Classic) |
| v5 | 2026-12-01 | separar los dos micrófonos de un adaptador SingStar: la consola ya los entrega mezclados, se descartó |

### Cómo saber qué versión tienes

- **DBI** → *Browse installed applications* → Let's Sing 2026: la actualización debe ser `v131072`
  (versión 0.2.0).
- **Build ID**: si tienes un volcado del juego, `hactool -t nso main` muestra el *Build ID* del ejecutable de la
  actualización. También aparece en los registros de error de Atmosphère (`sd:/atmosphere/crash_reports/`).

### Si el juego se actualiza

Con otra versión, lo más probable es que el juego se cierre al abrirlo o al empezar una canción. Para volver a jugar,
quita el mod (ver abajo). Mientras no se publique una versión nueva del mod, no actualices el juego si quieres seguir
usándolo. Cómo adaptarlo a otra versión: [Adaptarlo a otra versión](#adaptarlo-a-otra-versión).

## Celular como micrófono (v8)

El juego ya trae un sistema para usar un celular como micrófono por la red de la casa, pero el código de
emparejamiento lo pedía a un servidor oficial. Con el mod, **la consola genera el código ella misma** (por ejemplo
`48-570`, se ve en el menú principal arriba a la derecha) y la petición al servidor oficial no sale de la consola.

Con la app **CantaMic** en un celular de la misma Wi-Fi: pestaña Micrófono, **Cantar**. La app encuentra la consola
sola; si no, se escribe el código. En la selección de jugadores, un "aaa" largo y el juego asigna el jugador, con su
color en la app. El juego lo puntúa igual que un micrófono USB. Funciona con la pantalla del celular apagada.

La consola necesita internet aceptado (el mismo requisito que el juego tenía para el código). La app oficial de celular
ya no puede emparejarse nueva con el mod puesto; los celulares que ya estaban emparejados siguen funcionando.

## Cantar a distancia (v8)

Cada persona en su casa, con su propia copia del juego y el mod, y CantaMic en su celular:

1. Uno crea una sala en CantaMic (pestaña Sala) y comparte el código de 4 letras; los demás se unen con él.
2. La app le pasa la sala a su consola por la Wi-Fi de la casa: no hay que escribir nada en la consola.
3. Quien creó la sala abre una canción: es la de la sala. Los demás abren la misma (otra canción = cantar solo).
4. Cada consola espera en la selección de jugadores; quien creó la sala pulsa **¡Empezar ahora!** en la app (o ZL+ZR en
   su consola) y, tras una cuenta atrás de 3 segundos, la canción empieza a la vez en todas las casas.
5. Los puntajes de todos se ven en vivo en la app, y al final el podio.

Un invitado puede pulsar ZL+ZR mientras espera para cantar solo. Sin sala ni app, el mod se comporta como la v6.

### Tus amigos como un jugador más (v9)

Cada amigo de la sala aparece en tu juego como un jugador. El mod conecta, dentro de tu propia consola, un "teléfono
virtual" por amigo al sistema de micrófonos de celular del juego:

1. En la selección de jugadores, primero cantan los de tu casa (cada uno elige su avatar con A).
2. A los 10 segundos sin ventanas abiertas, cada amigo canta una nota corta y toma el siguiente jugador (J2, J3...).
   Para no esperar: **ZL+ZR** en la selección de jugadores o **Sumar amigos al juego** en CantaMic. Acepta su avatar
   con A.
3. Durante la canción, su puntaje es el que manda su consola, cada medio segundo: se ve avanzar en la barra de abajo.
4. En los resultados aparece con su puntaje, su porcentaje y su medalla, como si cantara a tu lado.

**Su voz en tu pantalla (v10).** Cada consola manda el análisis de la voz de su primer jugador (tono, energía y
calidad, unas 10 veces por segundo, muy pocos datos) y tu juego lo usa como si tu amigo cantara en tu micrófono, medio
segundo más tarde (lo que tarda en llegar): su línea se dibuja en su pentagrama y sus notas se encienden. El juego
compensa ese medio segundo igual que el retraso de cualquier micrófono, así que la línea cae en su sitio. En Classic su
puntaje sigue siendo el real de su consola. Si un amigo tiene varios jugadores en su casa, viaja la voz del primero y se
muestra el mejor puntaje.

**Feat (v10).** En Feat todos son un mismo equipo y las partes se reparten por número de jugador, igual en todas las
casas. Por eso los jugadores entran en el orden de la sala, primero quien creó la sala: en su casa cantan primero los
de casa y a los 10 segundos entran los amigos; en las demás casas, al entrar a la selección aparece primero quien creó
la sala y después cantan los de casa. Con la voz de cada uno en todas las pantallas, sus partes llenan el medidor del
equipo y los objetos, corazones y medalla salen igual que si estuvieran juntos.

Opcional: una sala fija en `sd:/letssing/duo.ini` (`server=<IP>`, `port=47900`, `name=Ana`, `code=FAMILIA`).

## Instalar / quitar

1. Descarga `letssing2026_saltar_intro_v6.zip` de [Releases](../../releases).
2. Descomprímelo en la raíz de la SD. Quedan estos dos archivos:
   ```
   sd:/atmosphere/contents/0100EE4020D18000/exefs/subsdk9
   sd:/atmosphere/contents/0100EE4020D18000/exefs/main.npdm
   ```
3. Abre el juego normalmente (con Atmosphère). Si estaba abierto, ciérralo del todo y vuelve a abrirlo: el mod se
   carga al arrancar el juego.

Para actualizar desde una versión anterior del mod basta con cambiar `subsdk9`; `main.npdm` es el mismo en todas.

Para quitarlo, borra la carpeta `sd:/atmosphere/contents/0100EE4020D18000`. No toca las canciones (el parche de
canciones va en la carpeta del DLC) ni la partida guardada.

### Por qué lleva `main.npdm`

`main.npdm` es el del juego (v131072) con **solo 4 llamadas al sistema añadidas**: `0x40`, `0x43`, `0x74` y `0x75`.
exlaunch las necesita para instalar sus ganchos. Sin ellas, el juego se cierra al abrirse con "Undefined System Call
0x74" en `atmosphere/crash_reports`. El resto de permisos son idénticos al original (comparado campo a campo).

## Compilar

Necesitas Linux (o WSL) con `git`, `make`, `python3` y [devkitPro](https://devkitpro.org/wiki/Getting_Started)
(devkitA64 y `switch-tools`, que trae `npdmtool`).

```
./build.sh
```

El script descarga [exlaunch](https://github.com/shadowninja108/exlaunch) en `build/` y lo fija en el commit
`f9f4b0d`. Después aplica `exlaunch.patch`, copia `source/main.cpp`, compila y genera
`dist/letssing2026_saltar_intro.zip` con `subsdk9` y `main.npdm`. Variables opcionales:

| Variable | Por defecto | Para qué |
|---|---|---|
| `DEVKITPRO` | `/opt/devkitpro` | dónde está devkitPro |
| `EXLAUNCH_URL` | el repositorio de exlaunch | usar un clon local de exlaunch, sin descargarlo |
| `GAME_EXEFS` | (obligatoria con `--static`) | carpeta con el exefs de la actualización v131072 de tu volcado (`main`, `main.npdm`, `rtld`, `sdk`, `subsdk0`) |

`./build.sh --static` genera la variante de ganchos fijos (`dist-static/`: `subsdk9` y el parche `exefs_patches`), la
que usan Android (peanuts-native), la Switch 2 con kaiHEN y Atmosphère sin `main.npdm`. Necesita `GAME_EXEFS`: el
constructor de [letssing-port](https://github.com/leleletus/letssing-port) lo saca solo de tu volcado.

La compilación es **reproducible**: las rutas de compilación no quedan dentro del binario
(`-ffile-prefix-map`) y las carpetas de exlaunch se enlazan siempre en el mismo orden, así que el mismo commit da el
mismo `subsdk9` byte a byte en cualquier equipo.

La ruta de la carpeta no puede tener apóstrofes: el Makefile de exlaunch falla con ellos.

`exlaunch.patch` cambia tres cosas: el ID del juego en `config.mk`; un aviso de gcc 16 que no debe ser error; y el
símbolo `g_LookupGlobalManualFunctionPointer`, que pasa a débil porque el SDK de este juego no lo exporta.

### Generar `main.npdm` desde tu propio volcado

```
python3 tools/npdm2json.py "<exefs de la actualización>/main.npdm" > juego.json
# añadir "svc40", "svc43", "svc74" y "svc75" a "syscalls" (npdm/main_npdm.json ya los trae)
npdmtool juego.json main.npdm
```

Otra opción es `python3 tools/npdm_svc.py juego.npdm main.npdm 0x40,0x43,0x74,0x75`. Activa esas llamadas
directamente en el archivo binario y no toca nada más.

## Adaptarlo a otra versión

Los nombres de las funciones no cambian entre versiones, pero sus direcciones sí:

1. Saca `exefs/main` y `global-metadata.dat` de la versión nueva (nxdumptool en la consola, con la actualización
   instalada) y pasa los dos por [Il2CppDumper](https://github.com/Perfare/Il2CppDumper).
2. En `dump.cs`, busca las direcciones (RVA) de las funciones del bloque `offsets` de `source/main.cpp`:
   `InGameClassic.UpdateVx`, `InGameSimple.UpdateVx`, `InGameSimple.SetTime`, `KaraokeManager.get_Instance` y
   `KaraokeManager.get_KTime`. Comprueba también los campos (`InGame.songEnd`, `InGame.karaokeTime`,
   `KaraokeManager.KaraokeSong`, `KaraokeSong.KaraokeNotes`, `KaraokeSong.KaraokeNotesAll`,
   `KaraokeObject.StartTime`, `KaraokeObject.EndTime`).
   Para la canción aleatoria: `SongsScreen.UpdateVx`, los `get_Instance` de `GameManager`, `SortManager`,
   `SuggestionsManager` y `PlaylistManager`, `GameSong.get_IsLocked` y `get_CanRetrieveData`,
   `GridSongCover.get_Song`, los campos de `SongsScreen`, `SongsGrid`, `GridSongCategory` y `BaseHubCategory`, los
   puestos de `set_CurrentGameSong` y `GoTo` en la tabla virtual de `GameManager` (`Slot` en `dump.cs`: 0x138 +
   16 × puesto) y, desensamblando, la casilla del texto `"PlayerSelection4P"`, la función que inicializa esas
   casillas y la barrera de escritura (las tres se ven en `SongsScreen.UpdateVx`, donde el juego elige la canción).
   Para los micrófonos: la instrucción `mov w8, #2` del constructor de `MicrophoneManager` que fija `MaxMicrophones`
   (`mics::MaxMicrophonesInst`); el mod solo la cambia si encuentra la original, así que en otra versión no toca nada.
3. Rehaz `main.npdm` con el de la versión nueva (ver arriba). Actualiza el build ID y la versión en este README.

## Sin conexión (v11)

Para jugar sin internet o en una red local (LAN) sin salida a internet, por ejemplo con CantaMic y las salas en casa:

| Aviso del juego | Con el mod |
|---|---|
| «Please link your Nintendo Account» (cuenta sin vincular) o el error **2123-0011** (cuenta vinculada sin llegar a los servidores de Nintendo) al arrancar | Se responde como si se pulsara **Cancelar**: el juego sigue sin iniciar sesión en la cuenta Nintendo. El código del celular y las salas son del mod y no la necesitan |
| «Comprueba tu conexión a internet» al entrar en la zona karaoke u otras pantallas | No sale; las partes online lo dicen solas si se usan |
| «Imposible acceder a los datos en línea de la canción» en la tarjeta Karaoke | Pasa directo a Classic/Feat, como cuando la conexión va bien |

Siguen saliendo, a propósito: «hay una actualización obligatoria» y «cuenta restringida». Fest y Carrera online
necesitan internet. Ganchos: `NetworkServiceAccount.EnsureAvailable`, `GameScreen.CheckInternet` y
`KaraokeHubLoading.DisplayError`. Probado en la Switch 2 (nx2-flow) con el wifi sin conexión y en una LAN sin
internet, y en la Switch 1 (Atmosphère) con la cuenta vinculada y Nintendo bloqueado.

## Switch 2 (nx2-flow)

Con [nx2-flow](https://github.com/Olmectron/nx2-flow) (game loader) se usa la variante de ganchos fijos (`./build.sh
--static`), siempre los dos archivos **de la misma compilación**:

```text
/nx2-flow/0100ee4020d18000/modsets/letssing_mod/exefs/subsdk9
/nx2-flow/0100ee4020d18000/exefs_patches/letssing_mod/1C344DD17322D4FA3E8F50063340C7D0.ips
```

y el mod marcado en las opciones del juego (Mods). El `.ips` cambia cuando cambia el código del mod: no se mezclan
archivos de versiones distintas. Los micrófonos USB necesitan un título donante de Switch 1 con `audin` (por ejemplo
Minecraft).

## Idioma (v10)

- El juego solo reconocía los códigos exactos "es", "fr", "de"...: una consola en **Español (Latinoamérica)**
  ("es-419") o francés de Canadá arrancaba en inglés. Ahora cualquier español es español y cualquier francés, francés.
- En una partida nueva el juego pregunta el idioma una vez (FRANÇAIS, ENGLISH, DEUTSCH, ESPAÑOL, POLSKI) con el
  cursor siempre en FRANÇAIS. Ahora el cursor empieza en el idioma de tu consola; tú eliges igual.
- El juego trae cinco idiomas de interfaz: francés, inglés, alemán, español y polaco (italiano y japonés salen en
  inglés).

## Android (v10, variante de ganchos fijos)

`./build.sh --static` compila el mismo mod para emuladores que no dejan escribir código del juego mientras corre
(peanuts-native en Android): los saltos a las funciones del mod se escriben antes, con un parche del ejecutable
(`dist-static/atmosphere/exefs_patches/letssing_mod/<build id>.ips`), y el módulo trae sus trampolines
(`tools/static_hooks.py`). En la consola y en Lichii funciona igual.

## Pendiente

- Que el video salte directo: ahora, tras el salto, se pone al día en un momento (se ve avanzar rápido) y luego sigue
  sincronizado.
- HOME en la Switch congela el juego al instante: la pausa común de la sala no siempre llega a los demás.
- Un amigo de la sala que no entró a la canción ocupa un puesto con 0 % en las otras consolas (solo visual).
- Pruebas en equipos reales y fallos corregidos: repositorio `letssing-port`, `docs/09_SALAS_PRUEBAS.md`.

## Versiones del mod

| Versión | Juego | Cambios |
|---|---|---|
| v1 (2026-11-01) | Let's Sing 2026 v131072 | Primera versión: ZR/ZL durante el intro → 3 s antes de la primera nota |
| v2 (2026-11-12) | Let's Sing 2026 v131072 | También en Feat. Mantener ZR/ZL 3 s después de la última nota → 1 s antes del final (resultados y puntuación como siempre) |
| v3 (2026-11-15) | Let's Sing 2026 v131072 | ZL+ZR en la lista de canciones → canción al azar de la fila donde está el cursor |
| v4 (2026-11-15) | Let's Sing 2026 v131072 | La canción al azar sale de la fila actual en Recomendadas, Idioma, Año, Tema y Género, y de toda la lista en Título, Artista y Favoritas. Al repetir con B y ZL+ZR sigue en la misma fila aunque el juego mueva el cursor |
| v5 (2026-12-01, sin publicar) | Let's Sing 2026 v131072 | Prueba: hasta 4 micrófonos USB y los dos micrófonos de un adaptador SingStar como dos jugadores. La separación no funciona en la consola (mezcla las dos entradas) |
| v6 (2026-12-01) | Let's Sing 2026 v131072 | Hasta 4 micrófonos USB (el juego solo admitía 2), sin la separación de la v5. Saltar el final: mantener ZL o ZR 1,5 s (antes 3 s), solo después de la última nota. Saltar el intro: permitido si faltan más de 3,5 s para la primera nota (antes 6 s); sigue llevando a 3 s antes de ella |
| v7 (2026-12-08, sin publicar) | Let's Sing 2026 v131072 | Modo dúo con grupo fijo en `duo.ini` (reemplazado por la v8) |
| v8 (2026-12-08, en pruebas) | Let's Sing 2026 v131072 | El código del celular como micrófono lo genera la consola (sin el servidor oficial) y la app CantaMic es un micrófono real del juego. Salas a distancia con código, salida sincronizada y puntajes en vivo. Probado en emulador; falta en la consola |
| v9 (2026-12-08, en pruebas) | Let's Sing 2026 v131072 | Los amigos de la sala entran como jugadores de tu juego, con su puntaje real en vivo y en los resultados (medalla incluida). Arreglado un bloqueo de los hilos de red (cerrojo con prioridades). Puntajes cada medio segundo. Probado en emulador |
| v10 (2026-12-09) | Let's Sing 2026 v131072 | La voz de cada amigo se ve en su pentagrama (tono inyectado en el análisis del juego, medio segundo de retraso compensado). Amigos también en Feat, en el mismo orden en todas las casas. Idioma: es-419/fr-CA reconocidos y el selector de la primera partida empieza en el idioma de la consola. Variante de ganchos fijos para Android (`--static`). **Probado en la Switch, Android (peanuts), PC Linux y Windows (Wine)**, salas por internet entre plataformas. Salas: pausa común (cualquiera pausa o reanuda y todas las casas siguen a la vez), canción al azar abre la de la sala, la consola atrasada alcanza a la sala en la intro, el invitado que llega antes espera, amigos que llegan tarde entran solos y los de la canción anterior recuperan su puesto, conexión con tiempo límite y vigilante de 15 s (vuelve sola a la sala), el código del celular caducado se regenera solo. Arreglados cierres: Repetir con la canción retenida, salto a mitad de canción, amigo asignado mientras se construye la escena, celular que se va sin micrófono, hilo del enlace colgado (static local), importación inexistente (build.sh ahora lo detecta) |
| v11 (2026-12-22) | Let's Sing 2026 v131072 | Canción aleatoria en modo barajar: no repite hasta que salen todas y se reinicia al empezar a cantar. Sin conexión: sin el diálogo de la cuenta Nintendo ni el error 2123-0011, sin «comprueba tu conexión» y sin «imposible acceder a los datos en línea». Instalación en la Switch 2 con nx2-flow. **Probado en la Switch 2 y en la Switch 1** |

## Licencia



GPL-2.0, igual que exlaunch, en el que se basa (ver `LICENSE`).

---

**English.** Let's Sing 2026 (Switch, Atmosphère) mod, all with ZL/ZR. **Random song:** in the song list, press ZL
and ZR together to start a random song as if it had been chosen with A; B comes back to the list and ZL+ZR gives
another one. It is taken from the row the cursor is in when the list is ordered by Recommended, Language, Year,
Theme or Genre, and from the whole list in Title, Artist and Favorites. **Skip the intro:** press ZR/ZL (SL/SR on a
single Joy-Con) during a song's intro to jump to 3 s before the first note (only when more than 3.5 s are left).
**Skip the end:** hold ZL or ZR for 1.5 s after the last note to jump to 1 s before the end (results and score as
usual). **Up to 4 USB microphones:** the game alone takes 2. A SingStar adapter with two microphones counts as one,
because the console mixes both inputs. Classic and Feat modes; never online
(Fest) or Career. **Only for update v131072 (version 0.2.0), build ID `1C344DD17322D4FA3E8F50063340C7D0`**. Install:
unzip the release to the root of the SD card. Remove: delete `atmosphere/contents/0100EE4020D18000`. Build:
`./build.sh` (devkitPro). GPL-2.0.
