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

    WindowAgent {
        id: agent
    }

    header: Rectangle {
        id: titleBar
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
        if (agent.setup(window)) {
            agent.titleBar = titleBar
            agent.setSystemButton(WindowAgent.Minimize, minimizeButton)
            agent.setSystemButton(WindowAgent.Maximize, maximizeButton)
            agent.setSystemButton(WindowAgent.Close, closeButton)
            agent.setHitTestVisible(settingsButton, true)
        }
        window.visible = true
    }
}
