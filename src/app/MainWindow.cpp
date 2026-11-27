#include "app/MainWindow.h"

#include "app/FrameUtils.h"
#include "app/ImageView.h"
#include "app/LiveWorker.h"
#include "app/OperationCatalog.h"
#include "app/ParamPanel.h"
#include "processing/Characterization.h"
#include "processing/Morphology.h"

#include <QAction>
#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMetaObject>
#include <QMimeData>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabBar>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QTime>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>

namespace {

    bool saveImageUnicode(const QString& path, const cv::Mat& img) {
        cv::Mat toSave = proc::to8U(img);
        if (toSave.empty()) return false;
        QString ext = QFileInfo(path).suffix().toLower();
        if (ext.isEmpty()) ext = "png";
        std::vector<uchar> buf;
        if (!cv::imencode("." + ext.toStdString(), toSave, buf)) return false;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return false;
        const qint64 written = f.write(reinterpret_cast<const char*>(buf.data()), (qint64)buf.size());
        return written == (qint64)buf.size();
    }

    cv::Mat loadImageUnicode(const QString& path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return cv::Mat();
        const QByteArray ba = f.readAll();
        if (ba.isEmpty()) return cv::Mat();
        const cv::Mat buffer(1, ba.size(), CV_8U, (void*)ba.constData());
        const cv::Mat decoded = cv::imdecode(buffer, cv::IMREAD_UNCHANGED);
        if (decoded.empty()) return cv::Mat();
        return proc::to8U(decoded);
    }

    bool saveCalibrationUnicode(const QString& path, const proc::CalibResult& result) {
        const QString tmp = QDir(QDir::tempPath()).filePath("visionlab_calibration_tmp.yaml");
        QFile::remove(tmp);
        if (!proc::saveCalibration(tmp.toStdString(), result)) return false;
        QFile::remove(path);
        return QFile::copy(tmp, path);
    }

    bool loadCalibrationUnicode(const QString& path, proc::CalibResult& result) {
        const QString tmp = QDir(QDir::tempPath()).filePath("visionlab_calibration_load.yaml");
        QFile::remove(tmp);
        if (!QFile::copy(path, tmp)) {
            result.message = "No se pudo leer el archivo de calibración.";
            return false;
        }
        return proc::loadCalibration(tmp.toStdString(), result);
    }

    QLabel* mkHint(const QString& text) {
        auto* label = new QLabel(text);
        label->setWordWrap(true);
        label->setStyleSheet("color:#888;");
        return label;
    }

    QString matInfo(const cv::Mat& m) {
        if (m.empty()) return "sin imagen";
        return QString("%1x%2 · %3").arg(m.cols).arg(m.rows)
            .arg(QString::fromStdString(proc::typeName(m.type())));
    }

    QString photoDir() {
        const QString pics = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        return pics.isEmpty() ? QDir::homePath() : pics;
    }

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Laboratorio de Visión Artificial · OpenCV + Qt");
    resize(1500, 900);
    setAcceptDrops(true);

    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(6, 6, 6, 6);

    auto* body = new QHBoxLayout;
    mainLayout->addLayout(body, 1);

    tabs_ = new QTabWidget;
    tabs_->setMinimumWidth(540);
    tabs_->setMaximumWidth(620);
    tabs_->tabBar()->setStyleSheet("QTabBar::tab { padding: 5px 7px; }");
    tabs_->addTab(buildCalibrationTab(), "Cámara/Calib.");
    tabs_->addTab(buildOperationTab(1), "Filtros");
    tabs_->addTab(buildOperationTab(2), "Histogr.");
    tabs_->addTab(buildOperationTab(3), "Umbral");
    tabs_->addTab(buildOperationTab(4), "Morfología");
    tabs_->addTab(buildOperationTab(5), "Segment.");
    tabs_->addTab(buildOperationTab(6), "Caracter.");
    tabs_->setTabToolTip(0, "Cámara y calibración");
    tabs_->setTabToolTip(1, "Filtros espaciales, afines y de frecuencia");
    tabs_->setTabToolTip(2, "Histogramas y ecualización");
    tabs_->setTabToolTip(3, "Umbralización y binarización");
    tabs_->setTabToolTip(4, "Morfología matemática");
    tabs_->setTabToolTip(5, "Segmentación");
    tabs_->setTabToolTip(6, "Caracterización");
    body->addWidget(tabs_);

    auto* right = new QSplitter(Qt::Vertical);
    auto* views = new QSplitter(Qt::Horizontal);
    inView_ = new ImageView("Entrada\n(abra una imagen, arrástrela o inicie la cámara)");
    outView_ = new ImageView("Resultado");
    views->addWidget(inView_);
    views->addWidget(outView_);
    views->setSizes({ 650, 650 });
    right->addWidget(views);
    log_ = new QPlainTextEdit;
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(3000);
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    log_->setFont(mono);
    right->addWidget(log_);
    right->setSizes({ 620, 220 });
    body->addWidget(right, 1);

    buildMenus();
    buildToolbar();
    buildStatusBar();

    connect(inView_, &ImageView::pixelInfo, this, [this](int x, int y, int b, int g, int r, bool valid) {
        coordLbl_->setText(valid ? QString("x=%1 y=%2 · BGR(%3,%4,%5)").arg(x).arg(y).arg(b).arg(g).arg(r)
            : QString("x=— y=—"));
        });
    connect(outView_, &ImageView::pixelInfo, this, [this](int x, int y, int b, int g, int r, bool valid) {
        coordLbl_->setText(valid ? QString("x=%1 y=%2 · BGR(%3,%4,%5)").arg(x).arg(y).arg(b).arg(g).arg(r)
            : QString("x=— y=—"));
        });
    connect(inView_, &ImageView::zoomChanged, this, [this](double z) {
        zoomLbl_->setText(QString("Zoom %1%").arg(z, 0, 'f', 0));
        });
    connect(outView_, &ImageView::zoomChanged, this, [this](double z) {
        zoomLbl_->setText(QString("Zoom %1%").arg(z, 0, 'f', 0));
        });

