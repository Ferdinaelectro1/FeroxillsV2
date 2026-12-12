#ifndef FEROXILLS_IDISPLAYMODE_H
#define FEROXILLS_IDISPLAYMODE_H

#include <cstddef>
#include <optional>
#include "../FBuffer.h"
#include "../FConstantes.h"
#include "../ScaleSuggestion.h"

/**
 * A display mode decides which part of the signal fills the display window.
 *
 * Contract with the view: the screen starts at window[0] and shows the first N
 * samples, where N depends on the time/div. A mode must therefore put the part of
 * the signal it wants to be seen at the beginning of the window.
 */
class IDisplayMode {
public:
    virtual ~IDisplayMode() = default;

    virtual std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, size_t window_size) = 0;
};

#endif //FEROXILLS_IDISPLAYMODE_H