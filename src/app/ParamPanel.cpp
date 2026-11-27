#include "app/ParamPanel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpacerItem>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {

    double readWidget(QWidget* w, const ParamSpec& spec) {
        switch (spec.kind) {
        case ParamKind::Int:
            if (auto* s = qobject_cast<QSpinBox*>(w)) return s->value();
            break;
        case ParamKind::Double:
            if (auto* s = qobject_cast<QDoubleSpinBox*>(w)) return s->value();
            break;
        case ParamKind::Bool:
            if (auto* c = qobject_cast<QCheckBox*>(w)) return c->isChecked() ? 1.0 : 0.0;
            break;
        case ParamKind::Choice:
            if (auto* c = qobject_cast<QComboBox*>(w)) {
                const int i = c->currentIndex();
                if (i >= 0 && i < spec.choiceValues.size()) return spec.choiceValues[i];
                return (double)i;
            }
            break;
        }
        return 0.0;
    }

}  // namespace

ParamSpec ParamSpec::integer(const QString& label, int mn, int mx, int def, const QString& suffix) {
    ParamSpec s;
    s.label = label;
    s.kind = ParamKind::Int;
    s.min = mn;
    s.max = mx;
    s.def = def;
    s.step = 1.0;
    s.decimals = 0;
    s.suffix = suffix;
    return s;
}

ParamSpec ParamSpec::real(const QString& label, double mn, double mx, double def, double step,
    int decimals, const QString& suffix) {
    ParamSpec s;
    s.label = label;
    s.kind = ParamKind::Double;
    s.min = mn;
    s.max = mx;
    s.def = def;
    s.step = step;
    s.decimals = decimals;
    s.suffix = suffix;
    return s;
}

ParamSpec ParamSpec::boolean(const QString& label, bool def) {
    ParamSpec s;
    s.label = label;
    s.kind = ParamKind::Bool;
    s.def = def ? 1.0 : 0.0;
    return s;
}

ParamSpec ParamSpec::choice(const QString& label, const QStringList& choices, int defIndex,
    const QVector<double>& values) {
    ParamSpec s;
    s.label = label;
    s.kind = ParamKind::Choice;
    s.choices = choices;
    s.choiceValues = values;
    s.def = defIndex;
    return s;
}

ParamPanel::ParamPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    combo_ = new QComboBox;
    stack_ = new QStackedWidget;
    layout->addWidget(combo_);
    layout->addWidget(stack_, 1);
    connect(combo_, &QComboBox::currentIndexChanged, this, [this](int index) {
        stack_->setCurrentIndex(index);
        emit operationChanged(index);
        });
}

void ParamPanel::setOperations(const QVector<OperationDef>& defs) {
    defs_ = defs;
    pages_.clear();
    widgets_.clear();
    combo_->clear();
    while (stack_->count() > 0) {
        QWidget* w = stack_->widget(0);
        stack_->removeWidget(w);
        w->deleteLater();
    }

    for (const auto& def : defs_) {
        auto* page = new QWidget;
        auto* form = new QFormLayout(page);
        form->setContentsMargins(0, 4, 0, 4);
        QVector<QWidget*> rowWidgets;
        for (const auto& spec : def.params) {
            QWidget* w = nullptr;
            switch (spec.kind) {
            case ParamKind::Int: {
                auto* spin = new QSpinBox;
                spin->setRange((int)spec.min, (int)spec.max);
                spin->setValue((int)spec.def);
                if (!spec.suffix.isEmpty()) spin->setSuffix(" " + spec.suffix);
                w = spin;
                form->addRow(spec.label + ":", spin);
                break;
            }
            case ParamKind::Double: {
                auto* spin = new QDoubleSpinBox;
                spin->setRange(spec.min, spec.max);
                spin->setDecimals(std::max(0, spec.decimals));
                spin->setSingleStep(spec.step);
                spin->setValue(spec.def);
                if (!spec.suffix.isEmpty()) spin->setSuffix(" " + spec.suffix);
                w = spin;
                form->addRow(spec.label + ":", spin);
                break;
            }
            case ParamKind::Bool: {
                auto* check = new QCheckBox(spec.label);
                check->setChecked(spec.def != 0.0);
                w = check;
                form->addRow(check);
                break;
            }
            case ParamKind::Choice: {
                auto* box = new QComboBox;
                box->addItems(spec.choices);
                box->setCurrentIndex(std::clamp((int)spec.def, 0, std::max(0, (int)spec.choices.size() - 1)));
                w = box;
                form->addRow(spec.label + ":", box);
                break;
            }
            }
            if (w) rowWidgets.push_back(w);
        }
        form->addItem(new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding));
        pages_.push_back(page);
        widgets_.push_back(rowWidgets);
        stack_->addWidget(page);
        combo_->addItem(def.name);
    }
    if (!defs_.isEmpty()) {
        combo_->setCurrentIndex(0);
        stack_->setCurrentIndex(0);
    }
    setEnabled(!defs_.isEmpty());
}

int ParamPanel::currentOp() const {
    return combo_ ? std::max(0, combo_->currentIndex()) : 0;
}