    // Al cambiar de módulo se descarta el resultado de la operación anterior:
    // cada pestaña parte de un panel de resultado limpio. hasLastOp_ se invalida
    // para que el modo en vivo no vuelva a pintar la operación del módulo viejo.
    connect(tabs_, &QTabWidget::currentChanged, this, [this](int) {
        result_.release();
        if (outView_) outView_->clearImage();
        hasLastOp_ = false;
        heavyLiveWarned_ = false;
        updateStatus();
        });

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &MainWindow::grabFrame);

    qRegisterMetaType<QVector<double>>("QVector<double>");
    worker_ = new LiveWorker;
    worker_->moveToThread(&workerThread_);
    connect(&workerThread_, &QThread::finished, worker_, &QObject::deleteLater);
    connect(worker_, &LiveWorker::finished, this, &MainWindow::onLiveFinished);
    workerThread_.start();

    // Ctrl+Espacio evita el choque del antiguo atajo global Espacio con los widgets.
    auto* calibShot = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Space), this);
    calibShot->setContext(Qt::WidgetWithChildrenShortcut);
    connect(calibShot, &QShortcut::activated, this, &MainWindow::manualCalibrationSample);

    customKernel_ = { 0, -1, 0, -1, 5, -1, 0, -1, 0 };
    loadSettings();
    updateStatus();
    updateCalibStatus();
    logInfo("Listo. Abra una imagen, arrástrela sobre la ventana o inicie la cámara.");
}

MainWindow::~MainWindow() {
    stopCamera();
    workerThread_.quit();
    // Espera indefinida: es preferible a destruir el QThread mientras una
    // operación pesada sigue en curso. El cierre tarda lo que tarde esa operación.
    workerThread_.wait();
}

void MainWindow::buildMenus() {
    auto* fileMenu = menuBar()->addMenu("&Archivo");
    actOpen_ = fileMenu->addAction("Abrir imagen…", QKeySequence::Open, this, &MainWindow::openImage);
    actFolderCalib_ = fileMenu->addAction("Abrir carpeta de calibración…", this, &MainWindow::calibrateFromFolder);
    actSave_ = fileMenu->addAction("Guardar resultado…", QKeySequence::Save, this, &MainWindow::saveResult);
    actExport_ = fileMenu->addAction("Exportar métricas de contornos (CSV)…", this, &MainWindow::exportMetricsCsv);
    fileMenu->addSeparator();
    actRestore_ = fileMenu->addAction("Restaurar original", QKeySequence("Ctrl+R"), this, &MainWindow::restoreOriginal);
    actUse_ = fileMenu->addAction("Resultado → Entrada", QKeySequence("Ctrl+E"), this, &MainWindow::useResultAsInput);
    actUndo_ = fileMenu->addAction("Deshacer", QKeySequence::Undo, this, &MainWindow::undo);
    fileMenu->addSeparator();
    actExit_ = fileMenu->addAction("Salir", QKeySequence::Quit, this, &QWidget::close);

    auto* camMenu = menuBar()->addMenu("&Cámara");
    actCam_ = camMenu->addAction("Iniciar cámara", QKeySequence("Ctrl+K"), this, &MainWindow::toggleCamera);
    actCapture_ = camMenu->addAction("Capturar frame", QKeySequence("Ctrl+F"), this, &MainWindow::captureFrame);
    camMenu->addSeparator();
    actCalibLive_ = camMenu->addAction("Calibrar en vivo…", this, &MainWindow::toggleCalibration);
    actLoadCalib_ = camMenu->addAction("Cargar calibración (YAML)…", this, &MainWindow::loadCalibration);
    actSaveCalib_ = camMenu->addAction("Guardar calibración como…", this, &MainWindow::saveCalibrationAs);

    auto* procMenu = menuBar()->addMenu("&Procesamiento");
    addOperationMenu(procMenu->addMenu("Filtros"), 1, catalog::filters());
    addOperationMenu(procMenu->addMenu("Histograma"), 2, catalog::histograms());
    addOperationMenu(procMenu->addMenu("Umbral"), 3, catalog::thresholds());
    addOperationMenu(procMenu->addMenu("Morfología"), 4, catalog::morphology());
    addOperationMenu(procMenu->addMenu("Segmentación"), 5, catalog::segmentation());
    addOperationMenu(procMenu->addMenu("Caracterización"), 6, catalog::characterization());

    auto* viewMenu = menuBar()->addMenu("&Ver");
    actFit_ = viewMenu->addAction("Ajustar a ventana", QKeySequence("Ctrl+0"), this, [this] {
        inView_->fitToWindow(); outView_->fitToWindow();
        });
    actOne_ = viewMenu->addAction("1:1", QKeySequence("Ctrl+1"), this, [this] {
        inView_->actualSize(); outView_->actualSize();
        });
    actZoomIn_ = viewMenu->addAction("Zoom +", QKeySequence::ZoomIn, this, [this] {
        inView_->zoomIn(); outView_->zoomIn();
        });
    actZoomOut_ = viewMenu->addAction("Zoom −", QKeySequence::ZoomOut, this, [this] {
        inView_->zoomOut(); outView_->zoomOut();
        });
    viewMenu->addSeparator();
    actLive_ = viewMenu->addAction("Aplicar última operación en vivo (cámara)");
    actLive_->setCheckable(true);
    connect(actLive_, &QAction::toggled, this, [this](bool) { heavyLiveWarned_ = false; });

    auto* helpMenu = menuBar()->addMenu("A&yuda");
    actGuide_ = helpMenu->addAction("Guía rápida de pruebas", this, &MainWindow::showGuide);
    actAbout_ = helpMenu->addAction("Acerca de VisionLab", this, &MainWindow::showAbout);
}

void MainWindow::buildToolbar() {
    auto* bar = addToolBar("Principal");
    bar->setMovable(false);
    bar->setIconSize(QSize(18, 18));
    bar->addAction(actOpen_);
    bar->addAction(actCam_);
    bar->addAction(actCapture_);
    bar->addAction(actSave_);
    bar->addSeparator();
    bar->addAction(actUse_);
    bar->addAction(actRestore_);
    bar->addAction(actUndo_);
    bar->addSeparator();
    bar->addAction(actFit_);
    bar->addAction(actOne_);
    bar->addSeparator();
    bar->addAction(actLive_);
}

void MainWindow::buildStatusBar() {
    sizeLbl_ = new QLabel("Entrada: sin imagen");
    fpsLbl_ = new QLabel("FPS: —  ");
    coordLbl_ = new QLabel("x=— y=—  ");
    calibLbl_ = new QLabel("Calibración: no  ");
    zoomLbl_ = new QLabel("Zoom 100%  ");
    statusBar()->addPermanentWidget(sizeLbl_, 2);
    statusBar()->addPermanentWidget(calibLbl_);
    statusBar()->addPermanentWidget(zoomLbl_);
    statusBar()->addPermanentWidget(fpsLbl_);
    statusBar()->addPermanentWidget(coordLbl_);
}

