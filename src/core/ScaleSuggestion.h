#ifndef FEROXILLS_SCALESUGGESTION_H
#define FEROXILLS_SCALESUGGESTION_H

#include <optional>

struct ScaleSuggestion {
    std::optional<double> timeDiv;   // seconds per division
    std::optional<double> voltDiv;   // volts per division (CH1)
};

#endif //FEROXILLS_SCALESUGGESTION_H