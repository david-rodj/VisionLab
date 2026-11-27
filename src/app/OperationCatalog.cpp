#include "app/OperationCatalog.h"

namespace catalog {

    namespace {

        ParamSpec channelSpec(int defIndex = 0) {
            return ParamSpec::choice("Canal",
                { "Automático (-1)", "Gris (0)", "Azul (1)", "Verde (2)", "Rojo (3)" },
                defIndex, { -1, 0, 1, 2, 3 });
        }

        OperationDef makeFilter(const QString& name, int k, double v, double vmin, double vmax,
            const QString& kLabel = "Tamaño de kernel / radio FFT",
            const QString& vLabel = "Parámetro (σ, α, factor, ángulo, orden)") {
            OperationDef d;
            d.name = name;
            d.params = {
                ParamSpec::integer(kLabel, 1, 301, k),
                ParamSpec::real(vLabel, vmin, vmax, v, 0.1, 2),
                channelSpec()
            };
            return d;
        }

        QVector<OperationDef> buildFilters() {
            QVector<OperationDef> v;
            v << makeFilter("Caja (blur)", 5, 0, -360, 360)
              << makeFilter("Gaussiano", 5, 1.5, 0, 50, "Tamaño de kernel", "Sigma")
              << makeFilter("Mediana", 5, 0, -360, 360)
              << makeFilter("Bilateral", 9, 1.0, 0, 10, "Diámetro", "Sigma de color")
              << makeFilter("Sobel (magnitud)", 3, 0, -360, 360)
              << makeFilter("Laplaciano", 3, 0, -360, 360)
              << makeFilter("Mínimo (erosión gris)", 5, 0, -360, 360)
              << makeFilter("Máximo (dilatación gris)", 5, 0, -360, 360)
              << makeFilter("Nitidez (unsharp mask)", 5, 1.0, 0, 5, "Tamaño de kernel", "Intensidad")
              << makeFilter("Espejo horizontal", 1, 0, -360, 360)
              << makeFilter("Espejo vertical", 1, 0, -360, 360)
              << makeFilter("Afín: escala", 1, 0.5, 0.1, 5, "Tamaño de kernel", "Factor de escala")
              << makeFilter("Afín: rotación", 1, 45, -360, 360, "Tamaño de kernel", "Ángulo (grados)")
              << makeFilter("Afín: cizallamiento", 1, 0.3, -2, 2, "Tamaño de kernel", "Factor de cizalla")
              << makeFilter("Frecuencia: espectro FFT", 1, 0, -360, 360)
              << makeFilter("Frecuencia: paso bajo ideal", 30, 0, -360, 360, "Radio", "No usado")
              << makeFilter("Frecuencia: paso alto ideal", 30, 0, -360, 360, "Radio", "No usado")
              << makeFilter("Scharr X", 3, 0, -360, 360)
              << makeFilter("Scharr Y", 3, 0, -360, 360)
              << makeFilter("Sobel: orientación", 3, 0, -360, 360)
              << makeFilter("Filtro separable gaussiano", 5, 1.5, 0.1, 20, "Tamaño de kernel", "Sigma")
              << makeFilter("FFT paso a paso", 30, 0, -360, 360, "Radio", "No usado")
              << makeFilter("Fase del espectro", 1, 0, -360, 360)
              << makeFilter("FFT paso bajo gaussiano", 30, 2.0, 0.1, 20, "Radio", "Sigma")
              << makeFilter("FFT paso alto gaussiano", 30, 2.0, 0.1, 20, "Radio", "Sigma")
              << makeFilter("FFT paso bajo Butterworth", 30, 2.0, 1, 10, "Radio", "Orden")
              << makeFilter("FFT paso alto Butterworth", 30, 2.0, 1, 10, "Radio", "Orden");
            OperationDef custom;
            custom.name = "Convolución personalizada (kernel editable)";
            custom.params = {
                ParamSpec::integer("Tamaño del kernel (3 o 5)", 3, 5, 3),
                channelSpec()
            };
            v << custom;
            return v;
        }

