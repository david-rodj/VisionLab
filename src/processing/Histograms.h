#pragma once
// HISTOGRAMAS (HISTOGRAMAS, UMBRALIZACION Y BINARIZACION.md)
#include "Common.h"

namespace proc {

    // Histograma dibujado. channel: -1 todos, 0 gris, 1 B, 2 G, 3 R.
    // normalized pinta frecuencias relativas; threshold >= 0 dibuja una línea roja.
    cv::Mat drawHistogram(const cv::Mat& src, int channel = -1, bool normalized = false, int threshold = -1);

    // Curva de distribución acumulada (CDF) normalizada.
    cv::Mat drawCDF(const cv::Mat& src, int channel = -1);

    cv::Mat equalizeAny(const cv::Mat& src, int channel = -1);
    cv::Mat claheAny(const cv::Mat& src, double clip, int channel = -1);

    // Estiramiento de contraste por mínimo/máximo (o percentiles 1-99).
    cv::Mat stretchContrast(const cv::Mat& src);

    // Especificación de histograma: aproxima cada canal a una gaussiana (128, 50).
    cv::Mat matchHistogram(const cv::Mat& src);

    // op: 0 ver, 1 ecualizar, 2 CLAHE, 3 histograma tras ecualizar,
    //     4 estiramiento, 5 coincidencia, 6 CDF, 7 histograma normalizado,
    //     8 comparación antes/después, 9 histograma con línea de umbral.
    Out histogramOp(const cv::Mat& src, int op, double clip = 2.0, int channel = -1, int threshold = 127);

}  // namespace proc
