import QtQuick
import QtQuick.Controls
import TimerTool

// Text field with a Browse button that opens the native file picker (QFileDialog, from C++). The picker starts in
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
            const path = field.sound.browseFile(field.title, field.nameFilters,
                                                field.settings.lastSoundDirectory);
            if (path.length === 0)
                return;
            input.text = path;
            field.settings.setLastSoundDirectory(path.substring(0, Math.max(path.lastIndexOf("\\"), path.lastIndexOf("/"))));
            field.edited(path);
        }
    }
}
