#include "Threshold.h"
#include "Histograms.h"
#include <sstream>

namespace proc {

    Out thresholdOp(const cv::Mat& src, int mode, int t, int block, double C, bool invertOtsu) {
        Out o;
        cv::Mat g = toGray(src);
        if (g.empty()) return o;
        double used = t;
        switch (mode) {
        case 0: used = cv::threshold(g, o.img, t, 255, cv::THRESH_BINARY); break;
        case 1: used = cv::threshold(g, o.img, t, 255, cv::THRESH_BINARY_INV); break;
        case 2: used = cv::threshold(g, o.img, t, 255, cv::THRESH_TRUNC); break;
        case 3: used = cv::threshold(g, o.img, t, 255, cv::THRESH_TOZERO); break;
        case 4: {
            const int flag = invertOtsu
                ? (cv::THRESH_BINARY_INV | cv::THRESH_OTSU)
                : (cv::THRESH_BINARY | cv::THRESH_OTSU);
            used = cv::threshold(g, o.img, 0, 255, flag);
            break;
        }
        case 5:
            cv::adaptiveThreshold(g, o.img, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY,
                std::max(3, odd(block)), C);
            break;
        case 6:
            cv::adaptiveThreshold(g, o.img, 255, cv::ADAPTIVE_THRESH_GAUSSIAN_C, cv::THRESH_BINARY,
                std::max(3, odd(block)), C);
            break;
        case 7:
            used = cv::threshold(g, o.img, 0, 255, cv::THRESH_BINARY | cv::THRESH_TRIANGLE);
            break;
        case 8:
            used = cv::threshold(g, o.img, 0, 255, cv::THRESH_BINARY_INV | cv::THRESH_TRIANGLE);
            break;
        default:
            used = cv::threshold(g, o.img, t, 255, cv::THRESH_BINARY);
            break;
        }
        std::ostringstream ss;
        if (mode <= 4 || mode >= 7) {
            ss << "Umbral usado T = " << (int)std::lround(used);
            if (mode == 4) ss << (invertOtsu ? " (Otsu invertido)" : " (Otsu)");
            if (mode == 7) ss << " (Triangle)";
            if (mode == 8) ss << " (Triangle invertido)";
        }
        else {
            ss << "Umbral adaptativo: bloque=" << std::max(3, odd(block)) << ", C=" << C;
        }
        o.text = ss.str();
        return o;
    }

    Out inRangeHSVOpp(const cv::Mat& src, int hmin, int hmax, int smin, int smax, int vmin, int vmax) {
        Out o;
        if (src.empty()) return o;
        cv::Mat hsv;
        cv::cvtColor(toBGR(src), hsv, cv::COLOR_BGR2HSV);
        hmin = std::clamp(hmin, 0, 179);
        hmax = std::clamp(hmax, 0, 179);
        smin = std::clamp(smin, 0, 255);
        smax = std::clamp(smax, 0, 255);
        vmin = std::clamp(vmin, 0, 255);
        vmax = std::clamp(vmax, 0, 255);

        cv::Mat mask;
        if (hmin <= hmax) {
            cv::inRange(hsv, cv::Scalar(hmin, smin, vmin), cv::Scalar(hmax, smax, vmax), mask);
        }
        else {
            cv::Mat m1, m2;
            cv::inRange(hsv, cv::Scalar(hmin, smin, vmin), cv::Scalar(179, smax, vmax), m1);
            cv::inRange(hsv, cv::Scalar(0, smin, vmin), cv::Scalar(hmax, smax, vmax), m2);
            cv::bitwise_or(m1, m2, mask);
        }

        cv::Mat overlay = toBGR(src);
        cv::Mat red(overlay.size(), CV_8UC3, cv::Scalar(0, 0, 255));
        overlay.setTo(cv::Scalar(0, 0, 255), mask);
        cv::Mat blend;
        cv::addWeighted(toBGR(src), 0.35, overlay, 0.65, 0, blend);
        o.img = blend;
        const int count = cv::countNonZero(mask);
        std::ostringstream ss;
        ss << "inRange HSV: H[" << hmin << "," << hmax << "] S[" << smin << "," << smax
            << "] V[" << vmin << "," << vmax << "] -> " << count << " px ("
            << (100.0 * count / std::max(1.0, (double)mask.total())) << "%).";
        o.text = ss.str();
        return o;
    }

    Out thresholdWithHistogram(const cv::Mat& src, int mode, int t, int block, double C, bool invertOtsu) {
        Out bin = thresholdOp(src, mode, t, block, C, invertOtsu);
        Out o;
        // Modos 5 y 6 son adaptativos: no existe un único T que dibujar.
        const bool global = (mode <= 4 || mode >= 7);
        double used = -1.0;
        if (global) {
            // Recupera el T real que devolvió thresholdOp.
            const size_t pos = bin.text.find("T = ");
            if (pos != std::string::npos) used = std::atof(bin.text.c_str() + pos + 4);
        }
        cv::Mat hist = drawHistogram(src, -1, false, used >= 0 ? (int)std::lround(used) : -1);
        cv::Mat binSmall;
        cv::resize(bin.img, binSmall, cv::Size(512, 200), 0, 0, cv::INTER_NEAREST);
        if (binSmall.channels() == 1) cv::cvtColor(binSmall, binSmall, cv::COLOR_GRAY2BGR);
        cv::vconcat(hist, binSmall, o.img);
        if (used >= 0) {
            o.text = bin.text + " | Histograma con la línea del umbral y resultado debajo.";
        }
        else {
            o.text = bin.text + " | Umbral adaptativo: no hay un único T; el histograma se muestra como referencia.";
        }
        return o;
    }

}  // namespace proc
