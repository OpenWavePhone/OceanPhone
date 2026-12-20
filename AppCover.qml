import OpenWave.Cover 1.0

ApplicationCover {
    required property var app
    readonly property string number: app.dialNumber.display

    window: app
    style: ApplicationCover.List
    accent: "#0b8a0b"
    headline: number || qsTr("Keypad")
    detail: app.telephony.status
}
