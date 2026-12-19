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

#include <algorithm>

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

QStringList LocalModSortFilterModel::getModIds() const {
    QStringList modsIds;
    const int rowsCount = rowCount();
    modsIds.reserve(rowsCount);

    for (int i = 0; i < rowsCount; ++i) {
        const QModelIndex idx = index(i, 0);
        modsIds.append(idx.data(LocalModListModel::IdRole).toString());
    }
    return modsIds;
}

QStringList LocalModSortFilterModel::getRangeModIds(const QString &startModId, int toRow) const {
    if (toRow < 0 || toRow >= rowCount()) {
        return {};
    }

    const QModelIndex startId = mapFromSource(mLocalModListModel->indexOf(startModId));
    const int fromRow = startId.isValid() ? startId.row() : toRow;
    const auto [start, end] = std::minmax(fromRow, toRow);

    QStringList modsIds;
    modsIds.reserve(end - start + 1);
    for (int i = start; i <= end; ++i) {
        modsIds.append(index(i, 0).data(LocalModListModel::IdRole).toString());
    }

    return modsIds;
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