QString ParamPanel::currentName() const {
    return combo_ ? combo_->currentText() : QString();
}

void ParamPanel::setCurrentOp(int index) {
    if (!combo_ || defs_.isEmpty()) return;
    const int clamped = std::clamp(index, 0, (int)defs_.size() - 1);
    const bool changed = combo_->currentIndex() != clamped;
    {
        const QSignalBlocker block(combo_);
        combo_->setCurrentIndex(clamped);
        stack_->setCurrentIndex(clamped);
    }
    if (changed) emit operationChanged(clamped);
}

double ParamPanel::value(int index) const {
    const int op = currentOp();
    if (op < 0 || op >= widgets_.size()) return 0.0;
    if (index < 0 || index >= widgets_[op].size()) return 0.0;
    return valueOr(index, 0.0);
}

double ParamPanel::valueOr(int index, double fallback) const {
    const int op = currentOp();
    if (op < 0 || op >= widgets_.size()) return fallback;
    if (index < 0 || index >= widgets_[op].size()) return fallback;
    return readWidget(widgets_[op][index], defs_[op].params[index]);
}

bool ParamPanel::flag(int index) const {
    return valueOr(index, 0.0) != 0.0;
}

void ParamPanel::setValue(int index, double value) {
    const int op = currentOp();
    if (op < 0 || op >= widgets_.size()) return;
    if (index < 0 || index >= widgets_[op].size()) return;
    QWidget* w = widgets_[op][index];
    const ParamSpec& spec = defs_[op].params[index];
    switch (spec.kind) {
    case ParamKind::Int:
        if (auto* s = qobject_cast<QSpinBox*>(w)) s->setValue((int)std::lround(value));
        break;
    case ParamKind::Double:
        if (auto* s = qobject_cast<QDoubleSpinBox*>(w)) s->setValue(value);
        break;
    case ParamKind::Bool:
        if (auto* c = qobject_cast<QCheckBox*>(w)) c->setChecked(value != 0.0);
        break;
    case ParamKind::Choice:
        if (auto* c = qobject_cast<QComboBox*>(w)) {
            const int count = spec.choices.isEmpty() ? 1 : (int)spec.choices.size();
            c->setCurrentIndex(std::clamp((int)std::lround(value), 0, count - 1));
        }
        break;
    }
}

QVector<double> ParamPanel::params() const {
    QVector<double> out;
    const int op = currentOp();
    if (op < 0 || op >= defs_.size()) return out;
    out.reserve((int)defs_[op].params.size());
    for (int i = 0; i < (int)defs_[op].params.size(); ++i) out.push_back(valueOr(i, defs_[op].params[i].def));
    return out;
}

void ParamPanel::save(QSettings& settings, const QString& group) const {
    if (defs_.isEmpty()) return;
    settings.beginGroup(group);
    settings.setValue("op", currentOp());
    for (int op = 0; op < (int)defs_.size(); ++op) {
        settings.beginGroup("op" + QString::number(op));
        for (int i = 0; i < (int)defs_[op].params.size() && op < (int)widgets_.size(); ++i) {
            settings.setValue("p" + QString::number(i),
                readWidget(widgets_[op][i], defs_[op].params[i]));
        }
        settings.endGroup();
    }
    settings.endGroup();
}

void ParamPanel::load(QSettings& settings, const QString& group) {
    if (defs_.isEmpty()) return;
    settings.beginGroup(group);
    const int op = settings.value("op", 0).toInt();
    for (int o = 0; o < (int)defs_.size(); ++o) {
        settings.beginGroup("op" + QString::number(o));
        for (int i = 0; i < (int)defs_[o].params.size() && o < (int)widgets_.size(); ++i) {
            if (!settings.contains("p" + QString::number(i))) continue;
            const double v = settings.value("p" + QString::number(i)).toDouble();
            QWidget* w = widgets_[o][i];
            const ParamSpec& spec = defs_[o].params[i];
            switch (spec.kind) {
            case ParamKind::Int:
                if (auto* s = qobject_cast<QSpinBox*>(w)) s->setValue((int)std::lround(v));
                break;
            case ParamKind::Double:
                if (auto* s = qobject_cast<QDoubleSpinBox*>(w)) s->setValue(v);
                break;
            case ParamKind::Bool:
                if (auto* c = qobject_cast<QCheckBox*>(w)) c->setChecked(v != 0.0);
                break;
            case ParamKind::Choice:
                if (auto* c = qobject_cast<QComboBox*>(w)) {
                    int index = (int)std::lround(v);
                    if (!spec.choiceValues.isEmpty()) {
                        index = 0;
                        for (int k = 0; k < (int)spec.choiceValues.size(); ++k) {
                            if (std::abs(spec.choiceValues[k] - v) < 1e-9) {
                                index = k;
                                break;
                            }
                        }
                    }
                    c->setCurrentIndex(std::clamp(index, 0, std::max(0, (int)spec.choices.size() - 1)));
                }
                break;
            }
        }
        settings.endGroup();
    }
    settings.endGroup();
    setCurrentOp(op);
}
