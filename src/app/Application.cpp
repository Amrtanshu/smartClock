#include "Application.h"

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlContext>
#include <QtQml>
#include <utility>
#include <QStandardPaths>
#include <QUrl>

Application::Application(int &argc, char **argv)
    : app_(argc, argv)
{
    app_.setApplicationName(QStringLiteral("Chloe"));
}

int Application::run()
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Chloe desk clock"));
    parser.addHelpOption();
    const QCommandLineOption fullscreen(QStringLiteral("fullscreen"),
                                       QStringLiteral("Use the entire display."));
    const QCommandLineOption mockCalendar(QStringLiteral("mock-calendar"),
                                         QStringLiteral("Use local sample events."));
    const QCommandLineOption gpioBuzzer(QStringLiteral("gpio-buzzer"),
                                      QStringLiteral("Use BCM GPIO 17 on the specified Raspberry Pi SoC chip."),
                                      QStringLiteral("gpiochip"));
    parser.addOption(gpioBuzzer);
    parser.addOption(fullscreen);
    parser.addOption(mockCalendar);
    parser.process(app_);

    const auto configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/chloe");
    const bool demo = parser.isSet(mockCalendar);
    QString calendarId;
    if (!demo) {
        QFile config(configDir + QStringLiteral("/calendar.json"));
        if (config.open(QIODevice::ReadOnly)) {
            const auto document = QJsonDocument::fromJson(config.read(65536));
            calendarId = document.object().value(QStringLiteral("calendar_id")).toString().trimmed();
        }
    }

    auth_ = std::make_unique<GoogleAuth>(network_, configDir);
    calendarClient_ = std::make_unique<GoogleCalendarClient>(network_, *auth_);
    QObject::connect(auth_.get(), &GoogleAuth::persistenceFailed, &app_, [] {
        qWarning("Google token refreshed but could not be saved. Check the private Chloe config directory.");
    });

    settings_ = std::make_unique<SettingsService>(configDir + QStringLiteral("/pomodoro.json"));
    std::unique_ptr<BuzzerOutput> output;
    if (parser.isSet(gpioBuzzer)) {
        output = BuzzerController::gpioOutput(parser.value(gpioBuzzer));
        if (!output)
            qWarning("GPIO buzzer unavailable. Using simulated output.");
    }
    if (!output)
        output = BuzzerController::simulatedOutput();
    buzzer_ = std::make_unique<BuzzerController>(std::move(output));
    pomodoro_ = std::make_unique<PomodoroService>(*settings_, *buzzer_);

    qmlRegisterUncreatableType<PomodoroService>("Chloe.Services", 1, 0, "PomodoroService",
                                               QStringLiteral("Owned by Chloe"));
    tasksClient_ = std::make_unique<GoogleTasksClient>(network_, *auth_);
    taskService_ = std::make_unique<TaskService>(taskRepository_, *tasksClient_);
    alarmService_ = std::make_unique<AlarmService>(alarmRepository_, *buzzer_);
    eventNotifications_ = std::make_unique<EventNotifications>(*buzzer_, *alarmService_);
    auto *context = engine_.rootContext();
    context->setContextProperty(QStringLiteral("eventNotifications"), eventNotifications_.get());
    context->setContextProperty(QStringLiteral("alarmService"), alarmService_.get());
    context->setContextProperty(QStringLiteral("taskService"), taskService_.get());
    context->setContextProperty(QStringLiteral("settingsService"), settings_.get());
    context->setContextProperty(QStringLiteral("pomodoroService"), pomodoro_.get());
    context->setContextProperty(QStringLiteral("clockService"), &clock_);
    context->setContextProperty(QStringLiteral("calendarService"), &calendar_);
    context->setContextProperty(QStringLiteral("startFullscreen"),
                                parser.isSet(fullscreen) || app_.platformName() == QStringLiteral("eglfs"));

    engine_.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine_.rootObjects().isEmpty())
        return 1;

    CalendarStore *store = nullptr;
    {
        const auto dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!dataDir.isEmpty() && QDir().mkpath(dataDir) &&
            QFile::setPermissions(dataDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                           QFileDevice::ExeOwner) &&
            database_.open(dataDir + QStringLiteral("/chloe.sqlite3")))
            store = &calendarStore_;
    }
    calendar_.start(*calendarClient_, store, calendarId, demo);
    alarmService_->start([this](const QString &id, const QString &title) {
        return calendar_.wakeupEvents(id, title);
    });
    QObject::connect(&calendar_, &CalendarService::cachedEventsChanged,
                     alarmService_.get(), &AlarmService::refreshWakeups);
    eventNotifications_->start(calendar_, demo ? nullptr : store);
    taskService_->start();
    return app_.exec();
}
