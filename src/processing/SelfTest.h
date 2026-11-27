#pragma once
// Autocomprobación sin interfaz: recorre todas las operaciones sobre una imagen sintética.
// Se ejecuta con `VisionLab.exe --selftest` y con el objetivo `selftest`.
#include <opencv2/opencv.hpp>

namespace proc {

    cv::Mat selftestSample();
    int selfTest();

}  // namespace proc
