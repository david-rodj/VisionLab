#include "app/LiveWorker.h"
#include "app/FrameUtils.h"
#include "processing/Pipeline.h"

void LiveWorker::process(QImage frame, int tab, int op, QVector<double> params, QVector<double> extra) {
    const cv::Mat src = qImageToMat(frame);
    if (src.empty()) {
        emit finished(QImage(), QStringLiteral("Frame vacío."));
        return;
    }
    proc::Request req;
    req.tab = tab;
    req.op = op;
    req.params.assign(params.begin(), params.end());
    req.extra.assign(extra.begin(), extra.end());
    proc::PipelineResult res;
    try {
        res = proc::compute(src, req);
    }
    catch (const cv::Exception& e) {
        emit finished(QImage(), QString::fromStdString(e.what()));
        return;
    }
    emit finished(matToQImage(res.img), QString::fromStdString(res.text));
}
