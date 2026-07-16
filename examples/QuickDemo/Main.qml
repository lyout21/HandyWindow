import QtQuick 2.12
import QtQuick.Controls 2.12
import HandyWindow 1.0

ApplicationWindow {
    id: window
    width: 900
    height: 560
    flags: Qt.Window | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint | Qt.WindowCloseButtonHint
    visible: false
    title: "HandyWindow Quick Demo"

    WindowShell {
        id: shell
    }

    header: Rectangle {
        id: captionArea
        height: 42
        color: "#30343b"

        Row {
            anchors.right: parent.right
            height: parent.height

            Button { id: settingsButton; text: "Settings" }
            Button { id: minimizeButton; text: "—"; onClicked: window.showMinimized() }
            Button { id: maximizeButton; text: "□"; onClicked: window.visibility === Window.Maximized ? window.showNormal() : window.showMaximized() }
            Button { id: closeButton; text: "×"; onClicked: window.close() }
        }
    }

    TextField {
        anchors.centerIn: parent
        width: 360
        text: "Interactive Quick item"
    }

    Component.onCompleted: {
        if (shell.attachTo(window)) {
            shell.captionArea = captionArea
            shell.setCaptionButton(WindowShell.Minimize, minimizeButton)
            shell.setCaptionButton(WindowShell.Maximize, maximizeButton)
            shell.setCaptionButton(WindowShell.Close, closeButton)
            shell.setCaptionInteractive(settingsButton, true)
        }
        window.visible = true
    }
}
