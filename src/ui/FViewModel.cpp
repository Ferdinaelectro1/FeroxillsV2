//
// Created by ferdinand on 31/03/2026.
//

#include "FViewModel.h"
#include "src/core/FConstantes.h"
#include "src/core/FSettings.h"
#include "src/core/TimeBase.h"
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

void FViewModel::setWindow(const QVector<double> &window, const double sampleRate) {
    // No source has told us its sample rate yet: keep showing the previous frame.
    if (!(sampleRate > 0.0)) return;

    _windows_display.clear();
    _size_of_window_display = static_cast<qsizetype>(Feroxills::TimeBase::samplesPerScreen(FSettings::instance()->getTimeDiv(), sampleRate));
    if (_size_of_window_display < 2) return;   // a line needs at least 2 points (also avoids size-1 == 0 below)
    if (_size_of_window_display > window.size()) {
        qWarning() << "window that want to be display is more than real available window";
        return;
    }
    for (int i = _display_samples_start_index; i < _display_samples_start_index+_size_of_window_display; i++) {
        _windows_display.append(window[i]);
    }
    _displayValues.clear();
    /*
     * Normalise values computing
     */
    for (int i = 0; i < _windows_display.size(); i++) {
        const auto xNormalise = static_cast<double>(i) / (_windows_display.size() - 1);
        const double Yrange = _verticalScale * Feroxills::Constants::VERTICAL_DIVISIONS / 2;
        const auto yNormalise = (_windows_display[i]) / Yrange;
        _displayValues.append(QPointF(xNormalise, yNormalise));
    }
    emit displayValuesChanged();
}






