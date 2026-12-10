//
// Created by ferdinand on 12/10/26.
//

#ifndef FEROXILLS_TIMEBASE_H
#define FEROXILLS_TIMEBASE_H

#include <cmath>
#include <cstddef>
#include <iterator>
#include "FConstantes.h"

/**
 * Everything that links "seconds per division" to "number of samples",
 * as a function of the sample rate of the current source.
 */
namespace Feroxills::TimeBase {

    // The scale table is float, so allow a tiny relative error when comparing.
    inline constexpr double kTolerance = 1e-6;

    struct ScaleLimits {
        double min;   // smallest usable time/div, in seconds
        double max;   // largest usable time/div, in seconds
    };

    /// Largest table scale <= value (or the smallest scale if value is below the table).
    inline double floorToScale(const double value) {
        double result = Constants::HORIZONTAL_SCALES[0];
        for (const float scale : Constants::HORIZONTAL_SCALES) {
            if (scale <= value * (1.0 + kTolerance)) result = scale;
            else break;   // the table is sorted ascending
        }
        return result;
    }

    /// Smallest table scale >= value (or the largest scale if value is above the table).
    inline double ceilToScale(const double value) {
        for (const float scale : Constants::HORIZONTAL_SCALES) {
            if (scale >= value * (1.0 - kTolerance)) return scale;
        }
        return Constants::HORIZONTAL_SCALES[std::size(Constants::HORIZONTAL_SCALES) - 1];
    }

    /// Number of samples that fill the whole screen for a given time/div.
    inline std::size_t samplesPerScreen(const double timeDiv, const double sampleRate) {
        const double n = Constants::HORIZONTAL_DIVISIONS * timeDiv * sampleRate;
        return static_cast<std::size_t>(std::llround(n));   // round, do not truncate
    }

    /// Usable time/div range for a source running at sampleRate (Hz).
    /// min: the screen must still show at least MIN_WIDOWS_SIZE samples (round UP).
    /// max: the screen must not need more than MAX_WINDOWS_SIZE samples (round DOWN).
    inline ScaleLimits horizontalScaleLimits(const double sampleRate) {
        if (!(sampleRate > 0.0)) {   // also catches NaN
            return { Constants::HORIZONTAL_SCALES[0],
                     Constants::HORIZONTAL_SCALES[std::size(Constants::HORIZONTAL_SCALES) - 1] };
        }
        const double samplesPerSecondAcrossScreen = Constants::HORIZONTAL_DIVISIONS * sampleRate;
        return {
            ceilToScale (Constants::MIN_WIDOWS_SIZE / samplesPerSecondAcrossScreen),
            floorToScale(Constants::MAX_WINDOWS_SIZE / samplesPerSecondAcrossScreen)
        };
    }
}

#endif //FEROXILLS_TIMEBASE_H