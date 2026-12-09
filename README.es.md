# Music by DSK

**Escribe un prompt y obtén música que encaja en tu proyecto: una pista instrumental completa o un loop sobre el que construir, generado al 100 % en tu propio ordenador.**

Generador de música con IA gratuito (VST3 / AU / Standalone) de [DSK Music](https://www.dskmusic.com). Sin nube, sin suscripción, sin cuenta.
Pensado para productores: sigue el tempo y el compás de tu DAW, trabaja en compases y te deja arrastrar el resultado directamente a tu proyecto.

**[Descargar](#descarga)** · [Última versión](https://github.com/dskmusic/music-by-dsk/releases/latest) · [English](README.md)

[![build](https://github.com/dskmusic/music-by-dsk/actions/workflows/build.yml/badge.svg)](https://github.com/dskmusic/music-by-dsk/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/dskmusic/music-by-dsk?include_prereleases)](https://github.com/dskmusic/music-by-dsk/releases/latest)
[![descargas](https://img.shields.io/github/downloads/dskmusic/music-by-dsk/total)](https://github.com/dskmusic/music-by-dsk/releases)
![licencia](https://img.shields.io/badge/licencia-GPLv3-blue)

![Music by DSK](docs/screenshots-es/result.png)

![Modo SFX](docs/screenshots-es/sfx.png)

> **Estado: v1.1.0.** Windows es la plataforma probada. Las versiones de macOS y Linux pasan las comprobaciones del CI (pluginval y, en macOS, `auval`) pero **no** se han probado todavía en máquinas reales.

## Características

- **De prompt a música, instrumental por defecto.** Describe estilo, ambiente, instrumentos y producción. La voz y la letra son **opcionales y están desactivadas por defecto** (solo en los modelos que las admiten).
- **Dos formas de trabajar:** *Pista completa* o *Loop / frase*, medidas en **compases**. ¿Necesitas una línea de bajo bajo tus acordes, un loop de batería o una idea de arreglo? Pide 4 compases y llévalos a una pista.
- **Sincronizado con tu DAW:** el tempo y el compás vienen del host (plugin) o de un selector de tempo (standalone). El resultado se analiza, se estira a la rejilla y se recorta a compases exactos; los loops llevan un crossfade para repetirse sin cortes.
- **Funciona en equipos modestos.** Un modelo ligero (unos 1,3 GB) va en una GTX 1650 o solo con CPU; hay modelos más pesados y de más calidad para equipos potentes. El motor usa la GPU cuando cabe y **pasa a la CPU automáticamente**.
- **Los modelos se descargan en el primer uso** y tú decides:
  - qué modelo (la app muestra espacio en disco, RAM, VRAM, velocidad y licencia **antes** de descargar),
  - la carpeta de destino (se propone la del plugin o standalone, pero puedes cambiarla antes de empezar),
  - las descargas se reanudan y se verifican con SHA256.
- **Todos los parámetros que importan:** pasos, semilla, variaciones (varias versiones seguidas), creatividad, top-p / top-k, penalización de repetición, sampler, shift, prompt negativo, idioma, computo, ajuste de tempo y crossfade del loop.
- **SFX (novedad en 1.1.0):** un modo que crea efectos de sonido, ruidos, animales y ambientes a partir de un texto (Stable Audio 3 Small SFX). Eliges la duración en segundos y un loop continuo opcional funde el final con el principio para que los sonidos constantes (un motor, la lluvia) se repitan sin corte.
- **Samples y loops:** un modo SAMPLE para loops y sonidos cortos y aislados (loop de batería, bajo 808, arpegio, textura) con Stable Audio 3, que sigue tu tempo con precisión.
- **Capas sobre tu clip (experimental):** con ACE-Step eliges una pista (bajo, batería, guitarra, teclado, sintetizador, cuerdas...) y escribe una línea nueva, de la misma duración y tempo, para acompañar a tu clip.
- **Stems y MIDI (beta):** separa un clip en 6 stems (batería, bajo, voz, otros, guitarra, piano) con un modelo diminuto de 41 MB, arrastra cada uno a tu DAW y obtén un .mid cuantizado con el bajo, los acordes y la batería (beta).
- **Guía de prompts** con bloques de construcción y ejemplos completos, un botón *Sorpréndeme* y **Mis prompts** y **Mis letras** (guardar, cargar, editar, borrar, importar, exportar), con un editor de letras grande y etiquetas de sección ([verse], [chorus]...).
- **Resultados utilizables:** arrastra la onda (WAV de 24 bits) a tu DAW; el clip se guarda también dentro del proyecto. Haz clic en la onda para reproducir desde ese punto y usa Espacio como play/pausa. La reproducción va anclada al transporte del host.
- **Una pantalla en movimiento mientras esperas:** animación ligera dibujada por CPU, para que la GPU quede libre para el modelo.
- Interfaz en English / Español.

Ayuda integrada (English / Español), ventana maximizable y un botón *Restaurar valores por defecto* en Ajustes.

## Capturas

| Generando | Modelos | Guía de prompts |
|---|---|---|
| ![generando](docs/screenshots-es/generating.png) | ![modelos](docs/screenshots-es/models.png) | ![guía](docs/screenshots-es/guide.png) |

## Modelos

| Modelo | Tipo | Descarga | Necesita | Licencia |
|---|---|---|---|---|
| **Magenta RealTime 2 Small** | ligero, instrumental | 1,3 GB | 4 GB de RAM, cualquier GPU o CPU | CC-BY-4.0 (Google Magenta) |
| **Magenta RealTime 2 Base** | equilibrado, instrumental | 3,7 GB | 8 GB de RAM | CC-BY-4.0 |
| **Stable Audio 3 Small SFX** | efectos de sonido (modo SFX) | 1,6 GB | 4 GB de RAM, cualquier GPU o CPU | Stability AI Community License |
| **Stable Audio 3 Small** | ligero, instrumental, loops y samples | 1,6 GB | 4 GB de RAM, cualquier GPU o CPU | Stability AI Community License |
| **Stable Audio 3 Medium** | instrumental, más detalle | 3,4 GB | 8 GB de RAM | Stability AI Community License |
| **ACE-Step 1.5 Turbo** (q8) | alta calidad, voz opcional | 6,2 GB | 12 GB de RAM; 8 GB de VRAM para GPU, si no CPU | MIT |
| **YuE2 3B** | canciones completas con voz (necesita letra) | 2,8 GB | 8 GB de RAM; en CPU en GPU pequeñas | CC-BY-NC-4.0 |
| **ACE-Step 1.5 Turbo** (bf16) | máxima calidad | 10,1 GB | 16 GB de RAM | MIT |

Medido en una GTX 1650 (4 GB) con un i5-9400F (tus números serán distintos):

| | GPU | CPU |
|---|---|---|
| Magenta RealTime 2 Small | **más rápido que tiempo real** (16 s de música en 9,6 s) | unas 2,8 veces la duración |
| Stable Audio 3 Small | **casi tiempo real** (10,9 s de música en 11,9 s, tempo exacto) | unas 1,5 veces la duración |
| ACE-Step 1.5 Turbo q8 | no cabe en 4 GB de VRAM, pasa a CPU | unas 6,5 veces la duración (12 s de música en 78 s) |
| Separación de stems (6) | clip de 8 s en unos 16 s | sin medir |

ACE-Step respeta exactamente el BPM pedido cuando la app envía a la vez tempo, tonalidad y compás (lo hace), y el ajuste a la rejilla del DAW corrige a los otros modelos, que se desvían un 6-17 % del tempo que pides.

Los modelos se descargan de [Hugging Face](https://huggingface.co/audio-cpp) y los ejecuta [audio.cpp](https://github.com/0xShug0/audio.cpp) (Apache-2.0), que la app descarga una vez como proceso independiente.

## Descarga

| Sistema | Recomendado | Otros formatos |
|---|---|---|
| **Windows** 10/11 (64 bits) | [Instalador (.exe)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-win-x64-setup.exe) | [VST3 (zip)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-win-x64-vst3.zip) · [Standalone (zip)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-win-x64-standalone.zip) |
| **macOS** 11+ (Universal) | [Instalador (.pkg)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-installer.pkg) | [VST3](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-vst3.zip) · [AU](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-au.zip) · [Standalone](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-macos-universal-standalone.zip) |
| **Linux** x86_64 | [VST3 (tar.gz)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-linux-x64-vst3.tar.gz) | [Standalone (tar.gz)](https://github.com/dskmusic/music-by-dsk/releases/latest/download/Music-by-DSK-linux-x64-standalone.tar.gz) |

Estos enlaces funcionan en cuanto se publique la primera Release (la insignia de descargas de arriba las cuenta). Todos los archivos y notas: [última versión](https://github.com/dskmusic/music-by-dsk/releases/latest) · sumas: [SHA256SUMS.txt](https://github.com/dskmusic/music-by-dsk/releases/latest/download/SHA256SUMS.txt)

Los binarios no están firmados. **Windows:** puede aparecer SmartScreen, pulsa *Más información* → *Ejecutar de todas formas*.
**macOS:** si el instalador "no se puede abrir" o "está dañado", clic derecho → *Abrir*, o ejecuta `xattr -dr com.apple.quarantine <archivo>` en Terminal.

### Inicio rápido

1. Abre **Music by DSK** (plugin como instrumento, o el Standalone). La primera vez, elige un modelo y una carpeta de descarga.
2. Escribe un prompt (o usa **Guía de prompts** / **Sorpréndeme**), elige *Loop* o *Pista completa* y el número de compases.
3. Pulsa **GENERAR**. Verás el progreso; el resultado aparece con la rejilla de compases.
4. Pulsa play (o arranca tu DAW) para oírlo anclado al tempo, y **arrastra la onda** a tu proyecto.

Notas: la primera generación carga el modelo (10-60 s). Todo se queda en tu equipo. El descargador usa el `curl` que incluyen Windows 10+, macOS y Linux.

## Compilar desde el código

Requisitos: CMake 3.22+, compilador C++20 (Visual Studio 2022, Xcode 15 o GCC 11+), Ninja. JUCE 8 se descarga solo.

```bash
./build_local.sh Release            # macOS / Linux
build_local.bat Release             # Windows
```

`MusicTool` (se compila a la vez) ejecuta los tests (`test`) y genera el icono y las capturas.

## Créditos y licencia

GPLv3, ver [LICENSE](LICENSE) y [licenses/](licenses/). Hecho con [JUCE](https://juce.com) y la fuente Orbitron (OFL).
Stable Audio 3 es *Powered by Stability AI* y se usa bajo la [Stability AI Community License](https://stability.ai/license) (gratis para particulares y organizaciones con menos de 1 M$ de ingresos anuales; por encima hay que registrarse).
Motor: [audio.cpp](https://github.com/0xShug0/audio.cpp) de ShugoAI LLC (Apache-2.0). Modelos: [ACE-Step 1.5](https://github.com/ace-step/ACE-Step-1.5) (MIT) y Google [Magenta RealTime 2](https://huggingface.co/google/magenta-realtime-2) (CC-BY-4.0, requiere atribución).
La música que generes es tuya, pero revisa la licencia de cada modelo antes de publicarla comercialmente.
