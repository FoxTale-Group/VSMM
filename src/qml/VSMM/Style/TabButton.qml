import QtQuick
import QtQuick.Templates as T
import VSMM.Theme

T.TabButton {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)
    padding: 6
    font.pixelSize: Theme.fonts.label
    font.bold: true

    property int borderThickness: 2
    property color borderColor: {
        control.checked ? Theme.colors.border :
            control.hovered ? Theme.colors.surfaceRaised : Theme.colors.background
    }

    property color bottomBorder: {
        control.checked ? Theme.colors.surface : Theme.colors.border
    }

    property color backgroundColor: {
        control.checked ? Theme.colors.surface :
            control.hovered ? Theme.colors.surfaceRaised : Theme.colors.background
    }

    property color textColor: {
        control.checked ? Theme.colors.text :
            control.hovered ? Theme.colors.text : Theme.colors.textDim
    }

    contentItem: Text {
        text: control.text
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        color: control.textColor
        font: control.font
    }

    // Main background rectangle with rounded corners
    background: Rectangle {
        color: control.backgroundColor
        radius: Theme.radius.button
        border.width: control.borderThickness
        border.color: control.borderColor

        // The bottom-half rectangle without rounded corners
        Rectangle {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right

            width: parent.width
            height: parent.height - parent.radius

            color: parent.color

            // The left border for bottom half
            Rectangle {
                width: control.borderThickness
                height: parent.height
                anchors.left: parent.left
                color: control.borderColor
            }
            // The right border for bottom half
            Rectangle {
                width: control.borderThickness
                height: parent.height
                anchors.right: parent.right
                color: control.borderColor
            }
        }

        // The bottom border
        Rectangle {
            width: control.checked ? parent.width - 4 : parent.width
            height: control.borderThickness
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter

            color: control.bottomBorder
        }
    }
}
