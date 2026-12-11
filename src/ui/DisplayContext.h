//
// Created by ferdinand on 11/02/2026.
//

#ifndef FEROXILLS_DISPLAYCONTEXT_H
#define FEROXILLS_DISPLAYCONTEXT_H

#include <memory>
#include <optional>
#include <QDebug>

#include "DisplayMode.h"
#include "mode/Auto.h"
#include "mode/Continu.h"
#include "mode/Trigger.h"
#include "../core/FConstantes.h"
#include "../core/FSettings.h"
#include "../core/TriggerConfig.h"

class DisplayContext final : public QObject {
    Q_OBJECT
public:
    explicit DisplayContext(QObject *parent = nullptr, std::unique_ptr<FDisplayMode> initMode = nullptr)
        : QObject(parent), _current_mode(std::move(initMode)) {
        // The trigger type is a persisted user setting. The mode itself never reads it:
        // we read it here and hand it over.
        _triggerConfig.type = static_cast<TriggerType>(FSettings::instance()->getTriggerModeTriggerType());
        connect(FSettings::instance(), &FSettings::onTriggerMode_triggerTypeChanged, this, [this]() {
            _triggerConfig.type = static_cast<TriggerType>(FSettings::instance()->getTriggerModeTriggerType());
            pushTriggerConfig();
        });
    }
    ~DisplayContext() override = default;

    void setCurrentMode(std::unique_ptr<FDisplayMode> new_mode) {
        _current_mode = std::move(new_mode);
    }

    Q_INVOKABLE [[nodiscard]] FDisplayMode::DisplayMode getCurrentMode() const {
        qDebug() << "Current mode: " << _current_mode->getModeType();
        return _current_mode->getModeType();
    }

    Q_INVOKABLE void setNewMode(const FDisplayMode::DisplayMode new_mode) {
        switch (new_mode) {
            case FDisplayMode::AUTO:
                setCurrentMode(std::make_unique<AutoMode>());
                break;
            case FDisplayMode::CONTINU:
                setCurrentMode(std::make_unique<ContinuMode>());
                break;
            case FDisplayMode::TRIGGER:
                setCurrentMode(std::make_unique<TriggerMode>(_triggerConfig));
                emit triggerModeActivated();   // QML opens the trigger popups
                break;
            default:
                qWarning() << "Assignment of the new mode failed";
                break;
        }
        qDebug() << "New mode" << new_mode;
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

signals:
    void triggerModeActivated();

private:
    void pushTriggerConfig() {
        if (auto *trigger = dynamic_cast<TriggerMode *>(_current_mode.get())) {
            trigger->setConfig(_triggerConfig);
        }
    }

    std::unique_ptr<FDisplayMode> _current_mode;
    TriggerConfig _triggerConfig;   // survives mode switches: the level is remembered
};

#endif //FEROXILLS_DISPLAYCONTEXT_H