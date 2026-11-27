#pragma once
// CARACTERIZACIÓN (CARACTERIZACION.md)
#include "Common.h"
#include <vector>

namespace proc {

    struct ContourMetric {
        int id = 0;
        int contourIndex = 0;
        double area = 0.0;
        double perimeter = 0.0;
        double circularity = 0.0;
        double aspect = 0.0;
        double extent = 0.0;
        double solidity = 0.0;
        double convexity = 0.0;
        double cx = 0.0, cy = 0.0;
        double orientation = 0.0;  // grados
        double equivDiameter = 0.0;
    };

    struct GlcmFeatures {
        double contrast = 0.0;
        double homogeneity = 0.0;
        double energy = 0.0;
        double entropy = 0.0;
        double correlation = 0.0;
    };

    std::vector<ContourMetric> contourMetrics(const cv::Mat& src, double minArea);
    std::string contourMetricsCSV(const cv::Mat& src, double minArea);
    GlcmFeatures glcmFeatures(const cv::Mat& gray, int distance, double angleDeg, int levels = 16);

    // op: 0 métricas de contornos, 1 estadísticas de intensidad, 2 GLCM 0°,
    //     3 SIFT, 4 ORB, 5 esquinas Shi-Tomasi, 6 Harris,
    //     7 momentos de Hu, 8 GLCM multidirección.
    Out characterizeOp(const cv::Mat& src, int op, int a, int b = 0);

}  // namespace proc
