//
// Created by ferdinand on 13/03/2026.
//

#ifndef FEROXILLS_FSETTINGS_H
#define FEROXILLS_FSETTINGS_H
#include <qobject.h>
#include <QSettings>


class FSettings final : public QObject {
    Q_OBJECT
    Q_PROPERTY(double timeDiv READ getTimeDiv WRITE setTimeDiv NOTIFY onTimeDivChanged)
    Q_PROPERTY(double ch1VoltDiv READ getCh1VoltDiv WRITE setCh1VoltDiv NOTIFY onCh1VoltDivChanged)
    Q_PROPERTY(int triggerModeTriggerType READ getTriggerModeTriggerType WRITE setTriggerModeTriggerType NOTIFY onTriggerMode_triggerTypeChanged)
public:
    static FSettings *instance();
    FSettings(const FSettings &) = delete;
    FSettings &operator=(const FSettings &) = delete;
    FSettings(const FSettings &&) = delete;
    FSettings &operator=(const FSettings &&) = delete;
    [[nodiscard]] double getTimeDiv() const;
    [[nodiscard]] double getCh1VoltDiv() const;
    [[nodiscard]] int getTriggerModeTriggerType() const;
    void setTimeDiv(double timeDiv);
    void setCh1VoltDiv(double ch1VoltDiv);
    void setTriggerModeTriggerType(int triggerMode); // 0 = continuous, 1 = single shot
    void setTimeDivLimits(double min, double max);
    Q_INVOKABLE void incrementCh1VoltDiv();
    Q_INVOKABLE void decrementCh1VoltDiv();
    Q_INVOKABLE void incrementTimeDiv();
    Q_INVOKABLE void decrementTimeDiv();

    signals:
    void onTimeDivChanged();
    void onCh1VoltDivChanged();
    void onTriggerMode_triggerTypeChanged();
    void limit_scale_increment();
    void limit_scale_decrement();
    void unlimit_all_scale();

private:
    FSettings();
    double _timeDiv;
    double _ch1VoltDiv;
    QSettings _localSettings;
    int _triggerMode_triggerType;
    unsigned long _current_vertical_scale_pos = 0;
    unsigned long _current_horizontal_scale_pos = 0;
    void stepCh1VoltDiv(bool decrement);
    void stepTimeDiv(bool decrement);
    double _timeDivMin;
    double _timeDivMax;
    void emitLimitState();
};

#endif //FEROXILLS_FSETTINGS_H