QWidget* MainWindow::buildCalibrationTab() {
    auto* w = new QWidget;
    auto* layout = new QVBoxLayout(w);
    auto* form = new QFormLayout;
    layout->addLayout(form);

    form->addRow(mkHint("Calibración con tablero de ajedrez. En vivo se captura una muestra cada >1.5 s "
        "si el tablero se movió; también con Ctrl+Espacio. Con una carpeta se calibra sin cámara."));
    calCols_ = new QSpinBox;
    calCols_->setRange(2, 30);
    calCols_->setValue(9);
    calRows_ = new QSpinBox;
    calRows_->setRange(2, 30);
    calRows_->setValue(6);
    calSquare_ = new QDoubleSpinBox;
    calSquare_->setRange(0.1, 500);
    calSquare_->setValue(25.0);
    calSquare_->setDecimals(1);
    calSquare_->setSuffix(" mm");
    calMax_ = new QSpinBox;
    calMax_->setRange(3, 100);
    calMax_->setValue(15);
    form->addRow("Esquinas interiores (columnas):", calCols_);
    form->addRow("Esquinas interiores (filas):", calRows_);
    form->addRow("Tamaño de casilla:", calSquare_);
    form->addRow("Muestras a capturar:", calMax_);

    calCount_ = new QLabel("Estado: sin iniciar");
    form->addRow(calCount_);

    calBtn_ = new QPushButton("Iniciar calibración automática en vivo");
    connect(calBtn_, &QPushButton::clicked, this, &MainWindow::toggleCalibration);
    form->addRow(calBtn_);

    auto* manual = new QPushButton("Capturar muestra manual (Ctrl+Espacio)");
    connect(manual, &QPushButton::clicked, this, &MainWindow::manualCalibrationSample);
    form->addRow(manual);

    auto* reset = new QPushButton("Reiniciar muestras / recalibrar");
    connect(reset, &QPushButton::clicked, this, &MainWindow::resetCalibration);
    form->addRow(reset);

    auto* folder = new QPushButton("Calibrar desde carpeta de imágenes…");
    connect(folder, &QPushButton::clicked, this, &MainWindow::calibrateFromFolder);
    form->addRow(folder);

    auto* discard = new QPushButton("Descartar vistas con RMS alto y recalibrar");
    connect(discard, &QPushButton::clicked, this, &MainWindow::recalibrateDiscardingOutliers);
    form->addRow(discard);

    auto* loadBtn = new QPushButton("Cargar calibración (YAML)…");
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::loadCalibration);
    form->addRow(loadBtn);

    auto* saveBtn = new QPushButton("Guardar calibración como…");
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::saveCalibrationAs);
    form->addRow(saveBtn);

    calUndist_ = new QCheckBox("Mostrar cámara corregida en vivo (remap)");
    calUndist_->setChecked(true);
    form->addRow(calUndist_);
    calAxes_ = new QCheckBox("Dibujar ejes de pose (solvePnP) al detectar el tablero");
    calAxes_->setChecked(true);
    form->addRow(calAxes_);

    calTable_ = new QTableWidget(0, 3);
    calTable_->setHorizontalHeaderLabels({ "Vista", "RMS (px)", "Estado" });
    calTable_->horizontalHeader()->setStretchLastSection(true);
    calTable_->verticalHeader()->setVisible(false);
    calTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    calTable_->setMaximumHeight(170);
    layout->addWidget(calTable_);
    layout->addWidget(mkHint("El YAML se guarda por defecto junto al .exe (camera_calibration.yaml) "
        "y se puede exportar a cualquier ruta, incluidas tildes y ñ."));
    layout->addStretch();
    return w;
}

QWidget* MainWindow::buildOperationTab(int tab) {
    auto* w = new QWidget;
    auto* layout = new QVBoxLayout(w);
    auto* panel = new ParamPanel;
    QString applyText;
    switch (tab) {
    case 1: fltPanel_ = panel; panel->setOperations(catalog::filters()); applyText = "Aplicar filtro"; break;
    case 2: hisPanel_ = panel; panel->setOperations(catalog::histograms()); applyText = "Aplicar histograma"; break;
    case 3: thrPanel_ = panel; panel->setOperations(catalog::thresholds()); applyText = "Aplicar umbral"; break;
    case 4: morPanel_ = panel; panel->setOperations(catalog::morphology()); applyText = "Aplicar morfología"; break;
    case 5: segPanel_ = panel; panel->setOperations(catalog::segmentation()); applyText = "Segmentar"; break;
    default: chrPanel_ = panel; panel->setOperations(catalog::characterization()); applyText = "Caracterizar"; break;
    }
    layout->addWidget(panel, 1);

    auto* apply = new QPushButton(applyText);
    layout->addWidget(apply);
    connect(apply, &QPushButton::clicked, this, [this, tab] { trigger(tab); });
    connect(panel, &ParamPanel::operationChanged, this, [apply, panel, applyText](int) {
        apply->setText(applyText + ": " + panel->currentName());
        });
    apply->setText(applyText + ": " + panel->currentName());

    if (tab == 1) {
        auto* kernel = new QPushButton("Editar kernel personalizado (3x3 / 5x5)…");
        connect(kernel, &QPushButton::clicked, this, &MainWindow::editCustomKernel);
        layout->addWidget(kernel);
        // Al entrar en la convolución personalizada, el panel refleja el tamaño real.
        connect(panel, &ParamPanel::operationChanged, this, [this, panel](int op) {
            if (op == 27) panel->setValue(0, customKernelSize_);
            });
        layout->addWidget(mkHint("Filtros espaciales lineales y no lineales, transformaciones afines y "
            "filtros en frecuencia (ideal, Gaussiano y Butterworth, con fase y pasos de la FFT)."));
    }
    else if (tab == 4) {
        auto* preview = new QPushButton("Ver elemento estructurante…");
        connect(preview, &QPushButton::clicked, this, &MainWindow::showStructuringElement);
        layout->addWidget(preview);
        layout->addWidget(mkHint("Sin Otsu se opera en grises (mín/máx); con Otsu, en binaria. "
            "El EE rectangular puede ser no cuadrado."));
    }
    else if (tab == 2) {
        layout->addWidget(mkHint("El histograma puede ser por canal (B/G/R/gris). "
            "Compare el antes/después y use la CDF para explicar la ecualización."));
    }
    else if (tab == 3) {
        layout->addWidget(mkHint("Global con iluminación uniforme; adaptativa con sombras. "
            "Otsu, Triangle e inRange HSV están disponibles."));
    }
    else if (tab == 5) {
        layout->addWidget(mkHint("Segmentación clásica: Canny, K-means, componentes conexas, watershed, "
            "GrabCut, mean shift, flood fill y color HSV. Las redes ONNX quedan fuera de alcance."));
    }
    else {
        auto* csv = new QPushButton("Exportar métricas de contornos (CSV)…");
        connect(csv, &QPushButton::clicked, this, &MainWindow::exportMetricsCsv);
        layout->addWidget(csv);
        layout->addWidget(mkHint("Métricas cuantitativas: área, perímetro, circularidad, solidez, "
            "convexidad, extent, centroide, orientación y diámetro equivalente. GLCM multidirección."));
    }
    layout->addStretch();
    return w;
}