        QVector<OperationDef> buildHistograms() {
            QVector<OperationDef> v;
            auto def = [](const QString& name, QVector<ParamSpec> params) {
                OperationDef d;
                d.name = name;
                d.params = std::move(params);
                return d;
                };
            v << def("Ver histograma de la entrada", { channelSpec() })
              << def("Ecualizar histograma", { channelSpec() })
              << def("CLAHE (ecualización adaptativa)", { ParamSpec::real("clipLimit", 0.5, 40, 2.0, 0.5, 2), channelSpec() })
              << def("Histograma tras ecualizar", { channelSpec() })
              << def("Estiramiento de contraste", {})
              << def("Coincidencia de histograma (referencia gaussiana)", {})
              << def("CDF (distribución acumulada)", { channelSpec() })
              << def("Histograma normalizado", { channelSpec() })
              << def("Comparación antes / después", { channelSpec() })
              << def("Histograma con línea de umbral", {
                    ParamSpec::integer("Umbral T", 0, 255, 127), channelSpec() });
            return v;
        }

        QVector<OperationDef> buildThresholds() {
            QVector<OperationDef> v;
            const ParamSpec t = ParamSpec::integer("Umbral T", 0, 255, 127);
            const ParamSpec block = ParamSpec::integer("Tamaño de bloque (adaptativa)", 3, 201, 11);
            const ParamSpec c = ParamSpec::real("Constante C (adaptativa)", -50, 50, 2.0, 0.5, 2);
            const ParamSpec inv = ParamSpec::boolean("Invertir (objeto negro sobre fondo blanco)");
            auto def = [](const QString& name, QVector<ParamSpec> params) {
                OperationDef d;
                d.name = name;
                d.params = std::move(params);
                return d;
                };
            v << def("Binaria", { t, block, c, inv })
              << def("Binaria inversa", { t, block, c, inv })
              << def("Truncamiento", { t, block, c, inv })
              << def("A cero (tozero)", { t, block, c, inv })
              << def("Otsu (automática)", { t, block, c, inv })
              << def("Adaptativa (media)", { t, block, c, inv })
              << def("Adaptativa (gaussiana)", { t, block, c, inv })
              << def("Triangle (automática)", { t, block, c, inv })
              << def("Triangle inverso", { t, block, c, inv })
              << def("inRange HSV (binarización por color)", {
                    ParamSpec::integer("H mínimo", 0, 179, 100),
                    ParamSpec::integer("H máximo", 0, 179, 130),
                    ParamSpec::integer("S mínimo", 0, 255, 60),
                    ParamSpec::integer("S máximo", 0, 255, 255),
                    ParamSpec::integer("V mínimo", 0, 255, 40),
                    ParamSpec::integer("V máximo", 0, 255, 255) })
              << def("Umbral + histograma con la línea T", {
                    ParamSpec::choice("Modo de umbral", {
                        "Binaria", "Binaria inversa", "Truncamiento", "A cero", "Otsu",
                        "Adaptativa media", "Adaptativa gaussiana", "Triangle", "Triangle inverso" }, 4,
                        { 0, 1, 2, 3, 4, 5, 6, 7, 8 }),
                    t, block, c, inv });
            return v;
        }

        QVector<OperationDef> buildMorphology() {
            const QVector<QString> names = {
                "Erosión", "Dilatación", "Apertura (erosión→dilatación)",
                "Cierre (dilatación→erosión)", "Gradiente morfológico",
                "Frontera (X − erosión)", "Gradiente externo", "Top-hat", "Bottom-hat",
                "Esqueleto morfológico", "Hit-or-miss (aislados)", "Convex hull (relleno)",
                "Convex hull (contorno sobre la imagen)"
            };
            QVector<OperationDef> v;
            for (int i = 0; i < names.size(); ++i) {
                OperationDef d;
                d.name = names[i];
                d.params = {
                    ParamSpec::choice("Elemento estructurante",
                        { "Rectángulo", "Cruz (+)", "Elipse / disco" }, 0, { 0, 1, 2 }),
                    ParamSpec::integer("Ancho del EE", 1, 99, i >= 11 ? 5 : 5),
                    ParamSpec::integer("Alto del EE", 1, 99, i >= 11 ? 5 : 5),
                    ParamSpec::integer("Iteraciones", 1, 20, 1),
                    ParamSpec::boolean("Binarizar con Otsu antes (morfología binaria)", i >= 9)
                };
                v << d;
            }
            return v;
        }

