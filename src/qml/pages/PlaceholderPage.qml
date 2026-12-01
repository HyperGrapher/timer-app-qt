import QtQuick

// Temporary tab content until the real Timer / Alarm / Stopwatch pages land (see
// docs/PROGRESS.md). Shows the page header with the standard staggered entrance.
PageBase {
    id: page

    property string title: ""
    property string subtitle: ""

    implicitHeight: header.implicitHeight + 120

    PageHeader {
        id: header

        width: parent.width
        title: page.title
        subtitle: page.subtitle
        opacity: page.reveal(0)
        transform: Translate { y: page.revealShift(0) }
    }
}
