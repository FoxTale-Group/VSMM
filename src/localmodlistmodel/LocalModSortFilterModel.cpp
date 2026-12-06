/*
 * VSMM - A mod management tool for Vintage Story
 * Copyright (C) 2026 FoxTale-Group VSMM Team
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "LocalModSortFilterModel.hpp"
#include <QLoggingCategory>

// not used for now
// Q_STATIC_LOGGING_CATEGORY(cLocalModSortFilterModel, "localmodsortfiltermodel");

namespace vsmm {
LocalModSortFilterModel::LocalModSortFilterModel(QObject *parent)
    : QSortFilterProxyModel{parent}, mLocalModListModel{std::make_unique<LocalModListModel>()} {
    setDynamicSortFilter(true);
    QSortFilterProxyModel::sort(0);
    setSortRole(LocalModListModel::NameRole);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setFilterRole(LocalModListModel::NameRole);
    setFilterCaseSensitivity(Qt::CaseInsensitive);

    QSortFilterProxyModel::setSourceModel(mLocalModListModel.get());
}

LocalModSortFilterModel::~LocalModSortFilterModel() { QSortFilterProxyModel::setSourceModel(nullptr); }

void LocalModSortFilterModel::setStore(IModStore *store) const { mLocalModListModel->setStore(store); }
void LocalModSortFilterModel::setInfoCache(IModInfoCache *infoCache) const {
    mLocalModListModel->setInfoCache(infoCache);
}

void LocalModSortFilterModel::setFilterStatus(const FilterStatus status) {
    if (mFilterStatus == status) {
        return;
    }

    beginFilterChange();
    mFilterStatus = status;
    endFilterChange(Direction::Rows);
}

bool LocalModSortFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const {
    const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
    switch (mFilterStatus) {
    case All:
        break;
    case Enabled:
        if (idx.data(LocalModListModel::DisabledRole).toBool()) {
            return false;
        }
        break;
    default:
        if (!idx.data(mFilterStatus).toBool()) {
            return false;
        }
        break;
    }
    return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
}
} // namespace vsmm