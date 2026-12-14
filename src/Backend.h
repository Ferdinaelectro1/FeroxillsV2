//
// Created by ferdinand on 08/02/2026.
//

#ifndef FEROXILLS_BACKEND_H
#define FEROXILLS_BACKEND_H

#include "core/FBuffer.h"
#include <QTimer>

#include "ui/DisplayContext.h"
#include "core/analyser/SamplesAnalyser.h"
#include "core/FConstantes.h"
#include  "io/ProviderSourceController.h"
#include "core/processing/ProcessingChain.h"

class Backend final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double maxVoltage READ getMaxVoltage NOTIFY MaxVoltageChanged)
    Q_PROPERTY(DisplayContext * display_context READ getDisplayContext CONSTANT)
    Q_PROPERTY(bool run READ get_run WRITE setRun NOTIFY runChanged)
    Q_PROPERTY(ProviderSourceController * sourceController READ getProviderSourceController CONSTANT)
public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override = default;
    [[nodiscard]] double getMaxVoltage() const;
    void setMaxVoltage(const std::vector<double>& voltageSamples);
    [[nodiscard]] DisplayContext* getDisplayContext() { return &_display_context; }
    [[nodiscard]] bool get_run() const;
    [[nodiscard]] ProviderSourceController *getProviderSourceController() const ;
    void setRun(bool run);

    signals:
        void displaySamplesReady(const QVector<double>& window, qsizetype viewStart, qsizetype screenSamples);
        void MaxVoltageChanged();
        void runChanged();
        void suggestVoltPerDiv(float );

private:
    ProviderSourceController *_source_controller;
    QVector<double> _samples;
    FRingBuf<double,Feroxills::Constants::RING_BUFFER_SIZE> _samplesRingBuf;
    QVector<double> _displaySamples;
    double _maxVoltage;
    QTimer *_timer;
    DisplayContext _display_context;
    bool _run = true;
    SamplesAnalyser _analyser;
    bool checkContinuity(const SampleBlock& block);
    // Next startIndex we expect, per channel. Used to detect lost samples.
    std::unordered_map<uint32_t, uint64_t> _nextExpectedIndex;

    void updateTimeDivLimits(double sampleRate);
    double _limitsSampleRate = 0.0;   // rate the time/div limits were last computed for
    void applyScaleSuggestion(const std::optional<ScaleSuggestion>& suggestion);

    ProcessingChain _chain;

public slots:
    void onTimeOut();
    void dataAvailable(SampleBlockPtr block);

};

#endif //FEROXILLS_BACKEND_H