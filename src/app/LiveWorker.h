#pragma once
// Worker que procesa frames de cámara fuera del hilo de la interfaz.
#include <QImage>
#include <QObject>
#include <QString>
#include <QVector>

class LiveWorker : public QObject {
    Q_OBJECT
public slots:
    // Procesa un frame con la operación indicada. La GUI descarta frames si el
    // worker está ocupado (se cumple "drop frames when busy").
    void process(QImage frame, int tab, int op, QVector<double> params, QVector<double> extra);

signals:
    void finished(QImage result, QString text);
};
