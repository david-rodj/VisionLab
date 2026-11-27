#pragma once
// Visor de imágenes con zoom, pan e inspector de píxel (QGraphicsView).
#include <QGraphicsView>
#include <QImage>
#include <opencv2/opencv.hpp>

class QGraphicsScene;
class QGraphicsPixmapItem;

class ImageView : public QGraphicsView {
    Q_OBJECT
public:
    explicit ImageView(const QString& placeholder, QWidget* parent = nullptr);

    void setImage(const cv::Mat& mat);
    void setImage(const QImage& image);
    void clearImage();
    void fitToWindow();
    void actualSize();
    void zoomIn();
    void zoomOut();
    bool isFitMode() const { return fit_; }
    void setSmooth(bool smooth);

signals:
    void pixelInfo(int x, int y, int b, int g, int r, bool valid);
    void zoomChanged(double zoom);

protected:
    void wheelEvent(QWheelEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void drawForeground(QPainter* painter, const QRectF& rect) override;

private:
    void applyZoom(double factor);
    void emitZoom();

    QGraphicsScene* scene_ = nullptr;
    QGraphicsPixmapItem* item_ = nullptr;
    QImage image_;
    QString placeholder_;
    bool fit_ = true;
    bool smooth_ = true;
};