void MainWindow::addOperationMenu(QMenu* menu, int tab, const QVector<OperationDef>& defs) {
    for (int i = 0; i < defs.size(); ++i) {
        QAction* action = menu->addAction(defs[i].name);
        connect(action, &QAction::triggered, this, [this, tab, i] {
            if (ParamPanel* panel = panelForTab(tab)) panel->setCurrentOp(i);
            tabs_->setCurrentIndex(tab);
            trigger(tab);
            });
    }
}

ParamPanel* MainWindow::panelForTab(int tab) const {
    switch (tab) {
    case 1: return fltPanel_;
    case 2: return hisPanel_;
    case 3: return thrPanel_;
    case 4: return morPanel_;
    case 5: return segPanel_;
    case 6: return chrPanel_;
    default: return nullptr;
    }
}

proc::Request MainWindow::currentRequest(int tab) const {
    proc::Request request;
    request.tab = tab;
    if (ParamPanel* panel = panelForTab(tab)) {
        request.op = panel->currentOp();
        const QVector<double> values = panel->params();
        request.params.reserve(values.size());
        for (double v : values) request.params.push_back(v);
    }
    if (tab == 1 && request.op == 27) {
        // El tamaño real vive en customKernelSize_: el panel puede haber quedado
        // desincronizado tras editar el kernel. Forzamos el tamaño antes de
        // rellenar extra para que kernel y parámetro siempre coincidan.
        if (request.params.empty()) request.params.push_back(customKernelSize_);
        else request.params[0] = customKernelSize_;
        request.extra.reserve(customKernel_.size());
        for (double v : customKernel_) request.extra.push_back(v);
    }
    return request;
}

void MainWindow::trigger(int tab) {
    if (source_.empty()) {
        logWarn("Cargue una imagen o inicie la cámara primero.");
        return;
    }
    ParamPanel* panel = panelForTab(tab);
    try {
        const proc::Request request = currentRequest(tab);
        lastRequest_ = request;
        hasLastOp_ = true;
        heavyLiveWarned_ = false;
        const proc::PipelineResult result = proc::compute(source_, request);
        if (!result.ok) {
            logError("La operación no produjo imagen. " + QString::fromStdString(result.text));
            return;
        }
        showResult(result.img);
        logInfo(QString("%1 · %2: %3").arg(tabs_->tabText(tab), panel ? panel->currentName() : QString())
            .arg(QString::fromStdString(result.text)));
    }
    catch (const cv::Exception& e) {
        logError(QString("Error OpenCV: %1").arg(QString::fromStdString(e.what())));
    }
}

void MainWindow::applyFilter() { trigger(1); }
void MainWindow::applyHistogram() { trigger(2); }
void MainWindow::applyThreshold() { trigger(3); }
void MainWindow::applyMorphology() { trigger(4); }
void MainWindow::applySegmentation() { trigger(5); }
void MainWindow::applyCharacterization() { trigger(6); }

void MainWindow::openFile(const QString& path) {
    openImagePath(path);
}

void MainWindow::applyOperation(int tab, int op) {
    if (tab < 0 || tab > 6) return;
    if (ParamPanel* panel = panelForTab(tab)) panel->setCurrentOp(op);
    tabs_->setCurrentIndex(tab);
    trigger(tab);
}

void MainWindow::openImage() {
    const QString path = QFileDialog::getOpenFileName(this, "Abrir imagen", lastDir_.isEmpty() ? photoDir() : lastDir_,
        "Imágenes (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp)");
    if (!path.isEmpty()) openImagePath(path);
}

void MainWindow::openImagePath(const QString& path) {
    stopCamera();
    const cv::Mat decoded = loadImageUnicode(path);
    if (decoded.empty()) {
        logError("No se pudo abrir o decodificar: " + path);
        return;
    }
    setSource(decoded, true);
    result_.release();
    outView_->clearImage();
    lastDir_ = QFileInfo(path).absolutePath();
    logInfo(QString("Imagen cargada: %1 (%2)").arg(path, matInfo(source_)));
    updateStatus();
}

void MainWindow::setSource(const cv::Mat& m, bool resetOriginal) {
    if (m.empty()) return;
    source_ = m.clone();
    if (resetOriginal) {
        original_ = source_.clone();
        history_.clear();
    }
    inView_->setImage(source_);
    updateStatus();
}

void MainWindow::showResult(const cv::Mat& m) {
    if (m.empty()) return;
    result_ = m.clone();
    outView_->setImage(result_);
    updateStatus();
}

void MainWindow::pushHistory() {
    if (source_.empty()) return;
    if (history_.size() >= kMaxHistory) history_.pop_front();
    history_.push_back(source_.clone());
}

void MainWindow::undo() {
    if (history_.empty()) {
        logWarn("No hay estados anteriores para deshacer.");
        return;
    }
    source_ = history_.back();
    history_.pop_back();
    inView_->setImage(source_);
    updateStatus();
    logInfo("Deshecho. Estado anterior restaurado.");
}

void MainWindow::restoreOriginal() {
    if (original_.empty()) {
        logWarn("No hay imagen original guardada (abra una imagen para fijarla).");
        return;
    }
    pushHistory();
    source_ = original_.clone();
    inView_->setImage(source_);
    updateStatus();
    logInfo("Imagen original restaurada.");
}

void MainWindow::useResultAsInput() {
    if (result_.empty()) {
        logWarn("No hay resultado para usar como entrada.");
        return;
    }
    stopCamera();
    pushHistory();
    source_ = result_.clone();
    inView_->setImage(source_);
    updateStatus();
    logInfo("El resultado ahora es la entrada (puede encadenar operaciones).");
}

void MainWindow::saveResult() {
    if (result_.empty()) {
        logWarn("No hay resultado para guardar.");
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, "Guardar resultado",
        QDir(lastDir_.isEmpty() ? photoDir() : lastDir_).filePath("resultado.png"),
        "PNG (*.png);;JPG (*.jpg);;TIFF (*.tif)");
    if (path.isEmpty()) return;
    if (!saveImageUnicode(path, result_)) {
        logError("No se pudo guardar el resultado en: " + path);
        return;
    }
    lastDir_ = QFileInfo(path).absolutePath();
    logInfo("Guardado: " + path);
}

