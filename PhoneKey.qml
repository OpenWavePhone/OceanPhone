import QtQuick
import OpenWave.Fonts 1.0

Item {
    id: key

    property string digit: ""
    property string letters: ""
    property string name: digit
    property color fill: "#14ffffff"
    property real unit: 1
    property bool holdable: false
    property bool held: false
    default property alias content: extra.data
    signal tapped
    signal heldDown

    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.onPressAction: key.tapped()

    Rectangle {
        anchors.fill: parent
        radius: 28 * key.unit
        color: key.fill
    }
    Rectangle {
        anchors.fill: parent
        radius: 28 * key.unit
        color: "white"
        opacity: area.pressed ? 0.2 : 0
    }
    Column {
        anchors.centerIn: parent
        visible: key.digit.length > 0
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: key.digit
            color: "white"
            font.family: Fonts.family
            font.weight: Font.Light
            font.pixelSize: Math.max(1, Math.round(Math.min(68 * key.unit, key.height * 0.5)))
            textFormat: Text.PlainText
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: key.letters.length ? key.letters : " "
            color: "#b8ffffff"
            font.family: Fonts.family
            font.weight: Font.Light
            font.letterSpacing: 4 * key.unit
            font.pixelSize: Math.max(1, Math.round(Math.min(22 * key.unit, key.height * 0.17)))
            textFormat: Text.PlainText
        }
    }
    Item {
        id: extra
        anchors.fill: parent
    }
    MouseArea {
        id: area
        anchors.fill: parent
        pressAndHoldInterval: 500
        onPressed: key.held = false
        onPressAndHold: {
            if (key.holdable) {
                key.held = true
                key.heldDown()
            }
        }
        onReleased: {
            if (!key.held && containsMouse)
                key.tapped()
        }
    }
}
