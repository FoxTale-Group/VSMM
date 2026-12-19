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

#include <IModInfoCache.hpp>
#include <IModStore.hpp>
#include <LocalModListModelExport.hpp>
#include <ModEntry.hpp>

#include <QAbstractListModel>
#include <QHash>
#include <QList>

namespace vsmm {
class LOCALMODLISTMODEL_EXPORT LocalModListModel : public QAbstractListModel {
    Q_OBJECT

  public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        AuthorRole,
        VersionRole,
        UpdateVersionRole,
        TagsRole,
        UrlRole,
        SideRole,
        IconRole,
        IdRole,
        FavoriteRole,
        SelectRole,
        DescriptionRole,
        DependenciesRole,
        DisabledRole,
    };

    explicit LocalModListModel(QObject *parent = nullptr);
    [[nodiscard]] int rowCount(const QModelIndex &parent) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
    [[nodiscard]] QModelIndex indexOf(const QString &modId) const;

    void setStore(IModStore *store);
    void setInfoCache(IModInfoCache *infoCache);

  private slots:
    void onModAdded(QStringView modId);
    void onModUpdated(QStringView modId);
    void onModsReloading();
    void onModRemoved(QStringView modId);
    void onModsDetailsStored(QSet<QString> storedModsDetails);
    void onModDisabledStateChanged(const QString &modId);
    void onModSelected(const QString &modId);
    void onModOnlineInfoUpdated(const QString &modId);
    void onModFavoriteStateChanged(const QString &modId);

  private:
    IModStore *mStore{nullptr};
    IModInfoCache *mInfoCache{nullptr};
    QStringList mOrder;           // mods ids
    QHash<QString, int> mIdToRow; // mod id -> row index
};
} // namespace vsmm
