import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts
import VSMM.Theme

Rectangle {
    color: "transparent"

    property alias content: innerContent.data

    // Background
    Rectangle {
        anchors.fill: parent

        color: Theme.colors.surface
        radius: Theme.radius.window
        border.width: 2
        border.color: Theme.colors.border

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right

            width: parent.width
            height: parent.height - parent.radius

            color: parent.color

            // The left border for bottom half
            Rectangle {
                width: 2
                height: parent.height
                anchors.left: parent.left
                color: Theme.colors.border
            }
            // The right border for bottom half
            Rectangle {
                width: 2
                height: parent.height
                anchors.right: parent.right
                color: Theme.colors.border
            }
        }
    }

    Item {
        id: innerContent
        anchors.fill: parent
        anchors.margins: 20
    }
}