//
// Created by ferdinand on 31/03/2026.
//

#include "FViewModel.h"
#include "src/core/FConstantes.h"
#include "src/core/FSettings.h"
#include <QDebug>

FViewModel::FViewModel(QObject *parent) : QObject(parent), _verticalScale(FSettings::instance()->getCh1VoltDiv())
{
    connect(FSettings::instance(),&FSettings::onCh1VoltDivChanged,this,[this]() {
        _verticalScale = FSettings::instance()->getCh1VoltDiv();
    });
}

QVector<QPointF> FViewModel::displayValues() const {
    return _displayValues;
}


void FViewModel::setWindow(const QVector<double> &window, const qsizetype viewStart, const qsizetype screenSamples) {
    // Not enough points to draw a line: unknown time base or an extreme zoom.
    // Keep showing the previous frame.
    if (screenSamples < 2) return;
    if (viewStart < 0 || viewStart + screenSamples > window.size()) {
        qWarning() << "The requested screen" << viewStart << "+" << screenSamples
                   << "does not fit in a window of" << window.size() << "samples";
        return;
    }

    const double yRange = _verticalScale * Feroxills::Constants::VERTICAL_DIVISIONS / 2;
    _displayValues.clear();
    _displayValues.reserve(screenSamples);
    for (qsizetype i = 0; i < screenSamples; ++i) {
        const double x = static_cast<double>(i) / static_cast<double>(screenSamples - 1);
        const double y = window[viewStart + i] / yRange;
        _displayValues.append(QPointF(x, y));
    }
    emit displayValuesChanged();
}