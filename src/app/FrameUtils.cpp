#include "app/FrameUtils.h"
#include "processing/Common.h"

QImage matToQImage(const cv::Mat& mat) {
    if (mat.empty()) return QImage();
    cv::Mat m = proc::to8U(mat);
    if (m.empty()) return QImage();
    if (m.channels() == 3) {
        cv::Mat rgb;
        cv::cvtColor(m, rgb, cv::COLOR_BGR2RGB);
        return QImage(rgb.data, rgb.cols, rgb.rows, (int)rgb.step, QImage::Format_RGB888).copy();
    }
    return QImage(m.data, m.cols, m.rows, (int)m.step, QImage::Format_Grayscale8).copy();
}

cv::Mat qImageToMat(const QImage& image) {
    if (image.isNull()) return cv::Mat();
    if (image.format() == QImage::Format_Grayscale8) {
        cv::Mat m(image.height(), image.width(), CV_8UC1,
            const_cast<uchar*>(image.constBits()), (size_t)image.bytesPerLine());
        return m.clone();
    }
    const QImage bgr = image.convertToFormat(QImage::Format_BGR888);
    if (bgr.isNull()) return cv::Mat();
    cv::Mat m(bgr.height(), bgr.width(), CV_8UC3,
        const_cast<uchar*>(bgr.constBits()), (size_t)bgr.bytesPerLine());
    return m.clone();
}
