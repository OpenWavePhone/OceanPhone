import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import OpenWave.Application 1.0
import OpenWave.Fonts 1.0
import OpenWave.Theme 1.0

WRApplicationWindow {
    id: root

    required property var dialNumber
    required property var telephony
    required property var callHistory
    required property var links
    property bool recentShown: false
    property var wallpaperClient: null
    property string notice: ""
    readonly property string typedName: people.nameOf(dialNumber.number)
    readonly property bool wide: width > height
    readonly property real unit: Math.min(width, height) / 768
    readonly property real statusInset: Math.min(70, Math.min(width, height) * 0.1)

    width: 768
    height: 1366
    visible: true
    title: qsTr("Phone")
    color: "#454e53"
    flags: Qt.Window | Qt.FramelessWindowHint
    font.family: Fonts.family

    Component.onCompleted: coverLoader.setSource("AppCover.qml", {"app": root})
    Loader { id: coverLoader }

    function press(key) {
        recentShown = false
        telephony.dismissError()
        dialNumber.press(key)
    }

    function call() {
        if (telephony.inCall)
            telephony.hangUp()
        else
            telephony.dial(dialNumber.number)
    }

    Connections {
        target: Qt.application
        function onStateChanged() {
            if (Qt.application.state === Qt.ApplicationActive)
                root.callHistory.reload()
        }
    }

    Connections {
        target: root.dialNumber
        function onOpened() {
            root.telephony.dismissError()
            root.recentShown = false
        }
    }
    Connections {
        target: root.links
        function onFailed() {
            root.notice = qsTr("The contact could not be opened")
            noticeTimer.restart()
        }
    }
    Timer {
        id: noticeTimer
        interval: 5000
        onTriggered: root.notice = ""
    }

    // The user is asked for the contacts in the list, never while somebody dials.
    People {
        id: people
        readonly property var listed: [...new Set(root.callHistory.rows.map(row => row.number))]
        active: true
        mayAsk: root.recentShown
        numbers: listed.concat(root.dialNumber.number)
    }

    Shortcut { sequence: "Back"; onActivated: root.showMinimized() }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (root.recentShown)
                root.recentShown = false
            else if (root.dialNumber.empty)
                root.showMinimized()
            else
                root.dialNumber.clear()
        }
    }

    Image {
        id: wallpaper
        anchors.fill: parent
        source: root.wallpaperClient ? root.wallpaperClient.source : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        visible: false
    }
    MultiEffect {
        anchors.fill: parent
        source: wallpaper
        visible: wallpaper.status === Image.Ready
        blurEnabled: true
        blurMax: 64
        blur: 1
        autoPaddingEnabled: false
    }
    Rectangle { anchors.fill: parent; color: "#b3454e53" }
    Rectangle { anchors.fill: parent; color: "black"; opacity: 0.35 }

    Item {
        id: content
        anchors.fill: parent
        anchors.topMargin: root.statusInset
        focus: true

        Keys.onPressed: event => {
            if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !root.recentShown)
                root.call()
            else if (event.key === Qt.Key_Backspace && !root.recentShown)
                root.dialNumber.erase()
            else if (/^[0-9*#+]$/.test(event.text))
                root.press(event.text)
            else
                return
            event.accepted = true
        }

        Row {
            id: tabs
            anchors.top: parent.top
            anchors.horizontalCenter: root.recentShown ? parent.horizontalCenter : number.horizontalCenter
            height: 92 * root.unit
            spacing: 72 * root.unit

            Repeater {
                model: [{label: qsTr("recent"), recent: true}, {label: qsTr("keypad"), recent: false}]
                delegate: Item {
                    id: tab
                    required property var modelData
                    readonly property bool current: modelData.recent === root.recentShown
                    objectName: modelData.recent ? "recentTab" : "keypadTab"
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData.label
                    Accessible.onPressAction: root.recentShown = modelData.recent
                    width: tabLabel.implicitWidth + 32 * root.unit
                    height: tabs.height

                    Text {
                        id: tabLabel
                        anchors.centerIn: parent
                        text: tab.modelData.label
                        color: tab.current ? "white" : "#b8ffffff"
                        font.family: Fonts.family
                        font.weight: Font.Light
                        font.pixelSize: Math.max(1, Math.round(44 * root.unit))
                        textFormat: Text.PlainText
                    }
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: Math.max(1, 4 * root.unit)
                        color: WaterRouge.accentColor
                        visible: tab.current
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.recentShown = tab.modelData.recent
                    }
                }
            }
        }

        RecentList {
            anchors.top: tabs.bottom
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width, 768 * root.unit)
            visible: root.recentShown
            history: root.callHistory
            people: people
            unit: root.unit
            canCall: root.telephony.available && !root.telephony.inCall
            note: root.telephony.error || root.notice
            onCallRequested: number => {
                root.telephony.dismissError()
                root.telephony.dial(number)
            }
            onKeypadRequested: number => {
                root.telephony.dismissError()
                root.dialNumber.set(number)
                root.recentShown = false
            }
            onContactRequested: number => root.links.open(people.addressOf(number))
        }

        Item {
            id: number
            visible: !root.recentShown
            anchors.left: parent.left
            anchors.top: tabs.bottom
            anchors.right: root.wide ? keypad.left : parent.right
            anchors.bottom: root.wide ? parent.bottom : keypad.top

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 32 * root.unit
                anchors.rightMargin: 32 * root.unit
                spacing: 8 * root.unit

                Item {
                    width: parent.width
                    height: 120 * root.unit

                    Text {
                        objectName: "numberText"
                        anchors.left: parent.left
                        anchors.right: caret.left
                        anchors.rightMargin: 8 * root.unit
                        anchors.verticalCenter: parent.verticalCenter
                        readonly property int length: root.dialNumber.number.length
                        text: root.dialNumber.display
                        color: "white"
                        font.family: Fonts.family
                        font.weight: Font.ExtraLight
                        font.pixelSize: Math.max(1, Math.round((length > 19 ? 60 : length > 15 ? 76 : 92) * root.unit))
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: Math.max(1, Math.round(36 * root.unit))
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideLeft
                        textFormat: Text.PlainText
                    }
                    Rectangle {
                        id: caret
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(1, 4 * root.unit)
                        height: 80 * root.unit
                        color: WaterRouge.accentColor
                    }
                }
                Text {
                    objectName: "statusText"
                    width: parent.width
                    text: root.typedName && !root.telephony.inCall && !root.telephony.error
                        ? root.typedName + " • " + root.telephony.status : root.telephony.status
                    color: "#b8ffffff"
                    font.family: Fonts.family
                    font.weight: Font.Light
                    font.pixelSize: Math.max(1, Math.round(34 * root.unit))
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
            }
        }

        Item {
            id: keypad
            visible: !root.recentShown
            readonly property real gap: 12 * root.unit
            readonly property real side: 28 * root.unit
            readonly property real room: root.wide ? content.height - 2 * side
                : content.height - tabs.height - 200 * root.unit - side
            readonly property real keyWidth: (width - 2 * gap) / 3
            readonly property real keyHeight: Math.max(1, Math.min(140 * root.unit, (room - 4 * gap) / 5))

            anchors.right: parent.right
            anchors.rightMargin: side
            anchors.bottom: parent.bottom
            anchors.bottomMargin: side
            width: (root.wide ? content.width * 0.5 : content.width) - 2 * side
            height: 5 * keyHeight + 4 * gap

            Grid {
                columns: 3
                spacing: keypad.gap

                Repeater {
                    model: [["1", ""], ["2", "ABC"], ["3", "DEF"], ["4", "GHI"], ["5", "JKL"], ["6", "MNO"],
                        ["7", "PQRS"], ["8", "TUV"], ["9", "WXYZ"], ["*", ""], ["0", "+"], ["#", ""]]
                    delegate: PhoneKey {
                        id: digitKey
                        required property var modelData
                        objectName: "key" + modelData[0]
                        width: keypad.keyWidth
                        height: keypad.keyHeight
                        unit: root.unit
                        digit: modelData[0]
                        letters: modelData[1]
                        holdable: modelData[0] === "0"
                        onTapped: root.press(digitKey.digit)
                        onHeldDown: {
                            root.telephony.dismissError()
                            root.dialNumber.holdZero()
                        }
                    }
                }

                Item {
                    width: keypad.keyWidth
                    height: keypad.keyHeight
                }
                PhoneKey {
                    objectName: "callButton"
                    width: keypad.keyWidth
                    height: keypad.keyHeight
                    unit: root.unit
                    name: root.telephony.inCall ? qsTr("Hang up") : qsTr("Call")
                    fill: root.telephony.inCall ? "#c42b1c" : "#0b8a0b"
                    opacity: root.telephony.inCall || (root.telephony.available && !root.dialNumber.empty) ? 1 : 0.4
                    onTapped: root.call()

                    Image {
                        anchors.centerIn: parent
                        width: Math.min(68 * root.unit, parent.height * 0.5)
                        height: width
                        sourceSize.width: Math.ceil(width)
                        sourceSize.height: Math.ceil(height)
                        source: "assets/handset.svg"
                        rotation: root.telephony.inCall ? 135 : 0
                    }
                }
                PhoneKey {
                    objectName: "eraseButton"
                    width: keypad.keyWidth
                    height: keypad.keyHeight
                    unit: root.unit
                    name: qsTr("Delete")
                    fill: "transparent"
                    holdable: true
                    visible: !root.dialNumber.empty
                    onTapped: root.dialNumber.erase()
                    onHeldDown: root.dialNumber.clear()

                    Image {
                        anchors.centerIn: parent
                        width: Math.min(68 * root.unit, parent.width * 0.5)
                        height: width * 36 / 56
                        sourceSize.width: Math.ceil(width)
                        sourceSize.height: Math.ceil(height)
                        source: "assets/erase.svg"
                    }
                }
            }
        }
    }
}
