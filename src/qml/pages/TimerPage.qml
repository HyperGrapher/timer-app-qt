import QtQuick
import QtQuick.Controls
import TimerTool

// Timer tab: the list of timers and, sliding over it, the editor. Closing the editor with
// Back keeps the draft; Cancel or a successful Save discards it.
PageBase {
    id: page

    required property TimerModel model
    required property AppSettings settings
    required property SoundService sound
    required property ConfirmSheet confirmSheet

    property bool editing: false
    property bool hasDraft: false
    property var draft: model.newDraft()
    // Bumped every second so "date in the past" style errors appear without any edit.
    property int clockTick: 0

    readonly property string error: { clockTick; return hasDraft ? model.validate(draft) : ""; }

    implicitHeight: Math.max(listView.neededHeight, editorView.neededHeight)

    function setField(key, value) {
        const updated = Object.assign({}, draft);
        updated[key] = value;
        draft = updated;
    }

    function openNew() {
        if (!hasDraft || draft.id !== 0) {
            draft = model.newDraft();
            hasDraft = true;
        }
        editing = true;
    }

    function openEdit(id) {
        if (!hasDraft || draft.id !== id) {
            draft = model.draft(id);
            hasDraft = true;
        }
        editing = true;
    }

    function discardDraft() {
        sound.stopPreview();
        hasDraft = false;
        editing = false;
    }

    function commitSave() {
        const message = model.save(draft);
        if (message.length === 0)
            discardDraft();
    }

    function save() {
        if (error.length > 0)
            return;
        const proceed = () => {
            if (model.durationChanges(draft)) {
                confirmSheet.ask({
                    title: qsTr("Restart this timer?"),
                    message: qsTr("Changing the duration restarts the timer from the new full duration."),
                    confirmText: qsTr("Restart"),
                    accept: commitSave
                });
            } else {
                commitSave();
            }
        };
        if (model.commandNeedsAcknowledgment(draft)) {
            confirmSheet.ask({
                title: qsTr("Run a program automatically?"),
                message: qsTr("This timer will start the chosen program every time it completes."),
                confirmText: qsTr("I understand"),
                accept: proceed
            });
        } else {
            proceed();
        }
    }

    function requestDelete(id) {
        if (model.isRunning(id)) {
            confirmSheet.ask({
                title: qsTr("Delete this running timer?"),
                message: qsTr("It will not complete."),
                confirmText: qsTr("Delete"),
                danger: true,
                accept: () => model.remove(id)
            });
        } else {
            model.remove(id);
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: page.editing && page.isCurrent
        onTriggered: page.clockTick += 1
    }

    // ---- List view ----
    SlidePane {
        id: listView

        readonly property real neededHeight: listHeader.implicitHeight + Theme.spacingL
                                               + Math.max(list.contentHeight, emptyState.implicitHeight)

        shown: !page.editing
        side: -1
        width: parent.width
        height: parent.height

        PageHeader {
            id: listHeader

            width: parent.width
            title: qsTr("Timers")
            subtitle: page.model.runningCount > 0 ? qsTr("%n running", "", page.model.runningCount) : qsTr("Nothing is counting down")
            opacity: page.reveal(0)
            transform: Translate { y: page.revealShift(0) }

            PrimaryButton {
                implicitHeight: 40
                implicitWidth: 120
                glyph: Icons.plus
                text: page.hasDraft ? qsTr("Draft") : qsTr("New")
                onClicked: page.openNew()
            }
        }

        ListView {
            id: list

            anchors.top: listHeader.bottom
            anchors.topMargin: Theme.spacingL
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: Theme.spacingM
            clip: true
            model: page.model
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: TimerCard {
                width: ListView.view.width
                onPauseResumeRequested: page.model.pauseOrResume(timerId)
                onRestartRequested: page.model.restart(timerId)
                onEditRequested: page.openEdit(timerId)
                onDeleteRequested: page.requestDelete(timerId)
            }
        }

        Column {
            id: emptyState

            anchors.top: listHeader.bottom
            anchors.topMargin: Theme.spacingXl
            width: parent.width
            spacing: Theme.spacingM
            visible: list.count === 0

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Start a countdown for tea, a meeting or a break. TimerTool keeps counting while hidden in the tray.")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody + 1
                wrapMode: Text.WordWrap
            }
        }
    }

    // ---- Editor view ----
    SlidePane {
        id: editorView

        readonly property real neededHeight: editorColumn.implicitHeight

        shown: page.editing
        side: 1
        width: parent.width
        height: parent.height

        Column {
            id: editorColumn

            width: parent.width
            spacing: 10

            Row {
                spacing: Theme.spacingM
                height: 44

                IconButton {
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: Icons.arrowLeft
                    text: qsTr("Back (keeps your changes)")
                    onClicked: { page.sound.stopPreview(); page.editing = false; }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: page.draft.id === 0 ? qsTr("New timer") : qsTr("Edit timer")
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.Bold
                }
            }

            Column {
                width: parent.width
                spacing: 6

                FormLabel { text: qsTr("Name") }
                GlassField {
                    width: parent.width
                    text: page.draft.name
                    maximumLength: 80
                    placeholderText: qsTr("Timer")
                    onTextEdited: page.setField("name", text)
                }
            }

            Column {
                width: parent.width
                spacing: 6

                FormLabel { text: qsTr("Duration") }
                Row {
                    spacing: Theme.spacingS

                    TimeField {
                        from: 0; to: 99; unit: qsTr("hours")
                        value: page.draft.hours
                        onValueModified: page.setField("hours", value)
                    }
                    TimeField {
                        from: 0; to: 59; unit: qsTr("min")
                        value: page.draft.minutes
                        onValueModified: page.setField("minutes", value)
                    }
                    TimeField {
                        from: 0; to: 59; unit: qsTr("sec")
                        value: page.draft.seconds
                        onValueModified: page.setField("seconds", value)
                    }
                }
            }

            SoundRow {
                width: parent.width
                path: page.draft.soundPath
                defaultPath: page.settings.defaultSound
                settings: page.settings
                sound: page.sound
                onChosen: path => page.setField("soundPath", path)
            }

            CommandSection {
                width: parent.width
                draft: page.draft
                settings: page.settings
                sound: page.sound
                onChanged: (key, value) => page.setField(key, value)
            }

            Item {
                width: parent.width
                height: 46

                Text {
                    anchors.left: parent.left
                    anchors.right: buttonRow.left
                    anchors.rightMargin: Theme.spacingS
                    anchors.verticalCenter: parent.verticalCenter
                    text: page.error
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
                    text: page.draft.id === 0 ? qsTr("Start timer") : qsTr("Save")
                    enabled: page.error.length === 0
                    onClicked: page.save()
                }
                SecondaryButton {
                    text: qsTr("Cancel")
                    onClicked: page.discardDraft()
                }
                }
            }
        }
    }
}
