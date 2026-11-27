# Guion de demostración (5–10 minutos)

Requisitos: `VisionLab.exe` desplegado (`dist/VisionLab/`) y la carpeta `samples/`.
Los tiempos son orientativos.

## 0. Arranque (30 s)

1. Abra `VisionLab.exe`.
2. Muestre el menú **Archivo**, **Cámara**, **Procesamiento** (submenús por tema) y la barra de herramientas.
3. Arrastre `samples/monedas.png` sobre la ventana o use **Archivo → Abrir imagen**.
4. Señale la barra de estado: tamaño, canales, calibración, zoom, FPS y valor BGR al mover el ratón.

## 1. Filtros y frecuencia (2 min)

1. Pestaña **Filtros** → *Caja (blur)*, kernel 9 → **Aplicar**. Comente el suavizado.
2. Cambie a *Mediana* y luego *Bilateral* sobre `ruido_sal_pimienta.png` (arrástrelo). La mediana elimina sal y pimienta sin emborronar bordes.
3. *Sobel (magnitud)* y *Scharr X* para bordes.
4. **Editar kernel personalizado** → 3x3, pruebe la matriz de nitidez:

   ```
    0 -1  0
   -1  5 -1
    0 -1  0
   ```

5. Frecuencia: *FFT paso a paso* (radio 30) muestra original, espectro, máscara, espectro filtrado, fase y resultado. Pruebe *paso bajo gaussiano* y *paso alto Butterworth*.
6. **Resultado → Entrada** (`Ctrl+E`) y aplique otro filtro para demostrar el encadenado.

## 2. Histograma y umbral (1.5 min)

1. Abra `imagen_oscura.png`. Pestaña **Histograma** → *Ver histograma*: picos a la izquierda.
2. *Ecualizar histograma* y luego *CLAHE*: mejora visible.
3. *Comparación antes/después* y *CDF* para explicar la transformación.
4. Abra `documento_sombra.png`, pestaña **Umbral**:
   - *Otsu (automática)* falla con la sombra.
   - *Adaptativa (gaussiana)*, bloque 31, C 5: recupera el texto.
5. Pruebe *Triangle* y *Umbral + histograma con la línea T* (se ve el corte sobre el histograma).
6. *inRange HSV* sobre `monedas.png` para binarizar por color.

## 3. Morfología (1 min)

1. Con una imagen binarizada (o active *Binarizar con Otsu antes*):
   - *Apertura* elimina ruido blanco.
   - *Cierre* rellena huecos.
   - *Frontera* y *Gradiente morfológico* para contornos.
   - *Esqueleto morfológico*.
   - *Hit-or-miss* y *Convex hull* (relleno y contorno).
2. **Ver elemento estructurante** para mostrar la cruz, el disco y el rectángulo no cuadrado.

## 4. Segmentación y caracterización (2 min)

1. `monedas.png` → pestaña **Segmentación**:
   - *Otsu + componentes conexas*: instancias coloreadas y conteo.
   - *Watershed con máximos locales*: fronteras en rojo.
   - *K-means* (K=4) y *Mean shift*: segmentación por color.
2. **Resultado → Entrada** (con la máscara/instancias si se desea).
3. Pestaña **Caracterización**:
   - *Métricas de contornos*: área, perímetro, circularidad, solidez, convexidad, centroide y diámetro equivalente en el log.
   - *Exportar métricas CSV* y abrirlo en Excel.
   - *GLCM multidirección*: contraste/entropía/correlación en 0/45/90/135°.
   - *Harris*, *Shi-Tomasi*, *SIFT* y *Momentos de Hu*.

## 5. Calibración (1.5 min)

1. Pestaña **Cámara/Calib.**: columnas 9, filas 6, casilla 25 mm.
2. **Calibrar desde carpeta** → `samples/calibracion/` (18 vistas sintéticas).
3. Muestre la tabla de RMS por vista y el mensaje: 18/18 tableros, RMS ≈ 0.051 px.
4. **Descartar vistas con RMS alto y recalibrar** (demuestra el filtrado).
5. **Guardar calibración como…** en una ruta con tilde/ñ (p. ej. `C:\Users\david\Escritorio\calibración_ñ.yaml`).
6. Con cámara: **Iniciar calibración automática en vivo**, mueva el tablero y use `Ctrl+Espacio` para muestras manuales; al terminar se ve la imagen corregida y los ejes de pose.
7. Active **Mostrar cámara corregida en vivo (remap)** y **Dibujar ejes de pose**.

## 6. Cierre (30 s)

- `Ctrl+Z` para deshacer y **Restaurar original** (`Ctrl+R`).
- Comente que la configuración (última carpeta, pestaña, parámetros) persiste entre sesiones.
- Muestre `README.md`, `docs/TRAZABILIDAD.md` y el `selftest` (133 comprobaciones).

## Plan B sin cámara

Todo el guion funciona con las imágenes de `samples/`; la calibración se demuestra con la carpeta sintética y `VisionLab.exe --calibrate-folder samples\calibracion`.

## Origen de los binarios

- CMake (vía principal): `build/vs2026-x64/Release/VisionLab.exe`.
- MSBuild (vía secundaria): `build/msbuild/Release/VisionLab.exe`.
- Entrega portable: `dist/VisionLab/VisionLab.exe` (generada con `tools/make_dist.ps1`).
