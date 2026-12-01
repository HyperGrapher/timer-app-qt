import QtQuick

// One of two views inside a tab (list and editor). The shown view sits at x = 0; the hidden
// one waits off to the side, so the pair slides and fades like tab pages do. A hidden view
// keeps its state (a half-filled editor survives) but takes no input.
Item {
    id: pane

    property bool shown: true
    // Where this view waits while hidden: +1 to the right (editor), -1 to the left (list).
    property int side: 1

    readonly property real hiddenX: Motion.reducedMotion ? 0 : side * (side > 0 ? width : width * 0.2)

    x: shown ? 0 : hiddenX
    opacity: shown ? 1 : 0
    visible: opacity > 0.001
    enabled: shown

    Behavior on x { NumberAnimation { duration: Motion.pageIn; easing.type: Easing.OutCubic } }
    Behavior on opacity { NumberAnimation { duration: pane.shown ? Motion.pageIn : Motion.pageOut; easing.type: Easing.OutQuad } }
}
