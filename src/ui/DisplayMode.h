//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_DISPLAYMODE_H
#define FEROXILLS_DISPLAYMODE_H

#include <qobject.h>
#include <optional>
#include "../core/FBuffer.h"
#include "../core/FConstantes.h"
#include "../core/ScaleSuggestion.h"

class FDisplayMode : public QObject {
    Q_OBJECT
    public:
      ~FDisplayMode() override = default;
    virtual std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double,Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) = 0;

    enum DisplayMode {
        AUTO,
        CONTINU,
        TRIGGER,
        UNKNOW
    };
    [[nodiscard]] virtual DisplayMode getModeType() const = 0;
    Q_ENUM(DisplayMode)
};

#endif //FEROXILLS_DISPLAYMODE_H