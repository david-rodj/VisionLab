#include "Segmentation.h"
#include <sstream>
#include <vector>

namespace proc {

    namespace {

        cv::Mat overlayMask(const cv::Mat& src, const cv::Mat& mask, const cv::Scalar& color) {
            cv::Mat base = toBGR(src);
            cv::Mat painted = base.clone();
            painted.setTo(color, mask);
            cv::Mat out;
            cv::addWeighted(base, 0.45, painted, 0.55, 0, out);
            return out;
        }

        cv::Mat binaryMask(const cv::Mat& src) {
            cv::Mat bin = otsuForeground(src);
            cv::Mat opened;
            cv::morphologyEx(bin, opened, cv::MORPH_OPEN, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3)));
            return opened;
        }

    }  // namespace

    cv::Mat colorizeLabels(const cv::Mat& labels, int n) {
        n = std::max(1, n);
        std::vector<cv::Vec3b> palette(n);
        cv::RNG rng(12345);
        palette[0] = cv::Vec3b(0, 0, 0);
        for (int i = 1; i < n; ++i) {
            palette[i] = cv::Vec3b((uchar)rng.uniform(60, 255), (uchar)rng.uniform(60, 255), (uchar)rng.uniform(60, 255));
        }
        if (n <= 256) {
            cv::Mat lutB(1, 256, CV_8U, cv::Scalar(0));
            cv::Mat lutG(1, 256, CV_8U, cv::Scalar(0));
            cv::Mat lutR(1, 256, CV_8U, cv::Scalar(0));
            for (int i = 0; i < n; ++i) {
                lutB.at<uchar>(0, i) = palette[i][0];
                lutG.at<uchar>(0, i) = palette[i][1];
                lutR.at<uchar>(0, i) = palette[i][2];
            }
            cv::Mat idx;
            labels.convertTo(idx, CV_8U);
            cv::Mat b, g, r;
            cv::LUT(idx, lutB, b);
            cv::LUT(idx, lutG, g);
            cv::LUT(idx, lutR, r);
            cv::Mat out;
            cv::merge(std::vector<cv::Mat>{ b, g, r }, out);
            return out;
        }
        cv::Mat out(labels.size(), CV_8UC3);
        for (int y = 0; y < labels.rows; ++y) {
            for (int x = 0; x < labels.cols; ++x) {
                const int l = labels.at<int>(y, x);
                out.at<cv::Vec3b>(y, x) = palette[std::clamp(l, 0, n - 1)];
            }
        }
        return out;
    }

    Out segmentOp(const cv::Mat& src, int op, int a, int b, int c, int d, int e, int f) {
        Out o;
        if (src.empty()) return o;
        cv::Mat src3 = toBGR(src);
        switch (op) {
        case 0: {
            cv::Mat g = toGray(src), bl;
            cv::GaussianBlur(g, bl, cv::Size(5, 5), 1.4);
            cv::Canny(bl, o.img, std::max(1, a), std::max(a + 1, b));
            o.text = "Canny: umbral bajo=" + std::to_string(a) + ", alto=" + std::to_string(b);
            break;
        }
        case 1: {
            const int K = std::max(2, a);
            const int maxDim = 640;
            const double sc = std::min(1.0, (double)maxDim / std::max(src3.cols, src3.rows));
            cv::Mat small;
            if (sc < 1.0) cv::resize(src3, small, cv::Size(), sc, sc, cv::INTER_AREA);
            else small = src3;
            cv::Mat data;
            small.convertTo(data, CV_32F);
            data = data.reshape(1, small.rows * small.cols);
            cv::Mat labels, centers;
            cv::setRNGSeed(12345);
            cv::kmeans(data, K, labels,
                cv::TermCriteria(cv::TermCriteria::EPS + cv::TermCriteria::COUNT, 10, 1.0),
                3, cv::KMEANS_PP_CENTERS, centers);
            cv::Mat smallOut(small.size(), CV_8UC3);
            for (int y = 0; y < small.rows; ++y) {
                for (int x = 0; x < small.cols; ++x) {
                    const int l = labels.at<int>(y * small.cols + x, 0);
                    smallOut.at<cv::Vec3b>(y, x) = cv::Vec3b(
                        cv::saturate_cast<uchar>(centers.at<float>(l, 0)),
                        cv::saturate_cast<uchar>(centers.at<float>(l, 1)),
                        cv::saturate_cast<uchar>(centers.at<float>(l, 2)));
                }
            }
            if (sc < 1.0) cv::resize(smallOut, o.img, src3.size(), 0, 0, cv::INTER_NEAREST);
            else o.img = smallOut;
            o.text = "K-means color con K=" + std::to_string(K) + " (agrupa píxeles por clase de color).";
            break;
        }
        case 2: {
            cv::Mat bin = otsuForeground(src), labels, stats, cent;
            const int n = cv::connectedComponentsWithStats(bin, labels, stats, cent, 8, CV_32S);
            o.img = colorizeLabels(labels, n);
            int valid = 0;
            for (int i = 1; i < n; ++i) {
                if (stats.at<int>(i, cv::CC_STAT_AREA) >= 50) ++valid;
            }
            o.text = "Componentes conexas (instancias): " + std::to_string(n - 1) + " totales, " +
                std::to_string(valid) + " con área >= 50 px.";
            break;
        }
        case 3: {
            cv::Mat bin = otsuForeground(src);
            cv::Mat opened, sureBg, dist, sureFg, unknown, markers;
            cv::morphologyEx(bin, opened, cv::MORPH_OPEN, cv::Mat(), cv::Point(-1, -1), 2);
            cv::dilate(opened, sureBg, cv::Mat(), cv::Point(-1, -1), 3);
            cv::distanceTransform(opened, dist, cv::DIST_L2, 5);
            double mx = 0.0;
            cv::minMaxLoc(dist, nullptr, &mx);
            cv::threshold(dist, sureFg, 0.5 * mx, 255, cv::THRESH_BINARY);
            sureFg.convertTo(sureFg, CV_8U);
            cv::subtract(sureBg, sureFg, unknown);
            int n = cv::connectedComponents(sureFg, markers, 8, CV_32S);
            markers += 1;
            markers.setTo(0, unknown == 255);
            o.img = src3.clone();
            cv::watershed(o.img, markers);
            o.img.setTo(cv::Scalar(0, 0, 255), markers == -1);
            o.text = "Watershed: " + std::to_string(std::max(0, n - 1)) + " semillas/objetos; fronteras en rojo.";
            break;
        }
        case 4: {
            cv::Mat hsv;
            cv::cvtColor(src3, hsv, cv::COLOR_BGR2HSV);
            int hmin = std::clamp(a, 0, 179), hmax = std::clamp(b, 0, 179);
            const int smin = std::clamp(c, 0, 255), smax = std::clamp(d, 0, 255);
            const int vmin = std::clamp(e, 0, 255), vmax = std::clamp(f, 0, 255);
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
            o.img = overlayMask(src3, mask, cv::Scalar(0, 0, 255));
            o.text = "Segmentación por color (HSV): " + std::to_string(cv::countNonZero(mask)) + " px seleccionados.";
            break;
        }
        case 5: {
            const int iters = std::clamp(a, 1, 10);
            const int margin = std::clamp(b, 1, 40);
            const cv::Rect rect(
                src3.cols * margin / 100,
                src3.rows * margin / 100,
                src3.cols * (100 - 2 * margin) / 100,
                src3.rows * (100 - 2 * margin) / 100);
            cv::Mat mask(src3.size(), CV_8U, cv::Scalar(cv::GC_BGD));
            mask(rect).setTo(cv::GC_PR_FGD);
            cv::Mat bgd, fgd;
            try {
                cv::grabCut(src3, mask, rect, bgd, fgd, iters, cv::GC_INIT_WITH_RECT);
            }
            catch (const cv::Exception& ex) {
                o.img = src3.clone();
                o.text = std::string("GrabCut falló: ") + ex.what();
                break;
            }
            cv::Mat fg = (mask == cv::GC_FGD) | (mask == cv::GC_PR_FGD);
            o.img = overlayMask(src3, fg, cv::Scalar(0, 255, 0));
            o.text = "GrabCut: rectángulo inicial " + std::to_string(margin) + "% margen, " +
                std::to_string(iters) + " iteraciones; " + std::to_string(cv::countNonZero(fg)) + " px primer plano.";
            break;
        }
        case 6: {
            cv::Mat filtered;
            const int sp = std::clamp(a, 1, 50);
            const int sr = std::clamp(b, 1, 100);
            cv::pyrMeanShiftFiltering(src3, filtered, sp, sr, 2);
            o.img = filtered;
            o.text = "Mean shift: radio espacial=" + std::to_string(sp) + ", radio de color=" + std::to_string(sr) + ".";
            break;
        }
        case 7: {
            cv::Mat mask(src3.rows + 2, src3.cols + 2, CV_8U, cv::Scalar(0));
            cv::Mat flooded = src3.clone();
            const cv::Point seed(src3.cols / 2, src3.rows / 2);
            const cv::Scalar lo(std::max(1, a), std::max(1, a), std::max(1, a));
            const cv::Scalar hi = lo;
            cv::Rect rect;
            cv::floodFill(flooded, mask, seed, cv::Scalar(0, 0, 255),
                &rect, lo, hi, 4 | cv::FLOODFILL_FIXED_RANGE);
            o.img = flooded;
            o.text = "FloodFill desde el centro con tolerancia " + std::to_string(a) + ".";
            break;
        }
        default: {
            cv::Mat bin = binaryMask(src);
            cv::Mat dist, dist8;
            cv::distanceTransform(bin, dist, cv::DIST_L2, 5);
            cv::normalize(dist, dist8, 0, 255, cv::NORM_MINMAX, CV_8U);
            cv::Mat dilated, maxima;
            cv::dilate(dist8, dilated, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5)));
            cv::compare(dist8, dilated, maxima, cv::CMP_GE);
            const int rel = std::clamp(a, 1, 99);
            cv::Mat strong;
            cv::threshold(dist8, strong, 255.0 * rel / 100.0, 255, cv::THRESH_BINARY);
            cv::bitwise_and(maxima, strong, maxima);
            maxima.convertTo(maxima, CV_8U);
            cv::Mat markers;
            int n = cv::connectedComponents(maxima, markers, 8, CV_32S);
            markers += 1;
            cv::Mat ws = src3.clone();
            cv::watershed(ws, markers);
            ws.setTo(cv::Scalar(0, 0, 255), markers == -1);
            o.img = ws;
            o.text = "Watershed con máximos locales (" + std::to_string(rel) + "%): " +
                std::to_string(std::max(0, n - 1)) + " semillas.";
            break;
        }
        }
        return o;
    }

}  // namespace proc
