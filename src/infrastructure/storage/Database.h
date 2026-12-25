#pragma once

#include <QSqlDatabase>
#include <QString>

class Database {
public:
    Database() = default;
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool open(const QString &path);
    bool isOpen() const { return connection_.isOpen(); }
    QSqlDatabase connection() const { return connection_; }

private:
    bool migrate();
    void close();

    QSqlDatabase connection_;
};
