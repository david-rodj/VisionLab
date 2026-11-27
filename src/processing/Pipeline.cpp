#include "Pipeline.h"
#include "Filters.h"
#include "Histograms.h"
#include "Threshold.h"
#include "Morphology.h"
#include "Segmentation.h"
#include "Characterization.h"
#include <cmath>

namespace proc {

    namespace {

        double at(const std::vector<double>& v, size_t i, double def = 0.0) {
            return i < v.size() ? v[i] : def;
        }

        int iat(const std::vector<double>& v, size_t i, int def = 0) {
            return i < v.size() ? (int)std::lround(v[i]) : def;
        }

        // El tamaño efectivo del kernel se deduce de extra cuando es un cuadrado
        // perfecto; así nunca se rellena con ceros por un panel desincronizado.
        int kernelSideFromExtra(const std::vector<double>& extra, int requested) {
            if (!extra.empty()) {
                const int n = (int)extra.size();
                const int root = (int)std::lround(std::sqrt((double)n));
                if (root >= 3 && root <= 15 && root * root == n) return odd(root);
            }
            return std::max(3, odd(requested));
        }

        cv::Mat kernelFromExtra(const std::vector<double>& extra, int size) {
            size = std::max(3, odd(size));
            cv::Mat k = cv::Mat::zeros(size, size, CV_32F);
            const int n = size * size;
            for (int i = 0; i < n && i < (int)extra.size(); ++i) {
                k.at<float>(i / size, i % size) = (float)extra[i];
            }
            if (extra.empty()) {
                // Nitidez 3x3 por defecto.
                const cv::Matx33f sharpen(0, -1, 0,
                    -1, 5, -1,
                    0, -1, 0);
                k = cv::Mat(sharpen);
            }
            return k;
        }

    }  // namespace

    PipelineResult compute(const cv::Mat& src, const Request& r) {
        PipelineResult out;
        if (src.empty()) {
            out.text = "No hay imagen de entrada.";
            return out;
        }
        const auto& p = r.params;
        switch (r.tab) {
        case 1: {
            if (r.op == 27) {
                const int size = kernelSideFromExtra(r.extra, iat(p, 0, 3));
                const int channel = iat(p, 1, -1);
                out.img = filter2DCustom(src, kernelFromExtra(r.extra, size), channel);
                out.text = "Convolución personalizada " + std::to_string(size) + "x" +
                    std::to_string(size) + " (filter2D).";
            }
            else {
                out.img = filterApply(src, r.op, iat(p, 0, 5), at(p, 1, 0.0), iat(p, 2, -1));
                out.text = "Filtro aplicado (op=" + std::to_string(r.op) + ").";
            }
            break;
        }
        case 2: {
            Out o;
            switch (r.op) {
            case 0:
                o = histogramOp(src, 0, 2.0, iat(p, 0, -1), 127);
                break;
            case 2:
                o = histogramOp(src, 2, at(p, 0, 2.0), iat(p, 1, -1), 127);
                break;
            case 9:
                o = histogramOp(src, 9, 2.0, iat(p, 1, -1), iat(p, 0, 127));
                break;
            default:
                o = histogramOp(src, r.op, 2.0, iat(p, 0, -1), 127);
                break;
            }
            out.img = o.img;
            out.text = o.text;
            break;
        }
        case 3: {
            if (r.op == 9) {
                const Out o = inRangeHSVOpp(src, iat(p, 0, 0), iat(p, 1, 179), iat(p, 2, 50),
                    iat(p, 3, 255), iat(p, 4, 50), iat(p, 5, 255));
                out.img = o.img;
                out.text = o.text;
            }
            else if (r.op == 10) {
                const Out o = thresholdWithHistogram(src, iat(p, 0, 4), iat(p, 1, 127),
                    iat(p, 2, 11), at(p, 3, 2.0), at(p, 4, 0.0) != 0.0);
                out.img = o.img;
                out.text = o.text;
            }
            else {
                const Out o = thresholdOp(src, r.op, iat(p, 0, 127), iat(p, 1, 11),
                    at(p, 2, 2.0), at(p, 3, 0.0) != 0.0);
                out.img = o.img;
                out.text = o.text;
            }
            break;
        }
        case 4: {
            out.img = morphOp(src, r.op, iat(p, 0, 0), iat(p, 1, 5), iat(p, 2, 5),
                iat(p, 3, 1), at(p, 4, 0.0) != 0.0);
            out.text = "Morfología aplicada (op=" + std::to_string(r.op) + ").";
            break;
        }
        case 5: {
            const Out o = segmentOp(src, r.op, iat(p, 0, 80), iat(p, 1, 160), iat(p, 2, 50),
                iat(p, 3, 255), iat(p, 4, 50), iat(p, 5, 255));
            out.img = o.img;
            out.text = o.text;
            break;
        }
        case 6: {
            const Out o = characterizeOp(src, r.op, iat(p, 0, 100), iat(p, 1, 0));
            out.img = o.img;
            out.text = o.text;
            break;
        }
        default:
            out.text = "Operación no válida.";
            return out;
        }
        out.ok = !out.img.empty();
        if (!out.ok && out.text.empty()) out.text = "La operación no produjo imagen.";
        return out;
    }

}  // namespace proc
