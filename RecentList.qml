import QtQuick
import OpenWave.Fonts 1.0

Item {
    id: recent

    required property var history
    required property var people
    required property real unit
    property bool canCall: false
    property string note: ""
    property int openId: -1
    property real keptPosition: 0
    readonly property var rows: history ? history.rows : []
    signal callRequested(string number)
    signal keypadRequested(string number)
    signal contactRequested(string number)

    function px(value) {
        return value * 2 * unit
    }

    onRowsChanged: {
        const position = keptPosition
        Qt.callLater(() => {
            list.contentY = Math.max(list.originY,
                Math.min(position, list.originY + list.contentHeight - list.height))
        })
    }

    component Label: Text {
        color: "white"
        font.family: Fonts.family
        font.weight: Font.Light
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }

    component Choice: Rectangle {
        id: choice
        property string label: ""
        property bool selected: false
        signal tapped

        width: choiceLabel.implicitWidth + recent.px(32)
        height: recent.px(34)
        radius: height / 2
        color: selected ? "#8c00b7f0" : "#1affffff"
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: choice.tapped()

        Label {
            id: choiceLabel
            anchors.centerIn: parent
            text: choice.label
            font.pixelSize: Math.max(1, Math.round(recent.px(15)))
        }
        MouseArea {
            anchors.fill: parent
            onClicked: choice.tapped()
        }
    }

    component Action: Rectangle {
        id: action
        property string label: ""
        signal tapped

        height: recent.px(46)
        radius: recent.px(12)
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: action.tapped()

        Label {
            anchors.centerIn: parent
            text: action.label
            font.pixelSize: Math.max(1, Math.round(recent.px(16)))
        }
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: "white"
            opacity: actionArea.pressed ? 0.2 : 0
        }
        MouseArea {
            id: actionArea
            anchors.fill: parent
            onClicked: action.tapped()
        }
    }

    Row {
        id: choices
        anchors.top: parent.top
        anchors.topMargin: recent.px(12)
        anchors.left: parent.left
        anchors.leftMargin: recent.px(18)
        spacing: recent.px(8)

        Choice {
            objectName: "allCalls"
            label: qsTr("all")
            selected: recent.history !== null && !recent.history.missedOnly
            onTapped: {
                recent.openId = -1
                recent.keptPosition = 0
                recent.history.missedOnly = false
            }
        }
        Choice {
            objectName: "missedCalls"
            label: qsTr("missed")
            selected: recent.history !== null && recent.history.missedOnly
            onTapped: {
                recent.openId = -1
                recent.keptPosition = 0
                recent.history.missedOnly = true
            }
        }
    }

    ListView {
        id: list
        objectName: "recentList"
        anchors.top: choices.bottom
        anchors.topMargin: recent.px(4)
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: banner.visible ? banner.top : parent.bottom
        anchors.leftMargin: recent.px(18)
        anchors.rightMargin: recent.px(18)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: recent.rows
        onContentYChanged: if (moving) recent.keptPosition = contentY

        delegate: Column {
            id: entry
            required property int index
            required property var modelData
            readonly property bool open: recent.openId === modelData.ids[0]
            readonly property bool missed: modelData.direction === "missed"
            readonly property string person: recent.people.nameOf(modelData.number)
            readonly property string title: person || modelData.title
            readonly property string detail: person ? modelData.title + " • " + modelData.detail : modelData.detail

            width: list.width

            Label {
                visible: entry.index === 0 || !recent.rows[entry.index - 1]
                    || recent.rows[entry.index - 1].day !== entry.modelData.day
                width: parent.width
                topPadding: recent.px(12)
                bottomPadding: recent.px(6)
                text: entry.modelData.day
                color: "#b8ffffff"
                font.pixelSize: Math.max(1, Math.round(recent.px(15)))
            }
            Rectangle {
                width: parent.width
                height: Math.max(1, Math.round(recent.px(1)))
                color: "#33ffffff"
            }
            Item {
                objectName: "recentRow" + entry.index
                width: parent.width
                height: recent.px(62)
                Accessible.role: Accessible.Button
                Accessible.name: entry.title + ", " + entry.detail + ", " + entry.modelData.time
                Accessible.onPressAction: rowArea.toggle()

                Image {
                    id: arrow
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: recent.px(22)
                    height: width
                    sourceSize.width: Math.ceil(width)
                    sourceSize.height: Math.ceil(height)
                    source: "assets/call-" + entry.modelData.direction + ".svg"
                }
                Column {
                    anchors.left: arrow.right
                    anchors.leftMargin: recent.px(12)
                    anchors.right: time.left
                    anchors.rightMargin: recent.px(12)
                    anchors.verticalCenter: parent.verticalCenter

                    Row {
                        width: parent.width
                        spacing: recent.px(5)

                        Label {
                            id: name
                            width: Math.min(implicitWidth,
                                parent.width - (count.visible ? count.implicitWidth + parent.spacing : 0))
                            objectName: "recentName" + entry.index
                            text: entry.title
                            color: entry.missed ? "#ff8275" : "white"
                            font.pixelSize: Math.max(1, Math.round(recent.px(21)))
                        }
                        Label {
                            id: count
                            anchors.baseline: name.baseline
                            visible: entry.modelData.count > 1
                            text: "(" + entry.modelData.count + ")"
                            color: name.color
                            font.pixelSize: Math.max(1, Math.round(recent.px(15)))
                        }
                    }
                    Label {
                        objectName: "recentDetail" + entry.index
                        width: parent.width
                        text: entry.detail
                        color: "#b8ffffff"
                        font.pixelSize: Math.max(1, Math.round(recent.px(13)))
                    }
                }
                Label {
                    id: time
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: entry.modelData.time
                    color: "#b8ffffff"
                    font.pixelSize: Math.max(1, Math.round(recent.px(14)))
                }
                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    function toggle() {
                        recent.keptPosition = list.contentY
                        recent.openId = entry.open ? -1 : entry.modelData.ids[0]
                        if (entry.open)
                            Qt.callLater(() => list.positionViewAtIndex(entry.index, ListView.Contain))
                    }
                    onClicked: toggle()
                }
            }
            Row {
                id: actions
                readonly property bool callable: entry.modelData.number.length > 0
                readonly property real part: (width - leftPadding - 3 * spacing) / 4

                visible: entry.open
                width: parent.width
                leftPadding: recent.px(34)
                bottomPadding: recent.px(12)
                spacing: recent.px(6)

                Action {
                    objectName: "recentCall" + entry.index
                    visible: actions.callable
                    width: actions.part
                    label: qsTr("Call")
                    color: "#0b8a0b"
                    opacity: recent.canCall ? 1 : 0.4
                    onTapped: if (recent.canCall) recent.callRequested(entry.modelData.number)
                }
                Action {
                    objectName: "recentKeypad" + entry.index
                    visible: actions.callable
                    width: actions.part
                    label: qsTr("Keypad")
                    color: "#1affffff"
                    onTapped: recent.keypadRequested(entry.modelData.number)
                }
                Action {
                    objectName: "recentContact" + entry.index
                    visible: actions.callable
                    width: actions.part
                    label: qsTr("Contact")
                    color: "#1affffff"
                    onTapped: recent.contactRequested(entry.modelData.number)
                }
                Action {
                    objectName: "recentDelete" + entry.index
                    width: actions.part
                    label: qsTr("Delete")
                    color: "#bfc42b1c"
                    onTapped: {
                        recent.keptPosition = list.contentY
                        recent.openId = -1
                        recent.history.remove(entry.modelData.ids)
                    }
                }
            }
        }
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - recent.px(80)
        spacing: recent.px(10)
        visible: recent.history !== null && recent.history.loaded && recent.rows.length === 0

        Label {
            objectName: "emptyTitle"
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: !recent.history ? ""
                : recent.history.error ? recent.history.error
                : recent.history.missedOnly ? qsTr("No missed calls") : qsTr("No calls yet")
            font.weight: Font.ExtraLight
            font.pixelSize: Math.max(1, Math.round(recent.px(26)))
        }
        Label {
            width: parent.width
            visible: recent.history !== null && !recent.history.error && !recent.history.missedOnly
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: qsTr("Calls you make and receive are listed here.")
            color: "#b8ffffff"
            font.pixelSize: Math.max(1, Math.round(recent.px(15)))
        }
    }

    Label {
        id: banner
        objectName: "recentNote"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: recent.note.length > 0
        padding: recent.px(12)
        horizontalAlignment: Text.AlignHCenter
        text: recent.note
        color: "#b8ffffff"
        font.pixelSize: Math.max(1, Math.round(recent.px(17)))
    }
}
