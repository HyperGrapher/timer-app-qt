import QtQuick
import QtQuick.Controls
import TimerTool

// The editor view of a tab: a fixed header (Back + title), a scrollable form and a fixed
// footer (error text + Cancel / primary action) that always stays above the tab bar.
// Form content goes in as children. The form scrolls only when it does not fit.
SlidePane {
    id: pane

    default property alias content: form.data

    property string title
    property string primaryText
    property bool primaryEnabled: true
    property string error
    // Height of optional form content that is currently expanded; the window is sized as if
    // it were collapsed, so toggling an option scrolls instead of resizing the window.
    property real optionalHeight: 0

    signal backClicked
    signal cancelClicked
    signal primaryClicked

    readonly property real headerHeight: 44
    readonly property real footerHeight: 46
    readonly property real gap: 10
    readonly property real neededHeight: headerHeight + gap + (form.implicitHeight - optionalHeight)
                                         + gap + footerHeight

    Row {
        id: header

        spacing: Theme.spacingM
        height: pane.headerHeight

        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            glyph: Icons.arrowLeft
            text: qsTr("Back (keeps your changes)")
            onClicked: pane.backClicked()
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: pane.title
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontTitle
            font.weight: Font.Bold
        }
    }

    Flickable {
        id: flick

        anchors.top: header.bottom
        anchors.topMargin: pane.gap
        anchors.bottom: footer.top
        anchors.bottomMargin: pane.gap
        anchors.left: parent.left
        anchors.right: parent.right
        contentWidth: width
        contentHeight: form.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        Column {
            id: form

            // Leaves room on the right for the scroll bar.
            width: flick.width - (flick.interactive ? 10 : 0)
            spacing: 10
        }
    }

    Item {
        id: footer

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: pane.footerHeight

        Text {
            anchors.left: parent.left
            anchors.right: buttonRow.left
            anchors.rightMargin: Theme.spacingS
            anchors.verticalCenter: parent.verticalCenter
            text: pane.error
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption + 1
            wrapMode: Text.WordWrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }

        Row {
            id: buttonRow

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.spacingS
            layoutDirection: Qt.RightToLeft

            PrimaryButton {
                implicitWidth: 140
                text: pane.primaryText
                enabled: pane.primaryEnabled
                onClicked: pane.primaryClicked()
            }
            SecondaryButton {
                text: qsTr("Cancel")
                onClicked: pane.cancelClicked()
            }
        }
    }
}
