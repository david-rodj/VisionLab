#include "SelfTest.h"
#include "Common.h"
#include "Filters.h"
#include "Histograms.h"
#include "Threshold.h"
#include "Morphology.h"
#include "Segmentation.h"
#include "Characterization.h"
#include "Calibration.h"
#include "Pipeline.h"
#include <iostream>
#include <string>

namespace proc {

    cv::Mat selftestSample() {
        cv::Mat img(240, 320, CV_8UC3, cv::Scalar(40, 40, 40));
        cv::rectangle(img, cv::Rect(40, 60, 140, 110), cv::Scalar(230, 230, 230), -1);
        cv::circle(img, cv::Point(240, 120), 45, cv::Scalar(90, 180, 250), -1);
        cv::line(img, cv::Point(10, 10), cv::Point(300, 220), cv::Scalar(0, 200, 0), 3);
        cv::putText(img, "VisionLab", cv::Point(30, 30), cv::FONT_HERSHEY_SIMPLEX, 0.8,
            cv::Scalar(255, 255, 255), 2);
        return img;
    }

    int selfTest() {
        int pass = 0, fail = 0;
        auto check = [&](bool ok, const std::string& name) {
            if (ok) {
                ++pass;
            }
            else {
                ++fail;
                std::cout << "[FALLO] " << name << "\n";
            }
            };

        const cv::Mat bgr = selftestSample();
        const cv::Mat gray = toGray(bgr);
        check(!bgr.empty() && gray.type() == CV_8UC1, "imagen sintética y conversión a gris");

        // Filtros espaciales, afines y de frecuencia (0..26).
        {
            for (int op = 0; op <= 26; ++op) {
                int k = 5;
                double v = 0.0;
                switch (op) {
                case 2: k = 5; break;
                case 3: k = 9; v = 1.0; break;
                case 4: k = 3; break;
                case 5: k = 3; break;
                case 8: k = 5; v = 1.0; break;
                case 11: v = 0.5; break;
                case 12: v = 45.0; break;
                case 13: v = 0.3; break;
                case 15:
                case 16: k = 30; break;
                case 20: v = 1.5; break;
                case 21: k = 30; break;
                case 23:
                case 24:
                case 25:
                case 26: k = 30; v = 2.0; break;
                default: break;
                }
                const cv::Mat out = filterApply(bgr, op, k, v, -1);
                check(!out.empty() && out.depth() == CV_8U && (out.channels() == 1 || out.channels() == 3),
                    "filtro op=" + std::to_string(op));
            }
            const cv::Mat outGray = filterApply(gray, 4, 5, 0.0, -1);
            check(!outGray.empty() && outGray.depth() == CV_8U, "filtro en gris");

            const cv::Matx33f sharpen(0, -1, 0, -1, 5, -1, 0, -1, 0);
            const cv::Mat kernel(sharpen);
            const cv::Mat custom = filter2DCustom(bgr, kernel, -1);
            check(!custom.empty() && custom.type() == CV_8UC3, "convolución personalizada 3x3");
            check(!fftStepByStep(gray, 30, 0).empty(), "FFT paso a paso");
        }

        // Histogramas.
        for (int op = 0; op <= 9; ++op) {
            const Out o = histogramOp(bgr, op, 2.0, -1, 127);
            check(!o.img.empty() && !o.text.empty(), "histograma op=" + std::to_string(op));
        }
        const Out histGray = histogramOp(gray, 6, 2.0, 0);
        check(!histGray.img.empty(), "CDF en gris");

        // Umbralización, incluida la variante Otsu invertida, inRange y histograma.
        for (int mode = 0; mode <= 8; ++mode) {
            const Out o = thresholdOp(bgr, mode, 127, 11, 2.0, false);
            check(!o.img.empty() && o.img.depth() == CV_8U, "umbral mode=" + std::to_string(mode));
        }
        {
            const Out normal = thresholdOp(bgr, 4, 0, 11, 2.0, false);
            const Out invert = thresholdOp(bgr, 4, 0, 11, 2.0, true);
            check(!normal.img.empty() && !invert.img.empty() &&
                cv::countNonZero(normal.img != invert.img) > 0,
                "Otsu invertido produce una imagen distinta");
            const Out hsv = inRangeHSVOpp(bgr, 100, 130, 60, 255, 40, 255);
            check(!hsv.img.empty(), "inRange HSV");
            const Out withHist = thresholdWithHistogram(bgr, 4, 127, 11, 2.0, false);
            check(!withHist.img.empty(), "umbral + histograma");
        }

        // Morfología, incluida la ampliada.
        for (int op = 0; op <= 12; ++op) {
            for (int shape = 0; shape < 3; ++shape) {
                const cv::Mat out = morphOp(bgr, op, shape, 5, 7, 1, false);
                check(!out.empty(), "morfología op=" + std::to_string(op) + " shape=" + std::to_string(shape));
            }
            const cv::Mat bin = morphOp(bgr, op, 0, 5, 5, 1, true);
            check(!bin.empty() && bin.depth() == CV_8U, "morfología Otsu op=" + std::to_string(op));
        }
        check(!structuringElementPreview(7, 5, 2).empty(), "vista previa del EE");

        // Segmentación.
        for (int op = 0; op <= 8; ++op) {
            int a = 80, b = 160, c = 50, d = 255, e = 50, f = 255;
            if (op == 1) a = 4;
            if (op == 4) { a = 0; b = 179; c = 50; d = 255; e = 50; f = 255; }
            if (op == 5) { a = 3; b = 10; }
            if (op == 6) { a = 8; b = 20; }
            if (op == 7) a = 15;
            if (op == 8) a = 30;
            const Out o = segmentOp(bgr, op, a, b, c, d, e, f);
            check(!o.img.empty() && !o.text.empty(), "segmentación op=" + std::to_string(op));
        }

        // Caracterización.
        for (int op = 0; op <= 8; ++op) {
            const Out o = characterizeOp(bgr, op, 30, 2);
            check(!o.img.empty() && !o.text.empty(), "caracterización op=" + std::to_string(op));
        }
        check(!contourMetricsCSV(bgr, 30).empty(), "CSV de métricas de contornos");

        // Pipeline (misma ruta que usa la GUI y el worker).
        {
            Request r;
            r.tab = 1;
            r.op = 1;
            r.params = { 5, 1.5, -1 };
            const PipelineResult pr = compute(bgr, r);
            check(pr.ok && !pr.img.empty(), "pipeline filtros");
            Request r2;
            r2.tab = 3;
            r2.op = 4;
            r2.params = { 0, 11, 2.0, 0 };
            check(compute(bgr, r2).ok, "pipeline umbral");
        }

        // Calibración sintética: 6 vistas de un tablero 9x6 perfectamente proyectadas.
        {
            const cv::Size pattern(9, 6);
            const cv::Size imageSize(640, 480);
            const std::vector<cv::Point3f> obj = objectPoints(pattern, 25.0f);
            const cv::Matx33d Kx(600, 0, 320, 0, 600, 240, 0, 0, 1);
            cv::Mat K(Kx);
            const cv::Vec<double, 5> dcoef(0.1, -0.05, 0.001, 0.001, 0.0);
            const cv::Mat D(dcoef);
            std::vector<std::vector<cv::Point2f>> views;
            for (int i = 0; i < 6; ++i) {
                const cv::Vec3d rv(0.2 * i, 0.1 * i, 0.05 * i);
                const cv::Vec3d tv(-80.0 + 10.0 * i, -60.0 + 5.0 * i, 500.0);
                const cv::Mat rvec(rv), tvec(tv);
                std::vector<cv::Point2f> proj;
                cv::projectPoints(obj, rvec, tvec, K, D, proj);
                views.push_back(proj);
            }
            const CalibResult cal = calibrateFromViews(views, pattern, 25.0f, imageSize);
            check(cal.ok && cal.rms < 1.0 && cal.views.size() == views.size(), "calibración sintética");
            check(!cal.message.empty(), "mensaje de calibración");
        }

        // Utilidades.
        check(odd(0) == 1 && odd(4) == 5 && odd(7) == 7, "odd()");
        check(selectChannel(bgr, 0).channels() == 1 && selectChannel(bgr, 1).channels() == 1,
            "selectChannel");
        {
            cv::Mat labels(20, 20, CV_32S, cv::Scalar(0));
            labels(cv::Rect(5, 5, 10, 10)).setTo(1);
            const cv::Mat colored = colorizeLabels(labels, 2);
            check(!colored.empty() && colored.type() == CV_8UC3, "colorizeLabels con LUT");
        }

        std::cout << "Autocomprobacion: " << pass << " OK, " << fail << " fallos.\n";
        return fail == 0 ? 0 : 1;
    }

}  // namespace proc
