import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.impl
import QtQuick.Effects
import VSMM.GameMngr
import VSMM.ModStore
import VSMM.Theme
import VSMM.UIComponents

Rectangle {
    id: modEntryRoot
    width: modListView.width
    height: 64
    color: "transparent"

    HoverHandler {id: modEntryHoverHandler}

    // Divider between every mod entry
    HorizontalDivider {
        anchors.leftMargin: 6; anchors.rightMargin: 16
        visible: index !== modListView.count - 1
    }

    RowLayout {
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: parent.top; anchors.bottom: parent.bottom
        anchors.leftMargin: 12; anchors.rightMargin: 12
        spacing: 10

        Switch { 
            id: enableMod
            trackWidth: 34
            trackHeight: 20
            thumbSize: 14
            thumbInset: 3
            ringWidth: 4

            checked: !GameMngr.disabledMods.includes(modId)
            onToggled: {
                if (checked) {
                    GameMngr.removeDisabledMod(modId)
                } else {
                    GameMngr.addDisabledMod(modId, modVersion)
                }

                // in case disabling/enabling fails, keep real state
                checked = Qt.binding(() => !GameMngr.disabledMods.includes(modId))
            }
        }

        ModEntry_Icon {
            modEnabled: enableMod.checked
            checked: isMarkedForUpdate
            onToggled: ModStore.markForUpdate(modId, checked)
        }

        ColumnLayout {
            spacing: 4
            clip: true
            opacity: enableMod.checked ? 1.0 : 0.5

            Behavior on opacity { NumberAnimation { duration: enableMod.animationDuration } }

            // First Row: Mod info
            RowLayout {
                spacing: 6

                // Mod Name
                Label {
                    text: modName
                    color: Theme.colors.text
                    font.pixelSize: Theme.fonts.label
                    Layout.maximumWidth: 200
                    elide: Text.ElideRight
                }

                // Mod Author
                Label {
                    text: qsTr("by %1").arg(modAuthor[0])
                    font.pixelSize: Theme.fonts.body
                    color: Theme.colors.textDim
                }

                // Dot divider
                Label {
                    text: "·"
                    font.pixelSize: Theme.fonts.label
                    color: Theme.colors.textDim
                }

                // Mod version
                Label {
                    text: qsTr("v%1").arg(modVersion)
                    font.pixelSize: Theme.fonts.body
                    color: Theme.colors.textDim
                }

                // Update available badge
                Rectangle {
                    visible: modHasUpdate
                    radius: Theme.radius.badge
                    color: Theme.colors.info
                    implicitWidth: updateLabel.width + 16
                    implicitHeight: 18

                    Label {
                        id: updateLabel
                        anchors.centerIn: parent
                        text: qsTr("v%1 available").arg(modLatestVersion)
                        font.pixelSize: Theme.fonts.body
                        color: Theme.colors.textDark
                    }
                }
                // Latest version badge
                Rectangle {
                    visible: !modHasUpdate
                    radius: Theme.radius.badge
                    color: Theme.colors.success
                    implicitWidth: latestLabel.width + 16
                    implicitHeight: 18

                    Label {
                        id: latestLabel
                        anchors.centerIn: parent
                        text: qsTr("Latest")
                        font.pixelSize: Theme.fonts.body
                        color: Theme.colors.textDark
                    }
                }
            }

            // Second Row: Mod Tags
            RowLayout {
                Layout.maximumWidth: modEntryRoot.width * 0.55 // Restricted width of tags section, so mod entry buttons fit within window
                spacing: 8
                clip: true

                Rectangle {
                    id: modSideBadge

                    property string modSideText: modSide

                    visible: !StringHelpers.isNullOrWhitespace(modSideText)
                    color: Theme.colors.surfaceRaised

                    radius: Theme.radius.badge
                    implicitWidth: modSideLabel.width + 16
                    implicitHeight: 18

                    Label {
                        id: modSideLabel
                        anchors.centerIn: parent
                        text: StringHelpers.capitalizeModSide(modSideBadge.modSideText)
                        font.pixelSize: Theme.fonts.body
                        color: Theme.colors.textDim
                    }
                }

                Repeater {
                    model: modTags
                    delegate: Label {
                        text: modelData
                        font.pixelSize: Theme.fonts.meta
                        color: Theme.colors.textDim
                        background: Rectangle {
                            color: Theme.colors.surfaceRaised
                            radius: Theme.radius.chip
                        }
                        padding: 2
                    }
                }
                LayoutHorizontalSpacer{}
            }
        }
        LayoutHorizontalSpacer{}

        ModEntry_ButtonsSection{}
    }
}