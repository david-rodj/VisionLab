#include "Morphology.h"
#include <vector>

namespace proc {

    cv::Mat structuringElementPreview(int width, int height, int shape) {
        width = std::max(1, odd(width));
        height = std::max(1, odd(height));
        cv::Mat se = cv::getStructuringElement(shape, cv::Size(width, height));
        cv::Mat canvas(240, 240, CV_8UC3, cv::Scalar(25, 25, 25));
        const int cell = std::max(4, 200 / std::max(width, height));
        const int ox = (240 - cell * width) / 2;
        const int oy = (240 - cell * height) / 2;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const cv::Scalar col = se.at<uchar>(y, x) ? cv::Scalar(80, 220, 80) : cv::Scalar(55, 55, 55);
                cv::rectangle(canvas, cv::Rect(ox + x * cell, oy + y * cell, cell - 1, cell - 1), col, cv::FILLED);
            }
        }
        cv::putText(canvas, "EE " + std::to_string(width) + "x" + std::to_string(height),
            cv::Point(10, 22), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(220, 220, 220), 1, cv::LINE_AA);
        return canvas;
    }

    cv::Mat morphOp(const cv::Mat& srcIn, int op, int shape, int width, int height, int iters, bool otsuFirst) {
        if (srcIn.empty()) return cv::Mat();
        const bool needsBinary = otsuFirst || op == 9 || op == 10 || op == 11 || op == 12;
        cv::Mat src = needsBinary ? otsuForeground(srcIn) : srcIn.clone();
        cv::Mat se = cv::getStructuringElement(shape, cv::Size(std::max(1, odd(width)), std::max(1, odd(height))));
        cv::Mat dst, a;
        iters = std::max(1, iters);
        const cv::Point anchor(-1, -1);
        switch (op) {
        case 0: cv::erode(src, dst, se, anchor, iters); break;
        case 1: cv::dilate(src, dst, se, anchor, iters); break;
        case 2: cv::morphologyEx(src, dst, cv::MORPH_OPEN, se, anchor, iters); break;
        case 3: cv::morphologyEx(src, dst, cv::MORPH_CLOSE, se, anchor, iters); break;
        case 4: cv::morphologyEx(src, dst, cv::MORPH_GRADIENT, se, anchor, iters); break;
        case 5:
            cv::erode(src, a, se, anchor, iters);
            cv::subtract(src, a, dst);
            break;
        case 6:
            cv::dilate(src, a, se, anchor, iters);
            cv::subtract(a, src, dst);
            break;
        case 7: cv::morphologyEx(src, dst, cv::MORPH_TOPHAT, se, anchor, iters); break;
        case 8: cv::morphologyEx(src, dst, cv::MORPH_BLACKHAT, se, anchor, iters); break;
        case 9: {
            cv::Mat img = src.clone();
            cv::Mat skel = cv::Mat::zeros(img.size(), CV_8U);
            for (int i = 0; i < 100; ++i) {
                cv::Mat eroded, opened, temp;
                cv::erode(img, eroded, se);
                cv::morphologyEx(eroded, opened, cv::MORPH_OPEN, se);
                cv::subtract(eroded, opened, temp);
                cv::bitwise_or(skel, temp, skel);
                img = eroded;
                if (cv::countNonZero(img) == 0) break;
            }
            dst = skel;
            break;
        }
        case 10: {
            if (src.channels() != 1) cv::cvtColor(src, src, cv::COLOR_BGR2GRAY);
            cv::Mat bin;
            cv::threshold(src, bin, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
            // Patrón clásico de hit-or-miss: aislar píxeles con vecinos arriba/abajo/izq/der.
            const cv::Matx<int, 3, 3> pattern(0, 1, 0,
                1, -1, 1,
                0, 1, 0);
            const cv::Mat kernel(pattern);
            cv::morphologyEx(bin, dst, cv::MORPH_HITMISS, kernel);
            break;
        }
        case 11:
        case 12: {
            cv::Mat bin = src.channels() == 1 ? src : toGray(src);
            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(bin, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);
            std::vector<std::vector<cv::Point>> hulls(contours.size());
            for (size_t i = 0; i < contours.size(); ++i) {
                cv::convexHull(contours[i], hulls[i]);
            }
            if (op == 11) {
                dst = cv::Mat::zeros(bin.size(), CV_8U);
                cv::drawContours(dst, hulls, -1, cv::Scalar(255), cv::FILLED);
            }
            else {
                dst = toBGR(srcIn);
                cv::drawContours(dst, contours, -1, cv::Scalar(0, 255, 0), 2);
                cv::drawContours(dst, hulls, -1, cv::Scalar(0, 0, 255), 2);
            }
            break;
        }
        default: dst = src.clone(); break;
        }
        return dst;
    }

}  // namespace proc
