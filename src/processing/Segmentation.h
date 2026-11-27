#pragma once
// SEGMENTACIÓN (SEGMENTACION.md, SEGMENTACION2.md)
#include "Common.h"

namespace proc {

    cv::Mat colorizeLabels(const cv::Mat& labels, int n);

    // op: 0 Canny (a,b = umbrales), 1 K-means (a = K), 2 Otsu + componentes conexas,
    //     3 Watershed clásico, 4 inRange HSV (a..f = Hmin,Hmax,Smin,Smax,Vmin,Vmax),
    //     5 GrabCut (a = iteraciones, b = margen %), 6 Mean shift (a = sp, b = sr),
    //     7 FloodFill / region growing (a = tolerancia),
    //     8 Watershed con máximos locales (a = umbral relativo 1-99).
    Out segmentOp(const cv::Mat& src, int op, int a, int b = 0, int c = 0, int d = 0, int e = 0, int f = 0);

}  // namespace proc
