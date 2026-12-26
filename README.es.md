# CDS Online Co-op

[![Discord: unirse al servidor](https://img.shields.io/badge/Discord-unirse%20al%20servidor-5865F2?logo=discord&logoColor=white)](https://discord.gg/nyTPv7aUPQ) para preguntas y para avisar de errores, si prefiere no escribir en GitHub (en inglés).

**Juegue la campaña de *Conflict: Desert Storm* (2002) en línea con un amigo, cada uno en su PC o Steam Deck.**

Esta página es la versión corta en español. La tradujo una IA y todavía no la ha revisado ningún hablante nativo: las correcciones son bienvenidas. La versión completa está en inglés: [README.md](README.md) e [INSTRUCTIONS.md](INSTRUCTIONS.md).

Es un mod de aficionados, no oficial y sin terminar. Cuente con que haya errores.

## Qué necesita
- Su propia copia de Conflict: Desert Storm, la **versión de Steam o la de GOG**. No se incluye ningún archivo del juego.
- Para el cooperativo, dos personas que tengan el juego y la misma versión del mod.

Solo se ha probado en Windows 11 y en una Steam Deck. En el cooperativo en línea dos jugadores han terminado hasta ahora 5 de las 15 misiones (1, 2, 3, 4 y 5A); nadie ha terminado aún toda la campaña con él. El estado de cada misión está en GitHub, en la [hoja de ruta](ROADMAP.md) (en inglés). La versión de GOG le funciona a un jugador, pero nosotros no la tenemos. **Otras versiones del juego no están probadas.** Si el instalador no reconoce su copia, lo dice y no cambia nada. No hace falta una versión española: los textos y las voces de las misiones ya están en la versión de Steam.

## Instalar
La elección de idioma existe desde la versión 0.26 beta, una versión preliminar («Pre-release») en [Releases](../../releases). La 0.24, marcada como «Latest», todavía no la tiene.

**Windows**
1. Descargue el archivo ZIP y descomprímalo.
2. Cierre el juego, abra `DesertStormModSetup.exe` y pulse **Install**. La versión de Steam se encuentra sola; con GOG, elija la carpeta del juego con **Browse**. Puede que Windows avise de que el programa no está firmado: **Más información > Ejecutar de todas formas**.
3. Inicie el juego como siempre.

**Steam Deck**
1. Mantenga pulsado el botón de encendido, cambie al escritorio, descargue el mismo ZIP y descomprímalo.
2. Haga doble clic en **Install on Steam Deck** en la carpeta.
3. Inicie el juego como siempre, en el modo Juego o en el modo Escritorio.

## Elegir el idioma
Antes del juego se abre una ventana pequeña. Pulse **Settings** y elija «Español» abajo a la derecha, en **Game language**. A partir de ahí el juego, las páginas del mod y las voces de las misiones están en español. Los diálogos de las escenas de vídeo y los objetivos hablados siguen en inglés, porque la versión de Steam solo tiene esos sonidos en inglés. En el cooperativo cada jugador puede usar su idioma.

## Jugar entre dos
**Con una invitación de Steam**
1. Uno elige **MULTIJUGADOR > COOPERATIVO EN LÍNEA > CREAR UNA PARTIDA**, luego la misión, el amigo en la fila **INVITAR**, y pulsa Intro.
2. El otro acepta la invitación en el chat de Steam, mejor desde el menú principal del juego.
3. El anfitrión elige **EMPEZAR LA PARTIDA**.

**En la red de casa (LAN) o por dirección IP**
1. Uno crea la partida como arriba. En su pantalla aparece una dirección.
2. El otro elige **UNIRSE A UNA PARTIDA**, escribe esa dirección (o Ctrl+V) y elige **CONECTAR**.
3. Si Windows pregunta por el cortafuegos, permita las redes privadas. Por Internet lo más fácil es un programa de VPN como Radmin VPN, Tailscale o ZeroTier; sin VPN, el anfitrión tiene que redirigir el puerto UDP 41700 del router a su PC.

Dé su dirección solo a personas de confianza.

## Jugar solo
**JUGADOR > CAMPAÑAS PERSONALIZADAS > CAMPAÑA CON VEHÍCULOS** tiene las 15 misiones con los vehículos, los tanques que se apuntan con el ratón y el sandbox.

| Tecla | Qué hace |
|---|---|
| F5 | Trainer: llamar vehículos, trampas, tanque, misiones |
| F6 | Cámara libre; con ella, F5 abre el sandbox |
| F7 | Cambiar el equipamiento del pelotón |
| M | Zoom del minimapa |
| X (mantener) | Aguantar la respiración con la mira |
| F11 | Imágenes por segundo, y el ping en cooperativo |

Con mando: mantenga View (Share) y pulse la cruceta hacia arriba para abrir el trainer.

## Conviene saber
- En el cooperativo en línea **no se puede guardar**. El anfitrión puede elegir cualquier misión.
- Dos jugadores en línea, no más. Quien se desconecta no puede volver a la misión en curso.
- Antes de una pausa larga pulse Esc (Start): en pausa el juego espera al otro jugador todo el tiempo que haga falta, aunque su Steam Deck esté en reposo. Sin pausa, el cooperativo termina tras 10 segundos sin conexión.
- La pantalla dividida y el modo versus no están probados con este mod.

## Avisar de un problema
[Abra un «issue»](../../issues), en español si quiere: la misión, qué ha pasado y el archivo `DesertStormFix.log` de la carpeta del juego (en cooperativo, el de los dos PC). Revíselo antes de publicarlo, puede contener nombres de Steam y direcciones de red. Si la instalación falla, el instalador dice por qué y guarda `CDS-setup-log.txt` a su lado: envíe ese archivo.

## Avisos del antivirus
Algunos antivirus señalan el instalador. Creemos que son falsas alarmas: el programa es nuevo, no está firmado y cambia unos bytes del juego. Los detalles están en la [versión inglesa](README.md#antivirus-warnings). No desactive su antivirus por esto. Si no se siente cómodo, no lo instale; es totalmente comprensible.

## Quitar el mod
Abra otra vez el instalador y pulse **Remove the mod**; en Steam Deck, **Remove from Steam Deck**. El juego vuelve a estar como antes y sus partidas guardadas se conservan.

## Créditos
Basado en DesertStormFix y PivotalModKit de eSKylezZ. Todos los autores y licencias: [CREDITS.md](CREDITS.md). Conflict: Desert Storm pertenece a sus propietarios; este proyecto no tiene relación con ellos ni con Valve.

**Hecho con IA:** el código propio de este mod, sus pruebas y sus textos los escribió una IA (Claude, de Anthropic), dirigida por una persona que también probó el juego.
