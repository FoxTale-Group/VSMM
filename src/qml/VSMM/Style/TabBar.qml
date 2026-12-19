import QtQuick
import QtQuick.Templates as T
import VSMM.Theme

T.TabBar {
    id: control

    spacing: 4
    bottomPadding: 8

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)

    // Left and Right move between enabled tabs, skipping disabled ones
    function selectNeighbor(step) {
        for (let i = currentIndex + step; i >= 0 && i < count; i += step) {
            const tab = itemAt(i)
            if (tab.enabled) {
                setCurrentIndex(i)
                tab.forceActiveFocus(Qt.TabFocusReason)
                return
            }
        }
    }
    Keys.onLeftPressed: selectNeighbor(mirrored ? 1 : -1)
    Keys.onRightPressed: selectNeighbor(mirrored ? -1 : 1)

    contentItem: ListView {
        model: control.contentModel
        currentIndex: control.currentIndex
        spacing: control.spacing
        orientation: ListView.Horizontal
        keyNavigationEnabled: false
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.AutoFlickIfNeeded
        snapMode: ListView.SnapToItem
        highlightMoveDuration: 0
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: 40
        preferredHighlightEnd: width - 40
    }

    background: Item {
        Rectangle {
            width: parent.width
            height: 1
            anchors.bottom: parent.bottom
            color: Theme.colors.border
        }
    }
}
