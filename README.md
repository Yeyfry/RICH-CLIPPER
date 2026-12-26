# RICH CLIPPER

**THE HEADQUARTERS** · Plugin clipper **VST3** para Windows y macOS. Recorta picos para ganar volumen sin que el pico suba, con cuatro curvas, oversampling hasta 16x y un Glue de bus en el modo B.

![Modo A](docs/img/modo-a.jpg)
![Modo B](docs/img/modo-b.jpg)

## Descargar

1. Entra en la pestaña **Actions** y abre la ejecución más reciente de **Build VST3** con la marca verde.
2. En **Artifacts**:
   - **Windows:** `RICH-CLIPPER-Instalador-Windows.exe`. Doble clic y listo; incluye desinstalador.
   - **macOS:** `RICH-CLIPPER-macOS-VST3`, y sigue el `LEEME-instalacion.txt` que trae dentro.

El instalador no lleva firma digital de pago. Si Windows avisa: **Más información › Ejecutar de todas formas**. Los artefactos caducan a los 90 días; para recompilar usa **Actions › Build VST3 › Run workflow**. Si macOS se queda en cola, elige otro equipo en esa misma ventana.

## Probarlo en el navegador

Descarga `preview/index.html` y ábrelo: es un solo archivo, sin instalar nada. Deja oír un loop o tu propio audio. Es una versión simplificada: usa las mismas curvas, pero oversampling de 4x como máximo y un Auto Ceiling sin medición entre muestras.

## Controles

| Control | Rango | Qué hace |
|---|---|---|
| A / B | | A: rosa metálico. B: carbón, con el botón GLUE. El clipper suena igual en los dos. |
| Input Gain | ±18 dB | Empuja la señal contra el techo. |
| Ceiling | −18 a 0 dB | Nivel de recorte. |
| Soft Knee | 0–100 % | Cuánto antes del techo empieza a redondear. Con HARD al 0 %, recorte totalmente recto. |
| Clip Curve | | **HARD** recto · **SOFT** redondo (tanh) · **QUINTIC** polinomio de 5.º grado · **CLIP** tramo 2:1 y recorte |
| Saturation | 0–100 % | Color antes del recorte: armónicos impares y un poco de 2.º. |
| Output Gain | ±18 dB | Nivel después del recorte. |
| Oversampling | 2x–16x | Menos aliasing a cambio de CPU. |
| HQ | | Encendido: filtros de fase lineal. Apagado: baja latencia. |
| Auto Ceiling | | Contiene los picos finales, incluidos los que aparecen entre muestras. |
| Ceiling Link | | Encendido: el límite final acompaña a Output Gain. Apagado: queda fijo en Ceiling. Nunca pasa de 0 dBFS. |
| Dither / Shape | 16 o 24 bits | Solo para el último plugin antes de exportar. Shape mueve el ruido a los agudos. |
| Wet / Dry | 0–100 % | Mezcla con la entrada original. |
| MODE (barra inferior) | | Clic: estéreo enlazado al 100 %, 50 % o dual mono. |
| GLUE (modo B) | | Compresor de bus tipo VCA después del recorte: 4:1, ataque de 10 ms, release automático. **Nunca reduce más de 1 dB.** |

Gestos: arrastrar; **Shift** = ajuste fino; doble clic = valor inicial; rueda; clic en el valor para escribirlo.

## Colores de la pantalla

- **Verde** en la onda: el clipper está recortando ese tramo. El halo verde muestra lo que quitó.
- **Rojo** en el medidor: hay recorte. Cada dB en rojo, contado desde arriba, es un dB de reducción.
- **Cian** (modo A) o **gris azulado** (modo B): señal sin recortar.
- **Rosa:** la curva que se aplica al audio. El punto sigue el nivel de entrada.

Los números grandes son en vivo; el recuadro pequeño guarda los máximos. Haz clic en la pantalla para reiniciarlos.

## Compatibilidad

VST3 de 64 bits, mono y estéreo. Windows 10/11 y macOS 10.15+ (Intel y Apple Silicon). Pro Tools no carga VST3: necesita AAX.

Latencia a 2x/4x/8x/16x: 97/109/113/115 muestras en HQ; entre 52 y 54 con HQ apagado. El DAW la compensa.

## Código

```
Source/dsp/ClipCore.h        curvas, saturación y Glue (C++ puro)
Source/dsp/OutputStage.h     Auto Ceiling (pico real) y dither
Source/dsp/ClipperEngine.*   motor: oversampling, mezcla, bypass y telemetría
Source/PluginProcessor.*     parámetros, estado, undo/redo y presets
Source/PluginEditor.*        distribución del panel
Source/gui/                  dibujo: pieles, controles, medidor, curva y onda
Tests/Tests.cpp              pruebas de audio y de estado
preview/                     vista previa web (src/ + index.html generado con tools/)
installer/                   instalador de Windows (Inno Setup)
```

El audio y la interfaz están separados: el motor publica niveles, reducción y columnas de onda en `Telemetry`; la interfaz solo las lee.

```
in ─► 2x–16x ─► Input ─► Saturation ─► CLIP ─► Glue (B) ─► Output ─► Wet/Dry ─► decimación ─► Auto Ceiling ─► Dither ─► Bypass ─► out
```

GitHub Actions descarga **JUCE 8.0.12** al compilar. JUCE 8 se usa bajo AGPLv3 o licencia JUCE: revisa [sus condiciones](https://juce.com/legal/juce-8-licence/) antes de vender el plugin. Tipografía derivada de Roboto (SIL OFL).

Proyecto independiente. StandardCLIP y SSL son marcas de sus propietarios; no hay código suyo aquí ni afiliación con ellos.
