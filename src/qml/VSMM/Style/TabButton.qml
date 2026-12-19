import QtQuick
import QtQuick.Templates as T
import VSMM.Theme

T.TabButton {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            Math.ceil(boldMetrics.advanceWidth) + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    topPadding: 8
    bottomPadding: 8
    leftPadding: 12
    rightPadding: 12

    font.pixelSize: Theme.fonts.body
    font.bold: control.checked

    opacity: enabled ? 1.0 : 0.4

    property color backgroundColor: {
        if (control.checked) return Theme.colors.surfaceRaised
        if (control.hovered) return Theme.alpha(Theme.colors.surfaceRaised, 0.5)
        return "transparent"
    }

    property color textColor: control.checked || control.hovered ? Theme.colors.text : Theme.colors.textDim

    // The checked tab turns bold; measuring the bold text keeps every tab's width fixed,
    // so the row does not shift when the selection changes.
    TextMetrics {
        id: boldMetrics
        font.family: control.font.family
        font.pixelSize: control.font.pixelSize
        font.bold: true
        text: control.text
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.textColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radius.button
        color: control.backgroundColor
        Behavior on color { ColorAnimation { duration: 150; easing.type: Easing.OutCubic } }

        border.width: control.visualFocus ? 2 : 0
        border.color: Theme.colors.borderStrong
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
