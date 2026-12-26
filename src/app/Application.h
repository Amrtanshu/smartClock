#pragma once

#include "../infrastructure/google/GoogleAuth.h"
#include "../infrastructure/google/GoogleCalendarClient.h"
#include "../infrastructure/google/GoogleTasksClient.h"
#include "../infrastructure/storage/TaskRepository.h"
#include "../services/TaskService.h"
#include "../infrastructure/storage/Database.h"
#include "../infrastructure/hardware/BuzzerController.h"
#include "../services/PomodoroService.h"
#include "../services/SettingsService.h"
#include "../services/CalendarService.h"
#include "../services/ClockService.h"
#include "../services/AlarmService.h"
#include "../services/EventNotifications.h"
#include "../infrastructure/storage/AlarmRepository.h"

#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QQmlApplicationEngine>
#include <memory>

class Application {
public:
    Application(int &argc, char **argv);
    int run();

private:
    // QML goes away first, followed by the services and their dependencies.
    QGuiApplication app_;
    ClockService clock_;
    QNetworkAccessManager network_;
    std::unique_ptr<GoogleAuth> auth_;
    std::unique_ptr<GoogleCalendarClient> calendarClient_;
    Database database_;
    CalendarStore calendarStore_{database_};
    CalendarService calendar_;
    TaskRepository taskRepository_{database_};
    std::unique_ptr<GoogleTasksClient> tasksClient_;
    std::unique_ptr<TaskService> taskService_;
    std::unique_ptr<SettingsService> settings_;
    std::unique_ptr<BuzzerController> buzzer_;
    std::unique_ptr<PomodoroService> pomodoro_;
    AlarmRepository alarmRepository_{database_};
    std::unique_ptr<AlarmService> alarmService_;
    std::unique_ptr<EventNotifications> eventNotifications_;
    QQmlApplicationEngine engine_;
};