        QVector<OperationDef> buildSegmentation() {
            QVector<OperationDef> v;
            auto def = [](const QString& name, QVector<ParamSpec> params) {
                OperationDef d;
                d.name = name;
                d.params = std::move(params);
                return d;
                };
            v << def("Bordes: Canny", {
                    ParamSpec::integer("Umbral bajo", 1, 255, 80),
                    ParamSpec::integer("Umbral alto", 1, 255, 160) })
              << def("K-means por color", { ParamSpec::integer("K (clases)", 2, 16, 4) })
              << def("Otsu + componentes conexas (instancias)", {})
              << def("Watershed (semillas por distancia)", {})
              << def("inRange HSV (color)", {
                    ParamSpec::integer("H mínimo", 0, 179, 100),
                    ParamSpec::integer("H máximo", 0, 179, 130),
                    ParamSpec::integer("S mínimo", 0, 255, 60),
                    ParamSpec::integer("S máximo", 0, 255, 255),
                    ParamSpec::integer("V mínimo", 0, 255, 40),
                    ParamSpec::integer("V máximo", 0, 255, 255) })
              << def("GrabCut (rectángulo inicial)", {
                    ParamSpec::integer("Iteraciones", 1, 10, 3),
                    ParamSpec::integer("Margen del rectángulo (%)", 1, 40, 10) })
              << def("Mean shift", {
                    ParamSpec::integer("Radio espacial", 1, 50, 8),
                    ParamSpec::integer("Radio de color", 1, 100, 20) })
              << def("FloodFill / region growing", {
                    ParamSpec::integer("Tolerancia", 1, 100, 15) })
              << def("Watershed con máximos locales", {
                    ParamSpec::integer("Umbral relativo (%)", 1, 99, 30) });
            return v;
        }

        QVector<OperationDef> buildCharacterization() {
            QVector<OperationDef> v;
            auto def = [](const QString& name, QVector<ParamSpec> params) {
                OperationDef d;
                d.name = name;
                d.params = std::move(params);
                return d;
                };
            v << def("Métricas de contornos (área, perímetro, solidez…)", {
                    ParamSpec::integer("Área mínima (px)", 0, 5000, 50) })
              << def("Estadísticas de intensidad", {})
              << def("Textura GLCM (0°)", { ParamSpec::integer("Distancia", 1, 10, 1) })
              << def("Puntos clave SIFT", { ParamSpec::integer("Nº máximo de features", 0, 5000, 500) })
              << def("Puntos clave ORB", { ParamSpec::integer("Nº máximo de features", 1, 5000, 500) })
              << def("Esquinas Shi-Tomasi", { ParamSpec::integer("Nº máximo de esquinas", 1, 5000, 500) })
              << def("Esquinas Harris", {
                    ParamSpec::integer("Umbral de respuesta (%)", 1, 99, 20),
                    ParamSpec::integer("Bloque", 2, 15, 3) })
              << def("Momentos de Hu", {})
              << def("GLCM multidirección (0/45/90/135)", { ParamSpec::integer("Distancia", 1, 10, 1) });
            return v;
        }

    }  // namespace

    const QVector<OperationDef>& filters() { static const QVector<OperationDef> v = buildFilters(); return v; }
    const QVector<OperationDef>& histograms() { static const QVector<OperationDef> v = buildHistograms(); return v; }
    const QVector<OperationDef>& thresholds() { static const QVector<OperationDef> v = buildThresholds(); return v; }
    const QVector<OperationDef>& morphology() { static const QVector<OperationDef> v = buildMorphology(); return v; }
    const QVector<OperationDef>& segmentation() { static const QVector<OperationDef> v = buildSegmentation(); return v; }
    const QVector<OperationDef>& characterization() { static const QVector<OperationDef> v = buildCharacterization(); return v; }

    bool liveSafe(int tab, int op) {
        switch (tab) {
        case 1:  // filtros: bilateral y todos los filtros FFT son pesados
            return op != 3 && op != 15 && op != 16 && op != 21 &&
                op != 23 && op != 24 && op != 25 && op != 26;
        case 2:
            return true;
        case 3:
            return true;
        case 4:  // esqueleto y hull son iterativos
            return op != 9 && op != 10 && op != 11 && op != 12;
        case 5:  // segmentación: K-means, watershed, GrabCut y mean shift
            return op == 0 || op == 2 || op == 4 || op == 7;
        case 6:  // SIFT, ORB, Harris y GLCM
            return op == 0 || op == 1 || op == 5 || op == 7;
        default:
            return false;
        }
    }

}  // namespace catalog
