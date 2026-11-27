#pragma once
// Panel de parámetros dinámico: cada operación muestra solo sus controles.
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QComboBox;
class QStackedWidget;
class QSettings;

enum class ParamKind { Int, Double, Bool, Choice };

struct ParamSpec {
    QString label;
    ParamKind kind = ParamKind::Int;
    double min = 0.0;
    double max = 100.0;
    double def = 0.0;
    double step = 1.0;
    int decimals = 0;
    QString suffix;
    QStringList choices;
    QVector<double> choiceValues;

    static ParamSpec integer(const QString& label, int mn, int mx, int def, const QString& suffix = {});
    static ParamSpec real(const QString& label, double mn, double mx, double def, double step = 1.0,
        int decimals = 2, const QString& suffix = {});
    static ParamSpec boolean(const QString& label, bool def = false);
    static ParamSpec choice(const QString& label, const QStringList& choices, int defIndex = 0,
        const QVector<double>& values = {});
};

struct OperationDef {
    QString name;
    QVector<ParamSpec> params;
};

class ParamPanel : public QWidget {
    Q_OBJECT
public:
    explicit ParamPanel(QWidget* parent = nullptr);

    void setOperations(const QVector<OperationDef>& defs);
    int currentOp() const;
    QString currentName() const;
    void setCurrentOp(int index);

    QVector<double> params() const;
    double value(int index) const;
    double valueOr(int index, double fallback) const;
    bool flag(int index) const;
    void setValue(int index, double value);

    void save(QSettings& settings, const QString& group) const;
    void load(QSettings& settings, const QString& group);

signals:
    void operationChanged(int index);

private:
    QComboBox* combo_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QVector<OperationDef> defs_;
    QVector<QWidget*> pages_;
    QVector<QVector<QWidget*>> widgets_;
};
