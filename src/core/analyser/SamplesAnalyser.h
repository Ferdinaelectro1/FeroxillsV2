//
// Created by ferdinand on 14/02/2026.
//

#ifndef FEROXILLS_SIGNALANALYSER_H
#define FEROXILLS_SIGNALANALYSER_H

#include <QVector>
#include <optional>

struct SamplesParameter {
    double voltage_max;
    double voltage_min;
    unsigned long periodSamples;
    unsigned long _first_rising_pos;
    unsigned long _second_rising_pos;
    bool isPeriodic;
};

class SamplesAnalyser {
public:
    SamplesAnalyser();
    [[nodiscard]] SamplesParameter getSamplesParameter(const QVector<double>& samplesWindows);
    [[nodiscard]] static std::optional<unsigned long> getFirstRisingPos(const QVector<double>& buffer,double trigger = 0.0) ;
    [[nodiscard]] static std::optional<double> getPeriod(const QVector<double>& samples, double sampleRate);
    [[nodiscard]] static  std::pair<double,double> getMinMaxVoltage(const QVector<double>& samples);
    [[nodiscard]] static float getVerticalAdaptedScale(float calculatedScale);
    [[nodiscard]] static float getHorizontalAdaptedScale(float calculatedScale,float& currentScale);

private:
    //Methodes
    [[nodiscard]] std::pair<double,double> getMinMaxVoltage() const;
    [[nodiscard]] unsigned long getPeriodSamples() const;
    //Attributs
    SamplesParameter _samplesParameter;
    QVector<double> _samplesWindows;
    double _hysteresis;
};


#endif //FEROXILLS_SIGNALANALYSER_H