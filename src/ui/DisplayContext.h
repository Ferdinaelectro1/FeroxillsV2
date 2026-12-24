//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_DISPLAYCONTEXT_H
#define FEROXILLS_DISPLAYCONTEXT_H

#include <memory>
#include <optional>
#include <QDebug>
#include <QObject>

#include "DisplayModeEnum.h"
#include "../core/FConstantes.h"
#include "../core/FSettings.h"
#include "../core/TriggerConfig.h"
#include "../core/display/IDisplayMode.h"
#include "../core/display/Auto.h"
#include "../core/display/Continu.h"
#include "../core/display/Trigger.h"

/// QML-facing adapter around the current display mode: it creates the modes,
/// remembers the trigger configuration and tells QML when to open the trigger popups.
class DisplayContext final : public QObject {
    Q_OBJECT
public:
    explicit DisplayContext(QObject *parent = nullptr,
                            const DisplayModeEnum::Mode initialMode = DisplayModeEnum::CONTINU)
        : QObject(parent), _currentModeId(initialMode) {
        // The trigger type is a persisted user setting. The mode itself never reads it:
        // we read it here and hand it over.
        _triggerConfig.type = static_cast<TriggerType>(FSettings::instance()->getTriggerModeTriggerType());
        connect(FSettings::instance(), &FSettings::onTriggerMode_triggerTypeChanged, this, [this]() {
            _triggerConfig.type = static_cast<TriggerType>(FSettings::instance()->getTriggerModeTriggerType());
            pushTriggerConfig();
        });
        _current_mode = makeMode(initialMode);
    }
    ~DisplayContext() override = default;

    Q_INVOKABLE [[nodiscard]] DisplayModeEnum::Mode getCurrentMode() const {
        return _currentModeId;
    }

    Q_INVOKABLE void setNewMode(const DisplayModeEnum::Mode newMode) {
        auto mode = makeMode(newMode);
        if (!mode) {
            qWarning() << "Assignment of the new mode failed";
            return;
        }
        _current_mode = std::move(mode);
        _currentModeId = newMode;
        if (newMode == DisplayModeEnum::TRIGGER) {
            emit triggerModeActivated();   // QML opens the trigger popups
        }
        qDebug() << "New mode" << newMode;
    }

    /// Called from QML once the user has entered a trigger level.
    Q_INVOKABLE void setTriggerLevel(const double level) {
        _triggerConfig.level = level;
        pushTriggerConfig();
    }

    [[nodiscard]] std::optional<ScaleSuggestion> processDisplaySamples(
        FRingBuf<double, Feroxills::Constants::RING_BUFFER_SIZE> *ringBuf,
        double *window, const size_t window_size) const {
        if (_current_mode) {
            return _current_mode->processDisplaySamples(ringBuf, window, window_size);
        }
        qWarning() << "No processing system found";
        return std::nullopt;
    }

    [[nodiscard]] size_t viewStart(const size_t screenSamples, const size_t windowSize) const {
        return _current_mode ? _current_mode->viewStart(screenSamples, windowSize) : 0;
    }

    /// Drops the state of the current mode (e.g. positions remembered in a buffer that is
    /// no longer shown), without announcing anything to the UI.
    void resetMode() { _current_mode = makeMode(_currentModeId); }

signals:
    void triggerModeActivated();

private:
    [[nodiscard]] std::unique_ptr<IDisplayMode> makeMode(const DisplayModeEnum::Mode id) const {
        switch (id) {
            case DisplayModeEnum::AUTO:    return std::make_unique<AutoMode>();
            case DisplayModeEnum::CONTINU: return std::make_unique<ContinuMode>();
            case DisplayModeEnum::TRIGGER: return std::make_unique<TriggerMode>(_triggerConfig);
            default:                       return nullptr;
        }
    }

    void pushTriggerConfig() {
        if (auto *trigger = dynamic_cast<TriggerMode *>(_current_mode.get())) {
            trigger->setConfig(_triggerConfig);
        }
    }

    DisplayModeEnum::Mode _currentModeId;
    TriggerConfig _triggerConfig;   // survives mode switches: the level is remembered
    std::unique_ptr<IDisplayMode> _current_mode;
};

#endif //FEROXILLS_DISPLAYCONTEXT_H