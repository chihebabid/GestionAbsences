import QtQuick
import "qrc:/qml/."

// Heure ou durée en minutes, par pas de 15, affichée au format hh:mm
MySpinBox {
    readonly property string timeText: textFromValue(value)
    stepSize: 15
    textFromValue: function (value, locale) {
        let h = Math.floor(value / 60)
        let m = value % 60
        return Qt.formatTime(new Date(0, 0, 0, h, m), "hh:mm")
    }
    valueFromText: function (text, locale) {
        let parts = text.split(":")
        return parseInt(parts[0]) * 60 + parseInt(parts[1])
    }
}
