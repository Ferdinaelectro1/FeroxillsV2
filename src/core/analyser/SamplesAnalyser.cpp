//
// Created by ferdinand on 14/02/2026.
//

#include "SamplesAnalyser.h"
#include "../FConstantes.h"

static std::pair<unsigned long, unsigned long> getTwoRisingPos(const QVector<double>& samples) {
    if (samples.empty()) return {0,0};
    unsigned long firstRisingPos = 0;
    unsigned long secondRisingPos = 0;
    for (int i = 0; i < samples.size() - 1; ++i) {
        if (samples[i] < 0 && samples[i+1] > 0) {
            firstRisingPos = i;
            break;
        }
    }
    for (int i = firstRisingPos + 1 ; i < samples.size() - 1; ++i) {
        if (samples[i] < 0 && samples[i+1] > 0) {
            secondRisingPos = i;
            break;
        }
    }
    return {firstRisingPos,secondRisingPos};
}

// Retrieve the position of the first rising edge in a provided buffer
std::optional<unsigned long> SamplesAnalyser::getFirstRisingPos(const QVector<double>& buffer,const double trigger) {
    for (int i = 0; i < buffer.size() - 1; ++i) {
        if (buffer[i] <= trigger && buffer[i+1] > trigger) {
            return  i;
        }
    }
    return std::nullopt;
}

std::optional<double> SamplesAnalyser::getPeriod(const QVector<double>& samples, const double sampleRate) {
    if (!(sampleRate > 0.0)) return std::nullopt;   // no time base, no period in seconds
    const auto [firstRisingPos, secondRisingPos] = getTwoRisingPos(samples);
    if (firstRisingPos == secondRisingPos) return std::nullopt;
    return static_cast<double>(secondRisingPos - firstRisingPos) / sampleRate;
}

std::pair<double, double> SamplesAnalyser::getMinMaxVoltage(const QVector<double> &samples) {
    if (samples.empty()) return  {0.0,0.0};
    double MaxVoltage = samples[0];
    double MinVoltage = samples[0];
    for (const double _sample : samples) {
        if (_sample > MaxVoltage) MaxVoltage = _sample;
        if (_sample < MinVoltage) MinVoltage = _sample;
    }
    return {MinVoltage, MaxVoltage};
}

float SamplesAnalyser::getVerticalAdaptedScale(const float calculatedScale) {
    for (const float scale : Feroxills::Constants::VERTICAL_SCALES) {
        if (calculatedScale <= scale) return scale;
    }
    return calculatedScale;
}

static float getAdaptedScale (const float calculatedScale,float& currentScale) {
    for (const float scale : Feroxills::Constants::HORIZONTAL_SCALES) {
        if (calculatedScale <= scale) {
            currentScale = scale;
            return scale;
        }
    }
    return calculatedScale;
}

float SamplesAnalyser::getHorizontalAdaptedScale(const float calculatedScale,float& currentScale) {
    if (currentScale < std::numeric_limits<float>::epsilon()) {
        return getAdaptedScale(calculatedScale,currentScale);
    }
    /*Check that the calculated scale is not in the hysteresis zone to avoid abrupt variations*/
    if (calculatedScale <= currentScale*(1 + Feroxills::Constants::SCALE_HYSTERESIS) && (calculatedScale >= currentScale*(1 - Feroxills::Constants::SCALE_HYSTERESIS))) {
        return currentScale;
    }
    return getAdaptedScale(calculatedScale,currentScale);
}