void MainWindow::exportMetricsCsv() {
    if (source_.empty()) {
        logWarn("Cargue una imagen para exportar métricas.");
        return;
    }
    double minArea = 50.0;
    if (chrPanel_ && chrPanel_->currentOp() == 0) minArea = chrPanel_->valueOr(0, 50.0);
    const QString path = QFileDialog::getSaveFileName(this, "Exportar métricas CSV",
        QDir(lastDir_.isEmpty() ? photoDir() : lastDir_).filePath("metricas_contornos.csv"),
        "CSV (*.csv)");
    if (path.isEmpty()) return;
    const std::string csv = proc::contourMetricsCSV(source_, minArea);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        logError("No se pudo crear el CSV: " + path);
        return;
    }
    file.write("\xEF\xBB\xBF", 3);  // BOM para que Excel detecte UTF-8
    file.write(csv.data(), (qint64)csv.size());
    file.close();
    lastDir_ = QFileInfo(path).absolutePath();
    logInfo("Métricas exportadas: " + path);
}

bool MainWindow::startCamera() {
    if (cap_.isOpened()) return true;
    bool ok = cap_.open(cameraIndex_, cv::CAP_DSHOW);
    if (!ok) ok = cap_.open(cameraIndex_, cv::CAP_MSMF);
    if (!ok) ok = cap_.open(cameraIndex_);
    if (!ok) {
        logError("No se pudo abrir la cámara " + QString::number(cameraIndex_) + " (probado DSHOW/MSMF).");
        return false;
    }
    timer_->start(30);
    fpsStart_ = std::chrono::steady_clock::now();
    framesThisSecond_ = 0;
    if (actCam_) actCam_->setText("Detener cámara");
    logInfo("Cámara iniciada.");
    return true;
}

void MainWindow::toggleCamera() {
    if (timer_ && timer_->isActive()) {
        stopCamera();
        logInfo("Cámara detenida.");
        return;
    }
    startCamera();
}

void MainWindow::stopCamera() {
    const bool wasLive = (timer_ && timer_->isActive()) || cap_.isOpened();
    if (timer_) timer_->stop();
    calibMode_ = false;
    if (calBtn_) calBtn_->setText("Iniciar calibración automática en vivo");
    if (cap_.isOpened()) cap_.release();
    if (actCam_) actCam_->setText("Iniciar cámara");
    if (wasLive) {
        // No dejar el último frame congelado en la entrada. El resultado se
        // conserva (opción A) para poder guardarlo tras detener la cámara.
        source_.release();
        if (inView_) inView_->clearImage();
        fps_ = 0.0;
        framesThisSecond_ = 0;
        if (fpsLbl_) fpsLbl_->setText("FPS: —  ");
    }
    updateStatus();
}

void MainWindow::grabFrame() {
    cv::Mat frame;
    if (!cap_.read(frame) || frame.empty()) return;

    ++framesThisSecond_;
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - fpsStart_).count();
    if (seconds >= 1.0) {
        fps_ = framesThisSecond_ / seconds;
        framesThisSecond_ = 0;
        fpsStart_ = now;
        if (fpsLbl_) fpsLbl_->setText(QString("FPS: %1").arg(fps_, 0, 'f', 1));
    }

    if (calibMode_) {
        calibrationStep(frame);
        return;
    }

    if (calibrated_ && calUndist_ && calUndist_->isChecked()) {
        frame = undistortFrame(frame);
    }
    setSource(frame, original_.empty());

    if (actLive_ && actLive_->isChecked() && hasLastOp_) {
        if (!catalog::liveSafe(lastRequest_.tab, lastRequest_.op)) {
            // Operación pesada: no se procesa en vivo, pero se conserva el último
            // resultado visible en lugar de borrarlo en cada frame.
            if (!heavyLiveWarned_) {
                heavyLiveWarned_ = true;
                logWarn("Operación pesada para modo en vivo: se conserva el último resultado.");
                statusBar()->showMessage("Operación pesada para modo en vivo: se conserva el último resultado.", 3000);
            }
        }
        else if (!liveBusy_) {  // descarta el frame si el worker sigue ocupado
            liveBusy_ = true;
            QVector<double> params;
            params.reserve((int)lastRequest_.params.size());
            for (double v : lastRequest_.params) params.push_back(v);
            QVector<double> extra;
            extra.reserve((int)lastRequest_.extra.size());
            for (double v : lastRequest_.extra) extra.push_back(v);
            const QImage image = matToQImage(frame);
            QMetaObject::invokeMethod(worker_, "process", Qt::QueuedConnection,
                Q_ARG(QImage, image),
                Q_ARG(int, lastRequest_.tab),
                Q_ARG(int, lastRequest_.op),
                Q_ARG(QVector<double>, params),
                Q_ARG(QVector<double>, extra));
        }
    }
    // Con el modo en vivo apagado, el resultado calculado se mantiene visible
    // mientras la cámara actualiza la entrada (antes se borraba en cada frame).
    updateStatus();
}

void MainWindow::onLiveFinished(QImage result, QString text) {
    liveBusy_ = false;
    if (result.isNull()) {
        logWarn("Worker sin resultado: " + text);
        return;
    }
    result_ = qImageToMat(result);
    outView_->setImage(result);
    updateStatus();
    statusBar()->showMessage(text, 1200);
}

void MainWindow::captureFrame() {
    if (source_.empty()) {
        logWarn("No hay frame para capturar.");
        return;
    }
    const QString dirPath = QDir(QCoreApplication::applicationDirPath()).filePath("captures");
    QDir().mkpath(dirPath);
    const QString name = "frame_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz") + ".png";
    const QString path = QDir(dirPath).filePath(name);
    if (saveImageUnicode(path, source_)) {
        logInfo("Frame capturado: " + path);
    }
    else {
        logError("No se pudo guardar el frame en: " + path);
    }
}

