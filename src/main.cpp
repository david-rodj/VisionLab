#include <QApplication>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include "app/MainWindow.h"
#include "processing/Calibration.h"
#include "processing/SelfTest.h"

namespace {

    bool looksNumeric(const char* s) {
        if (!s || !*s) return false;
        char* end = nullptr;
        std::strtod(s, &end);
        return end && *end == '\0';
    }

    int calibrateFolderCli(const std::string& folder, cv::Size pattern, float square) {
        namespace fs = std::filesystem;
        std::vector<cv::Mat> images;
        try {
            for (const auto& entry : fs::directory_iterator(folder)) {
                if (!entry.is_regular_file()) continue;
                const std::string ext = entry.path().extension().string();
                if (ext != ".png" && ext != ".jpg" && ext != ".jpeg" && ext != ".bmp") continue;
                cv::Mat img = cv::imread(entry.path().string(), cv::IMREAD_COLOR);
                if (!img.empty()) images.push_back(img);
            }
        }
        catch (const std::exception& e) {
            std::cerr << "No se pudo leer la carpeta: " << e.what() << "\n";
            return 2;
        }
        if (images.empty()) {
            std::cerr << "No hay imágenes en " << folder << "\n";
            return 2;
        }
        int detected = 0;
        const proc::CalibResult result = proc::calibrateFromImages(images, pattern, square, 25, &detected);
        std::cout << "Patron: " << pattern.width << "x" << pattern.height
            << " | casilla: " << square << " mm\n";
        std::cout << "Imagenes: " << images.size() << " | tableros detectados: " << detected << "\n";
        std::cout << result.message << "\n";
        if (result.ok) {
            std::cout << "K=\n" << result.K << "\nD=" << result.D.t() << "\n";
        }
        return result.ok ? 0 : 1;
    }

}  // namespace

int main(int argc, char* argv[])
{
    QString openPath;
    int applyTab = -1;
    int applyOp = -1;
    // Modo sin interfaz: recorre todas las operaciones y devuelve 0 si pasan.
    // Uso: VisionLab.exe --selftest
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--selftest") == 0)
            return proc::selfTest();
        if (std::strcmp(argv[i], "--calibrate-folder") == 0 && i + 1 < argc) {
            const std::string folder = argv[++i];
            int cols = 9;
            int rows = 6;
            float square = 25.0f;
            if (i + 1 < argc && looksNumeric(argv[i + 1])) cols = std::atoi(argv[++i]);
            if (i + 1 < argc && looksNumeric(argv[i + 1])) rows = std::atoi(argv[++i]);
            if (i + 1 < argc && looksNumeric(argv[i + 1])) square = (float)std::atof(argv[++i]);
            if (cols < 2 || rows < 2 || square <= 0.0f) {
                std::cerr << "Argumentos invalidos. Uso: --calibrate-folder <carpeta> [cols] [rows] [casilla_mm]\n";
                return 2;
            }
            return calibrateFolderCli(folder, cv::Size(cols, rows), square);
        }
        if (std::strcmp(argv[i], "--open") == 0 && i + 1 < argc)
            openPath = QString::fromLocal8Bit(argv[++i]);
        if (std::strcmp(argv[i], "--apply") == 0 && i + 2 < argc) {
            applyTab = std::atoi(argv[++i]);
            applyOp = std::atoi(argv[++i]);
        }
    }

    QApplication app(argc, argv);
    MainWindow w;
    w.show();
    if (!openPath.isEmpty()) w.openFile(openPath);
    // --apply funciona también sin --open: si no hay imagen se muestra el aviso normal.
    if (applyTab >= 0 && applyOp >= 0) w.applyOperation(applyTab, applyOp);
    return app.exec();
}
