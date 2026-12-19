import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.impl
import QtQuick.Effects
import VSMM.ModStore
import VSMM.Style
import VSMM.Theme

RowLayout {
    spacing: 2
    Layout.rightMargin: 8
    clip: true
    opacity: modEntryHoverHandler.hovered ? 1.0 : 0.0
    visible: opacity > 0

    Behavior on opacity {
        NumberAnimation {
            duration: 200
            easing.type: Easing.OutCubic
        }
    }

    Button {
        variant: Button.Ghost
        icon.source: Theme.icons.downloadOneIcon

        Layout.preferredHeight: 35
        Layout.preferredWidth: 35

        tooltipText: modHasUpdate ? qsTr("Download update for '%1'").arg(modName) : ""

        // Shaded from the info role, since the transparent base has nothing to derive from
        colorOnHover: modHasUpdate ? Theme.shade(Theme.colors.info, Theme.hoverShade) : "transparent"
        colorOnPress: modHasUpdate ? Theme.shade(Theme.colors.info, Theme.pressShade) : "transparent"

        iconColor: modHasUpdate ? Theme.colors.info : Theme.colors.textDim

        enabled: modHasUpdate

        onClicked: {
            console.log("Updating mod" + modName)
            ModStore.update(modId)
        }
    }


    Button {
        variant: Button.Ghost

        icon.source: isFavoriteMod ? Theme.icons.favoriteFilledIcon : Theme.icons.favoriteIcon
        iconColor: isFavoriteMod ? Theme.colors.accent : Theme.colors.text

        Layout.preferredHeight: 35
        Layout.preferredWidth: 35

        tooltipText: !isFavoriteMod ? qsTr("Add '%1' to favorites").arg(modName) : qsTr("Remove '%1' from favorites").arg(modName)

        onClicked: {
            if (!isFavoriteMod) {
                console.info("Added '" + modName + "' to favorites")
            } else {
                console.info("Removed '" + modName + "' from favorites")
            }
            ModStore.setFavorite(modId, !isFavoriteMod);
        }
    }

    Button {
        variant: Button.Ghost

        icon.source: Theme.icons.openLinkIcon

        Layout.preferredHeight: 35
        Layout.preferredWidth: 35

        tooltipText: qsTr("Open '%1' mod page").arg(modName)

        onClicked: {
            console.info("Opening " + modName + " modpage: " + modUrl)
            Qt.openUrlExternally(modUrl)
        }
    }

    Button {
        variant: Button.Ghost

        icon.source: Theme.icons.deleteIcon
        iconColor: Theme.colors.errorText

        Layout.leftMargin: 5

        Layout.preferredHeight: 35
        Layout.preferredWidth: 35

        tooltipText: qsTr("Delete mod '%1'").arg(modName)

        colorOnHover: Theme.colors.dangerHover
        colorOnPress: Theme.colors.dangerPress

        onClicked: {
            console.info("Deleting " + modName)
            ModStore.remove(modId)
        }
    }
}