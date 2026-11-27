#include "Filters.h"
#include <cmath>

namespace proc {

    namespace {

        cv::Mat padForDft(const cv::Mat& gray, int& m, int& n) {
            cv::Mat f;
            gray.convertTo(f, CV_32F);
            m = cv::getOptimalDFTSize(f.rows);
            n = cv::getOptimalDFTSize(f.cols);
            cv::Mat p;
            cv::copyMakeBorder(f, p, 0, m - f.rows, 0, n - f.cols, cv::BORDER_CONSTANT, cv::Scalar::all(0));
            return p;
        }

        cv::Mat dftMagnitude(const cv::Mat& gray, cv::Mat* phaseOut = nullptr) {
            int m = 0, n = 0;
            cv::Mat p = padForDft(gray, m, n);
            cv::Mat planes[] = { p, cv::Mat::zeros(p.size(), CV_32F) };
            cv::Mat complexImg;
            cv::merge(planes, 2, complexImg);
            cv::dft(complexImg, complexImg);
            cv::split(complexImg, planes);
            if (phaseOut) {
                cv::Mat ph;
                cv::phase(planes[0], planes[1], ph);
                cv::normalize(ph, ph, 0, 1, cv::NORM_MINMAX);
                *phaseOut = ph;
            }
            cv::Mat mag;
            cv::magnitude(planes[0], planes[1], mag);
            mag += cv::Scalar::all(1);
            cv::log(mag, mag);
            shiftDFT(mag);
            cv::normalize(mag, mag, 0, 1, cv::NORM_MINMAX);
            return mag;
        }

        cv::Mat makeMask(cv::Size size, bool lowpass, int radius, int type, double order) {
            cv::Mat mask(size, CV_32F);
            const cv::Point2f center(size.width / 2.0f, size.height / 2.0f);
            const double r = std::max(1.0, (double)radius);
            for (int y = 0; y < size.height; ++y) {
                float* row = mask.ptr<float>(y);
                for (int x = 0; x < size.width; ++x) {
                    const double d = cv::norm(cv::Point2f((float)x, (float)y) - center);
                    double v = 0.0;
                    switch (type) {
                    case 1:  // Gaussiano
                        v = std::exp(-(d * d) / (2.0 * r * r));
                        break;
                    case 2:  // Butterworth
                        v = 1.0 / (1.0 + std::pow(d / r, 2.0 * std::max(1.0, order)));
                        break;
                    default:  // ideal
                        v = (d <= r) ? 1.0 : 0.0;
                        break;
                    }
                    row[x] = (float)(lowpass ? v : (1.0 - v));
                }
            }
            return mask;
        }

        cv::Mat spectrumTo8U(const cv::Mat& spec01) {
            cv::Mat out;
            spec01.convertTo(out, CV_8U, 255.0);
            return out;
        }

        cv::Mat labelPanel(const cv::Mat& img, const std::string& label) {
            cv::Mat bgr = toBGR(img);
            cv::Mat out;
            cv::resize(bgr, out, cv::Size(300, 210), 0, 0, cv::INTER_AREA);
            cv::Mat canvas(240, 300, CV_8UC3, cv::Scalar(20, 20, 20));
            out.copyTo(canvas(cv::Rect(0, 30, 300, 210)));
            cv::putText(canvas, label, cv::Point(8, 21), cv::FONT_HERSHEY_SIMPLEX, 0.55,
                cv::Scalar(230, 230, 230), 1, cv::LINE_AA);
            return canvas;
        }

    }  // namespace

    void shiftDFT(cv::Mat& m) {
        if (m.empty()) return;
        const int cx = m.cols / 2, cy = m.rows / 2;
        if (cx == 0 || cy == 0) return;
        cv::Mat q0(m, cv::Rect(0, 0, cx, cy)), q1(m, cv::Rect(cx, 0, cx, cy));
        cv::Mat q2(m, cv::Rect(0, cy, cx, cy)), q3(m, cv::Rect(cx, cy, cx, cy));
        cv::Mat t;
        q0.copyTo(t); q3.copyTo(q0); t.copyTo(q3);
        q1.copyTo(t); q2.copyTo(q1); t.copyTo(q2);
    }

