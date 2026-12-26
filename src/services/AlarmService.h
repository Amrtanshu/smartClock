#pragma once

#include "../models/AlarmModel.h"
#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QTimeZone>
#include <QTimer>
#include <QVariantMap>
#include <functional>
#include <optional>

class AlarmRepository;
class BuzzerController;

class AlarmService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel * alarms READ alarms CONSTANT)
    Q_PROPERTY(bool ringing READ ringing NOTIFY ringingChanged)
    Q_PROPERTY(QString nextAlarm READ nextAlarm NOTIFY nextAlarmChanged)
    Q_PROPERTY(QVariantMap wakeupSettings READ wakeupSettings NOTIFY wakeupChanged)
    Q_PROPERTY(QString wakeupTime READ wakeupTime NOTIFY wakeupChanged)
    Q_PROPERTY(QString ringingTitle READ ringingTitle NOTIFY ringingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    using WallClock = std::function<QDateTime()>;
    using MonotonicClock = std::function<qint64()>;
    AlarmService(AlarmRepository &repo, BuzzerController &buzzer, WallClock wall = {},
                 MonotonicClock monotonic = {}, QTimeZone zone = {});
    ~AlarmService() override;
    using WakeupSource = std::function<QMap<QString, qint64>(const QString &, const QString &)>;
    void start(WakeupSource source = {});
    void refreshWakeups();
    QVariantMap wakeupSettings() const;
    QString wakeupTime() const { return wakeupTime_; }
    QString ringingTitle() const;
    Q_INVOKABLE bool configureWakeup(bool enabled, const QString &calendarId, const QString &title);

    QAbstractItemModel *alarms() { return &model_; }
    bool ringing() const { return active_.has_value(); }
    QString nextAlarm() const { return nextAlarm_; }
    QString error() const { return error_; }

    Q_INVOKABLE QVariantMap editorValues(qint64 id) const;
    Q_INVOKABLE bool save(qint64 id, int hour, int minute, bool pm, int weekdays);
    Q_INVOKABLE bool remove(qint64 id);
    Q_INVOKABLE bool setEnabled(qint64 id, bool enabled);
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void snooze();

signals:
    void ringingChanged();
    void wakeupChanged();
    void nextAlarmChanged();
    void errorChanged();

private slots:
    void evaluate();

private:
    QDateTime wallNow() const;
    qint64 monotonicNow() const;
    QTimeZone zone() const;
    const Alarm *find(qint64 id) const;
    QDate nextOneTime(int minuteOfDay, const QDateTime &now) const;
    bool reload();
    bool finishWrite(bool ok);
    void setError(const QString &text);
    void publishNext(const QDateTime &now, qint64 monotonic);
    void startRinging(const AlarmOccurrence &occurrence, qint64 remaining, qint64 monotonic);
    void clearRinging();
    void collectRegular(const QDateTime &now);
    bool duplicatesManual(const AlarmOccurrence &occurrence) const;
    bool syncPending(const QDateTime &now, qint64 monotonic);

    AlarmRepository &repo_;
    BuzzerController &buzzer_;
    WallClock wall_;
    MonotonicClock monotonic_;
    QTimeZone zone_;
    QElapsedTimer elapsed_;
    QTimer timer_;
    AlarmModel model_;
    AlarmSnapshot state_;
    QHash<qint64, qint64> snoozeMonotonic_;
    std::optional<AlarmOccurrence> active_;
    qint64 ringLimit_ = 0;
    WakeupSource wakeupSource_;
    WakeupSettings wakeup_;
    QString wakeupTime_;
    QString nextAlarm_;
    QString error_;
    bool ready_ = false;
};
