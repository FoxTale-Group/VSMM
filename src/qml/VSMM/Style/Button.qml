import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls.impl // IconLabel
import VSMM.Theme

T.Button {
    id: rootButton

    // Call sites normally set only `variant`; colors stay overridable.
    // A button without text is icon-only and gets even padding around its icon.
    enum Variant { Primary, Neutral, Ghost, Danger }
    property int variant: Button.Neutral

    // Colors are set based on variant
    property color color: {
        switch (variant) {
            case Button.Primary: return Theme.colors.primary
            case Button.Ghost: return "transparent"
            case Button.Danger: return Theme.colors.error
            default: return Theme.colors.control // Neutral
        }
    }

    // no fill = transparent base color
    readonly property bool hasFill: color.a > 0

    property color colorOnHover: {
        if(hasFill) return Theme.shade(rootButton.color, Theme.hoverShade)
        return Theme.colors.surfaceRaised
    }

    property color colorOnPress: {
        if(hasFill) return Theme.shade(rootButton.color, Theme.pressShade)
        return Theme.colors.surface
    }

    property color inactiveColor: {
        if(hasFill) return Theme.colors.surface
        return "transparent"
    }

    property color textColor: {
        switch (variant) {
            case Button.Primary: return Theme.colors.textDark
            case Button.Neutral: return Theme.colors.controlText
            default: return Theme.colors.text // Danger and Ghost
        }
    }
    property color iconColor: rootButton.textColor

    property int radius: Theme.radius.button
    property string tooltipText: ""

    // Sizing calculations
    // Icon-only buttons size from their icon, so set icon.width/height to resize one
    implicitWidth:  Math.max(implicitBackgroundWidth + leftInset + rightInset,
                             implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    readonly property bool iconOnly: text === "" || display === T.AbstractButton.IconOnly

    topPadding: iconOnly ? 4 : 8
    bottomPadding: iconOnly ? 4 : 8
    leftPadding: iconOnly ? 4 : 14
    rightPadding: iconOnly ? 4 : 16
    spacing: 8

    icon.width:  iconOnly ? 20 : 18
    icon.height: iconOnly ? 20 : 18

    font.pixelSize: Theme.fonts.label
    font.bold: true

    icon.color:  enabled ? iconColor : Theme.colors.textDim

    scale: rootButton.down ? 0.95 : 1.0
    Behavior on scale { NumberAnimation { duration: 100; easing.type: Easing.OutQuad } }

    T.ToolTip.text: tooltipText
    T.ToolTip.visible: hovered && tooltipText !== ""
    T.ToolTip.delay: 500

    Accessible.name: text !== "" ? text : tooltipText

    contentItem: IconLabel {
        spacing: rootButton.spacing
        mirrored: rootButton.mirrored
        display: rootButton.display
        icon: rootButton.icon
        text: rootButton.text
        font: rootButton.font
        color: rootButton.enabled ? rootButton.textColor : Theme.colors.textDim
    }

    background: Rectangle {
        radius: rootButton.radius
        color: {
            if(!rootButton.enabled) return rootButton.inactiveColor
            else if(rootButton.down) return rootButton.colorOnPress
            else if(rootButton.hovered) return rootButton.colorOnHover
            else return rootButton.color
        }
        Behavior on color { ColorAnimation { duration: 200; easing.type: Easing.OutCubic } }

        border.width: rootButton.visualFocus ? 2 : 0
        border.color: Theme.colors.borderStrong
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