void MainWindow::calibrationStep(const cv::Mat& frame) {
    source_ = frame.clone();
    imgSize_ = frame.size();
    cv::Mat display = frame.clone();
    cv::Mat gray;
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);

    const cv::Size pattern(calCols_->value(), calRows_->value());
    std::vector<cv::Point2f> corners;
    const bool found = cv::findChessboardCorners(gray, pattern, corners,
        cv::CALIB_CB_ADAPTIVE_THRESH | cv::CALIB_CB_NORMALIZE_IMAGE);
    lastFound_ = found;

    if (found) {
        cv::cornerSubPix(gray, corners, cv::Size(11, 11), cv::Size(-1, -1),
            cv::TermCriteria(cv::TermCriteria::EPS + cv::TermCriteria::COUNT, 30, 0.1));
        cv::drawChessboardCorners(display, pattern, corners, found);
        lastCorners_ = corners;

        cv::Point2f center(0, 0);
        for (const auto& c : corners) center += c;
        center *= (1.0f / std::max<size_t>(1, corners.size()));

        const auto now = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastCaptureTime_).count();
        const float poseDistance = (float)cv::norm(center - lastCenter_);
        if (!calibrated_ && elapsed > 1500 && (int)livePts_.size() < calMax_->value() && poseDistance > 50.0f) {
            livePts_.push_back(corners);
            lastCaptureTime_ = now;
            lastCenter_ = center;
            logInfo(QString("[OK] Muestra %1/%2 (pose distinta)").arg((int)livePts_.size()).arg(calMax_->value()));
        }

        if (calibrated_ && calAxes_ && calAxes_->isChecked()) {
            cv::Mat rvec, tvec;
            const cv::Size p(calCols_->value(), calRows_->value());
            if (proc::estimatePose(proc::objectPoints(p, (float)calSquare_->value()), corners,
                calib_.K, calib_.D, rvec, tvec)) {
                proc::drawAxes(display, calib_.K, calib_.D, rvec, tvec, (float)calSquare_->value() * 2.0f);
            }
        }
    }

    if (!calibrated_ && (int)livePts_.size() >= calMax_->value()) {
        const proc::CalibResult result = proc::calibrateFromViews(livePts_, pattern,
            (float)calSquare_->value(), frame.size());
        if (result.ok) applyCalibration(result);
        else logError(QString::fromStdString(result.message));
    }

    const std::string status = calibrated_ ? "Estado: CALIBRADO"
        : "Muestras: " + std::to_string(livePts_.size()) + "/" + std::to_string(calMax_->value());
    cv::putText(display, status, cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 0.7,
        calibrated_ ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 255, 255), 2);
    inView_->setImage(display);
    updateCalibStatus();

    if (calibrated_) {
        cv::Mat und = undistortFrame(frame);
        cv::putText(und, "Corregida (sin distorsion)", cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX,
            0.7, cv::Scalar(255, 0, 0), 2);
        showResult(und);
    }
}

void MainWindow::toggleCalibration() {
    if (calibMode_) {
        calibMode_ = false;
        calBtn_->setText("Iniciar calibración automática en vivo");
        logInfo("Calibración en vivo detenida.");
        return;
    }
    if (!cap_.isOpened() && !startCamera()) return;
    resetCalibration();
    calibMode_ = true;
    calBtn_->setText("Detener calibración en vivo");
    logInfo(QString("CALIBRACIÓN EN VIVO: tablero %1x%2, %3 muestras. Ctrl+Espacio = manual.")
        .arg(calCols_->value()).arg(calRows_->value()).arg(calMax_->value()));
}

void MainWindow::manualCalibrationSample() {
    if (!calibMode_ || !lastFound_ || calibrated_ || (int)livePts_.size() >= calMax_->value()) return;
    livePts_.push_back(lastCorners_);
    logInfo(QString("[OK] Muestra manual %1/%2").arg((int)livePts_.size()).arg(calMax_->value()));
    updateCalibStatus();
}

void MainWindow::resetCalibration() {
    livePts_.clear();
    lastCenter_ = cv::Point2f(0.f, 0.f);
    lastCaptureTime_ = std::chrono::steady_clock::now();
    calibrated_ = false;
    calib_ = proc::CalibResult{};
    map1_.release();
    map2_.release();
    if (calTable_) calTable_->setRowCount(0);
    updateCalibStatus();
    logInfo("Muestras de calibración reiniciadas.");
}

void MainWindow::applyCalibration(const proc::CalibResult& res) {
    calib_ = res;
    calibrated_ = res.ok && !res.K.empty();
    if (calibrated_) {
        imgSize_ = res.imageSize.width > 0 ? res.imageSize
            : (source_.empty() ? cv::Size() : source_.size());
        rebuildRemap();
        calibMode_ = false;
        if (calBtn_) calBtn_->setText("Iniciar calibración automática en vivo");
    }
    updateCalibStatus();
    fillCalibrationTable();
    if (calibrated_) logInfo(QString::fromStdString(res.message));
    else logError(QString::fromStdString(res.message));
}

void MainWindow::rebuildRemap() {
    map1_.release();
    map2_.release();
    if (!calibrated_ || calib_.K.empty() || imgSize_.width <= 0 || imgSize_.height <= 0) return;
    try {
        const cv::Mat R = cv::Mat::eye(3, 3, CV_64F);
        cv::initUndistortRectifyMap(calib_.K, calib_.D, R, calib_.K, imgSize_, CV_32FC1, map1_, map2_);
    }
    catch (const cv::Exception& e) {
        logError(QString("No se pudo preparar remap: %1").arg(QString::fromStdString(e.what())));
    }
}

cv::Mat MainWindow::undistortFrame(const cv::Mat& frame) const {
    if (!calibrated_ || calib_.K.empty()) return frame.clone();
    if (!map1_.empty() && map1_.size() == frame.size()) {
        cv::Mat out;
        cv::remap(frame, out, map1_, map2_, cv::INTER_LINEAR);
        return out;
    }
    cv::Mat out;
    cv::undistort(frame, out, calib_.K, calib_.D);
    return out;
}

void MainWindow::updateCalibStatus() {
    if (!calCount_) return;
    if (calibrated_) {
        calCount_->setText(QString("Estado: CALIBRADO (RMS %1 px, %2 vistas)")
            .arg(calib_.rms, 0, 'f', 3).arg((int)calib_.views.size()));
    }
    else {
        calCount_->setText(QString("Muestras: %1/%2").arg((int)livePts_.size())
            .arg(calMax_ ? calMax_->value() : 0));
    }
    if (calibLbl_) calibLbl_->setText(calibrated_ ? "Calibración: OK" : "Calibración: no");
}

void MainWindow::fillCalibrationTable() {
    if (!calTable_) return;
    calTable_->setRowCount((int)calib_.views.size());
    std::vector<double> rms;
    rms.reserve(calib_.views.size());
    for (const auto& v : calib_.views) rms.push_back(v.rms);
    std::vector<double> sorted = rms;
    std::sort(sorted.begin(), sorted.end());
    const double median = sorted.empty() ? 0.0 : sorted[sorted.size() / 2];
    for (int i = 0; i < (int)calib_.views.size(); ++i) {
        calTable_->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        calTable_->setItem(i, 1, new QTableWidgetItem(QString::number(calib_.views[i].rms, 'f', 3)));
        const bool bad = median > 0.0 && calib_.views[i].rms > std::max(1.0, 2.0 * median);
        calTable_->setItem(i, 2, new QTableWidgetItem(bad ? "descartar" : "ok"));
    }
    calTable_->resizeColumnsToContents();
}

