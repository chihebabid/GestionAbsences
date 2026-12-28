import QtQuick
import QtQuick.Controls

import QtQuick.Controls.Material
import com.enhancetech.absences
ComboBox {
    id: control
    font.pixelSize: 14

    // Sélectionner le premier élément dès que la liste se remplit ou est rechargée
    // (ComboBox reste sur -1 quand son modèle, vide à la création, est chargé ensuite)
    property bool selectFirst: false

    function selectFirstIfNone() {
        if (selectFirst && currentIndex < 0 && count > 0)
            currentIndex = 0
    }

    onCountChanged: selectFirstIfNone()

    // Modèle rechargé sans changement du nombre d'éléments
    Connections {
        target: control.selectFirst ? control.model : null
        ignoreUnknownSignals: true
        function onModelReset() {
            Qt.callLater(control.selectFirstIfNone)
        }
    }
    leftPadding: 12
    rightPadding: 12
    topPadding: 9
    bottomPadding: 9

    // Fond du ComboBox
    background: Rectangle {
        id: comboBackground
        color: control.hovered && control.enabled ? Theme.accentFill : Theme.surface
        radius: 5
        border.color: control.activeFocus && control.enabled ? Theme.accent : (control.enabled ? Theme.accent : Theme.disabled)
        border.width: control.activeFocus ? 3 : 2

        // Animation pour le changement de couleur
        Behavior on color {
            ColorAnimation {
                duration: 200
            }
        }

        // Effet de clic : changement d'échelle
        scale: control.pressed ? 0.90 : 1.0
        Behavior on scale {
            NumberAnimation {
                duration: 100
            }
        }
    }

    // Texte affiché (élément sélectionné)
    contentItem: Text {
        text: control.displayText
        elide: Text.ElideRight
        color: control.hovered && control.enabled ? Theme.accentText : (control.enabled ? Theme.accent : Theme.disabled)
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        font: control.font
        leftPadding: 12
        rightPadding: control.indicator.width + control.spacing
    }

    // Indicateur (flèche déroulante)
    indicator: Canvas {
        id: canvas
        x: control.width - width - control.rightPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        width: 12
        height: 8
        contextType: "2d"

        onPaint: {
            // Pas encore disponible (ex. liste dans une boîte de dialogue qui s'ouvre)
            if (!context)
                return
            context.reset()
            context.beginPath()
            context.moveTo(0, 0)
            context.lineTo(width / 2, height)
            context.lineTo(width, 0)
            context.closePath()
            context.fillStyle = control.hovered && control.enabled ? Theme.accentText : (control.enabled ? Theme.accent : Theme.disabled)
            context.fill()
        }

        Connections {
            target: control
            function onPressedChanged() { canvas.requestPaint() }
            function onHoveredChanged() { canvas.requestPaint() }
            function onEnabledChanged() { canvas.requestPaint() }
        }
        Connections {
            target: Theme
            function onDarkChanged() { canvas.requestPaint() }
        }
    }

    // Fond de la liste déroulante
    popup: Popup {
        y: control.height - 1
        width: control.width
        implicitHeight: contentItem.implicitHeight
        padding: 1

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}

            // Animation de défilement
            Behavior on contentY {
                NumberAnimation {
                    duration: 200
                }
            }
        }

        background: Rectangle {
            color: Theme.surface
            border.color: Theme.accent
            border.width: 2
            radius: 5
        }
    }

    // Style des éléments de la liste déroulante
    delegate: ItemDelegate {
        width: control.width
        contentItem: Text {
            // Texte calculé par ComboBox : convient à tout type de modèle
            // (modèle C++, tableau de valeurs ou tableau d'objets avec textRole)
            text: control.textAt(index)
            color: highlighted ? Theme.accentText : Theme.accent
            font: control.font
            horizontalAlignment: Text.AlignLeft
            verticalAlignment: Text.AlignVCenter
        }
        highlighted: control.highlightedIndex === index
        background: Rectangle {
            color: highlighted ? Theme.accentFill : Theme.surface
            radius: 5
        }
    }
}
