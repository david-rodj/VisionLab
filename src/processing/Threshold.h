#pragma once
// UMBRALIZACIÓN / BINARIZACIÓN (HISTOGRAMAS, UMBRALIZACION Y BINARIZACION.md)
#include "Common.h"

namespace proc {

    // mode: 0 binaria, 1 binaria inversa, 2 truncamiento, 3 a cero,
    //       4 Otsu, 5 adaptativa media, 6 adaptativa gaussiana,
    //       7 Triangle, 8 Triangle inverso.
    // invertOtsu solo se aplica al modo 4 (y a Triangle si se desea).
    Out thresholdOp(const cv::Mat& src, int mode, int t, int block, double C, bool invertOtsu = false);

    // Binarización por color en HSV. H en [0,179]. Si hmin > hmax se interpreta
    // como un rango que cruza el rojo y se une con dos máscaras.
    Out inRangeHSVOpp(const cv::Mat& src, int hmin, int hmax, int smin, int smax, int vmin, int vmax);

    // Umbral + histograma con la línea del valor usado, apilados.
    Out thresholdWithHistogram(const cv::Mat& src, int mode, int t, int block, double C, bool invertOtsu = false);

}  // namespace proc