    cv::Mat fftSpectrum(const cv::Mat& gray) {
        if (gray.empty()) return cv::Mat();
        return dftMagnitude(gray);
    }

    cv::Mat fftPhase(const cv::Mat& gray) {
        if (gray.empty()) return cv::Mat();
        cv::Mat phase;
        dftMagnitude(gray, &phase);
        return phase;
    }

    cv::Mat fftFilter(const cv::Mat& gray, bool lowpass, int radius, int type, double order) {
        if (gray.empty()) return cv::Mat();
        int m = 0, n = 0;
        cv::Mat p = padForDft(gray, m, n);
        cv::Mat planes[] = { p, cv::Mat::zeros(p.size(), CV_32F) };
        cv::Mat complexImg;
        cv::merge(planes, 2, complexImg);
        cv::dft(complexImg, complexImg);
        cv::split(complexImg, planes);
        shiftDFT(planes[0]);
        shiftDFT(planes[1]);

        // B11: el radio nunca puede superar la mitad del lado menor.
        const int maxRadius = std::max(1, std::min(p.cols, p.rows) / 2);
        const int r = std::clamp(radius, 1, maxRadius);
        const cv::Mat mask = makeMask(p.size(), lowpass, r, type, order);
        planes[0] = planes[0].mul(mask);
        planes[1] = planes[1].mul(mask);

        shiftDFT(planes[0]);
        shiftDFT(planes[1]);
        cv::merge(planes, 2, complexImg);
        cv::idft(complexImg, complexImg, cv::DFT_SCALE | cv::DFT_REAL_OUTPUT);
        cv::Mat roi = complexImg(cv::Rect(0, 0, gray.cols, gray.rows)).clone();
        if (!lowpass) roi = cv::abs(roi);
        double mn = 0.0, mx = 0.0;
        cv::minMaxLoc(roi, &mn, &mx);
        if (mn < 0.0 || mx > 255.0 || mx <= 1e-9) cv::normalize(roi, roi, 0, 255, cv::NORM_MINMAX);
        cv::Mat out;
        roi.convertTo(out, CV_8U);
        return out;
    }

    cv::Mat fftStepByStep(const cv::Mat& gray, int radius, int type) {
        if (gray.empty()) return cv::Mat();
        const int r = std::clamp(radius, 1, std::max(1, std::min(gray.cols, gray.rows) / 2));

        int m = 0, n = 0;
        cv::Mat p = padForDft(gray, m, n);
        cv::Mat planes[] = { p, cv::Mat::zeros(p.size(), CV_32F) };
        cv::Mat complexImg;
        cv::merge(planes, 2, complexImg);
        cv::dft(complexImg, complexImg);
        cv::split(complexImg, planes);
        shiftDFT(planes[0]);
        shiftDFT(planes[1]);
        cv::Mat specMag;
        cv::magnitude(planes[0], planes[1], specMag);
        specMag += cv::Scalar::all(1);
        cv::log(specMag, specMag);
        shiftDFT(specMag);
        cv::normalize(specMag, specMag, 0, 1, cv::NORM_MINMAX);

        const cv::Mat mask = makeMask(p.size(), true, r, type, 2.0);
        cv::Mat filteredMag;
        {
            cv::Mat f0 = planes[0].mul(mask), f1 = planes[1].mul(mask);
            cv::magnitude(f0, f1, filteredMag);
            filteredMag += cv::Scalar::all(1);
            cv::log(filteredMag, filteredMag);
            shiftDFT(filteredMag);
            cv::normalize(filteredMag, filteredMag, 0, 1, cv::NORM_MINMAX);
        }
        cv::Mat phase;
        cv::phase(planes[0], planes[1], phase);
        cv::normalize(phase, phase, 0, 1, cv::NORM_MINMAX);
        cv::Mat result = fftFilter(gray, true, r, type);

        cv::Mat mask8;
        cv::Mat maskShifted = mask.clone();
        shiftDFT(maskShifted);
        maskShifted.convertTo(mask8, CV_8U, 255.0);

        std::vector<cv::Mat> panels = {
            labelPanel(gray, "1. Original"),
            labelPanel(spectrumTo8U(specMag), "2. Espectro (log)"),
            labelPanel(mask8, "3. Mascara"),
            labelPanel(spectrumTo8U(filteredMag), "4. Espectro filtrado"),
            labelPanel(spectrumTo8U(phase), "5. Fase"),
            labelPanel(result, "6. Resultado")
        };
        cv::Mat top, bottom, out;
        cv::hconcat(std::vector<cv::Mat>{ panels[0], panels[1], panels[2] }, top);
        cv::hconcat(std::vector<cv::Mat>{ panels[3], panels[4], panels[5] }, bottom);
        cv::vconcat(top, bottom, out);
        return out;
    }

