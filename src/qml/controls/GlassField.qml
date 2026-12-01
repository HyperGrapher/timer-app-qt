import QtQuick
import QtQuick.Controls

// Single-line text input in the glass style.
TextField {
    id: control

    implicitHeight: 42
    color: Theme.textPrimary
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.withAlpha(Theme.accent, 0.5)
    selectedTextColor: Theme.textPrimary
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody + 1
    leftPadding: 12
    rightPadding: 12
    selectByMouse: true
    opacity: enabled ? 1.0 : 0.45

    background: Rectangle {
        radius: Theme.radiusControl
        color: Theme.glassTint
        border.width: control.activeFocus ? 2 : 1
        border.color: control.activeFocus ? Theme.withAlpha(Theme.accent, 0.9) : Theme.glassStroke

        Behavior on border.color { ColorAnimation { duration: Motion.fast } }
    }
}
