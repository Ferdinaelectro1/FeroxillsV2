//
// Created by ferdinand on 12/10/26.
//

#ifndef FEROXILLS_TRIGGERCONFIG_H
#define FEROXILLS_TRIGGERCONFIG_H

#include <optional>

enum class TriggerType {
    CONTINUOUS_TRIGGER = 0,
    SINGLE_SHOOT_TRIGGER = 1
};

/// Everything a trigger needs to know. Pure data, owned by whoever creates the mode.
struct TriggerConfig {
    TriggerType type = TriggerType::CONTINUOUS_TRIGGER;
    std::optional<double> level;   // volts; no level means the trigger is not set up yet
};

#endif //FEROXILLS_TRIGGERCONFIG_H