QString MainWindow::calibrationPath() const {
    return QDir(QCoreApplication::applicationDirPath()).filePath("camera_calibration.yaml");
}

void MainWindow::loadCalibration() {
    const QString path = QFileDialog::getOpenFileName(this, "Cargar calibración",
        QDir(lastDir_.isEmpty() ? QCoreApplication::applicationDirPath() : lastDir_).filePath("camera_calibration.yaml"),
        "YAML (*.yaml *.yml)");
    if (path.isEmpty()) return;
    proc::CalibResult result;
    if (!loadCalibrationUnicode(path, result)) {
        logError(QString::fromStdString(result.message));
        return;
    }
    applyCalibration(result);
    lastDir_ = QFileInfo(path).absolutePath();
    logInfo(QString("Calibración cargada: %1").arg(path));

    if (!source_.empty() && !calibMode_) {
        showResult(undistortFrame(source_));
    }
}

void MainWindow::saveCalibrationAs() {
    if (!calibrated_) {
        logWarn("No hay calibración para guardar.");
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, "Guardar calibración",
        QDir(lastDir_.isEmpty() ? QCoreApplication::applicationDirPath() : lastDir_).filePath("camera_calibration.yaml"),
        "YAML (*.yaml *.yml)");
    if (path.isEmpty()) return;
    if (!saveCalibrationUnicode(path, calib_)) {
        logError("No se pudo guardar la calibración en: " + path);
        return;
    }
    lastDir_ = QFileInfo(path).absolutePath();
    logInfo("Calibración guardada: " + path);
}

void MainWindow::calibrateFromFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, "Carpeta con fotos del tablero",
        lastDir_.isEmpty() ? photoDir() : lastDir_);
    if (dir.isEmpty()) return;

    const QStringList files = QDir(dir).entryList(
        { "*.png", "*.jpg", "*.jpeg", "*.bmp", "*.tif", "*.tiff" }, QDir::Files, QDir::Name);
    if (files.size() < 3) {
        logWarn("Se necesitan al menos 3 imágenes del tablero en la carpeta.");
        return;
    }
    std::vector<cv::Mat> images;
    for (const QString& name : files) {
        if (images.size() >= 60) break;
        const cv::Mat img = loadImageUnicode(QDir(dir).filePath(name));
        if (!img.empty()) images.push_back(img);
    }
    const cv::Size pattern(calCols_->value(), calRows_->value());
    const float square = (float)calSquare_->value();
    int detected = 0;
    std::vector<std::vector<cv::Point2f>> pts;
    const proc::CalibResult result = proc::calibrateFromImages(images, pattern, square,
        calMax_->value(), &detected, &pts);
    folderPts_ = pts;
    folderPattern_ = pattern;
    folderSquare_ = square;
    folderImageSize_ = result.imageSize;
    lastDir_ = dir;
    logInfo(QString("Calibración desde carpeta: %1 imágenes, %2 tableros detectados.")
        .arg(files.size()).arg(detected));
    if (result.ok) {
        applyCalibration(result);
        if (!source_.empty()) showResult(undistortFrame(source_));
    }
    else {
        logError(QString::fromStdString(result.message));
    }
}

void MainWindow::recalibrateDiscardingOutliers() {
    if (folderPts_.size() < 3) {
        logWarn("No hay vistas de carpeta suficientes. Calibre primero desde una carpeta.");
        return;
    }
    const size_t n = std::min(folderPts_.size(), calib_.views.size());
    if (n == 0) {
        logWarn("No hay RMS por vista para filtrar.");
        return;
    }
    std::vector<double> rms;
    for (size_t i = 0; i < n; ++i) rms.push_back(calib_.views[i].rms);
    std::vector<double> sorted = rms;
    std::sort(sorted.begin(), sorted.end());
    const double median = sorted[sorted.size() / 2];
    const double limit = std::max(1.0, 2.0 * median);

    std::vector<std::vector<cv::Point2f>> kept;
    for (size_t i = 0; i < folderPts_.size(); ++i) {
        if (i >= n || calib_.views[i].rms <= limit) kept.push_back(folderPts_[i]);
    }
    if (kept.size() < 3) {
        logWarn(QString("El filtro dejaría solo %1 vistas; se conservan todas.").arg((int)kept.size()));
        return;
    }
    const proc::CalibResult result = proc::calibrateFromViews(kept, folderPattern_, folderSquare_, folderImageSize_);
    if (result.ok) {
        folderPts_ = kept;
        applyCalibration(result);
        logInfo(QString("Recalibrado con %1 vistas (límite RMS %2 px).")
            .arg((int)kept.size()).arg(limit, 0, 'f', 3));
    }
    else {
        logError(QString::fromStdString(result.message));
    }
}

void MainWindow::showStructuringElement() {
    if (!morPanel_) return;
    const int shape = (int)morPanel_->valueOr(0, 0);
    const int width = (int)morPanel_->valueOr(1, 5);
    const int height = (int)morPanel_->valueOr(2, 5);
    const cv::Mat preview = proc::structuringElementPreview(width, height, shape);
    QDialog dialog(this);
    dialog.setWindowTitle("Elemento estructurante");
    auto* layout = new QVBoxLayout(&dialog);
    auto* label = new QLabel;
    label->setPixmap(QPixmap::fromImage(matToQImage(preview)));
    layout->addWidget(label);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::editCustomKernel() {
    QDialog dialog(this);
    dialog.setWindowTitle("Kernel de convolución");
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    auto* sizeBox = new QSpinBox;
    sizeBox->setRange(3, 5);
    sizeBox->setSingleStep(2);
    sizeBox->setValue(customKernelSize_);
    form->addRow("Tamaño (3x3 o 5x5):", sizeBox);
    layout->addLayout(form);

    auto* grid = new QGridLayout;
    layout->addLayout(grid);
    QVector<QDoubleSpinBox*> spins;
    spins.reserve(25);
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 5; ++c) {
            auto* spin = new QDoubleSpinBox;
            spin->setRange(-99, 99);
            spin->setDecimals(2);
            spin->setSingleStep(0.5);
            spin->setValue(0.0);
            grid->addWidget(spin, r, c);
            spins.push_back(spin);
        }
    }
    auto loadValues = [&](int size) {
        for (int r = 0; r < 5; ++r) {
            for (int c = 0; c < 5; ++c) {
                QDoubleSpinBox* spin = spins[r * 5 + c];
                spin->setVisible(r < size && c < size);
                if (r < size && c < size) {
                    const int index = r * size + c;
                    spin->setValue(index < customKernel_.size() ? customKernel_[index] : 0.0);
                }
            }
        }
        };
    loadValues(customKernelSize_);
    connect(sizeBox, &QSpinBox::valueChanged, this, [spins](int size) {
        for (int r = 0; r < 5; ++r)
            for (int c = 0; c < 5; ++c)
                spins[r * 5 + c]->setVisible(r < size && c < size);
        });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) return;
    const int size = sizeBox->value();
    customKernelSize_ = size;
    customKernel_.clear();
    for (int r = 0; r < size; ++r) {
        for (int c = 0; c < size; ++c) customKernel_.push_back(spins[r * 5 + c]->value());
    }
    if (fltPanel_) {
        fltPanel_->setCurrentOp(27);
        fltPanel_->setValue(0, size);
    }
    logInfo(QString("Kernel actualizado a %1x%1 (%2 valores).").arg(size).arg(customKernel_.size()));
}

