import QtQuick
import QtQuick.Controls

import QtQuick.Controls.Material
import com.enhancetech.absences
Button {
    font.pixelSize: 14
    leftPadding: 12
    rightPadding: 12
    topPadding: 6
    bottomPadding: 6
    implicitHeight: 46

    background: Rectangle {
        id: buttonBackground
        color: parent.hovered && parent.enabled ? Theme.accentFill : Theme.surface

        radius: 5
        border.color: parent.activeFocus && parent.enabled ? Theme.accent : ( parent.enabled ? Theme.accent : Theme.disabled)
        border.width: parent.activeFocus ? 3 : 2

        // Animation pour le clic
        Behavior on color {
            ColorAnimation {
                duration: 200
            }
        }

        // Effet de clic : changement d'échelle
        scale: parent.pressed ? 0.90 : 1.0
        Behavior on scale {
            NumberAnimation {
                duration: 100
            }
        }
    }

    contentItem: Text {
        text: parent.text
        color: parent.hovered && parent.enabled ? Theme.accentText : (parent.enabled ? Theme.accent : Theme.disabled)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font: parent.font
    }
}
