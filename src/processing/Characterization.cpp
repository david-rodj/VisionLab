#include "Characterization.h"
#include "Histograms.h"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace proc {

    std::vector<ContourMetric> contourMetrics(const cv::Mat& src, double minArea) {
        std::vector<ContourMetric> out;
        if (src.empty()) return out;
        cv::Mat bin = otsuForeground(src);
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
        int id = 0;
        for (size_t ci = 0; ci < contours.size(); ++ci) {
            const auto& c = contours[ci];
            const double area = cv::contourArea(c);
            if (area < std::max(1.0, minArea)) continue;
            const double perimeter = cv::arcLength(c, true);
            std::vector<cv::Point> hull;
            cv::convexHull(c, hull);
            const double hullArea = std::max(1e-9, cv::contourArea(hull));
            const double hullPerim = std::max(1e-9, cv::arcLength(hull, true));
            const cv::Rect bbox = cv::boundingRect(c);

            ContourMetric m;
            m.id = id++;
            m.contourIndex = (int)ci;
            m.area = area;
            m.perimeter = perimeter;
            m.circularity = perimeter > 0 ? 4.0 * CV_PI * area / (perimeter * perimeter) : 0.0;
            m.aspect = bbox.height > 0 ? (double)bbox.width / bbox.height : 0.0;
            m.extent = bbox.area() > 0 ? area / (double)bbox.area() : 0.0;
            m.solidity = area / hullArea;
            m.convexity = hullPerim > 0 ? hullPerim / perimeter : 0.0;
            m.equivDiameter = std::sqrt(4.0 * area / CV_PI);

            const cv::Moments mo = cv::moments(c);
            if (mo.m00 > 1e-9) {
                m.cx = mo.m10 / mo.m00;
                m.cy = mo.m01 / mo.m00;
                if (c.size() >= 5) {
                    const cv::RotatedRect ell = cv::fitEllipse(c);
                    m.orientation = ell.angle;
                }
                else {
                    m.orientation = 0.5 * std::atan2(2.0 * (mo.mu11 / mo.m00),
                        (mo.mu20 / mo.m00) - (mo.mu02 / mo.m00)) * 180.0 / CV_PI;
                }
            }
            out.push_back(m);
        }
        return out;
    }

    std::string contourMetricsCSV(const cv::Mat& src, double minArea) {
        std::ostringstream ss;
        ss << "id,area_px,perimetro_px,circularidad,aspecto_bbox,extent,solidez,convexidad,"
            << "centroide_x,centroide_y,orientacion_deg,diametro_equivalente_px\n";
        ss << std::fixed << std::setprecision(4);
        for (const auto& m : contourMetrics(src, minArea)) {
            ss << m.id << "," << m.area << "," << m.perimeter << "," << m.circularity << ","
                << m.aspect << "," << m.extent << "," << m.solidity << "," << m.convexity << ","
                << m.cx << "," << m.cy << "," << m.orientation << "," << m.equivDiameter << "\n";
        }
        return ss.str();
    }

    GlcmFeatures glcmFeatures(const cv::Mat& grayIn, int distance, double angleDeg, int levels) {
        GlcmFeatures f;
        if (grayIn.empty()) return f;
        levels = std::clamp(levels, 4, 64);
        cv::Mat gray;
        cv::normalize(grayIn, gray, 0, levels - 1, cv::NORM_MINMAX, CV_8U);
        const int d = std::max(1, distance);
        const double rad = angleDeg * CV_PI / 180.0;
        const int dx = (int)std::lround(std::cos(rad) * d);
        const int dy = (int)std::lround(-std::sin(rad) * d);  // y crece hacia abajo
        cv::Mat glcm = cv::Mat::zeros(levels, levels, CV_64F);
        for (int y = 0; y < gray.rows; ++y) {
            const int yy = y + dy;
            if (yy < 0 || yy >= gray.rows) continue;
            for (int x = 0; x < gray.cols; ++x) {
                const int xx = x + dx;
                if (xx < 0 || xx >= gray.cols) continue;
                const int i = gray.at<uchar>(y, x);
                const int j = gray.at<uchar>(yy, xx);
                glcm.at<double>(i, j) += 1.0;
                glcm.at<double>(j, i) += 1.0;
            }
        }
        const double total = cv::sum(glcm)[0];
        if (total <= 0.0) return f;
        glcm /= total;

        double mi = 0.0, mj = 0.0, si = 0.0, sj = 0.0, asm_ = 0.0;
        for (int i = 0; i < levels; ++i) {
            for (int j = 0; j < levels; ++j) {
                const double p = glcm.at<double>(i, j);
                mi += i * p;
                mj += j * p;
                f.contrast += p * (i - j) * (i - j);
                f.homogeneity += p / (1.0 + std::abs(i - j));
                asm_ += p * p;
                if (p > 0.0) f.entropy -= p * std::log2(p);
            }
        }
        for (int i = 0; i < levels; ++i) {
            for (int j = 0; j < levels; ++j) {
                const double p = glcm.at<double>(i, j);
                si += (i - mi) * (i - mi) * p;
                sj += (j - mj) * (j - mj) * p;
            }
        }
        f.energy = std::sqrt(asm_);
        si = std::sqrt(si);
        sj = std::sqrt(sj);
        if (si > 1e-9 && sj > 1e-9) {
            for (int i = 0; i < levels; ++i) {
                for (int j = 0; j < levels; ++j) {
                    f.correlation += glcm.at<double>(i, j) * (i - mi) * (j - mj) / (si * sj);
                }
            }
        }
        return f;
    }

    namespace {

        void drawContourLabels(cv::Mat& img, const std::vector<std::vector<cv::Point>>& contours,
            const std::vector<ContourMetric>& metrics) {
            for (const auto& m : metrics) {
                if (m.contourIndex < 0 || m.contourIndex >= (int)contours.size()) continue;
                cv::drawContours(img, std::vector<std::vector<cv::Point>>{ contours[m.contourIndex] }, -1,
                    cv::Scalar(0, 255, 0), 2);
                const cv::Point p((int)m.cx - 10, (int)m.cy);
                cv::putText(img, std::to_string(m.id), p, cv::FONT_HERSHEY_SIMPLEX, 0.6,
                    cv::Scalar(0, 0, 255), 2, cv::LINE_AA);
                cv::circle(img, cv::Point((int)m.cx, (int)m.cy), 2, cv::Scalar(0, 0, 255), -1);
            }
        }

    }  // namespace

    Out characterizeOp(const cv::Mat& src, int op, int a, int b) {
        Out o;
        if (src.empty()) return o;
        cv::Mat src3 = toBGR(src), g = toGray(src);
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(3);
        switch (op) {
        case 0: {
            cv::Mat bin = otsuForeground(src);
            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
            const auto metrics = contourMetrics(src, std::max(1, a));
            o.img = src3.clone();
            drawContourLabels(o.img, contours, metrics);
            ss << "id  area  perim  circ  aspecto  extent  solidez  convex  orient  D_eq\n";
            for (const auto& m : metrics) {
                ss << m.id << "  " << m.area << "  " << m.perimeter << "  " << m.circularity << "  "
                    << m.aspect << "  " << m.extent << "  " << m.solidity << "  " << m.convexity << "  "
                    << m.orientation << "  " << m.equivDiameter << "\n";
            }
            ss << "Objetos (área >= " << a << "): " << metrics.size();
            break;
        }
        case 1: {
            cv::Scalar mean, stddev;
            cv::meanStdDev(g, mean, stddev);
            double mn = 0.0, mx = 0.0;
            cv::minMaxLoc(g, &mn, &mx);
            cv::Mat hist;
            const int histSize = 256;
            const float range[] = { 0, 256 };
            const float* ranges[] = { range };
            const int ch[] = { 0 };
            cv::calcHist(&g, 1, ch, cv::Mat(), hist, 1, &histSize, ranges);
            const double total = std::max(1.0, (double)g.total());
            double skew = 0.0, entropy = 0.0;
            for (int i = 0; i < 256; ++i) {
                const double p = hist.at<float>(i) / total;
                if (p <= 0.0) continue;
                if (stddev[0] > 1e-9) skew += p * std::pow((i - mean[0]) / stddev[0], 3.0);
                entropy -= p * std::log2(p);
            }
            ss << "Intensidad media = " << mean[0] << "\nDesviación estándar (contraste) = " << stddev[0]
                << "\nMin / Max = " << mn << " / " << mx << "\nAsimetría (skewness) = " << skew
                << "\nEntropía = " << entropy << " bits";
            o.img = drawHistogram(g, 0);
            break;
        }
        case 2:
        case 8: {
            const int d = std::max(1, a);
            const double angles[] = { 0.0, 45.0, 90.0, 135.0 };
            const int nAngles = (op == 2) ? 1 : 4;
            ss << "GLCM " << (op == 2 ? "0°" : "multidirección") << " (16 niveles, distancia " << d << ")\n";
            for (int i = 0; i < nAngles; ++i) {
                const GlcmFeatures f = glcmFeatures(g, d, angles[i]);
                ss << angles[i] << "°  contraste=" << f.contrast << "  homog=" << f.homogeneity
                    << "  energía=" << f.energy << "  entropía=" << f.entropy
                    << "  correlación=" << f.correlation << "\n";
            }
            cv::Mat heat;
            cv::Mat grayQ;
            cv::normalize(g, grayQ, 0, 15, cv::NORM_MINMAX, CV_8U);
            cv::Mat m = cv::Mat::zeros(16, 16, CV_32F);
            for (int y = 0; y < grayQ.rows; ++y) {
                for (int x = 0; x + d < grayQ.cols; ++x) {
                    m.at<float>(grayQ.at<uchar>(y, x), grayQ.at<uchar>(y, x + d)) += 1.0f;
                }
            }
            cv::normalize(m, heat, 0, 255, cv::NORM_MINMAX);
            heat.convertTo(heat, CV_8U);
            cv::applyColorMap(heat, heat, cv::COLORMAP_JET);
            cv::resize(heat, o.img, cv::Size(320, 320), 0, 0, cv::INTER_NEAREST);
            break;
        }
        case 3: {
            auto sift = cv::SIFT::create(std::max(0, a));
            std::vector<cv::KeyPoint> kp;
            cv::Mat desc;
            sift->detectAndCompute(g, cv::noArray(), kp, desc);
            cv::drawKeypoints(src3, kp, o.img, cv::Scalar::all(-1), cv::DrawMatchesFlags::DRAW_RICH_KEYPOINTS);
            ss << "SIFT: " << kp.size() << " puntos clave; descriptor " << desc.cols << " dimensiones (float).";
            break;
        }
        case 4: {
            auto orb = cv::ORB::create(std::max(1, a));
            std::vector<cv::KeyPoint> kp;
            cv::Mat desc;
            orb->detectAndCompute(g, cv::noArray(), kp, desc);
            cv::drawKeypoints(src3, kp, o.img, cv::Scalar::all(-1), cv::DrawMatchesFlags::DRAW_RICH_KEYPOINTS);
            ss << "ORB: " << kp.size() << " puntos clave; descriptor binario de " << desc.cols * 8 << " bits.";
            break;
        }
        case 5: {
            std::vector<cv::Point2f> pts;
            cv::goodFeaturesToTrack(g, pts, std::max(1, a), 0.01, 10);
            o.img = src3.clone();
            for (const auto& p : pts) cv::circle(o.img, p, 4, cv::Scalar(0, 0, 255), 2, cv::LINE_AA);
            ss << "Esquinas Shi-Tomasi: " << pts.size();
            break;
        }
        case 6: {
            const int block = std::max(2, b > 0 ? b : 2);
            cv::Mat resp;
            cv::cornerHarris(g, resp, block, 3, 0.04);
            cv::Mat respN;
            cv::normalize(resp, respN, 0, 255, cv::NORM_MINMAX, CV_8U);
            const int thr = std::clamp(a, 1, 99) * 255 / 100;
            int count = 0;
            o.img = src3.clone();
            for (int y = 0; y < respN.rows; ++y) {
                for (int x = 0; x < respN.cols; ++x) {
                    if (respN.at<uchar>(y, x) > thr) {
                        cv::circle(o.img, cv::Point(x, y), 3, cv::Scalar(0, 0, 255), 1, cv::LINE_AA);
                        ++count;
                    }
                }
            }
            ss << "Harris (bloque " << block << "): " << count << " esquinas con respuesta > "
                << thr << "/255.";
            break;
        }
        case 7: {
            cv::Mat bin = otsuForeground(src);
            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
            if (contours.empty()) {
                o.img = src3.clone();
                o.text = "Sin contornos para calcular momentos de Hu.";
                break;
            }
            size_t best = 0;
            double bestArea = 0.0;
            for (size_t i = 0; i < contours.size(); ++i) {
                const double area = cv::contourArea(contours[i]);
                if (area > bestArea) {
                    bestArea = area;
                    best = i;
                }
            }
            const cv::Moments mo = cv::moments(contours[best]);
            cv::Mat hu;
            cv::HuMoments(mo, hu);
            o.img = src3.clone();
            cv::drawContours(o.img, contours, (int)best, cv::Scalar(0, 255, 0), 2);
            ss << std::scientific << std::setprecision(6);
            ss << "Momentos de Hu (contorno mayor, área " << bestArea << "):\n";
            for (int i = 0; i < 7; ++i) {
                ss << "h" << (i + 1) << " = " << hu.at<double>(i) << "\n";
            }
            break;
        }
        default:
            o.img = src3.clone();
            ss << "Operación no reconocida.";
            break;
        }
        o.text = ss.str();
        return o;
    }

}  // namespace proc
