import QtQuick 2.15
import QtQuick.Window 2.15
import QtQuick.Controls 2.15
import "pages"
import "overlays"

Window {
    id: window
    width: Theme.screenWidth
    height: Theme.screenHeight
    minimumWidth: startFullscreen ? 0 : Theme.screenWidth
    maximumWidth: startFullscreen ? 16777215 : Theme.screenWidth
    minimumHeight: startFullscreen ? 0 : Theme.screenHeight
    maximumHeight: startFullscreen ? 16777215 : Theme.screenHeight
    visible: true
    title: "Chloe"
    color: Theme.background

    Component.onCompleted: {
        if (startFullscreen)
            showFullScreen()
    }

    Loader {
        id: page
        anchors.fill: parent
        sourceComponent: home
        enabled: !alarmService.ringing && !eventNotifications.visible
    }

    Component {
        id: home
        HomePage { onMenuRequested: page.sourceComponent = menu }
    }

    Component {
        id: menu
        MenuPage {
            onHomeRequested: page.sourceComponent = home
            onModuleRequested: function(module) {
                switch (module) {
                case "calendar": page.sourceComponent = calendar; break
                case "pomodoro": page.sourceComponent = pomodoro; break
                case "alarms": page.sourceComponent = alarms; break
                case "tasks":
                    taskService.open()
                    page.sourceComponent = tasks
                    break
                }
            }
        }
    }

    Component {
        id: calendar
        CalendarPage { onHomeRequested: page.sourceComponent = menu }
    }
    Component {
        id: pomodoro
        PomodoroPage {
            onHomeRequested: page.sourceComponent = menu
            onSettingsRequested: page.sourceComponent = pomodoroSettings
        }
    }

    Component {
        id: pomodoroSettings
        SettingsPage { onFinished: page.sourceComponent = pomodoro }
    }
    Component {
        id: tasks
        TasksPage { onCloseRequested: page.sourceComponent = menu }
    }
    Component {
        id: alarms
        AlarmPage { onCloseRequested: page.sourceComponent = menu }
    }

    EventOverlay {
        parent: Overlay.overlay
        anchors.fill: parent
        z: 100
    }

    AlarmOverlay {
        parent: Overlay.overlay
        anchors.fill: parent
        z: 101
    }
}
