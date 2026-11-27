#pragma once
// Conversión entre cv::Mat y QImage (una sola implementación para toda la app).
#include <QImage>
#include <opencv2/opencv.hpp>

QImage matToQImage(const cv::Mat& mat);
cv::Mat qImageToMat(const QImage& image);
