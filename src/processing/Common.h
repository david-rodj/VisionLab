#pragma once
// Utilidades comunes de procesamiento (sin Qt).
#include <opencv2/opencv.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/geometry.hpp>
#include <algorithm>
#include <string>
#include <vector>

namespace proc {

    struct Out {
        cv::Mat img;
        std::string text;
    };

    cv::Mat toGray(const cv::Mat& src);
    cv::Mat toBGR(const cv::Mat& src);

    // Devuelve una imagen de un solo canal a partir de una fuente BGR o gris.
    // channel: -1 = automático (gris si la fuente ya es gris, si no se conserva),
    //          0 = luminancia (gris), 1 = B, 2 = G, 3 = R.
    cv::Mat selectChannel(const cv::Mat& src, int channel);

    int odd(int k);

    // Normaliza cualquier matriz a CV_8U conservando el número de canales (1 o 3).
    cv::Mat to8U(const cv::Mat& src);

    // Binarización Otsu pensada para que el objeto quede en blanco.
    // invert=true fuerza la clase complementaria.
    cv::Mat otsuForeground(const cv::Mat& src, bool invert = false);

    // Texto con el tipo OpenCV legible (para el log).
    std::string typeName(int type);

}  // namespace proc
