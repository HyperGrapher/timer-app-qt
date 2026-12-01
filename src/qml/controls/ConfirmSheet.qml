import QtQuick
import QtQuick.Controls

// In-window confirmation. Dims the app, asks one question and runs a callback on accept.
// Optionally requires a typed word (for example RESET) before the confirm button works.
Item {
    id: sheet

    property string title: ""
    property string message: ""
    property string confirmText: qsTr("Confirm")
    property string requiredText: ""
    property bool danger: false
    property bool open: false
    property var acceptAction: null

    // options: { title, message, confirmText, danger, requiredText, accept }
    function ask(options) {
        title = options.title;
        message = options.message;
        confirmText = options.confirmText || qsTr("Confirm");
        danger = options.danger === true;
        requiredText = options.requiredText || "";
        acceptAction = options.accept || null;
        typed.text = "";
        open = true;
        if (requiredText.length > 0)
            typed.forceActiveFocus();
        else
            confirmButton.forceActiveFocus();
    }

    function close() {
        open = false;
    }

    anchors.fill: parent
    z: 100
    opacity: open ? 1 : 0
    visible: opacity > 0.001

    Behavior on opacity { NumberAnimation { duration: Motion.normal; easing.type: Easing.OutCubic } }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.02, 0.0, 0.05, 0.62)
    }

    // Swallows clicks so nothing behind the sheet can be pressed.
    MouseArea {
        anchors.fill: parent
        onClicked: sheet.close()
    }

    GlassPanel {
        id: card

        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Theme.spacingXl, 340)
        height: content.implicitHeight + 2 * Theme.spacingXl
        scale: sheet.open ? 1 : 0.96
        tintStrength: 1

        Behavior on scale { NumberAnimation { duration: Motion.normal; easing.type: Easing.OutCubic } }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: Qt.rgba(0.05, 0.03, 0.12, 0.88)
            z: -1
        }

        MouseArea { anchors.fill: parent } // clicks inside the card must not close it

        Column {
            id: content

            x: Theme.spacingXl
            y: Theme.spacingXl
            width: parent.width - 2 * Theme.spacingXl
            spacing: Theme.spacingM

            Text {
                width: parent.width
                text: sheet.title
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontTitle - 3
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Text {
                width: parent.width
                text: sheet.message
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody + 1
                wrapMode: Text.WordWrap
            }

            GlassField {
                id: typed

                width: parent.width
                visible: sheet.requiredText.length > 0
                placeholderText: qsTr("Type %1 to continue").arg(sheet.requiredText)
            }

            Row {
                spacing: Theme.spacingS
                layoutDirection: Qt.RightToLeft
                width: parent.width

                PrimaryButton {
                    id: confirmButton

                    implicitHeight: 40
                    implicitWidth: 120
                    text: sheet.confirmText
                    enabled: sheet.requiredText.length === 0 || typed.text === sheet.requiredText
                    onClicked: {
                        const action = sheet.acceptAction;
                        sheet.close();
                        if (action)
                            action();
                    }
                }

                SecondaryButton {
                    text: qsTr("Cancel")
                    onClicked: sheet.close()
                }
            }
        }
    }
}
