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
#include "core/ChannelHub.h"

class Backend final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double maxVoltage READ getMaxVoltage NOTIFY MaxVoltageChanged)
    Q_PROPERTY(DisplayContext * display_context READ getDisplayContext CONSTANT)
    Q_PROPERTY(bool run READ get_run WRITE setRun NOTIFY runChanged)
    Q_PROPERTY(ProviderSourceController * sourceController READ getProviderSourceController CONSTANT)
    Q_PROPERTY(int displayedChannel READ getDisplayedChannel WRITE setDisplayedChannel NOTIFY displayedChannelChanged)
public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override = default;
    [[nodiscard]] double getMaxVoltage() const;
    void setMaxVoltage(const std::vector<double>& voltageSamples);
    [[nodiscard]] DisplayContext* getDisplayContext() { return &_display_context; }
    [[nodiscard]] bool get_run() const;
    [[nodiscard]] ProviderSourceController *getProviderSourceController() const ;
    [[nodiscard]] int getDisplayedChannel() const { return static_cast<int>(_displayedChannel); }
    void setDisplayedChannel(int channel);
    void setRun(bool run);

    signals:
        void displaySamplesReady(const QVector<double>& window, qsizetype viewStart, qsizetype screenSamples);
        void MaxVoltageChanged();
        void runChanged();
        void suggestVoltPerDiv(float );
        void displayedChannelChanged();

private:
    ProviderSourceController *_source_controller;
    QVector<double> _samples;
    QVector<double> _displaySamples;
    double _maxVoltage;
    QTimer *_timer;
    DisplayContext _display_context;
    bool _run = true;
    SamplesAnalyser _analyser;
    // Next startIndex we expect, per channel. Used to detect lost samples.

    void updateTimeDivLimits(double sampleRate);
    double _limitsSampleRate = 0.0;   // rate the time/div limits were last computed for
    void applyScaleSuggestion(const std::optional<ScaleSuggestion>& suggestion);

    ChannelHub _hub;
    uint32_t _displayedChannel = 0;
    ChannelBuffer::Ring &displayedRing();
    static void setupStages(ProcessingChain &chain, uint32_t channel);

public slots:
    void onTimeOut();
    void dataAvailable(SampleBlockPtr block);

};

#endif //FEROXILLS_BACKEND_H