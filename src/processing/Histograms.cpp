#include "Histograms.h"
#include <opencv2/imgproc.hpp>
#include <sstream>
#include <vector>

namespace proc {

    namespace {

        std::vector<cv::Mat> histChannels(const cv::Mat& src, int channel) {
            std::vector<cv::Mat> out;
            if (channel == 0) {
                out.push_back(toGray(src));
                return out;
            }
            if (channel >= 1 && channel <= 3) {
                cv::Mat bgr = toBGR(src);
                std::vector<cv::Mat> ch;
                cv::split(bgr, ch);
                out.push_back(ch[std::clamp(channel, 1, 3)]);
                return out;
            }
            if (src.channels() == 1) {
                out.push_back(src);
            }
            else {
                cv::split(toBGR(src), out);
            }
            return out;
        }

        std::vector<cv::Scalar> histColors(size_t n) {
            // Orden B,G,R para el canvas BGR.
            if (n == 1) return { cv::Scalar(220, 220, 220) };
            return { cv::Scalar(255, 80, 80), cv::Scalar(80, 255, 80), cv::Scalar(80, 80, 255) };
        }

        cv::Mat applyLutPerChannel(const cv::Mat& src, const std::vector<cv::Mat>& luts) {
            if (src.channels() == 1) {
                cv::Mat out;
                cv::LUT(src, luts[0], out);
                return out;
            }
            std::vector<cv::Mat> ch;
            cv::split(src, ch);
            for (size_t i = 0; i < ch.size() && i < luts.size(); ++i) {
                cv::Mat m;
                cv::LUT(ch[i], luts[i], m);
                ch[i] = m;
            }
            cv::Mat out;
            cv::merge(ch, out);
            return out;
        }

        void drawAxisLabels(cv::Mat& canvas) {
            cv::putText(canvas, "0", cv::Point(4, canvas.rows - 6), cv::FONT_HERSHEY_SIMPLEX, 0.4,
                cv::Scalar(180, 180, 180), 1, cv::LINE_AA);
            cv::putText(canvas, "255", cv::Point(canvas.cols - 32, canvas.rows - 6), cv::FONT_HERSHEY_SIMPLEX, 0.4,
                cv::Scalar(180, 180, 180), 1, cv::LINE_AA);
            cv::line(canvas, cv::Point(0, canvas.rows - 18), cv::Point(canvas.cols - 1, canvas.rows - 18),
                cv::Scalar(90, 90, 90), 1, cv::LINE_AA);
        }

    }  // namespace

