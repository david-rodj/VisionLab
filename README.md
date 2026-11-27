# VisionLab — Laboratorio de Visión Artificial

Aplicación de escritorio para prácticas de visión artificial con **OpenCV 5.0**, **Qt 6.12.1** y **C++20**. Incluye siete módulos (cámara/calibración, filtros, histogramas, umbralización, morfología, segmentación y caracterización), visores con zoom/pan, menú, panel de parámetros dinámico, historial y autocomprobación sin interfaz.

![Vista de la aplicación](docs/captura_filtros.png)

## Nombre

- **Nombre del proyecto:** **VisionLab — Laboratorio de Visión Artificial**.
- **Nombre del repositorio:** `VisionLab` (`origin`: https://github.com/david-rodj/VisionLab.git).
- **Ejecutables:** `VisionLab.exe` (aplicación de escritorio) y `selftest.exe` (autocomprobación de consola).

## Ramificación

- **Rama activa:** `master`, alineada con `origin/master` en el remoto `origin` (GitHub).
- **Modelo de trabajo:** una única línea de desarrollo; no hay ramas de trabajo ni etiquetas adicionales. Los cambios se integran directamente en `master`.
- **Artefactos versionados:** se versionan fuentes, proyectos, documentación y muestras. `build/` y `dist/` están excluidos mediante `.gitignore`; la entrega portable se genera desde `master` con `.\tools\make_dist.ps1`.
- **Ramificación funcional:** el código se divide en siete módulos —cámara/calibración, filtros, histogramas, umbralización, morfología, segmentación y caracterización—, cada uno con una pestaña propia en la interfaz.

## Descripción de arquitectura

VisionLab es una aplicación por capas con un núcleo de procesamiento independiente de la interfaz:

| Capa | Ubicación | Responsabilidad |
|---|---|---|
| Entrada y datos | `src/app/MainWindow.cpp`, `LiveWorker.cpp`, `FrameUtils.*` | Captura de cámara, apertura de imágenes, conversión `cv::Mat` ↔ `QImage`, historial y procesamiento en segundo plano del modo en vivo. |
| Núcleo de procesamiento | `src/processing/` | Algoritmos de OpenCV puro, sin dependencias de Qt: filtros, histogramas, umbrales, morfología, segmentación, caracterización, calibración y despacho común en `Pipeline.cpp` (`proc::compute`). |
| Interfaz de usuario | `src/app/` | `QMainWindow`, visores `QGraphicsView` con zoom/pan, panel dinámico de parámetros, catálogo de operaciones y persistencia con `QSettings`. |
| Arranque y CLI | `src/main.cpp`, `src/Processing.h` | Punto de entrada, opciones `--selftest`, `--calibrate-folder`, `--open` y `--apply`, y cabecera umbrella del núcleo. |
| Construcción | `CMakeLists.txt`, `CMakePresets.json`, `cmake/DeployOpenCV.cmake`, `msvc/` | Vía principal CMake y vía secundaria MSBuild; despliegue automático de DLL de Qt y OpenCV. |
| Pruebas y entrega | `tests/selftest.cpp`, `tools/`, `samples/`, `docs/`, `dist/` | 133 comprobaciones automáticas, generación de muestras, capturas y paquete portable. |

**Flujo de datos:** imagen o cámara → `source_` → `proc::Request` → `proc::compute()` → `result_` → visor de salida. En modo en vivo, `LiveWorker` ejecuta la última operación en un `QThread` y descarta frames si está ocupado; las operaciones pesadas conservan el último resultado. Como el núcleo no depende de Qt, `selftest` también se compila como aplicación de consola. El detalle de carpetas está en la sección **Estructura**.

## Requisitos

| Componente | Versión / ruta usada |
|---|---|
| Windows | 10/11 x64 |
| Visual Studio | 2026 Community, MSVC 14.51 (v145) |
| Qt | 6.12.1 MSVC 2022 64 bits, `C:\Qt\6.12.1\msvc2022_64` |
| OpenCV | 5.0 precompilado MSVC x64, `C:\Users\david\Downloads\opencv\build` |
| CMake | 4.3.1 (el que trae VS 2026) o 3.30.5 (Qt) |
| Python (opcional) | 3.10+ con Pillow/numpy para regenerar `samples/` |

> El generador `Visual Studio 18 2026` requiere el CMake de VS 2026 (`C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`). El CMake de Qt (3.30.5) no conoce ese generador y se usa solo con Ninja.

## Compilación con CMake (vía principal)

```powershell
$cmake = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
& $cmake --preset vs2026-x64
& $cmake --build build/vs2026-x64 --config Release
& $cmake --build build/vs2026-x64 --config Debug
```

Salidas:

- `build/vs2026-x64/Release/VisionLab.exe`
- `build/vs2026-x64/Debug/VisionLab.exe`
- `build/vs2026-x64/Release/selftest.exe`

`CMakePresets.json` define `CMAKE_PREFIX_PATH` (Qt) y `OpenCV_DIR`. Si cambia la instalación, edite esos valores.

### Alternativa Ninja

Requiere una consola con `vcvars64.bat` cargado:

```powershell
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --preset ninja-msvc
& "C:\Qt\Tools\CMake_64\bin\cmake.exe" --build build/ninja-msvc
```

## Compilación con Visual Studio (vía secundaria)

Abra `VisionLab.slnx` (o `VisionLab.sln`) en VS 2026 y compile `Debug|x64` o `Release|x64`. La solución contiene dos proyectos en `msvc/`:

- `VisionLab.vcxproj`: la aplicación Qt. Incluye `..\src` en los includes, genera el `moc` como *Custom Build* para `MainWindow.h`, `ImageView.h`, `ParamPanel.h` y `LiveWorker.h` (salida en `msvc/generated/`), usa `Qt6EntryPoint.lib`, subsistema Windows y `C++20`, y en *Post-Build* copia las DLL de OpenCV y ejecuta `windeployqt`.
- `selftest.vcxproj`: la autocomprobación de consola (`tests/selftest.cpp` + `src/processing/`), sin Qt.

```powershell
$msbuild = "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"
& $msbuild VisionLab.sln /p:Configuration=Release /p:Platform=x64
& $msbuild VisionLab.sln /p:Configuration=Debug  /p:Platform=x64
```

Salidas: `build/msbuild/Release/VisionLab.exe` y `build/msbuild/Release/selftest.exe`.

## Ejecución

```powershell
build/vs2026-x64/Release/VisionLab.exe
```

Opciones de línea de comandos:

| Opción | Efecto |
|---|---|
| `--selftest` | Ejecuta las 133 comprobaciones de procesamiento y devuelve 0 si pasan. |
| `--calibrate-folder <carpeta> [cols] [rows] [casilla_mm]` | Calibra sin interfaz con las fotos de un tablero. Por defecto 9x6 y 25 mm. |
| `--open <imagen>` | Abre una imagen al arrancar. |
| `--apply <pestaña> <operación>` | Aplica una operación al arrancar (útil para demos y capturas). Funciona con o sin `--open`. |

Ejemplo:

```powershell
VisionLab.exe --open samples\monedas.png --apply 1 1
# calibración con un tablero 7x5 de 20 mm
VisionLab.exe --calibrate-folder samples\calibracion 9 6 25
```

## Interfaz

- **Menú**: Archivo, Cámara, Procesamiento (un submenú por tema), Ver y Ayuda.
- **Barra de herramientas**: abrir, cámara, capturar, guardar, resultado→entrada, restaurar, deshacer, ajustar/1:1 y modo en vivo.
- **Panel dinámico**: cada operación muestra solo sus parámetros, con valores por defecto coherentes.
- **Visores**: zoom con rueda, pan con arrastre, doble clic para 1:1/ajustar, coordenadas y valor BGR del píxel en la barra de estado.
- **Historial**: `Ctrl+Z` deshace hasta 20 estados; `Ctrl+R` restaura la primera imagen abierta.
- **Ciclo de vida del resultado**: se borra al cambiar de módulo o al abrir otra imagen. Con la cámara encendida y el modo en vivo apagado, el último resultado se mantiene visible mientras la entrada se actualiza. Al detener la cámara se limpia la entrada (no queda el frame congelado) y el resultado se conserva para poder guardarlo.
- **Ajustes persistentes**: geometría, última carpeta, pestaña, parámetros por operación y modo en vivo (`QSettings`).
- **Drag & drop** de imágenes sobre la ventana.
- **Modo en vivo**: la última operación se ejecuta en un worker (`QThread`); si el worker está ocupado se descarta el frame. Las operaciones pesadas se omiten con aviso.

### Atajos

| Atajo | Acción |
|---|---|
| `Ctrl+O` | Abrir imagen |
| `Ctrl+S` | Guardar resultado |
| `Ctrl+E` | Resultado → Entrada |
| `Ctrl+R` | Restaurar original |
| `Ctrl+Z` | Deshacer |
| `Ctrl+K` | Iniciar/detener cámara |
| `Ctrl+F` | Capturar frame |
| `Ctrl+0` / `Ctrl+1` | Ajustar a ventana / 1:1 |
| `Ctrl+Espacio` | Muestra manual de calibración |

## Módulos

| Pestaña | Operaciones principales |
|---|---|
| Cámara/Calib. | Calibración en vivo y desde carpeta, cornerSubPix, RMS por vista, descarte de vistas malas, YAML, `solvePnP` + ejes, `remap`. |
| Filtros | Caja, Gaussiano, mediana, bilateral, Sobel/Scharr, Laplaciano, mín/máx, unsharp, afinidades, FFT (espectro, fase, paso a paso, ideal/Gaussiano/Butterworth, paso bajo/alto) y kernel editable 3x3/5x5. |
| Histograma | Histograma por canal, ecualización, CLAHE, estiramiento, coincidencia con gaussiana, CDF, normalizado, comparación antes/después y línea de umbral. |
| Umbral | Binaria, inversa, truncamiento, tozero, Otsu (con inversión), adaptativa media/gaussiana, Triangle, inRange HSV y umbral + histograma. |
| Morfología | Erosión, dilatación, apertura, cierre, gradientes, frontera, top-hat, bottom-hat, esqueleto, hit-or-miss, convex hull y vista previa del EE (rectangular no cuadrado). |
| Segmentación | Canny, K-means, componentes conexas, watershed (semilla por distancia y máximos locales), inRange HSV, GrabCut, mean shift y flood fill. |
| Caracterización | Métricas ampliadas de contornos (solidez, convexidad, extent, centroide, orientación, diámetro equivalente), estadísticas, GLCM 0° y multidirección, SIFT, ORB, Shi-Tomasi, Harris y momentos de Hu. Exportación CSV. |

## Calibración

1. Elija columnas/filas interiores del tablero y el tamaño de casilla.
2. **En vivo**: inicie la cámara y la calibración; se captura una muestra cada >1.5 s si el tablero cambió de pose. `Ctrl+Espacio` captura manualmente.
3. **Desde carpeta**: seleccione una carpeta con 15–25 fotos. El programa detecta los tableros, calibra y muestra el RMS de cada vista.
4. Use **Descartar vistas con RMS alto y recalibrar** para eliminar las peores.
5. Guarde el YAML (por defecto `camera_calibration.yaml` junto al `.exe`). Se admiten rutas con tildes y ñ.
6. Active **Mostrar cámara corregida en vivo (remap)** y **Dibujar ejes de pose**.

Las muestras sintéticas de `samples/calibracion/` permiten probar el flujo completo sin cámara:

```powershell
VisionLab.exe --calibrate-folder samples\calibracion
```

Con las 18 muestras de fábrica se detectan 18/18 tableros con un RMS global de ≈ 0.051 px (peor vista ≈ 0.062 px). El tamaño del tablero y la casilla se pueden indicar: `--calibrate-folder <carpeta> <cols> <rows> <casilla_mm>`.

## Pruebas

```powershell
build\vs2026-x64\Release\selftest.exe
# o
build\vs2026-x64\Release\VisionLab.exe --selftest
# la vía MSBuild genera su propio ejecutable
build\msbuild\Release\selftest.exe
```

Cubren filtros, histogramas, umbrales, morfología, segmentación, caracterización, el pipeline completo y una calibración sintética. También hay un `ctest`:

```powershell
& $cmake --build build/vs2026-x64 --config Release --target selftest
ctest --test-dir build/vs2026-x64 -C Release --output-on-failure
```

## Estructura

```
CMakeLists.txt / CMakePresets.json / VisionLab.sln / VisionLab.slnx
cmake/DeployOpenCV.cmake   copia de las DLL de OpenCV junto a los .exe
src/
  main.cpp                  punto de entrada y CLI
  Processing.h              cabecera umbrella del núcleo
  app/                      interfaz Qt (MainWindow, ImageView, ParamPanel,
                            OperationCatalog, FrameUtils, LiveWorker)
  processing/               núcleo OpenCV puro (Common, Filters, Histograms,
                            Threshold, Morphology, Segmentation,
                            Characterization, Calibration, Pipeline, SelfTest)
msvc/                       proyectos de Visual Studio (VisionLab, selftest)
tests/selftest.cpp          autocomprobación de consola
samples/                    imágenes sintéticas para cada tema
docs/                       TRAZABILIDAD.md, DEMO.md, capturas
tools/                      generate_samples.py, make_dist.ps1, capture_gui.ps1
build/                      artefactos de CMake y MSBuild (generado)
dist/                       despliegue portable (generado)
```

Regla de la estructura: `src/` solo contiene fuentes, `msvc/` solo proyectos, y `build/` y `dist/` solo artefactos generados. Todos los includes se resuelven desde `src/`.

## Despliegue

`windeployqt` y las DLL de OpenCV se copian automáticamente junto al `.exe`. Para una entrega portable:

```powershell
.\tools\make_dist.ps1
```

Genera `dist/VisionLab/` con el ejecutable, DLL de Qt/OpenCV, plugins `platforms/`, `samples/` y `docs/`, y comprueba que existan `VisionLab.exe`, las DLL de Qt, `opencv_world500.dll` y `platforms/qwindows.dll`.

Para regenerar la captura del README:

```powershell
.\tools\capture_gui.ps1 -Output docs\captura_filtros.png
```

## Limitaciones

- Segmentación semántica/panóptica con redes (U-Net, Mask R-CNN, Mask2Former) queda fuera de alcance: requeriría un `.onnx` y `cv::dnn`; la pestaña deja el flujo clásico preparado.
- SURF/BRIEF no se usan (patentes/contrib); se ofrecen SIFT y ORB.
- La cámara se abre con DSHOW y, si falla, MSMF.

## Documentación

- [docs/TRAZABILIDAD.md](docs/TRAZABILIDAD.md): tema → documento → pestaña → funciones.
- [docs/DEMO.md](docs/DEMO.md): guion de demostración de 5–10 minutos.
