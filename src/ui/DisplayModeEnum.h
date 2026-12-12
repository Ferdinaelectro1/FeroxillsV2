//
// Created by ferdinand on 12/12/26.
//

#ifndef FEROXILLS_DISPLAYMODEENUM_H
#define FEROXILLS_DISPLAYMODEENUM_H

#include <QObject>

/// Exposes the display mode identifiers to QML (registered as "FDisplayMode").
/// It only carries the enum: the modes themselves are plain C++ classes in core/display.
class DisplayModeEnum : public QObject {
    Q_OBJECT
public:
    enum Mode { AUTO, CONTINU, TRIGGER, UNKNOW };
    Q_ENUM(Mode)
};

#endif //FEROXILLS_DISPLAYMODEENUM_H