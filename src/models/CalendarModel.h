#pragma once

#include "Types.h"

#include <QAbstractListModel>

class CalendarModel : public QAbstractListModel {
    Q_OBJECT

public:
    explicit CalendarModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setNow(const QDateTime &now);
    void setEvents(CalendarEvents events);

private:
    enum { TitleRole = Qt::UserRole + 1, TimeRole, CalendarRole, StateRole, AllDayRole, SectionRole };
    CalendarEvents events_;
    QDateTime now_ = QDateTime::currentDateTimeUtc();
};
