#include "Common.h"

namespace proc {

    cv::Mat toGray(const cv::Mat& src) {
        if (src.empty()) return cv::Mat();
        if (src.channels() == 1) return src.clone();
        cv::Mat g;
        if (src.channels() == 4) cv::cvtColor(src, g, cv::COLOR_BGRA2GRAY);
        else cv::cvtColor(src, g, cv::COLOR_BGR2GRAY);
        return g;
    }

    cv::Mat toBGR(const cv::Mat& src) {
        if (src.empty()) return cv::Mat();
        if (src.channels() == 3) return src.clone();
        cv::Mat c;
        if (src.channels() == 1) cv::cvtColor(src, c, cv::COLOR_GRAY2BGR);
        else if (src.channels() == 4) cv::cvtColor(src, c, cv::COLOR_BGRA2BGR);
        else return src.clone();
        return c;
    }

    cv::Mat selectChannel(const cv::Mat& src, int channel) {
        if (src.empty()) return cv::Mat();
        if (channel == 0) return toGray(src);
        if (channel >= 1 && channel <= 3) {
            cv::Mat bgr = toBGR(src);
            std::vector<cv::Mat> ch;
            cv::split(bgr, ch);
            return ch[std::clamp(channel, 1, 3)].clone();
        }
        return src.clone();
    }

    int odd(int k) {
        k = std::max(1, k);
        return (k % 2 == 0) ? k + 1 : k;
    }

    cv::Mat to8U(const cv::Mat& src) {
        if (src.empty()) return cv::Mat();
        cv::Mat c = src;
        const int channels = c.channels();
        if (c.depth() != CV_8U) {
            cv::Mat f;
            c.convertTo(f, CV_32F);
            if (channels == 1) {
                cv::normalize(f, f, 0, 255, cv::NORM_MINMAX);
            }
            else {
                std::vector<cv::Mat> ch;
                cv::split(f, ch);
                for (auto& x : ch) cv::normalize(x, x, 0, 255, cv::NORM_MINMAX);
                cv::merge(ch, f);
            }
            f.convertTo(c, CV_8U);
        }
        if (c.channels() == 4) cv::cvtColor(c, c, cv::COLOR_BGRA2BGR);
        else if (c.channels() != 1 && c.channels() != 3) {
            std::vector<cv::Mat> ch;
            cv::split(c, ch);
            c = ch.empty() ? cv::Mat() : ch[0];
        }
        return c;
    }

    cv::Mat otsuForeground(const cv::Mat& src, bool invert) {
        cv::Mat g = toGray(src), b;
        if (g.empty()) return b;
        cv::GaussianBlur(g, g, cv::Size(5, 5), 0);
        cv::threshold(g, b, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
        if (invert) b = 255 - b;
        // Heurística histórica: el objeto suele ocupar menos área que el fondo.
        else if (cv::mean(b)[0] > 127) b = 255 - b;
        return b;
    }

    std::string typeName(int type) {
        const int d = CV_MAT_DEPTH(type);
        const int c = CV_MAT_CN(type);
        std::string depth;
        switch (d) {
        case CV_8U: depth = "8U"; break;
        case CV_8S: depth = "8S"; break;
        case CV_16U: depth = "16U"; break;
        case CV_16S: depth = "16S"; break;
        case CV_32S: depth = "32S"; break;
        case CV_32F: depth = "32F"; break;
        case CV_64F: depth = "64F"; break;
        default: depth = "?"; break;
        }
        return "CV_" + depth + "C" + std::to_string(c);
    }

}  // namespace proc