    cv::Mat filter2DCustom(const cv::Mat& src, const cv::Mat& kernel, int channel) {
        if (src.empty() || kernel.empty()) return cv::Mat();
        cv::Mat base = selectChannel(src, channel);
        cv::Mat k = kernel;
        if (k.type() != CV_32F) k.convertTo(k, CV_32F);
        if (k.cols % 2 == 0 || k.rows % 2 == 0) {
            cv::Mat padded;
            cv::copyMakeBorder(k, padded, 0, k.rows % 2, 0, k.cols % 2, cv::BORDER_CONSTANT, cv::Scalar(0));
            k = padded;
        }
        cv::Mat dst;
        cv::filter2D(base, dst, -1, k);
        return dst;
    }

    cv::Mat filterApply(const cv::Mat& src, int op, int k, double v, int channel) {
        if (src.empty()) return cv::Mat();
        cv::Mat dst;
        cv::Mat base = selectChannel(src, channel);
        const int kk = odd(k);
        switch (op) {
        case 0: cv::boxFilter(base, dst, -1, cv::Size(kk, kk)); break;
        case 1: cv::GaussianBlur(base, dst, cv::Size(kk, kk), std::max(0.0, v)); break;
        case 2: cv::medianBlur(base, dst, std::max(3, kk)); break;
        case 3: {
            const double s = std::max(1.0, std::abs(v) * 30.0);
            cv::bilateralFilter(base, dst, std::min(kk, 25), s, s);
            break;
        }
        case 4: {
            cv::Mat g = toGray(base), gx, gy, ax, ay;
            const int sk = std::min(kk, 31);
            cv::Sobel(g, gx, CV_16S, 1, 0, sk);
            cv::Sobel(g, gy, CV_16S, 0, 1, sk);
            cv::convertScaleAbs(gx, ax);
            cv::convertScaleAbs(gy, ay);
            cv::addWeighted(ax, 0.5, ay, 0.5, 0, dst);
            break;
        }
        case 5: {
            cv::Mat g = toGray(base), l;
            cv::Laplacian(g, l, CV_16S, std::min(kk, 31));
            cv::convertScaleAbs(l, dst);
            break;
        }
        case 6: cv::erode(base, dst, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(kk, kk))); break;
        case 7: cv::dilate(base, dst, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(kk, kk))); break;
        case 8: {
            cv::Mat blur;
            cv::GaussianBlur(base, blur, cv::Size(kk, kk), 0);
            cv::addWeighted(base, 1.0 + v, blur, -v, 0, dst);
            break;
        }
        case 9: {
            cv::Mat m = cv::Mat::zeros(2, 3, CV_64F);
            m.at<double>(0, 0) = -1.0;
            m.at<double>(0, 2) = base.cols;
            m.at<double>(1, 1) = 1.0;
            cv::warpAffine(base, dst, m, base.size());
            break;
        }
        case 10: {
            cv::Mat m = cv::Mat::zeros(2, 3, CV_64F);
            m.at<double>(0, 0) = 1.0;
            m.at<double>(1, 1) = -1.0;
            m.at<double>(1, 2) = base.rows;
            cv::warpAffine(base, dst, m, base.size());
            break;
        }
        case 11: {
            const double s = std::max(0.05, v);
            cv::resize(base, dst, cv::Size(), s, s, s < 1.0 ? cv::INTER_AREA : cv::INTER_LINEAR);
            break;
        }
        case 12: {
            const double angle = v * CV_PI / 180.0;
            const double alpha = std::cos(angle), beta = std::sin(angle);
            const double cx = base.cols / 2.0, cy = base.rows / 2.0;
            cv::Mat m = cv::Mat::zeros(2, 3, CV_64F);
            m.at<double>(0, 0) = alpha;
            m.at<double>(0, 1) = beta;
            m.at<double>(0, 2) = (1 - alpha) * cx - beta * cy;
            m.at<double>(1, 0) = -beta;
            m.at<double>(1, 1) = alpha;
            m.at<double>(1, 2) = beta * cx + (1 - alpha) * cy;
            cv::warpAffine(base, dst, m, base.size());
            break;
        }
        case 13: {
            cv::Mat m = cv::Mat::zeros(2, 3, CV_64F);
            m.at<double>(0, 0) = 1.0;
            m.at<double>(0, 1) = v;
            m.at<double>(1, 1) = 1.0;
            if (v < 0) m.at<double>(0, 2) = -v * base.rows;
            const int nw = base.cols + (int)(std::abs(v) * base.rows);
            cv::warpAffine(base, dst, m, cv::Size(nw, base.rows));
            break;
        }
        case 14: {
            cv::Mat s = fftSpectrum(toGray(base));
            s.convertTo(dst, CV_8U, 255.0);
            break;
        }
        case 15: dst = fftFilter(toGray(base), true, k, 0); break;
        case 16: dst = fftFilter(toGray(base), false, k, 0); break;
        case 17: {
            cv::Mat g = toGray(base), gx;
            cv::Scharr(g, gx, CV_16S, 1, 0);
            cv::convertScaleAbs(gx, dst);
            break;
        }
        case 18: {
            cv::Mat g = toGray(base), gy;
            cv::Scharr(g, gy, CV_16S, 0, 1);
            cv::convertScaleAbs(gy, dst);
            break;
        }
        case 19: {
            cv::Mat g = toGray(base), gx, gy;
            const int sk = std::min(kk, 31);
            cv::Sobel(g, gx, CV_32F, 1, 0, sk);
            cv::Sobel(g, gy, CV_32F, 0, 1, sk);
            cv::Mat angle;
            cv::phase(gx, gy, angle, false);
            cv::normalize(angle, angle, 0, 255, cv::NORM_MINMAX);
            angle.convertTo(dst, CV_8U);
            break;
        }
        case 20: {
            cv::Mat kx, ky;
            const int sk = std::max(1, kk);
            const double sigma = std::max(0.1, v);
            cv::getGaussianKernel(sk, sigma, CV_32F).copyTo(kx);
            cv::getGaussianKernel(sk, sigma, CV_32F).copyTo(ky);
            cv::sepFilter2D(base, dst, -1, kx, ky);
            break;
        }
        case 21: {
            dst = fftStepByStep(toGray(base), k, 0);
            break;
        }
        case 22: {
            cv::Mat ph = fftPhase(toGray(base));
            ph.convertTo(dst, CV_8U, 255.0);
            break;
        }
        case 23: dst = fftFilter(toGray(base), true, k, 1, std::max(1.0, v)); break;
        case 24: dst = fftFilter(toGray(base), false, k, 1, std::max(1.0, v)); break;
        case 25: dst = fftFilter(toGray(base), true, k, 2, std::max(1.0, v)); break;
        case 26: dst = fftFilter(toGray(base), false, k, 2, std::max(1.0, v)); break;
        default: dst = base.clone(); break;
        }
        return dst;
    }

}  // namespace proc
