#pragma once
// Catálogo de operaciones por pestaña: nombres y parámetros de cada una.
#include "app/ParamPanel.h"

namespace catalog {

    const QVector<OperationDef>& filters();
    const QVector<OperationDef>& histograms();
    const QVector<OperationDef>& thresholds();
    const QVector<OperationDef>& morphology();
    const QVector<OperationDef>& segmentation();
    const QVector<OperationDef>& characterization();

    // Operaciones demasiado pesadas para el modo en vivo (se avisa y se omite).
    bool liveSafe(int tab, int op);

}  // namespace catalog
