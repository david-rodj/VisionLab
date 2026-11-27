# Trazabilidad — tema, documento, pestaña y funciones

Matriz de correspondencia entre los documentos de la asignatura, la interfaz y el código. Todos los algoritmos viven en `src/processing/` y son OpenCV puro (sin Qt), lo que permite probarlos con `selftest`.

| Tema | Documento fuente | Pestaña | Funciones (núcleo) | Operaciones de la UI |
|---|---|---|---|---|
| Cámara y calibración | `MODELOS DE CAMARA & CALIBRACION.md` | Cámara/Calib. | `calibrateFromViews`, `calibrateFromImages` (detección + subpíxel), `estimatePose`, `drawAxes`, `saveCalibration`, `loadCalibration` | En vivo (captura por pose), desde carpeta, RMS por vista, descarte de outliers, YAML, `solvePnP` + ejes, `remap` |
| Filtros espaciales y afines | `FILTROS1.md` | Filtros | `filterApply` (ops 0–26), `filter2DCustom` | Caja, Gauss, mediana, bilateral, Sobel, Scharr, Laplaciano, mín/máx, unsharp, espejos, escala, rotación, cizalla, separable y kernel editable (op 27) |
| Frecuencia | `FILTROS2 - FRECUENCIAS.md` | Filtros | `fftSpectrum`, `fftPhase`, `fftFilter`, `fftStepByStep`, `shiftDFT` | Espectro, fase, paso a paso, paso bajo/alto ideal, Gaussiano y Butterworth |
| Histogramas | `HISTOGRAMAS, UMBRALIZACION Y BINARIZACION.md` | Histograma | `drawHistogram`, `drawCDF`, `equalizeAny`, `claheAny`, `stretchContrast`, `matchHistogram`, `histogramOp` | Por canal, ecualizar, CLAHE, estiramiento, coincidencia, CDF, normalizado, antes/después, línea de umbral |
| Umbralización | `HISTOGRAMAS, UMBRALIZACION Y BINARIZACION.md` | Umbral | `thresholdOp`, `inRangeHSVOpp`, `thresholdWithHistogram` | Binaria/inversa/trunc/tozero, Otsu (inverso), adaptativa media/gaussiana, Triangle, inRange HSV, umbral + histograma |
| Morfología | `MORFOLOGIA MATEMATICA FILTROS 3.md` | Morfología | `morphOp`, `structuringElementPreview` | Erosión, dilatación, apertura, cierre, gradientes, frontera, top-hat, bottom-hat, esqueleto, hit-or-miss, convex hull y vista previa del EE |
| Segmentación clásica | `SEGMENTACION.md`, `SEGMENTACION2.md` | Segmentación | `segmentOp`, `colorizeLabels` | Canny, K-means, componentes conexas, watershed (distancia y máximos locales), inRange HSV, GrabCut, mean shift, flood fill |
| Caracterización | `CARACTERIZACION.md` | Caracterización | `contourMetrics`, `contourMetricsCSV`, `glcmFeatures`, `characterizeOp` | Métricas ampliadas, estadísticas, GLCM 0°/multidirección, SIFT, ORB, Shi-Tomasi, Harris, Hu y CSV |
| Despacho común | — | Todas | `proc::compute` (`src/processing/Pipeline.cpp`): aquí se despacha la convolución personalizada (op 27) que llama a `filter2DCustom` | Usado por la GUI y por `LiveWorker` |

## Parámetros por pestaña

Los parámetros y sus rangos están centralizados en `src/app/OperationCatalog.cpp`; el panel (`ParamPanel`) los construye dinámicamente y los persiste con `QSettings`. El orden de los parámetros de cada operación coincide con el que interpreta `src/processing/Pipeline.cpp`.

| Pestaña | Índice en `Pipeline` | Parámetros |
|---|---|---|
| Filtros | 1 | `[tamaño/radio, parámetro, canal]` (canal -1/0/1/2/3) |
| Filtros (kernel) | 1, op 27 | `[tamaño 3/5, canal]` + kernel en `Request::extra` |
| Histograma | 2 | Variable por op: `[canal]`, `[clip, canal]` o `[umbral, canal]` |
| Umbral | 3 | `[T, bloque, C, invertir]`; op 9 `[Hmin,Hmax,Smin,Smax,Vmin,Vmax]`; op 10 `[modo,T,bloque,C,invertir]` |
| Morfología | 4 | `[forma, ancho, alto, iteraciones, otsu]` |
| Segmentación | 5 | Variable por op (Canny, K, HSV, GrabCut, mean shift, flood fill, watershed) |
| Caracterización | 6 | `[a, b]` según operación (área mínima, distancia GLCM, nº features, umbral Harris…) |

## Estado de fases del plan

| Fase | Estado | Evidencia |
|---|---|---|
| 0. Build reproducible | Completada | CMake Debug/Release + `.vcxproj`; DLLs desplegadas |
| 1. Bugs P1 | Completada | B01–B18 aplicados (clone, Unicode, YAML validado, Sobel/Scharr, FFT, Otsu, K-means, LUT, 4 canales, etc.) |
| 1.5. División de `Processing` | Completada | `processing/*.h/.cpp`, librería `visionlab_processing`, `selftest` y `--selftest` |
| 2. Menú y UX | Completada | `QMenuBar`, `QToolBar`, `QStatusBar`, `ParamPanel`, `ImageView`, historial, `QSettings`, drag & drop |
| 3. Cobertura temática | Completada | Operaciones nuevas en las 7 pestañas (ver tabla) |
| 4. Rendimiento y calidad | Completada | `LiveWorker` + descarte de frames, lista de operaciones no aptas en vivo, `remap`, LUT, `calcHist`, downscale K-means, `selftest` |
| 5. Entrega | Completada | `README.md`, `samples/`, `docs/`, `tools/make_dist.ps1`, `dist/VisionLab/`, guion de demo |
| 6. Correcciones K01–K10 | Completada | Kernel personalizado sincronizado (K01), DLL de OpenCV en `selftest` (K02), `selftest.exe` en MSBuild (K03), CLI (K04), `per_view_rms` del YAML (K05), texto de umbral adaptativo (K06), `liveSafe` (K07), cierre del worker (K08), includes y `original_` (K09), documentación y privacidad (K10) |
| 7. Reorganización | Completada | `src/app` + `src/processing` + `msvc/` + `build/` + `dist/`; `VisionLab.sln`/`.slnx`; incluye resueltos desde `src/` |

## Pruebas

- `selftest` recorre 133 comprobaciones: filtros 0–26, histogramas 0–9, umbrales 0–10, morfología 0–12, segmentación 0–8, caracterización 0–8, pipeline y calibración sintética.
- Disponible en las dos vías de compilación: `build/vs2026-x64/Release/selftest.exe` (CMake) y `build/msbuild/Release/selftest.exe` (MSBuild).
- `VisionLab.exe --calibrate-folder samples\calibracion` detecta 18/18 tableros y obtiene RMS ≈ 0.051 px.
