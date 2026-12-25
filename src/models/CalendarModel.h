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
    void setEvents(CalendarEvents events);

private:
    enum { TitleRole = Qt::UserRole + 1, TimeRole };
    CalendarEvents events_;
};
