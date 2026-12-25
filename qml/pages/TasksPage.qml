import QtQuick 2.15
import ".." as Chloe
import "../components"

Item {
    id: root
    objectName: "tasksPage"
    signal closeRequested()

    component ScreenText: Text {
        color: Chloe.Theme.foreground
        font.family: Chloe.Theme.thin
        font.weight: Font.Thin
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }

    ListView {
        id: navigation
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: footer.top
        width: Math.round(root.width * 0.27)
        clip: true
        model: taskService.lists

        delegate: Rectangle {
            id: listRow
            width: navigation.width
            height: 58
            color: taskService.selectedListId === listId ? Chloe.Theme.pressed : "transparent"

            ScreenText {
                anchors.left: parent.left
                anchors.leftMargin: 12
                anchors.right: count.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 25
                text: listTitle
            }

            ScreenText {
                id: count
                anchors.right: parent.right
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 22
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
        anchors.top: parent.top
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
        anchors.top: parent.top
        anchors.topMargin: 8

        ScreenText {
            width: parent.width
            font.pixelSize: 34
            text: taskService.selectedListTitle || "Tasks"
        }

        ScreenText {
            width: parent.width
            font.pixelSize: 21
            text: taskService.status + " · " + taskService.pendingCount + " pending"
        }

        ScreenText {
            width: parent.width
            visible: text.length > 0
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            font.pixelSize: 20
            text: taskService.error
        }

        ScreenText {
            width: parent.width
            visible: text.length > 0
            font.pixelSize: 21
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
                fontPixelSize: 22
                onClicked: taskService.resolveConflict(false)
            }

            ChloeButton {
                width: parent.width / 2
                height: parent.height
                text: "Keep mine"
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

        delegate: TaskItem {
            width: taskRows.width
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
        width: parent.width
        height: 62

        ChloeButton {
            width: parent.width / 4
            height: parent.height
            text: "Close"
            onClicked: {
                if (taskService.save())
                    root.closeRequested()
            }
        }
        ChloeButton {
            width: parent.width / 4
            height: parent.height
            text: "Save"
            onClicked: taskService.save()
        }
        ChloeButton {
            width: parent.width / 4
            height: parent.height
            text: "Refresh"
            onClicked: taskService.refresh()
        }
        ChloeButton {
            width: parent.width / 4
            height: parent.height
            text: "Undo"
            visible: taskService.undoAvailable
            onClicked: taskService.undoDeletion()
        }
    }
}
