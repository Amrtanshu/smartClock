#pragma once

#include <QObject>
#include <QString>

class SettingsService : public QObject {
    Q_OBJECT
    Q_PROPERTY(int focusMinutes READ focusMinutes NOTIFY changed)
    Q_PROPERTY(int breakMinutes READ breakMinutes NOTIFY changed)
    Q_PROPERTY(int extensionMinutes READ extensionMinutes NOTIFY changed)

public:
    explicit SettingsService(const QString &path, QObject *parent = nullptr);

    int focusMinutes() const { return focusMinutes_; }
    int breakMinutes() const { return breakMinutes_; }
    int extensionMinutes() const { return extensionMinutes_; }
    Q_INVOKABLE bool savePomodoro(int focus, int normalBreak, int extension);

signals:
    void changed();

private:
    QString path_;
    int focusMinutes_ = 25;
    int breakMinutes_ = 5;
    int extensionMinutes_ = 15;
};
