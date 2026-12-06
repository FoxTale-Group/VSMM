import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VSMM.LocalModListModel
import VSMM.Style
import VSMM.Theme

TextField {
    id: searchInput

    Layout.fillWidth: true
    Layout.preferredHeight: 40

    iconSource: Theme.icons.searchIcon
    placeholderText: qsTr("Search installed mods...")

    onTextChanged: LocalModSortFilterModel.setFilterFixedString(searchInput.text)
}
