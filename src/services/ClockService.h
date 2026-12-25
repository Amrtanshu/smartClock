#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>

class ClockService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString time READ time NOTIFY changed)
    Q_PROPERTY(QString period READ period NOTIFY changed)
    Q_PROPERTY(QString date READ date NOTIFY changed)

public:
    explicit ClockService(QObject *parent = nullptr);
    QString time() const;
    QString period() const;
    QString date() const;

signals:
    void changed();

private:
    void update();

    QDateTime now_;
    QTimer timer_;
};