void MainWindow::showGuide() {
    QMessageBox::information(this, "Guía rápida de pruebas",
        "<b>1. Calibración</b><br>Abra una carpeta con 15–25 fotos del tablero → revise RMS por vista → "
        "descarte las peores → guarde el YAML.<br><br>"
        "<b>2. Filtros</b><br>Imagen con ruido: mediana vs caja; espectro FFT → paso bajo (desenfoque) "
        "y paso alto (bordes); kernel personalizado.<br><br>"
        "<b>3. Histograma/Umbral</b><br>Imagen oscura → ecualizar/CLAHE; documento con sombra → global vs "
        "adaptativa; Otsu/Triangle e inRange HSV.<br><br>"
        "<b>4. Morfología</b><br>Otsu activo: apertura quita ruido, cierre rellena huecos, esqueleto, "
        "hit-or-miss y convex hull.<br><br>"
        "<b>5. Segmentación/Caracterización</b><br>Monedas: Otsu → apertura → Resultado→Entrada → "
        "watershed → métricas de contornos (circularidad ≈ 0.9) → CSV.<br><br>"
        "<b>Atajos</b><br>Ctrl+O abrir · Ctrl+S guardar · Ctrl+E resultado→entrada · Ctrl+Z deshacer · "
        "Ctrl+R restaurar · Ctrl+K cámara · Ctrl+F capturar frame · Ctrl+Espacio muestra de calibración.");
}

void MainWindow::showAbout() {
    QMessageBox::about(this, "Acerca de VisionLab",
        "<h3>Laboratorio de Visión Artificial</h3>"
        "<p>OpenCV 5.0 · Qt 6.12.1 · C++20 · CMake</p>"
        "<p>Prácticas de filtros, histogramas, umbralización, morfología, segmentación, "
        "caracterización y calibración de cámara.</p>"
        "<p>Segmentación con redes neuronales (ONNX) queda fuera del alcance de esta versión.</p>");
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    for (const QUrl& url : e->mimeData()->urls()) {
        if (!url.isLocalFile()) continue;
        const QString path = url.toLocalFile();
        const QString suffix = QFileInfo(path).suffix().toLower();
        if (QStringList({ "png", "jpg", "jpeg", "bmp", "tif", "tiff", "webp" }).contains(suffix)) {
            openImagePath(path);
            e->acceptProposedAction();
            return;
        }
    }
}

void MainWindow::updateStatus() {
    if (!sizeLbl_) return;
    QString text = "Entrada: " + matInfo(source_);
    if (!result_.empty()) text += "   |   Resultado: " + matInfo(result_);
    sizeLbl_->setText(text);
    if (fpsLbl_ && !timer_->isActive()) fpsLbl_->setText("FPS: —");
}

void MainWindow::log(const QString& s, const QString& level) {
    if (!log_) return;
    log_->appendPlainText(QString("[%1] %2 %3")
        .arg(QTime::currentTime().toString("HH:mm:ss"), level, s));
    if (level == "ERROR") statusBar()->showMessage(s, 4000);
}

void MainWindow::loadSettings() {
    if (!settings_.value("window/geometry").toByteArray().isEmpty()) {
        restoreGeometry(settings_.value("window/geometry").toByteArray());
        restoreState(settings_.value("window/state").toByteArray());
    }
    lastDir_ = settings_.value("paths/lastDir", photoDir()).toString();
    cameraIndex_ = settings_.value("camera/index", 0).toInt();
    tabs_->setCurrentIndex(std::clamp(settings_.value("ui/tab", 1).toInt(), 0, 6));
    actLive_->setChecked(settings_.value("ui/live", false).toBool());
    calUndist_->setChecked(settings_.value("ui/undistort", true).toBool());
    calAxes_->setChecked(settings_.value("ui/axes", true).toBool());
    fltPanel_->load(settings_, "panels/filters");
    hisPanel_->load(settings_, "panels/histograms");
    thrPanel_->load(settings_, "panels/thresholds");
    morPanel_->load(settings_, "panels/morphology");
    segPanel_->load(settings_, "panels/segmentation");
    chrPanel_->load(settings_, "panels/characterization");

    // Kernel personalizado: solo se acepta si el tamaño y el número de valores cuadran.
    const int savedSize = settings_.value("kernel/size", 3).toInt();
    const QVariantList savedValues = settings_.value("kernel/values").toList();
    if ((savedSize == 3 || savedSize == 5) && savedValues.size() == savedSize * savedSize) {
        customKernelSize_ = savedSize;
        customKernel_.clear();
        for (const QVariant& v : savedValues) customKernel_.push_back(v.toDouble());
    }
    // El panel muestra siempre el tamaño real del kernel cargado.
    if (fltPanel_->currentOp() == 27) fltPanel_->setValue(0, customKernelSize_);
}

void MainWindow::saveSettings() {
    settings_.setValue("window/geometry", saveGeometry());
    settings_.setValue("window/state", saveState());
    settings_.setValue("paths/lastDir", lastDir_);
    settings_.setValue("camera/index", cameraIndex_);
    settings_.setValue("ui/tab", tabs_->currentIndex());
    settings_.setValue("ui/live", actLive_->isChecked());
    settings_.setValue("ui/undistort", calUndist_->isChecked());
    settings_.setValue("ui/axes", calAxes_->isChecked());
    fltPanel_->save(settings_, "panels/filters");
    hisPanel_->save(settings_, "panels/histograms");
    thrPanel_->save(settings_, "panels/thresholds");
    morPanel_->save(settings_, "panels/morphology");
    segPanel_->save(settings_, "panels/segmentation");
    chrPanel_->save(settings_, "panels/characterization");
    settings_.setValue("kernel/size", customKernelSize_);
    QVariantList kernelValues;
    for (double v : customKernel_) kernelValues.push_back(v);
    settings_.setValue("kernel/values", kernelValues);
}

void MainWindow::closeEvent(QCloseEvent* e) {
    saveSettings();
    stopCamera();
    e->accept();
}
