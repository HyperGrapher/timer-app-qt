import QtQuick

// Shows one page at a time with a cross-fade and a short slide whose direction follows the
// navigation order.
//
// Each slot has a "presence" (0..1) and an "offset". Switching restarts short animations
// from the current values, so rapid switching retargets instead of queuing. Pages are
// created at start and kept, so their state survives. Only the current page is
// enabled, so a fading page never takes input.
Item {
    id: host

    property list<Component> pages
    // Slide axis: vertical for stacked content, horizontal for tabs in a bottom bar.
    property bool horizontal: false
    readonly property int currentIndex: internal.currentIndex
    readonly property int direction: internal.direction
    // Height of the tallest page. The window uses it so it is as tall as the most demanding
    // tab needs, and never resizes when switching tabs.
    implicitHeight: internal.tallest

    function show(index) {
        if (index === internal.currentIndex || index < 0 || index >= pages.length)
            return;
        internal.direction = index > internal.currentIndex ? 1 : -1;
        internal.currentIndex = index;
    }

    // Starts on a page without a transition, but with its entrance stagger.
    function showImmediately(index) {
        internal.direction = 1;
        internal.currentIndex = index;
    }

    // Test/diagnostic access: the loaded page item of a slot (used by the demo tour).
    function pageItem(index) {
        return repeater.itemAt(index) ? repeater.itemAt(index).pageItem : null;
    }

    // Test/diagnostic access: presence values of all slots.
    function presences() {
        const values = [];
        for (let i = 0; i < repeater.count; ++i)
            values.push(repeater.itemAt(i).presence);
        return values;
    }

    QtObject {
        id: internal

        property int currentIndex: -1
        property int direction: 1
        property var heights: []
        readonly property real tallest: Math.max(0, ...heights)

        function setHeight(index, value) {
            const updated = heights.slice();
            updated[index] = value;
            heights = updated;
        }
    }

    Repeater {
        id: repeater

        model: host.pages.length

        delegate: Item {
            id: slot

            required property int index
            readonly property bool isCurrent: index === host.currentIndex
            property real presence: 0
            property real offset: 0
            property int enterDelay: 0
            readonly property Item pageItem: loader.item
            readonly property real pageHeight: loader.item ? loader.item.implicitHeight : 0

            onPageHeightChanged: internal.setHeight(index, pageHeight)

            width: host.width
            height: host.height
            visible: presence > 0.001
            enabled: isCurrent
            opacity: presence
            transform: Translate {
                x: host.horizontal ? slot.offset : 0
                y: host.horizontal ? 0 : slot.offset
            }

            onIsCurrentChanged: {
                if (isCurrent)
                    enter();
                else
                    leave();
            }

            function enter() {
                exitAnimation.stop();
                const fromHidden = presence < 0.001;
                if (fromHidden) {
                    offset = Motion.pageEnterShift * host.direction;
                    if (loader.item)
                        loader.item.playReveal();
                }
                enterDelay = fromHidden ? Motion.pageInDelay : 0;
                enterAnimation.restart();
            }

            function leave() {
                enterAnimation.stop();
                exitAnimation.exitTarget = -Motion.pageExitShift * host.direction;
                exitAnimation.restart();
            }

            Loader {
                id: loader

                anchors.fill: parent
                // All pages load at start: the window height depends on all of them.
                active: true
                sourceComponent: host.pages[slot.index]
                onLoaded: item.isCurrent = Qt.binding(() => slot.isCurrent)
            }

            SequentialAnimation {
                id: enterAnimation

                PauseAnimation { duration: slot.enterDelay }
                ParallelAnimation {
                    NumberAnimation {
                        target: slot
                        property: "presence"
                        to: 1
                        duration: Motion.pageIn
                        easing.type: Easing.OutCubic
                    }
                    NumberAnimation {
                        target: slot
                        property: "offset"
                        to: 0
                        duration: Motion.pageIn
                        easing.type: Easing.OutCubic
                    }
                }
            }

            ParallelAnimation {
                id: exitAnimation

                property real exitTarget: 0

                NumberAnimation {
                    target: slot
                    property: "presence"
                    to: 0
                    duration: Motion.pageOut
                    easing.type: Easing.OutQuad
                }
                NumberAnimation {
                    target: slot
                    property: "offset"
                    to: exitAnimation.exitTarget
                    duration: Motion.pageOut
                    easing.type: Easing.InQuad
                }
            }
        }
    }
}
