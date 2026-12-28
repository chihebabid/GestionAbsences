import QtQuick
import QtQuick.Controls

import QtQuick.Controls.Material
import com.enhancetech.absences
TextField {
    placeholderTextColor: Theme.textFaint
    font.pixelSize: 14
    leftPadding: 12
    rightPadding: 12
    topPadding: 9
    bottomPadding: 9
    background: Rectangle {
        color: Theme.surface
        radius: 5
        border.color: parent.enabled ? Theme.accent : Theme.border
        border.width: parent.activeFocus ? 3 : 2
    }
}



