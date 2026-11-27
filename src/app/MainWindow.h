#pragma once
#include <QImage>
#include <QMainWindow>
#include <QSettings>
#include <QThread>
#include <chrono>
#include <deque>
#include <vector>
#include <opencv2/opencv.hpp>
#include "app/ParamPanel.h"
#include "processing/Calibration.h"
#include "processing/Pipeline.h"

class QAction;
class QCheckBox;
class QDoubleSpinBox;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QTimer;
class ImageView;
class ParamPanel;
class LiveWorker;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    // Para la línea de comandos: abrir un archivo y ejecutar una operación.
    void openFile(const QString& path);
    void applyOperation(int tab, int op);

protected:
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void closeEvent(QCloseEvent* e) override;

private slots:
    // Archivo
    void openImage();
    void saveResult();
    void exportMetricsCsv();
    void restoreOriginal();
    void useResultAsInput();
    void undo();

    // Cámara
    void toggleCamera();
    void grabFrame();
    void captureFrame();

    // Calibración
    void toggleCalibration();
    void manualCalibrationSample();
    void resetCalibration();
    void loadCalibration();
    void saveCalibrationAs();
    void calibrateFromFolder();
    void recalibrateDiscardingOutliers();

    // Operaciones
    void applyFilter();
    void applyHistogram();
    void applyThreshold();
    void applyMorphology();
    void applySegmentation();
    void applyCharacterization();

    // Ver / Ayuda
    void showStructuringElement();
    void editCustomKernel();
    void showGuide();
    void showAbout();

    void onLiveFinished(QImage result, QString text);

private:
    void buildMenus();
    void buildToolbar();
    void buildStatusBar();
    QWidget* buildCalibrationTab();
    QWidget* buildOperationTab(int tab);
    void addOperationMenu(QMenu* menu, int tab, const QVector<OperationDef>& defs);

    ParamPanel* panelForTab(int tab) const;
    proc::Request currentRequest(int tab) const;
    void trigger(int tab);
    void openImagePath(const QString& path);
    void setSource(const cv::Mat& m, bool resetOriginal = false);
    void showResult(const cv::Mat& m);
    void pushHistory();
    void updateStatus();
    void log(const QString& s, const QString& level);
    void logInfo(const QString& s) { log(s, "INFO"); }
    void logWarn(const QString& s) { log(s, "WARN"); }
    void logError(const QString& s) { log(s, "ERROR"); }

    void stopCamera();
    bool startCamera();
    void calibrationStep(const cv::Mat& frame);
    void updateCalibStatus();
    void applyCalibration(const proc::CalibResult& res);
    void rebuildRemap();
    cv::Mat undistortFrame(const cv::Mat& frame) const;
    QString calibrationPath() const;
    void fillCalibrationTable();
    void loadSettings();
    void saveSettings();

    // Estado de imagen
    cv::Mat source_, result_, original_;
    std::deque<cv::Mat> history_;
    static constexpr size_t kMaxHistory = 20;

    // Cámara / modo en vivo
    cv::VideoCapture cap_;
    QTimer* timer_ = nullptr;
    bool liveBusy_ = false;
    bool heavyLiveWarned_ = false;
    proc::Request lastRequest_;
    bool hasLastOp_ = false;
    int cameraIndex_ = 0;
    QString lastDir_;
    double fps_ = 0.0;
    int framesThisSecond_ = 0;
    std::chrono::steady_clock::time_point fpsStart_ = std::chrono::steady_clock::now();

    // Calibración
    bool calibMode_ = false;
    bool calibrated_ = false;
    bool lastFound_ = false;
    std::vector<std::vector<cv::Point2f>> livePts_;
    std::vector<std::vector<cv::Point2f>> folderPts_;
    std::vector<cv::Point2f> lastCorners_;
    cv::Point2f lastCenter_{ 0.f, 0.f };
    std::chrono::steady_clock::time_point lastCaptureTime_ = std::chrono::steady_clock::now();
    cv::Size imgSize_;
    cv::Mat map1_, map2_;
    proc::CalibResult calib_;
    cv::Size folderPattern_;
    float folderSquare_ = 25.0f;
    cv::Size folderImageSize_;

    // Historial / kernel personalizado
    QVector<double> customKernel_;
    int customKernelSize_ = 3;

    // UI
    QTabWidget* tabs_ = nullptr;
    ImageView* inView_ = nullptr;
    ImageView* outView_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    ParamPanel* fltPanel_ = nullptr;
    ParamPanel* hisPanel_ = nullptr;
    ParamPanel* thrPanel_ = nullptr;
    ParamPanel* morPanel_ = nullptr;
    ParamPanel* segPanel_ = nullptr;
    ParamPanel* chrPanel_ = nullptr;

    QSpinBox* calCols_ = nullptr;
    QSpinBox* calRows_ = nullptr;
    QSpinBox* calMax_ = nullptr;
    QDoubleSpinBox* calSquare_ = nullptr;
    QLabel* calCount_ = nullptr;
    QPushButton* calBtn_ = nullptr;
    QCheckBox* calUndist_ = nullptr;
    QCheckBox* calAxes_ = nullptr;
    QTableWidget* calTable_ = nullptr;

    QLabel* sizeLbl_ = nullptr;
    QLabel* fpsLbl_ = nullptr;
    QLabel* coordLbl_ = nullptr;
    QLabel* calibLbl_ = nullptr;
    QLabel* zoomLbl_ = nullptr;

    QAction* actOpen_ = nullptr;
    QAction* actFolderCalib_ = nullptr;
    QAction* actSave_ = nullptr;
    QAction* actExport_ = nullptr;
    QAction* actRestore_ = nullptr;
    QAction* actUse_ = nullptr;
    QAction* actUndo_ = nullptr;
    QAction* actExit_ = nullptr;
    QAction* actCam_ = nullptr;
    QAction* actCapture_ = nullptr;
    QAction* actCalibLive_ = nullptr;
    QAction* actLoadCalib_ = nullptr;
    QAction* actSaveCalib_ = nullptr;
    QAction* actFit_ = nullptr;
    QAction* actOne_ = nullptr;
    QAction* actZoomIn_ = nullptr;
    QAction* actZoomOut_ = nullptr;
    QAction* actLive_ = nullptr;
    QAction* actGuide_ = nullptr;
    QAction* actAbout_ = nullptr;

    QThread workerThread_;
    LiveWorker* worker_ = nullptr;
    QSettings settings_{ QStringLiteral("VisionLab"), QStringLiteral("VisionLab") };
};
