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

#pragma once

#include "LocalModListModel.hpp"
#include <QSortFilterProxyModel>
#include <memory>
#include <qqmlintegration.h>

namespace vsmm {
class LOCALMODLISTMODEL_EXPORT LocalModSortFilterModel : public QSortFilterProxyModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(LocalModSortFilterModel)
    QML_SINGLETON

  public:
    explicit LocalModSortFilterModel(QObject *parent = nullptr);
    ~LocalModSortFilterModel() override;

    void setStore(IModStore *store) const;
    void setInfoCache(IModInfoCache *infoCache) const;

  private:
    std::unique_ptr<LocalModListModel> mLocalModListModel;
};
} // namespace vsmm
