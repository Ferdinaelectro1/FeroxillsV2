//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_AUTO_H
#define FEROXILLS_AUTO_H

#include "../DisplayMode.h"
#include <QDebug>

class AutoMode final : public  FDisplayMode {
public:
    std::optional<ScaleSuggestion> processDisplaySamples(
      FRingBuf<double,Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
      double *window, size_t window_size) override;
    [[nodiscard]] DisplayMode  getModeType() const  override {
        return AUTO;
    }
private:
    [[nodiscard]] std::optional<ScaleSuggestion> computeAutoScale(const QVector<double>& snapshot, double sampleRate);    bool _scaled = false;
    float _currentHorizontalScale = 0.0;
    bool _holdoffActive = true;
    uint64_t _pushCountAtTrigger = 0;
};


#endif //FEROXILLS_AUTO_H