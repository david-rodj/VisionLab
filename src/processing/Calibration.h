#pragma once
// CALIBRACIÓN DE CÁMARA (MODELOS DE CAMARA & CALIBRACION.md)
#include "Common.h"
#include <string>
#include <vector>

namespace proc {

    struct CalibView {
        double rms = 0.0;
        cv::Mat rvec, tvec;
    };

    struct CalibResult {
        bool ok = false;
        cv::Mat K, D;
        cv::Size imageSize;
        double rms = 0.0;
        std::vector<CalibView> views;
        std::string message;
    };

    std::vector<cv::Point3f> objectPoints(cv::Size pattern, float square);

    // Calibra a partir de las esquinas ya detectadas (una entrada por vista).
    CalibResult calibrateFromViews(const std::vector<std::vector<cv::Point2f>>& imgPts,
        cv::Size pattern, float square, cv::Size imageSize);

    // Detecta el tablero en cada imagen y calibra. Ignora las que no lo contienen.
    // outPts, si no es nulo, recibe las esquinas detectadas (para descartar vistas).
    CalibResult calibrateFromImages(const std::vector<cv::Mat>& images, cv::Size pattern,
        float square, int maxViews = 25, int* detected = nullptr,
        std::vector<std::vector<cv::Point2f>>* outPts = nullptr);

    bool estimatePose(const std::vector<cv::Point3f>& obj, const std::vector<cv::Point2f>& img,
        const cv::Mat& K, const cv::Mat& D, cv::Mat& rvec, cv::Mat& tvec);

    void drawAxes(cv::Mat& img, const cv::Mat& K, const cv::Mat& D,
        const cv::Mat& rvec, const cv::Mat& tvec, float length = 50.0f);

    bool saveCalibration(const std::string& path, const CalibResult& result);
    bool loadCalibration(const std::string& path, CalibResult& result);

}  // namespace proc
