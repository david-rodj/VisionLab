#pragma once
// FILTROS (FILTROS1.md, FILTROS2 - FRECUENCIAS.md)
#include "Common.h"

namespace proc {

    // Intercambia los cuadrantes de una matriz (centra el origen de la FFT).
    void shiftDFT(cv::Mat& m);

    // Espectro de magnitud en escala logarítmica y normalizado a [0,1] (CV_32F).
    cv::Mat fftSpectrum(const cv::Mat& gray);

    // Fase del espectro normalizada a [0,1] (CV_32F).
    cv::Mat fftPhase(const cv::Mat& gray);

    // Filtro en frecuencia. type: 0 ideal, 1 Gaussiano, 2 Butterworth.
    // order solo se usa en Butterworth.
    cv::Mat fftFilter(const cv::Mat& gray, bool lowpass, int radius, int type = 0, double order = 2.0);

    // Rejilla didáctica con los pasos de la FFT (original, espectro, máscara,
    // espectro filtrado, fase y resultado).
    cv::Mat fftStepByStep(const cv::Mat& gray, int radius = 30, int type = 0);

    // Filtros espaciales, afines y de frecuencia.
    // op: 0 caja, 1 Gaussiano, 2 mediana, 3 bilateral, 4 Sobel (magnitud),
    //     5 Laplaciano, 6 mínimo, 7 máximo, 8 unsharp, 9 espejo H, 10 espejo V,
    //     11 escala, 12 rotación, 13 cizallamiento, 14 FFT espectro,
    //     15 FFT paso bajo ideal, 16 FFT paso alto ideal, 17 Scharr X,
    //     18 Scharr Y, 19 orientación de Sobel, 20 separable Gaussiano,
    //     21 FFT paso a paso, 22 FFT fase, 23 FFT paso bajo Gaussiano,
    //     24 FFT paso alto Gaussiano, 25 FFT paso bajo Butterworth,
    //     26 FFT paso alto Butterworth.
    // channel: -1 automático, 0 gris, 1 B, 2 G, 3 R.
    cv::Mat filterApply(const cv::Mat& src, int op, int k, double v, int channel = -1);

    // Convolución genérica con un kernel editable (3x3 o 5x5).
    cv::Mat filter2DCustom(const cv::Mat& src, const cv::Mat& kernel, int channel = -1);

}  // namespace proc
