//
// Created by ferdinand on 11/02/2026.
//

#include "Continu.h"

std::optional<ScaleSuggestion> ContinuMode::processDisplaySamples(FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf, double *window,const size_t window_size) {
    ringBuf->advanceRead(5); // advance by 5 elements
    ringBuf->getWindow(window,window_size); // copy the new display_win_size data from the ring buffer to the display buffer
    return std::nullopt;
}
