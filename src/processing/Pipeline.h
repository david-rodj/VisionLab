#pragma once
// Despacho único de operaciones (sin Qt). Lo usan la GUI y el worker de cámara.
#include "Common.h"
#include <vector>

namespace proc {

    struct Request {
        int tab = -1;  // 1 Filtros, 2 Histograma, 3 Umbral, 4 Morfología, 5 Segmentación, 6 Caracterización
        int op = 0;
        std::vector<double> params;
        std::vector<double> extra;  // kernel personalizado de filtros (3x3 o 5x5)
    };

    struct PipelineResult {
        cv::Mat img;
        std::string text;
        bool ok = false;
    };

    PipelineResult compute(const cv::Mat& src, const Request& r);

}  // namespace proc