    cv::Mat drawHistogram(const cv::Mat& src, int channel, bool normalized, int threshold) {
        const int W = 512, H = 300;
        cv::Mat canvas(H, W, CV_8UC3, cv::Scalar(30, 30, 30));
        const auto chans = histChannels(src, channel);
        const auto cols = histColors(chans.size());
        const int histSize = 256;
        const float range[] = { 0, 256 };
        const float* ranges[] = { range };
        const int ch[] = { 0 };
        for (size_t i = 0; i < chans.size(); ++i) {
            cv::Mat h;
            cv::calcHist(&chans[i], 1, ch, cv::Mat(), h, 1, &histSize, ranges);
            if (normalized) {
                const double total = std::max(1.0, (double)chans[i].total());
                h /= total;
                cv::normalize(h, h, 0, H - 32, cv::NORM_MINMAX);
            }
            else {
                cv::normalize(h, h, 0, H - 32, cv::NORM_MINMAX);
            }
            for (int b = 1; b < 256; ++b) {
                cv::line(canvas,
                    cv::Point((b - 1) * 2, H - 22 - cvRound(h.at<float>(b - 1))),
                    cv::Point(b * 2, H - 22 - cvRound(h.at<float>(b))), cols[i], 1, cv::LINE_AA);
            }
        }
        if (threshold >= 0) {
            const int x = std::clamp(threshold, 0, 255) * 2;
            cv::line(canvas, cv::Point(x, 8), cv::Point(x, H - 22), cv::Scalar(0, 0, 255), 1, cv::LINE_AA);
            cv::putText(canvas, "T=" + std::to_string(threshold), cv::Point(std::min(x + 4, W - 70), 22),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 255), 1, cv::LINE_AA);
        }
        drawAxisLabels(canvas);
        return canvas;
    }

    cv::Mat drawCDF(const cv::Mat& src, int channel) {
        const int W = 512, H = 300;
        cv::Mat canvas(H, W, CV_8UC3, cv::Scalar(30, 30, 30));
        const auto chans = histChannels(src, channel);
        const auto cols = histColors(chans.size());
        const int histSize = 256;
        const float range[] = { 0, 256 };
        const float* ranges[] = { range };
        const int ch[] = { 0 };
        for (size_t i = 0; i < chans.size(); ++i) {
            cv::Mat h;
            cv::calcHist(&chans[i], 1, ch, cv::Mat(), h, 1, &histSize, ranges);
            double acc = 0.0;
            const double total = std::max(1.0, (double)chans[i].total());
            for (int b = 1; b < 256; ++b) {
                const double c0 = acc / total;
                acc += h.at<float>(b - 1);
                const double c1 = acc / total;
                cv::line(canvas,
                    cv::Point((b - 1) * 2, H - 22 - cvRound(c0 * (H - 40))),
                    cv::Point(b * 2, H - 22 - cvRound(c1 * (H - 40))), cols[i], 1, cv::LINE_AA);
            }
        }
        cv::putText(canvas, "CDF normalizada", cv::Point(10, 22), cv::FONT_HERSHEY_SIMPLEX, 0.55,
            cv::Scalar(230, 230, 230), 1, cv::LINE_AA);
        drawAxisLabels(canvas);
        return canvas;
    }

    cv::Mat equalizeAny(const cv::Mat& src, int channel) {
        if (src.empty()) return cv::Mat();
        if (src.channels() == 1 || channel == 0) {
            cv::Mat g = toGray(src), d;
            cv::equalizeHist(g, d);
            return d;
        }
        cv::Mat bgr = toBGR(src);
        std::vector<cv::Mat> ch;
        cv::split(bgr, ch);
        const int ci = channel - 1;  // 1=B, 2=G, 3=R -> 0..2
        if (ci < 0 || ci > 2) {
            cv::Mat ycc;
            cv::cvtColor(bgr, ycc, cv::COLOR_BGR2YCrCb);
            std::vector<cv::Mat> ych;
            cv::split(ycc, ych);
            cv::equalizeHist(ych[0], ych[0]);
            cv::merge(ych, ycc);
            cv::Mat d;
            cv::cvtColor(ycc, d, cv::COLOR_YCrCb2BGR);
            return d;
        }
        cv::equalizeHist(ch[ci], ch[ci]);
        cv::Mat d;
        cv::merge(ch, d);
        return d;
    }

    cv::Mat claheAny(const cv::Mat& src, double clip, int channel) {
        if (src.empty()) return cv::Mat();
        auto cl = cv::createCLAHE(std::max(0.1, clip), cv::Size(8, 8));
        if (src.channels() == 1 || channel == 0) {
            cv::Mat g = toGray(src), d;
            cl->apply(g, d);
            return d;
        }
        cv::Mat bgr = toBGR(src);
        std::vector<cv::Mat> ch;
        cv::split(bgr, ch);
        const int ci = channel - 1;
        if (ci < 0 || ci > 2) {
            cv::Mat ycc;
            cv::cvtColor(bgr, ycc, cv::COLOR_BGR2YCrCb);
            std::vector<cv::Mat> ych;
            cv::split(ycc, ych);
            cl->apply(ych[0], ych[0]);
            cv::merge(ych, ycc);
            cv::Mat d;
            cv::cvtColor(ycc, d, cv::COLOR_YCrCb2BGR);
            return d;
        }
        cl->apply(ch[ci], ch[ci]);
        cv::Mat d;
        cv::merge(ch, d);
        return d;
    }

    cv::Mat stretchContrast(const cv::Mat& src) {
        if (src.empty()) return cv::Mat();
        cv::Mat out;
        if (src.channels() == 1) {
            cv::normalize(src, out, 0, 255, cv::NORM_MINMAX);
            return out;
        }
        std::vector<cv::Mat> ch;
        cv::split(toBGR(src), ch);
        for (auto& c : ch) cv::normalize(c, c, 0, 255, cv::NORM_MINMAX);
        cv::merge(ch, out);
        return out;
    }

    cv::Mat matchHistogram(const cv::Mat& src) {
        if (src.empty()) return cv::Mat();
        // Referencia gaussiana (media 128, sigma 50) calculada una vez.
        static cv::Mat targetCdf;
        if (targetCdf.empty()) {
            cv::Mat pdf(1, 256, CV_64F);
            double acc = 0.0;
            for (int i = 0; i < 256; ++i) {
                const double z = (i - 128.0) / 50.0;
                pdf.at<double>(0, i) = std::exp(-0.5 * z * z);
                acc += pdf.at<double>(0, i);
            }
            pdf /= std::max(1e-12, acc);
            cv::Mat cdf(1, 256, CV_64F);
            double c = 0.0;
            for (int i = 0; i < 256; ++i) {
                c += pdf.at<double>(0, i);
                cdf.at<double>(0, i) = c;
            }
            targetCdf = cdf;
        }

        auto buildLut = [&](const cv::Mat& chan) {
            cv::Mat hist;
            const int histSize = 256;
            const float range[] = { 0, 256 };
            const float* ranges[] = { range };
            const int ch[] = { 0 };
            cv::calcHist(&chan, 1, ch, cv::Mat(), hist, 1, &histSize, ranges);
            cv::Mat srcCdf = hist.clone();
            for (int i = 1; i < 256; ++i) srcCdf.at<float>(i) += srcCdf.at<float>(i - 1);
            const double total = std::max(1.0, (double)chan.total());
            srcCdf /= (float)total;
            cv::Mat lut(1, 256, CV_8U);
            int j = 0;
            for (int i = 0; i < 256; ++i) {
                const double s = srcCdf.at<float>(i);
                while (j < 255 && targetCdf.at<double>(0, j) < s) ++j;
                lut.at<uchar>(0, i) = (uchar)j;
            }
            return lut;
        };

        if (src.channels() == 1) return applyLutPerChannel(src, { buildLut(src) });
        std::vector<cv::Mat> ch;
        cv::split(toBGR(src), ch);
        std::vector<cv::Mat> luts;
        for (auto& c : ch) luts.push_back(buildLut(c));
        return applyLutPerChannel(toBGR(src), luts);
    }

    Out histogramOp(const cv::Mat& src, int op, double clip, int channel, int threshold) {
        Out o;
        switch (op) {
        case 0:
            o.img = drawHistogram(src, channel);
            o.text = "Histograma de la entrada";
            break;
        case 1:
            o.img = equalizeAny(src, channel);
            o.text = "Ecualización de histograma (en color: canal Y salvo que se elija B/G/R).";
            break;
        case 2:
            o.img = claheAny(src, clip, channel);
            o.text = "CLAHE: clipLimit=" + std::to_string(clip) + ", mosaico 8x8.";
            break;
        case 3:
            o.img = drawHistogram(equalizeAny(src, channel), channel);
            o.text = "Histograma tras ecualizar (compare la forma con el original).";
            break;
        case 4:
            o.img = stretchContrast(src);
            o.text = "Estiramiento de contraste (normalización min-máx por canal).";
            break;
        case 5:
            o.img = matchHistogram(src);
            o.text = "Coincidencia de histograma con una referencia gaussiana (media 128, sigma 50).";
            break;
        case 6:
            o.img = drawCDF(src, channel);
            o.text = "CDF normalizada: la pendiente indica densidad de píxeles.";
            break;
        case 7:
            o.img = drawHistogram(src, channel, true);
            o.text = "Histograma normalizado (frecuencia relativa).";
            break;
        case 8: {
            cv::Mat a = to8U(src), b = to8U(equalizeAny(src, channel));
            cv::Mat ac, bc;
            cv::resize(a, ac, cv::Size(512, 300));
            cv::resize(b, bc, cv::Size(512, 300));
            cv::Mat left = ac.clone(), right = bc.clone();
            cv::putText(left, "Antes", cv::Point(12, 28), cv::FONT_HERSHEY_SIMPLEX, 0.8,
                cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
            cv::putText(right, "Despues (ecualizado)", cv::Point(12, 28), cv::FONT_HERSHEY_SIMPLEX, 0.8,
                cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
            cv::hconcat(left, right, o.img);
            o.text = "Comparación antes/después de la ecualización.";
            break;
        }
        default: {
            cv::Mat g = toGray(src);
            double used = (double)threshold;
            if (threshold < 0) used = cv::threshold(g, g, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
            o.img = drawHistogram(src, channel, false, (int)std::lround(used));
            std::ostringstream ss;
            ss << "Histograma con el umbral aplicado en T=" << (int)std::lround(used)
                << " (la línea roja marca el corte).";
            o.text = ss.str();
            break;
        }
        }
        return o;
    }

}  // namespace proc
