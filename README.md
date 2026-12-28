# Ojo ASCII

Un ojo humano realista dibujado en tiempo real con caracteres de texto. Sigue el ratón, parpadea, se enfada, se duerme y reacciona al sonido.

![Demostración](demo.gif)

![Captura](captura.png)

## Uso

Descarga `Ojo.exe` y ábrelo. Funciona en Windows de 64 bits y no necesita instalación. Como no está firmado, Windows puede mostrar un aviso de editor desconocido.

| Control | Acción |
|---|---|
| Mover el ratón | El ojo lo sigue |
| Clic o espacio | Parpadea; si mantienes pulsado, se queda cerrado |
| Clic derecho | Menú de opciones |
| Rueda | Tamaño de las letras |
| `A` | Reacción al sonido |
| `R` | Reflejo de la pantalla en la córnea |
| `B` | Blanco y negro |
| `T` | Siempre encima |
| `F11` | Pantalla completa |
| `Esc` | Salir |

## Qué hace

- **Emociones:** desconfía si agitas el ratón, se enfada con muchos clics y se asusta con los movimientos bruscos.
- **Sueño:** da cabezadas y se duerme si no lo tocas.
- **Sonido:** la pupila late con los graves, la ceja acompaña a la voz y parpadea a ritmo.
- **Reflejo:** la pantalla se ve reflejada en la córnea.

La pantalla y el audio se procesan solo en memoria: no se guardan ni se envían. El micrófono está apagado por defecto.

## Configuración

Al cambiar una opción se crea `ojo.ini` junto al programa. `parpadeo_min` y `parpadeo_max` son los segundos entre parpadeos.

## Compilar

```sh
pip install ziglang
./build.sh
```

## Código

| Archivo | Contenido |
|---|---|
| `src/ojo.h` | Dibujo procedural del ojo y conversión a caracteres |
| `src/anim.h` | Mirada, parpadeo, emociones y sueño |
| `src/audio.h` | Análisis de audio: FFT, bandas, golpes y compás |
| `src/main.c` | Ventana, menú, captura de pantalla y de audio (Win32, WASAPI) |

Está escrito en C, sin dependencias externas. Hecho con ayuda de Claude.
