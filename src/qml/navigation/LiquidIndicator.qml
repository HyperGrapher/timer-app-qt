import QtQuick

// Selection pill behind the active navigation item. Its two edges animate separately: the
// edge in the direction of travel leads, the other trails with a small overshoot, so the pill
// stretches like a drop of liquid and then settles. A new target simply retargets both
// edges from where they are. Works along either axis (vertical sidebar or horizontal bar).
Item {
    id: indicator

    property bool horizontal: false
    property real startEdge: 0
    property real endEdge: 0
    property bool movingForward: true

    function moveTo(start, end) {
        movingForward = start > startEdge;
        startEdge = start;
        endEdge = end;
    }

    function jumpTo(start, end) {
        startBehavior.enabled = false;
        endBehavior.enabled = false;
        startEdge = start;
        endEdge = end;
        startBehavior.enabled = true;
        endBehavior.enabled = true;
    }

    x: horizontal ? startEdge : 0
    y: horizontal ? 0 : startEdge
    width: horizontal ? Math.max(0, endEdge - startEdge) : parent.width
    height: horizontal ? parent.height : Math.max(0, endEdge - startEdge)

    Behavior on startEdge {
        id: startBehavior

        NumberAnimation {
            duration: indicator.movingForward ? Motion.indicatorTrail : Motion.indicatorLead
            easing.type: indicator.movingForward ? Easing.OutBack : Easing.OutCubic
            easing.overshoot: Motion.indicatorOvershoot
        }
    }

    Behavior on endEdge {
        id: endBehavior

        NumberAnimation {
            duration: indicator.movingForward ? Motion.indicatorLead : Motion.indicatorTrail
            easing.type: indicator.movingForward ? Easing.OutCubic : Easing.OutBack
            easing.overshoot: Motion.indicatorOvershoot
        }
    }

    SoftShadow {
        anchors.fill: pill
        anchors.margins: -blur
        radius: pill.radius
        blur: 20
        color: Theme.withAlpha(Theme.accent, 0.38)
    }

    Rectangle {
        id: pill

        anchors.fill: parent
        radius: 12
        border.width: 1
        border.color: Theme.withAlpha(Theme.accent, 0.5)
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Theme.withAlpha(Theme.accent, 0.32) }
            GradientStop { position: 1; color: Theme.withAlpha(Theme.accentSecondary, 0.12) }
        }
    }

    Rectangle {
        // Small accent mark: left edge for a vertical bar, bottom edge for a horizontal one.
        width: indicator.horizontal ? Math.min(parent.width - 18, 22) : 3
        height: indicator.horizontal ? 3 : Math.min(parent.height - 18, 22)
        radius: 1.5
        anchors.left: indicator.horizontal ? undefined : parent.left
        anchors.leftMargin: 5
        anchors.bottom: indicator.horizontal ? parent.bottom : undefined
        anchors.bottomMargin: 4
        anchors.horizontalCenter: indicator.horizontal ? parent.horizontalCenter : undefined
        anchors.verticalCenter: indicator.horizontal ? undefined : parent.verticalCenter
        color: Theme.accent
    }
}
