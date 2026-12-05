pragma ComponentBehavior: Bound
pragma Singleton
import QtQml
import QtQuick

QtObject {
    id: themeRoot

    readonly property string appLogo: "qrc:/qt/qml/VSMM/Assets/logo/VSMM.png"

    property bool isDarkTheme: true

    // region ICONS

    component IconSet: QtObject
    {
        readonly property string _iconsPath: "qrc:/qt/qml/VSMM/Assets/icons/"

        readonly property string addIcon:            _iconsPath + "add"              + ".svg"
        readonly property string addBoxIcon:         _iconsPath + "add_box"          + ".svg"
        readonly property string checkUpdateIcon:    _iconsPath + "check_update"     + ".svg"
        readonly property string closeIcon:          _iconsPath + "close"            + ".svg"
        readonly property string deleteIcon:         _iconsPath + "delete"           + ".svg"
        readonly property string downloadIcon:       _iconsPath + "download"         + ".svg"
        readonly property string downloadAllIcon:    _iconsPath + "download_all"     + ".svg"
        readonly property string downloadOneIcon:    _iconsPath + "download_one"     + ".svg"
        readonly property string downloadingIcon:    _iconsPath + "downloading"      + ".svg"
        readonly property string dropItemIcon:       _iconsPath + "drop_item"        + ".svg"
        readonly property string exitFullscreenIcon: _iconsPath + "exit_fullscreen"  + ".svg"
        readonly property string extensionIcon:      _iconsPath + "extension"        + ".svg"
        readonly property string favoriteIcon:       _iconsPath + "favorite"         + ".svg"
        readonly property string favoriteFilledIcon: _iconsPath + "favorite_filled"  + ".svg"
        readonly property string filterIcon:         _iconsPath + "filter"           + ".svg"
        readonly property string folderIcon:         _iconsPath + "folder"           + ".svg"
        readonly property string folderOpenIcon:     _iconsPath + "folder_open"      + ".svg"
        readonly property string gamepadIcon:        _iconsPath + "gamepad"          + ".svg"
        readonly property string goFullscreenIcon:   _iconsPath + "fullscreen"       + ".svg"
        readonly property string launchIcon:         _iconsPath + "launch"           + ".svg"
        readonly property string minimizeIcon:       _iconsPath + "minimize"         + ".svg"
        readonly property string openLinkIcon:       _iconsPath + "open_link"        + ".svg"
        readonly property string searchIcon:         _iconsPath + "search"           + ".svg"
        readonly property string selectCheckBoxIcon: _iconsPath + "select_check_box" + ".svg"
        readonly property string settingsIcon:       _iconsPath + "settings"         + ".svg"
        readonly property string syncIcon:           _iconsPath + "sync"             + ".svg"
        readonly property string upgradeOneIcon:     _iconsPath + "upgrade_one"      + ".svg"
        readonly property string clearAllIcon:       _iconsPath + "clear_all"        + ".svg"
    }
    readonly property IconSet icons: IconSet {}

    //endregion

    //region FONTS

    readonly property FontLoader nunitoRegular: FontLoader {
        source: "qrc:/qt/qml/VSMM/Assets/fonts/Nunito-Regular.ttf"
    }
    readonly property FontLoader nunitoBold: FontLoader {
        source: "qrc:/qt/qml/VSMM/Assets/fonts/Nunito-Bold.ttf"
    }
    readonly property FontLoader loraBold: FontLoader {
        source: "qrc:/qt/qml/VSMM/Assets/fonts/Lora-Bold.ttf"
    }

    property real fontScale: 1.0          // seeded from system, overridable in Settings
    component FontSet: QtObject
    {
        readonly property string content: themeRoot.nunitoRegular.name
        readonly property string display: themeRoot.loraBold.name   // Bold only: set font.bold with it

        readonly property int headline: Math.round(24 * themeRoot.fontScale)
        readonly property int title:    Math.round(18 * themeRoot.fontScale)
        readonly property int label:    Math.round(15 * themeRoot.fontScale)
        readonly property int body:     Math.round(13 * themeRoot.fontScale)
        readonly property int meta:     Math.round(12 * themeRoot.fontScale)
    }
    readonly property FontSet fonts: FontSet {}

    //endregion

    component RadiusSet: QtObject
    {
        readonly property int window:    10  // window frame, tab panel
        readonly property int panel:     12  // large containers: mod list, drop zone
        readonly property int field:      8  // text inputs and their wrappers
        readonly property int card:       8  // stat cards, mod icon tiles
        readonly property int button:     6  // Button, TabButton, ToolTip
        readonly property int badge:      6  // version badges on a mod row
        readonly property int chip:       4  // mod tag chips
        readonly property int indicator:  4  // CheckBox box
    }
    readonly property RadiusSet radius: RadiusSet {}

    //region COLORS

    // Signed lightness offsets for a control's interaction states, applied to its base
    // colour by shade(). Negative darkens; a role whose states get lighter passes the
    // negated value.
    readonly property real hoverShade: -0.09
    readonly property real pressShade: -0.19

    // Shifts `base` along HSL lightness, keeping hue, saturation and alpha.
    // The saturation test is required: Qt returns hslHue -1 for an achromatic colour, and
    // feeding that back through Qt.hsla does not reproduce the input.
    function shade(base, delta) {
        return Qt.hsla(base.hslSaturation > 0 ? base.hslHue : 0,
                       base.hslSaturation,
                       Math.max(0, Math.min(1, base.hslLightness + delta)),
                       base.a);
    }

    property int accentIndex: 0

    // Copy of `color` with its alpha replaced.
    function alpha(color, a) {
        return Qt.rgba(color.r, color.g, color.b, a);
    }

    // The only color values in the app. Color roles below map onto these, and app QML reads
    // the roles, never the palette.
    // Colors from the Apollo palette: https://lospec.com/palette-list/apollo
    component PaletteSet: QtObject
    {
        readonly property color background:    "#10141f"
        readonly property color surface:       "#202e37"
        readonly property color surfaceRaised: "#394a50"
        readonly property color control:       "#577277"
        readonly property color borderStrong:  "#819796"

        readonly property color text:          "#ebede9"
        readonly property color textDim:       "#a8b5b2"

        readonly property color primary:       "#c09473"
        readonly property color primaryDeep:   "#ad7757"

        readonly property color success:       "#75a743"
        readonly property color warning:       "#de9e41"
        readonly property color error:         "#a53030"
        readonly property color errorText:     "#cf573c"
        readonly property color info:          "#4f8fba"

        // Choices for the user's accent.
        readonly property list<color> accents: ["#3584e4",
                                                "#3c5e8b", // Apollo Color Palette
                                                "#1D9E75",
                                                "#33914e",
                                                "#468232", // Apollo Color Palette
                                                '#9f9341',
                                                "#ad7757", // Apollo Color Palette
                                                '#bc5800',
                                                "#884b2b", // Apollo Color Palette
                                                '#b14248',
                                                "#752438", // Apollo Color Palette
                                                '#9a4da1',
                                                "#7a367b"] // Apollo Color Palette

        // Data visualization only (storage chart), never UI state.
        readonly property color chart1: "#73bed3"
        readonly property color chart2: "#df84a5"
        readonly property color chart3: "#e8c170"
        readonly property color chart4: "#a8ca58"
        readonly property color chart5: "#a23e8c"
    }
    readonly property PaletteSet palette: PaletteSet {}

    component StatusBadgesColors: QtObject {
        readonly property color queued:          themeRoot.palette.surfaceRaised
        readonly property color queuedText:      themeRoot.colors.textDim
        readonly property color downloading:     themeRoot.palette.info
        readonly property color downloadingText: themeRoot.colors.textDark
        readonly property color installing:      themeRoot.palette.info
        readonly property color installingText:  themeRoot.palette.background
        readonly property color done:            themeRoot.palette.success
        readonly property color doneText:        themeRoot.palette.background
        readonly property color failed:          themeRoot.palette.error
        readonly property color failedText:      themeRoot.palette.text
    }

    component ColorSet: QtObject
    {
        readonly property PaletteSet p: themeRoot.palette

        // Surfaces, from the window back to raised elements
        readonly property color background:    p.background
        readonly property color surface:       p.surface
        readonly property color surfaceRaised: p.surfaceRaised
        readonly property color control:       p.control

        readonly property color border:       p.surfaceRaised
        readonly property color borderStrong: p.borderStrong

        // Text and icons. `textDark` goes on light fills: primary, info, success, warning.
        readonly property color text:     p.text
        // Lightened just enough to reach 4.5:1 on surfaceRaised (chips, fields).
        readonly property color textDim:  themeRoot.shade(p.textDim, 0.03)
        readonly property color textDark: p.background
        // Text on `control` fills, lightened just enough to reach 4.5:1.
        readonly property color controlText: themeRoot.shade(p.text, 0.04)

        // Brand: main action buttons, mod icon placeholder
        readonly property color primary: p.primary

        // The user's accent: selection, checked and progress states. The only color that
        // changes at runtime.
        readonly property list<color> accents: p.accents
        readonly property color accent: accents[Math.min(Math.max(themeRoot.accentIndex, 0), accents.length - 1)]

        // Status. Info also colors updates. Text colors are lightened to reach 4.5:1 on
        // background and surface.
        readonly property color info:      p.info
        readonly property color success:   p.success
        readonly property color warning:   p.warning
        readonly property color error:     p.error
        readonly property color errorText: themeRoot.shade(p.errorText, 0.02)
        readonly property color link:      themeRoot.shade(p.info, 0.08)

        // Tints over a surface
        readonly property color accentTint:  themeRoot.alpha(accent, 0.15)
        readonly property color infoTint:    themeRoot.alpha(p.info, 0.15)
        readonly property color dangerHover: themeRoot.alpha(p.error, 0.25)
        readonly property color dangerPress: themeRoot.alpha(p.error, 0.4)

        // Lightens on hover and press, unlike buttons, so it is not derived by shade().
        readonly property color scrollBarHandle:      p.control
        readonly property color scrollBarHandleHover: p.borderStrong
        readonly property color scrollBarHandlePress: p.textDim

        // Icon and floating label once the field is unfocused and holds text.
        readonly property color searchBarAccent: themeRoot.shade(accent, 0.25)

        // Behind the placeholder glyph of a mod with no icon
        readonly property color modIconPlaceholder: themeRoot.alpha(p.primaryDeep, 0.3)

        readonly property StatusBadgesColors statusBadges: StatusBadgesColors {}
    }
    readonly property ColorSet colors: ColorSet {}

    //endregion
}