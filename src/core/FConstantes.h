//
// Created by ferdinand on 15/03/2026.
//

#ifndef FEROXILLS_FCONSTANTES_H
#define FEROXILLS_FCONSTANTES_H

#include <cstddef>

static float getAdaptedScale(float value);

namespace Feroxills::Constants {
    static constexpr unsigned int HORIZONTAL_DIVISIONS = 10;
    static constexpr unsigned int VERTICAL_DIVISIONS = 8;
    static constexpr float VERTICAL_SCALES[] = {
        0.01f,0.02f,0.05f,
        0.1f,0.2f,0.5f,
        1.0f,2.0f,5.0f,
        10.0f,20.0f,50.0f
    };
    static constexpr float HORIZONTAL_SCALES[] = {
        1e-9f, 2e-9f, 5e-9f,
        1e-8f, 2e-8f, 5e-8f,
        1e-7f, 2e-7f, 5e-7f,
        1e-6f, 2e-6f, 5e-6f,
        1e-5f, 2e-5f, 5e-5f,
        1e-4f, 2e-4f, 5e-4f,
        1e-3f, 2e-3f, 5e-3f,
        1e-2f, 2e-2f, 5e-2f,
        1e-1f, 2e-1f, 5e-1f,
        1.0f,  2.0f,  5.0f
    };
    static constexpr std::size_t HORIZONTAL_SCALES_SIZE = 30;
    static constexpr unsigned long SAMPLING_FREQUENCY = 44100;
    static constexpr double SAMPLING_PERIOD = 1.0 / SAMPLING_FREQUENCY;
    static constexpr unsigned int NUMBER_OF_PERIOD_PRINT_IN_AUTO = 2;
    static constexpr double SCALE_HYSTERESIS = 0.2; // 20%
    static constexpr  unsigned long RING_BUFFER_SIZE = 20000;
    static constexpr unsigned long MAX_WINDOWS_SIZE = 7000; //Maximum number of points contained within a window
    static constexpr unsigned long MIN_WIDOWS_SIZE = 4; //Minimum number of points contained within a window
    static  const double MAX_HORIZONTAL_SCALE = getAdaptedScale((SAMPLING_PERIOD * MAX_WINDOWS_SIZE) / HORIZONTAL_DIVISIONS); //Maximum selected scale
    static  const double MIN_HORIZONTAL_SCALE = getAdaptedScale((SAMPLING_PERIOD * MIN_WIDOWS_SIZE) / HORIZONTAL_DIVISIONS);//Minimum selected scale
}

/**
 * Returns the largest scale in the array that is <= value.
 * If value is smaller than the smallest scale, returns the smallest one.
 * If value is larger than the largest scale, returns the largest one.
 */
static float getAdaptedScale(const float value)
{
    // Edge case: value too small -> use the smallest available scale
    if (value <= Feroxills::Constants::HORIZONTAL_SCALES[0])
        return Feroxills::Constants::HORIZONTAL_SCALES[0];
    // Edge case: value too large -> use the largest available scale
    if (value >= Feroxills::Constants::HORIZONTAL_SCALES[Feroxills::Constants::HORIZONTAL_SCALES_SIZE - 1])
        return Feroxills::Constants::HORIZONTAL_SCALES[Feroxills::Constants::HORIZONTAL_SCALES_SIZE - 1];
    // Find the largest scale <= value
    float result = Feroxills::Constants::HORIZONTAL_SCALES[0];
    for (size_t i = 0; i < Feroxills::Constants::HORIZONTAL_SCALES_SIZE; ++i)
    {
        if (Feroxills::Constants::HORIZONTAL_SCALES[i] <= value)
            result = Feroxills::Constants::HORIZONTAL_SCALES[i];
        else
            break; // array is sorted ascending, we can stop once we go past value
    }
    return result;
}

#endif //FEROXILLS_FCONSTANTES_H