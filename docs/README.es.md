# GT5 Recomp (español)

Esta página traduce el principio del [README en inglés](../README.md). Las páginas en inglés son las de
referencia y están más al día; los enlaces de abajo llevan a ellas. El launcher y el menú F1 del juego están en
español; el instalador está en inglés.

Una adaptación no oficial de **Gran Turismo 5** (PS3) a PC, que se compila en tu PC a partir de tu propia copia
del juego. Funciona en Windows 10 y 11, y hay una versión nativa para [Linux](LINUX.md). No hay que confundirla con
[Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5), otra adaptación de GT5, ni con las
adaptaciones de GT5 Prologue.

<a id="master-mod"></a>

## El GT5 Master Mod funciona

El [GT5 Master Mod](https://gt5mm.gt-mod.site/) (de Nenkai y ddm) es compatible con las copias europea y norteamericana. En el launcher:
**Mods** > **Explorar** > **GT5 Master Mod** > **Instalar**. Ese botón lleva el juego a la actualización 2.11, descarga
el Master Mod más nuevo de su propia página y vuelve a compilar el juego. [Más (en inglés)](GAME-VERSIONS.md#game-mods)

<a id="what-this-is"></a>

## Qué es y qué no es

**Es una recompilación estática.** El código del juego se traduce una vez, en tu PC, a un programa de Windows:

- El código del procesador principal de la PS3 (PowerPC) se traduce a C++, y el de sus procesadores auxiliares
  (los SPU) a C, con las herramientas de [ps3recomp](https://github.com/sp00nznet/ps3recomp). Después Clang lo
  compila para tu procesador x64.
- Todo lo que rodea al juego está escrito de nuevo para PC: las bibliotecas del sistema de la PS3, su chip
  gráfico (con Direct3D 12 o Vulkan), el sonido, los mandos, los archivos y las partidas guardadas. No hace falta
  el firmware de la PS3.
- Ningún emulador ejecuta el juego. `gt5.exe` es el juego, compilado. Una parte pequeña sigue siendo un
  intérprete: el código de los procesadores auxiliares que la traducción no encontró de antemano se ejecuta paso a
  paso. El registro del juego cuenta cada uno de esos pasos; en las partidas revisadas aquí el número fue cero.

**Dónde entra RPCS3** (el emulador de PS3), solo en estos puntos:

- Al instalar, la herramienta propia del port lee las claves de descifrado de Sony de dos archivos públicos del
  código de RPCS3 en GitHub, en una versión fija comprobada por su SHA-256. Este repositorio no contiene claves.
- Los parches de la comunidad de RPCS3 (`patch.yml`) se pueden convertir en mods en la página **Mods** del
  launcher, si los pides.
- Se leyó RPCS3 para aprender cómo se comporta la PS3, pero su código no se copia.
- Las partidas guardadas de RPCS3 se pueden copiar ([partidas](FAQ.md#saves)).

**Lo que no es.**

- No es el juego. Necesitas un volcado de tu propio disco; el juego se compila a partir de él en tu PC, y lo que
  se compila no se debe compartir nunca. Una descarga que ya trae el juego (en Telegram, Bilibili, Baidu, Yandex
  o donde sea) no es de este proyecto.
- No está completo. Casi todo el juego funciona, pero en muchos PC el procesador deja las carreras por debajo de
  60 imágenes por segundo.
- No está hecho por Sony ni por Polyphony Digital, ni con ellos.

<a id="what-you-need"></a>

## Qué necesitas

- **Windows 10 u 11 de 64 bits**, o un Linux de 64 bits.
- **Un volcado de tu propio disco de GT5**: Europa (BCES00569), Norteamérica (BCUS98114) o Asia (BCAS20108), como
  carpeta con `PS3_GAME` dentro o como `.iso` descifrado. Basta con la versión 1.00 del disco: las
  actualizaciones hasta la 2.17 y el GT5 Master Mod se añaden después desde el launcher
  ([qué funciona en cada copia](COMPATIBILITY.md#game-copies)).
- **Un procesador de 64 bits con SSE4.2** (Intel desde 2008, AMD desde 2011).
- **Una tarjeta gráfica con Direct3D 12** (o Vulkan).
- **8 GB de memoria como mínimo**; con 16 GB la primera compilación es más rápida.
- **Unos 25 GB libres** en la unidad donde instalas.
- **Conexión a internet** para la instalación: unos 1,5 GB de herramientas de compilación y el código del port.

<a id="how-long"></a>

## Cuánto tarda

Alrededor de una hora la primera vez en un PC de sobremesa reciente; más en un portátil o en un procesador
antiguo de 4 núcleos. El instalador calcula una estimación para tu PC y la muestra en cada paso. Las
actualizaciones solo recompilan lo que cambió: a menudo unos minutos.

<a id="install"></a>

## Instalar en tres pasos

1. Descarga **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   de la [página de versiones](https://github.com/MormonFTP-hub/gt5-recomp/releases) y haz doble clic en él. Si
   Windows avisa de un archivo descargado, elige **Más información** y después **Ejecutar de todas formas**.
2. Elige tu juego (la carpeta de tu volcado con `PS3_GAME` dentro, o un `.iso`) y una carpeta de instalación, lee
   la línea de licencias encima de **Install** y pulsa **Install**.
3. Al terminar, haz doble clic en **Gran Turismo 5 (PC)** en el escritorio y pulsa **Jugar**.

Este repositorio y [RecompLauncher](https://recomplauncher.com/game/gt5-recomp) son los únicos sitios oficiales.

<a id="will-it-run"></a>

## ¿Funcionará en mi PC?

Casi cualquier PC con Windows de los últimos diez años y una tarjeta gráfica con DirectX 12 puede compilar y
arrancar el juego. Las carreras son otra cosa: en carrera manda el **procesador**, no la tarjeta gráfica, y una
parrilla completa de 16 coches es el caso más duro. Lo que han contado los jugadores:

- Con un procesador antiguo de 6 núcleos, una carrera de 16 coches va a **unas 30 a 35** imágenes por segundo con
  los ajustes del juego, y a unas 55 con ajustes más ligeros. Con 8 rivales o menos se mantiene en 60 casi siempre.
- Con un procesador reciente de 8 núcleos, o uno rápido de 6, las carreras van a 45-60 y bajan en la salida.
- Con un procesador de 4 núcleos o un portátil, hoy hay que esperar bastante menos de 30 en carrera.
- La **Steam Deck** va a casi 60 con sus propios ajustes; con los del juego, a unas 33.

[`check-my-pc.ps1`](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) mira tu PC antes de
instalar y dice en palabras sencillas (en inglés) qué esperar: clic derecho > **Ejecutar con PowerShell**. No
instala ni cambia nada y no usa internet. Más detalles y la tabla completa: [Will it run on my PC?](WILL-IT-RUN.md)

<a id="is-it-safe"></a>

## ¿Es seguro?

El instalador es un archivo de texto que puedes leer antes de ejecutarlo. Descarga el código de este proyecto y
herramientas de compilación de código abierto desde los sitios de [esta lista](SAFETY.md#downloads), comprueba
cada descarga con una suma de verificación escrita en los scripts, y compila el juego a partir de tu disco. Todo va
a una carpeta que eliges tú. No instala nada en Windows y no pide permisos de administrador.

- Windows puede mostrar **"Windows protegió su PC"** porque el archivo no está firmado: **Más información** >
  **Ejecutar de todas formas**.
- Un antivirus puede detener la compilación o el juego, porque `gt5.exe` se crea en tu PC y ningún otro PC tiene
  ese archivo exacto. Permite la carpeta de instalación (no toda la unidad) y pulsa **Try again**. No apagues el
  antivirus.
- Las copias que ya traen el juego no son de este proyecto, pueden contener cualquier cosa y no se pueden
  actualizar. Más: [Is it safe?](SAFETY.md)

<a id="help"></a>

## Ayuda

- Primero: [preguntas y respuestas](FAQ.md) y los [problemas conocidos](../STATUS.md#known-problems).
- Preguntar: el [Discord del Workshop](https://discord.gg/xvhGcuD7Kk) (#gt5-help).
- Informar de un problema: el [formulario](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml),
  con el `.zip` de launcher > **?** > **Guardar informe** (tu nombre de usuario y tus carpetas
  se quitan del archivo).
