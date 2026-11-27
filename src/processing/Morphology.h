#pragma once
// MORFOLOGÍA MATEMÁTICA (MORFOLOGIA MATEMATICA FILTROS 3.md)
#include "Common.h"

namespace proc {

    // Vista previa del elemento estructurante (útil para explicar la operación).
    cv::Mat structuringElementPreview(int width, int height, int shape);

    // op: 0 erosión, 1 dilatación, 2 apertura, 3 cierre, 4 gradiente,
    //     5 frontera (X - erosión), 6 gradiente externo, 7 top-hat, 8 bottom-hat,
    //     9 esqueleto morfológico, 10 hit-or-miss, 11 convex hull (relleno),
    //     12 convex hull (contorno sobre la imagen).
    // shape: 0 rectángulo, 1 cruz, 2 elipse. width/height forman el EE (no necesita ser cuadrado).
    cv::Mat morphOp(const cv::Mat& srcIn, int op, int shape, int width, int height, int iters, bool otsuFirst);

}  // namespace proc
