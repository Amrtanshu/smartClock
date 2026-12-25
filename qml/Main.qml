import QtQuick 2.15
import QtQuick.Window 2.15
import "pages"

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
    }

    Component {
        id: home
        HomePage { onMenuRequested: page.sourceComponent = menu }
    }

    Component {
        id: menu
        MenuPage {
            onHomeRequested: page.sourceComponent = home
            onPomodoroRequested: page.sourceComponent = pomodoro
            onTasksRequested: {
                taskService.open()
                page.sourceComponent = tasks
            }
            onCalendarRequested: {
                calendarService.today()
                page.sourceComponent = calendar
            }
        }
    }

    Component {
        id: calendar
        CalendarPage { onHomeRequested: page.sourceComponent = home }
    }
    Component {
        id: pomodoro
        PomodoroPage {
            onHomeRequested: page.sourceComponent = home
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
}
