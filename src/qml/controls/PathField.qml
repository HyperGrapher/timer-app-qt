import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import TimerTool

// Text field with a Browse button that opens the native file picker. The picker starts in
// the folder of the last browsed sound or program.
Item {
    id: field

    property alias text: input.text
    property alias placeholderText: input.placeholderText
    property var nameFilters: []
    property string title: qsTr("Choose a file")
    required property AppSettings settings
    required property SoundService sound

    signal edited(string path)

    implicitHeight: input.implicitHeight

    GlassField {
        id: input

        anchors.left: parent.left
        anchors.right: browse.left
        anchors.rightMargin: Theme.spacingS
        onTextEdited: field.edited(text)
    }

    IconButton {
        id: browse

        anchors.right: parent.right
        height: input.height
        glyph: Icons.folderOpen
        text: qsTr("Browse…")
        onClicked: {
            if (dialogLoader.item)
                dialogLoader.item.open();
            else
                dialogLoader.active = true;
        }
    }

    // The native dialog is created only when Browse is pressed, not at startup.
    Loader {
        id: dialogLoader

        active: false
        sourceComponent: FileDialog {
            title: field.title
            nameFilters: field.nameFilters
            currentFolder: field.sound.folderUrl(field.settings.lastSoundDirectory)
            onAccepted: {
                const path = field.sound.toLocalPath(selectedFile);
                input.text = path;
                field.settings.setLastSoundDirectory(path.substring(0, Math.max(path.lastIndexOf("\\"), path.lastIndexOf("/"))));
                field.edited(path);
            }
        }
        onLoaded: item.open()
    }
}
