//
// Created by ferdinand on 13/03/2026.
//

#include "FSettings.h"
#include "FConstantes.h"

static ssize_t getScalePos(const double scale, const float *scaleBuffer, const size_t scaleBufferSize) {
    for (int i = 0; i < scaleBufferSize; i++) {
        if (std::abs(scale - scaleBuffer[i]) < 1e-12f) { //this is equivalent to scale == scaleBuffer[i]
            return i;
        }
    }
    return -1;
}

FSettings::FSettings() : _localSettings("feroxills.org","Feroxills") {
    _timeDiv = _localSettings.value("timeDiv",0.001).toDouble();
    _ch1VoltDiv = _localSettings.value("ch1VoltDiv",4).toDouble();
    _triggerMode_triggerType = _localSettings.value("triggerMode_triggerType",0).toInt();
    _timeDivMin = Feroxills::Constants::HORIZONTAL_SCALES[0];
    _timeDivMax = Feroxills::Constants::HORIZONTAL_SCALES[std::size(Feroxills::Constants::HORIZONTAL_SCALES) - 1];
}

FSettings * FSettings::instance() {
    static FSettings instance;
    return &instance;
}

double FSettings::getTimeDiv() const {
    return _timeDiv;
}

double FSettings::getCh1VoltDiv() const {
    return  _ch1VoltDiv;
}

int FSettings::getTriggerModeTriggerType() const {
    return  _triggerMode_triggerType;
}

void FSettings::setTimeDiv(const double timeDiv) {
    const double clamped = std::clamp(timeDiv, _timeDivMin, _timeDivMax);
    if (clamped != _timeDiv) {
        _timeDiv = clamped;
        emit onTimeDivChanged();
        _localSettings.setValue("timeDiv", clamped);   // was: the unclamped value
    }
    emitLimitState();
}

void FSettings::setTimeDivLimits(const double min, const double max) {
    if (!(min <= max)) {   // also rejects NaN
        qWarning() << "FSettings::setTimeDivLimits: invalid range" << min << max;
        return;
    }
    if (min == _timeDivMin && max == _timeDivMax) return;
    _timeDivMin = min;
    _timeDivMax = max;
    setTimeDiv(_timeDiv);   // re-clamp the current value into the new range
}

void FSettings::emitLimitState() {
    if (_timeDiv <= _timeDivMin)      emit limit_scale_decrement();
    else if (_timeDiv >= _timeDivMax) emit limit_scale_increment();
    else                              emit unlimit_all_scale();
}

void FSettings::setCh1VoltDiv(const double ch1VoltDiv) {
    if (ch1VoltDiv != _ch1VoltDiv) {
        _ch1VoltDiv = ch1VoltDiv;
        emit onCh1VoltDivChanged();
        _localSettings.setValue("ch1VoltDiv",ch1VoltDiv);
    }
}

void FSettings::setTriggerModeTriggerType(const int triggerMode) {
    if (_triggerMode_triggerType != triggerMode) {
        _triggerMode_triggerType = triggerMode;
        qDebug() << "Fsettings::setTriggerModeTriggerType" << triggerMode;
        _localSettings.setValue("triggerMode_triggerType",triggerMode);
        emit onTriggerMode_triggerTypeChanged();
    }
}

void FSettings::stepCh1VoltDiv(const bool decrement) {
    constexpr auto totalScaleSize = std::size(Feroxills::Constants::VERTICAL_SCALES);
    const ssize_t posFound = getScalePos(getCh1VoltDiv(),Feroxills::Constants::VERTICAL_SCALES,totalScaleSize);
    if (posFound != -1) {
        _current_vertical_scale_pos = posFound;
    }
    if (decrement) {
        if (_current_vertical_scale_pos > 0)
           _current_vertical_scale_pos--;
    }
    else {
        if (_current_vertical_scale_pos < totalScaleSize - 1)
          _current_vertical_scale_pos++;
    }
    setCh1VoltDiv(Feroxills::Constants::VERTICAL_SCALES[_current_vertical_scale_pos]);
    //qDebug() << "Pos : "<<_current_vertical_scale_pos<<" Value = "<<Feroxills::Constants::VERTICAL_SCALES[_current_vertical_scale_pos];
}

void FSettings::stepTimeDiv(const bool decrement) {
    constexpr auto totalScaleSize = std::size(Feroxills::Constants::HORIZONTAL_SCALES);
    const ssize_t posFound = getScalePos(getTimeDiv(),Feroxills::Constants::HORIZONTAL_SCALES,totalScaleSize);
    if (posFound != -1) {
        _current_horizontal_scale_pos = posFound;
    }
    if (decrement) {
        if (_current_horizontal_scale_pos > 0)
            _current_horizontal_scale_pos--;
    }
    else {
        if (_current_horizontal_scale_pos < totalScaleSize - 1)
            _current_horizontal_scale_pos++;
    }
    setTimeDiv(Feroxills::Constants::HORIZONTAL_SCALES[_current_horizontal_scale_pos]);
}

void FSettings::decrementCh1VoltDiv() {
   stepCh1VoltDiv(true);
}

void FSettings::incrementCh1VoltDiv() {
    stepCh1VoltDiv(false);
}

void FSettings::incrementTimeDiv() {
    stepTimeDiv(false);
}

void FSettings::decrementTimeDiv() {
    stepTimeDiv(true);
}
//Temporaire
