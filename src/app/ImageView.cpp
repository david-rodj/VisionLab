#include "app/ImageView.h"
#include "app/FrameUtils.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>
#include <cmath>

ImageView::ImageView(const QString& placeholder, QWidget* parent)
    : QGraphicsView(parent), placeholder_(placeholder) {
    scene_ = new QGraphicsScene(this);
    setScene(scene_);
    setBackgroundBrush(QColor(26, 26, 26));
    setFrameShape(QFrame::NoFrame);
    setDragMode(QGraphicsView::ScrollHandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setRenderHint(QPainter::SmoothPixmapTransform, true);
    setMinimumSize(320, 240);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scene_->setSceneRect(0, 0, 640, 480);
}

void ImageView::setImage(const QImage& image) {
    image_ = image;
    if (image_.isNull()) {
        clearImage();
        return;
    }
    if (!item_) {
        item_ = scene_->addPixmap(QPixmap::fromImage(image_));
        item_->setTransformationMode(smooth_ ? Qt::SmoothTransformation : Qt::FastTransformation);
    }
    else {
        item_->setPixmap(QPixmap::fromImage(image_));
    }
    scene_->setSceneRect(0, 0, image_.width(), image_.height());
    viewport()->update();
    if (fit_) fitToWindow();
}

void ImageView::setImage(const cv::Mat& mat) {
    if (mat.empty()) {
        clearImage();
        return;
    }
    setImage(matToQImage(mat));
}

void ImageView::clearImage() {
    image_ = QImage();
    if (item_) {
        scene_->removeItem(item_);
        delete item_;
        item_ = nullptr;
    }
    scene_->setSceneRect(0, 0, 640, 480);
    viewport()->update();
}

void ImageView::fitToWindow() {
    if (!item_) return;
    fit_ = true;
    fitInView(item_, Qt::KeepAspectRatio);
    emitZoom();
}

void ImageView::actualSize() {
    if (!item_) return;
    fit_ = false;
    resetTransform();
    emitZoom();
}

void ImageView::zoomIn() { applyZoom(1.25); }

void ImageView::zoomOut() { applyZoom(0.8); }

void ImageView::setSmooth(bool smooth) {
    smooth_ = smooth;
    setRenderHint(QPainter::SmoothPixmapTransform, smooth_);
    if (item_) item_->setTransformationMode(smooth_ ? Qt::SmoothTransformation : Qt::FastTransformation);
}

void ImageView::applyZoom(double factor) {
    if (!item_) return;
    fit_ = false;
    const double current = transform().m11();
    const double target = current * factor;
    if (target < 0.02 || target > 64.0) return;
    scale(factor, factor);
    emitZoom();
}

void ImageView::emitZoom() {
    emit zoomChanged(transform().m11() * 100.0);
}

void ImageView::wheelEvent(QWheelEvent* e) {
    if (!item_) {
        QGraphicsView::wheelEvent(e);
        return;
    }
    const double factor = e->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
    applyZoom(factor);
    e->accept();
}

void ImageView::mouseMoveEvent(QMouseEvent* e) {
    if (item_) {
        const QPointF p = mapToScene(e->position().toPoint());
        const int x = (int)std::floor(p.x());
        const int y = (int)std::floor(p.y());
        if (x >= 0 && y >= 0 && x < image_.width() && y < image_.height()) {
            const QColor c = image_.pixelColor(x, y);
            emit pixelInfo(x, y, c.blue(), c.green(), c.red(), true);
        }
        else {
            emit pixelInfo(0, 0, 0, 0, 0, false);
        }
    }
    QGraphicsView::mouseMoveEvent(e);
}

void ImageView::mouseDoubleClickEvent(QMouseEvent* e) {
    if (fit_) actualSize();
    else fitToWindow();
    QGraphicsView::mouseDoubleClickEvent(e);
}

void ImageView::resizeEvent(QResizeEvent* e) {
    QGraphicsView::resizeEvent(e);
    if (fit_ && item_) fitInView(item_, Qt::KeepAspectRatio);
}

void ImageView::drawForeground(QPainter* painter, const QRectF& rect) {
    QGraphicsView::drawForeground(painter, rect);
    if (item_) return;
    painter->save();
    painter->setPen(QColor(150, 150, 150));
    QFont f = painter->font();
    f.setPointSize(13);
    painter->setFont(f);
    painter->drawText(sceneRect(), Qt::AlignCenter, placeholder_);
    painter->restore();
}
