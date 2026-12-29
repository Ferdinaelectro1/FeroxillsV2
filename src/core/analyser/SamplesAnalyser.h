//
// Created by ferdinand on 14/02/2026.
//

#ifndef FEROXILLS_SIGNALANALYSER_H
#define FEROXILLS_SIGNALANALYSER_H

#include <QVector>
#include <optional>

/// Measurements and scale helpers on a window of samples. Stateless: every function is static.
class SamplesAnalyser {
public:
    SamplesAnalyser() = delete;
    [[nodiscard]] static std::optional<unsigned long> getFirstRisingPos(const QVector<double>& buffer,double trigger = 0.0) ;
    [[nodiscard]] static std::optional<double> getPeriod(const QVector<double>& samples, double sampleRate);
    [[nodiscard]] static  std::pair<double,double> getMinMaxVoltage(const QVector<double>& samples);
    [[nodiscard]] static float getVerticalAdaptedScale(float calculatedScale);
    [[nodiscard]] static float getHorizontalAdaptedScale(float calculatedScale,float& currentScale);
};


#endif //FEROXILLS_SIGNALANALYSER_H