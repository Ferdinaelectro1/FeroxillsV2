//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_TRIGGER_H
#define FEROXILLS_TRIGGER_H

#include <vector>
#include "IDisplayMode.h"
#include "../TriggerConfig.h"

class TriggerMode final : public IDisplayMode {
public:
    explicit TriggerMode(const TriggerConfig &config = {});

    std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) override;

    /// Replaces the configuration and re-arms the trigger (a new single shot may fire).
    void setConfig(const TriggerConfig &config);
    [[nodiscard]] const TriggerConfig &config() const { return _config; }

private:
    TriggerConfig _config;
    bool _captured = false;
    std::vector<double> _capturedWindow;
};


#endif //FEROXILLS_TRIGGER_H