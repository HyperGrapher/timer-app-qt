import QtQuick
import QtQuick.Controls
import TimerTool

// Alarm tab: the list of alarms and, sliding over it, the editor. Closing the editor with
// Back keeps the draft; Cancel or a successful Save discards it.
PageBase {
    id: page

    required property AlarmModel model
    required property AppSettings settings
    required property SoundService sound
    required property ConfirmSheet confirmSheet

    property bool editing: false
    property bool hasDraft: false
    property var draft: model.newDraft()
    // Bumped every second so "date in the past" style errors appear without any edit.
    property int clockTick: 0
    property string notice: ""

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
        if (model.commandNeedsAcknowledgment(draft)) {
            confirmSheet.ask({
                title: qsTr("Run a program automatically?"),
                message: qsTr("This alarm will start the chosen program every time it rings."),
                confirmText: qsTr("I understand"),
                accept: commitSave
            });
        } else {
            commitSave();
        }
    }

    function toggleAlarm(id, on) {
        notice = model.setEnabled(id, on);
        noticeTimer.restart();
    }

    function requestDelete(id) {
        if (model.isEnabled(id)) {
            confirmSheet.ask({
                title: qsTr("Delete this enabled alarm?"),
                message: qsTr("It will not ring."),
                confirmText: qsTr("Delete"),
                danger: true,
                accept: () => model.remove(id)
            });
        } else {
            model.remove(id);
        }
    }

    Timer {
        id: noticeTimer

        interval: 4000
        onTriggered: page.notice = ""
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
            title: qsTr("Alarms")
            subtitle: page.notice.length > 0 ? page.notice : page.model.enabledCount > 0 ? qsTr("%n active", "", page.model.enabledCount) : qsTr("No active alarms")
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

            delegate: AlarmCard {
                width: ListView.view.width
                onEnabledToggled: on => page.toggleAlarm(alarmId, on)
                onEditRequested: page.openEdit(alarmId)
                onDeleteRequested: page.requestDelete(alarmId)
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
                text: qsTr("Set an alarm for a time of day, a date, or selected weekdays. Alarms ring even while TimerTool is hidden in the tray.")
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
                    text: page.draft.id === 0 ? qsTr("New alarm") : qsTr("Edit alarm")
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
                    placeholderText: qsTr("Alarm")
                    onTextEdited: page.setField("name", text)
                }
            }

            Column {
                width: parent.width
                spacing: 6

                FormLabel { text: qsTr("Time") }
                Row {
                    spacing: Theme.spacingS

                    TimeField {
                        from: 0; to: 23; unit: qsTr("hour")
                        value: page.draft.hour
                        onValueModified: page.setField("hour", value)
                    }
                    TimeField {
                        from: 0; to: 59; unit: qsTr("min")
                        value: page.draft.minute
                        onValueModified: page.setField("minute", value)
                    }
                    TimeField {
                        from: 0; to: 59; unit: qsTr("sec")
                        value: page.draft.second
                        onValueModified: page.setField("second", value)
                    }
                }
            }

            Column {
                width: parent.width
                spacing: 6

                FormLabel { text: qsTr("Repeat") }
                SegmentedControl {
                    options: [qsTr("Next"), qsTr("Date"), qsTr("Weekdays")]
                    currentIndex: page.draft.mode
                    onActivated: index => page.setField("mode", index)
                }

                // Both variants share one fixed-height slot, so the editor never changes size.
                Item {
                    width: parent.width
                    height: 62

                    Row {
                        id: dateRow

                        spacing: Theme.spacingS
                        visible: page.draft.mode === 1

                        TimeField {
                            from: 2000; to: 2100; unit: qsTr("year"); implicitWidth: 120
                            value: page.draft.year
                            textFromValue: v => String(v)
                            onValueModified: page.setField("year", value)
                        }
                        TimeField {
                            from: 1; to: 12; unit: qsTr("month"); implicitWidth: 104
                            value: page.draft.month
                            onValueModified: page.setField("month", value)
                        }
                        TimeField {
                            from: 1; to: 31; unit: qsTr("day"); implicitWidth: 104
                            value: page.draft.day
                            onValueModified: page.setField("day", value)
                        }
                    }

                    WeekdayChips {
                        width: parent.width
                        visible: page.draft.mode === 2
                        mask: page.draft.weekdayMask
                        onToggled: newMask => page.setField("weekdayMask", newMask)
                    }

                    Text {
                        width: parent.width
                        visible: page.draft.mode === 0
                        text: qsTr("Rings at the next time this clock time comes around, then turns itself off.")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption + 1
                        wrapMode: Text.WordWrap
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
                    text: page.draft.id === 0 ? qsTr("Add alarm") : qsTr("Save")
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
