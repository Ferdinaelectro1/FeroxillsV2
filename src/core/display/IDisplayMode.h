#ifndef FEROXILLS_IDISPLAYMODE_H
#define FEROXILLS_IDISPLAYMODE_H

#include <cstddef>
#include <optional>
#include "../FBuffer.h"
#include "../FConstantes.h"
#include "../ScaleSuggestion.h"

/**
 * A display mode decides which part of the signal fills the display window.
 * Contract with the view: the screen shows `screenSamples` samples starting at
 * viewStart(). The default is window[0]; a mode that places the interesting part
 * elsewhere (e.g. a trigger centered on the screen) overrides it.
 */
class IDisplayMode {
public:
    virtual ~IDisplayMode() = default;

    virtual std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) = 0;

    /// Index in the window of the screen's left edge, for a screen showing
    /// `screenSamples` samples. By default the screen starts at window[0].
    [[nodiscard]] virtual size_t viewStart(size_t /*screenSamples*/, size_t /*windowSize*/) const {
        return 0;
    }
};

#endif //FEROXILLS_IDISPLAYMODE_H