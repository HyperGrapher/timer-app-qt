import QtQuick
import TimerTool

// Sound choice of one alarm or timer: file path, Browse, Default, No sound and a preview
// that plays once and can be stopped.
Column {
    id: row

    property string path: ""
    property string defaultPath: ""
    required property AppSettings settings
    required property SoundService sound

    signal chosen(string path)

    spacing: Theme.spacingS

    FormLabel { text: qsTr("Sound") }

    PathField {
        width: parent.width
        text: row.path
        placeholderText: qsTr("No sound")
        nameFilters: [qsTr("Audio files (*.wav *.mp3)")]
        title: qsTr("Choose a sound")
        settings: row.settings
        sound: row.sound
        onEdited: path => { row.sound.stopPreview(); row.chosen(path); }
    }

    Row {
        spacing: Theme.spacingS

        SecondaryButton {
            implicitHeight: 34
            text: qsTr("Default")
            enabled: row.defaultPath !== row.path
            onClicked: { row.sound.stopPreview(); row.chosen(row.defaultPath); }
        }

        SecondaryButton {
            implicitHeight: 34
            text: qsTr("No sound")
            enabled: row.path !== ""
            onClicked: { row.sound.stopPreview(); row.chosen(""); }
        }

        SecondaryButton {
            implicitHeight: 34
            glyph: row.sound.previewing ? Icons.pause : Icons.play
            text: row.sound.previewing ? qsTr("Stop") : qsTr("Preview")
            enabled: row.path !== ""
            onClicked: {
                if (row.sound.previewing)
                    row.sound.stopPreview();
                else
                    previewError.text = row.sound.preview(row.path);
            }
        }
    }

    Text {
        id: previewError

        width: parent.width
        color: Theme.danger
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption + 1
        wrapMode: Text.WordWrap
        visible: text.length > 0
    }

    // A file chosen elsewhere or a tab switch must not leave a preview playing.
    Component.onDestruction: sound.stopPreview()
}
