#include "SettingsService.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace {
bool validDurations(int focus, int normalBreak, int extension)
{
    return focus >= 5 && focus <= 90 &&
           normalBreak >= 1 && normalBreak <= 20 &&
           extension >= 5 && extension <= 60;
}
}

SettingsService::SettingsService(const QString &path, QObject *parent)
    : QObject(parent), path_(path)
{
    QFile file(path_);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 4096)
        return;

    const auto fields = QJsonDocument::fromJson(file.read(4096)).object();
    const auto focus = fields.value(QStringLiteral("focus_minutes")).toInt();
    const auto normalBreak = fields.value(QStringLiteral("break_minutes")).toInt();
    const auto extension = fields.value(QStringLiteral("extension_minutes")).toInt();
    if (validDurations(focus, normalBreak, extension)) {
        focusMinutes_ = focus;
        breakMinutes_ = normalBreak;
        extensionMinutes_ = extension;
    }
}

bool SettingsService::savePomodoro(int focus, int normalBreak, int extension)
{
    if (path_.isEmpty() || !validDurations(focus, normalBreak, extension) ||
        !QDir().mkpath(QFileInfo(path_).absolutePath()))
        return false;

    const QJsonObject fields{
        {QStringLiteral("focus_minutes"), focus},
        {QStringLiteral("break_minutes"), normalBreak},
        {QStringLiteral("extension_minutes"), extension}
    };
    const auto bytes = QJsonDocument(fields).toJson();
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
        file.write(bytes) != bytes.size() || !file.commit())
        return false;

    focusMinutes_ = focus;
    breakMinutes_ = normalBreak;
    extensionMinutes_ = extension;
    emit changed();
    return true;
}
