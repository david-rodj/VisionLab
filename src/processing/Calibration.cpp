#include "Calibration.h"
#include <opencv2/calib3d.hpp>
#include <cmath>
#include <sstream>

namespace proc {

    std::vector<cv::Point3f> objectPoints(cv::Size pattern, float square) {
        std::vector<cv::Point3f> obj;
        obj.reserve((size_t)pattern.width * pattern.height);
        for (int r = 0; r < pattern.height; ++r) {
            for (int c = 0; c < pattern.width; ++c) {
                obj.emplace_back(c * square, r * square, 0.0f);
            }
        }
        return obj;
    }

    CalibResult calibrateFromViews(const std::vector<std::vector<cv::Point2f>>& imgPts,
        cv::Size pattern, float square, cv::Size imageSize) {
        CalibResult res;
        res.imageSize = imageSize;
        if ((int)imgPts.size() < 3) {
            res.message = "Se necesitan al menos 3 vistas con el tablero detectado.";
            return res;
        }
        const std::vector<cv::Point3f> obj = objectPoints(pattern, square);
        std::vector<std::vector<cv::Point3f>> objPts(imgPts.size(), obj);
        std::vector<cv::Mat> rvecs, tvecs;
        try {
            res.rms = cv::calibrateCamera(objPts, imgPts, imageSize, res.K, res.D, rvecs, tvecs);
        }
        catch (const cv::Exception& e) {
            res.message = std::string("calibrateCamera falló: ") + e.what();
            return res;
        }

        double worst = 0.0;
        res.views.reserve(imgPts.size());
        for (size_t i = 0; i < imgPts.size(); ++i) {
            CalibView v;
            v.rvec = rvecs[i];
            v.tvec = tvecs[i];
            std::vector<cv::Point2f> proj;
            cv::projectPoints(obj, rvecs[i], tvecs[i], res.K, res.D, proj);
            double acc = 0.0;
            for (size_t k = 0; k < proj.size() && k < imgPts[i].size(); ++k) {
                acc += cv::norm(proj[k] - imgPts[i][k]);
            }
            v.rms = acc / std::max<size_t>(1, proj.size());
            worst = std::max(worst, v.rms);
            res.views.push_back(v);
        }
        res.ok = true;
        std::ostringstream ss;
        ss << "Calibración OK: " << imgPts.size() << " vistas, RMS global " << res.rms
            << " px, peor vista " << worst << " px.";
        res.message = ss.str();
        return res;
    }

    CalibResult calibrateFromImages(const std::vector<cv::Mat>& images, cv::Size pattern,
        float square, int maxViews, int* detected, std::vector<std::vector<cv::Point2f>>* outPts) {
        CalibResult res;
        std::vector<std::vector<cv::Point2f>> imgPts;
        cv::Size imageSize;
        int found = 0;
        for (const auto& img : images) {
            if (img.empty()) continue;
            if ((int)imgPts.size() >= std::max(3, maxViews)) break;
            cv::Mat gray = toGray(img);
            if (imageSize.width == 0) imageSize = gray.size();
            std::vector<cv::Point2f> corners;
            if (!cv::findChessboardCorners(gray, pattern, corners,
                cv::CALIB_CB_ADAPTIVE_THRESH | cv::CALIB_CB_NORMALIZE_IMAGE)) {
                continue;
            }
            ++found;
            cv::cornerSubPix(gray, corners, cv::Size(11, 11), cv::Size(-1, -1),
                cv::TermCriteria(cv::TermCriteria::EPS + cv::TermCriteria::COUNT, 30, 0.1));
            imgPts.push_back(corners);
        }
        if (detected) *detected = found;
        if (outPts) *outPts = imgPts;
        if (imageSize.width == 0 && !images.empty() && !images.front().empty()) {
            imageSize = images.front().size();
        }
        res = calibrateFromViews(imgPts, pattern, square, imageSize);
        std::ostringstream ss;
        ss << res.message << " Tableros detectados: " << found << "/" << images.size() << ".";
        res.message = ss.str();
        return res;
    }

    bool estimatePose(const std::vector<cv::Point3f>& obj, const std::vector<cv::Point2f>& img,
        const cv::Mat& K, const cv::Mat& D, cv::Mat& rvec, cv::Mat& tvec) {
        if (obj.empty() || img.empty() || K.empty() || D.empty()) return false;
        try {
            return cv::solvePnP(obj, img, K, D, rvec, tvec, false, cv::SOLVEPNP_ITERATIVE);
        }
        catch (const cv::Exception&) {
            return false;
        }
    }

    void drawAxes(cv::Mat& img, const cv::Mat& K, const cv::Mat& D,
        const cv::Mat& rvec, const cv::Mat& tvec, float length) {
        if (img.empty() || K.empty() || D.empty() || rvec.empty() || tvec.empty()) return;
        try {
            cv::drawFrameAxes(img, K, D, rvec, tvec, length, 2);
        }
        catch (const cv::Exception&) {
        }
    }

    bool saveCalibration(const std::string& path, const CalibResult& result) {
        if (!result.ok || result.K.empty()) return false;
        cv::FileStorage fs(path, cv::FileStorage::WRITE);
        if (!fs.isOpened()) return false;
        fs << "image_width" << result.imageSize.width;
        fs << "image_height" << result.imageSize.height;
        fs << "camera_matrix" << result.K;
        fs << "distortion_coefficients" << result.D;
        fs << "reprojection_error" << result.rms;
        fs << "per_view_rms" << "[";
        for (const auto& v : result.views) fs << v.rms;
        fs << "]";
        fs.release();
        return true;
    }

    bool loadCalibration(const std::string& path, CalibResult& result) {
        cv::FileStorage fs(path, cv::FileStorage::READ);
        if (!fs.isOpened()) {
            result.message = "No se pudo abrir el YAML.";
            return false;
        }
        result = CalibResult{};
        int w = 0, h = 0;
        fs["image_width"] >> w;
        fs["image_height"] >> h;
        fs["camera_matrix"] >> result.K;
        fs["distortion_coefficients"] >> result.D;
        fs["reprojection_error"] >> result.rms;
        if (w <= 0 || h <= 0) {
            result.message = "YAML inválido: image_width/image_height deben ser mayores que 0.";
            return false;
        }
        if (result.K.total() != 9 || result.K.rows != 3 || result.K.cols != 3 || result.D.empty()) {
            result.message = "YAML inválido: se esperaban camera_matrix 3x3 y distortion_coefficients no vacíos.";
            return false;
        }
        if (result.K.depth() != CV_64F) result.K.convertTo(result.K, CV_64F);
        if (result.D.depth() != CV_64F) result.D.convertTo(result.D, CV_64F);
        const cv::FileNode viewRms = fs["per_view_rms"];
        if (viewRms.type() == cv::FileNode::SEQ) {
            for (const auto& node : viewRms) {
                CalibView view;
                node >> view.rms;
                result.views.push_back(view);
            }
        }
        result.imageSize = cv::Size(w, h);
        result.ok = true;
        result.message = "Calibración cargada.";
        return true;
    }

}  // namespace proc
