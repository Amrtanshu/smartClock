import QtQuick 2.15
import QtQuick.Controls 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "tasksPage"
    signal closeRequested()

    PageHeader {
        id: header
        width: parent.width
        height: implicitHeight
        title: "Tasks"
        backText: "Close"
        onBackRequested: {
            if (taskService.save())
                root.closeRequested()
        }
    }

    component ScreenText: Text {
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.medium
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }

    ListView {
        id: navigation
        anchors.left: parent.left
        anchors.top: header.bottom
        anchors.bottom: footer.top
        width: Math.round(root.width * 0.27)
        clip: true
        model: taskService.lists
        ScrollBar.vertical: ScrollBar {}

        delegate: Rectangle {
            id: listRow
            width: navigation.width
            height: 58
            color: taskService.selectedListId === listId ? Chloe.Theme.surface : "transparent"

            Rectangle {
                width: 3; height: parent.height - 12
                anchors.verticalCenter: parent.verticalCenter
                color: Chloe.Theme.accent
                visible: taskService.selectedListId === listId
            }

            ScreenText {
                anchors.left: parent.left
                anchors.leftMargin: 12
                anchors.right: count.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 18
                wrapMode: Text.Wrap
                maximumLineCount: 2
                text: listTitle
            }

            ScreenText {
                id: count
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 16
                color: Chloe.Theme.secondaryText
                text: incompleteCount
            }

            MouseArea {
                anchors.fill: parent
                onClicked: {
                    if (taskService.selectedListId !== listId) {
                        taskRows.positionViewAtBeginning()
                        taskService.selectList(listId)
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.left: navigation.right
        anchors.top: header.bottom
        anchors.bottom: footer.top
        width: 1
        color: Chloe.Theme.pressed
    }

    Column {
        id: heading
        anchors.left: navigation.right
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.top: header.bottom
        anchors.topMargin: 8

        ScreenText {
            width: parent.width
            font.pixelSize: 24
            text: taskService.selectedListTitle || "Tasks"
        }

        ScreenText {
            width: parent.width
            font.pixelSize: 16
            text: taskService.status + " · " + taskService.pendingCount + " pending"
        }

        ScreenText {
            width: parent.width
            visible: text.length > 0
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            font.pixelSize: 16
            color: Chloe.Theme.error
            text: taskService.error
        }

        ScreenText {
            width: parent.width
            visible: text.length > 0
            font.pixelSize: 21
            wrapMode: Text.Wrap
            maximumLineCount: 2
            color: Chloe.Theme.warning
            text: taskService.conflict
        }

        Row {
            visible: taskService.conflict.length > 0
            width: parent.width
            height: visible ? 48 : 0

            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Use Google"
                variant: "secondary"
                fontPixelSize: 22
                onClicked: taskService.resolveConflict(false)
            }

            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Keep mine"
                variant: "secondary"
                fontPixelSize: 22
                visible: taskService.canKeepLocal
                onClicked: taskService.resolveConflict(true)
            }
        }
    }

    ListView {
        id: taskRows
        anchors.left: navigation.right
        anchors.leftMargin: 10
        anchors.right: parent.right
        anchors.rightMargin: 10
        anchors.top: heading.bottom
        anchors.topMargin: 4
        anchors.bottom: footer.top
        clip: true
        model: taskService.tasks
        ScrollBar.vertical: ScrollBar {}

        delegate: TaskItem {
            width: taskRows.width - 10
            title: taskTitle
            due: dueText
            completed: isComplete
            depth: taskDepth
            onCompletionRequested: function(value) {
                taskService.setCompleted(taskService.selectedListId, taskId, value)
            }
            onDeletionRequested: taskService.deleteTask(taskService.selectedListId, taskId)
        }
    }

    ScreenText {
        anchors.centerIn: taskRows
        width: taskRows.width
        horizontalAlignment: Text.AlignHCenter
        visible: taskRows.count === 0 && !taskService.busy && !taskService.error
        font.pixelSize: 28
        text: navigation.count === 0 ? "No task lists" : "No tasks"
    }

    Row {
        id: footer
        anchors.bottom: parent.bottom
        height: 58
        spacing: 8
        x: 10
        width: parent.width - 20

        ChloeButton {
            width: (parent.width - 40) / 3
            height: 50
            text: "Save"
            variant: "primary"
            onClicked: taskService.save()
        }
        ChloeButton {
            width: (parent.width - 40) / 3
            height: 50
            text: "Refresh"
            glyph: "refresh"
            variant: "secondary"
            onClicked: taskService.refresh()
        }
        ChloeButton {
            width: (parent.width - 40) / 3
            height: 50
            text: "Undo delete"
            variant: "secondary"
            visible: taskService.undoAvailable
            onClicked: taskService.undoDeletion()
        }
    }
}
