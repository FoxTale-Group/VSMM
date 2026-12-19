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

#include "LocalModListModel.hpp"
#include <QLoggingCategory>

Q_STATIC_LOGGING_CATEGORY(cLocalModListModel, "localmodlistmodel");

namespace vsmm {
LocalModListModel::LocalModListModel(QObject *parent) : QAbstractListModel(parent) {}

int LocalModListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(mOrder.size());
}

QVariant LocalModListModel::data(const QModelIndex &index, int role) const {
    using namespace Qt::StringLiterals;
    if (!index.isValid() || index.row() >= mOrder.size()) {
        return {};
    }

    const ModEntry *mod = mStore->find(mOrder.at(index.row()));
    if (!mod) {
        return {};
    }

    switch (role) {
    case NameRole:
        return mod->getName().toString();
    case VersionRole:
        return QString::fromStdString(mod->getVersion().to_string());
    case AuthorRole:
        return mod->getAuthors();
    case UpdateVersionRole:
        if (const auto updateVersion = mod->getUpdate(); updateVersion) {
            return QString::fromStdString(updateVersion->mModVersion.to_string());
        }
        return QString{};
    case TagsRole:
        return mInfoCache->getModTags(mod->getId().toString());
    case UrlRole:
        return mod->getUrl();
    case SideRole:
        return mod->getSide().toString();
    case IconRole: {
        return u"image://modicon/%1?file=%2&url=%3"_s.arg(
            *mod, QString::fromLatin1(QUrl::toPercentEncoding(mod->getFileInfo().absoluteFilePath())),
            QString::fromLatin1(QUrl::toPercentEncoding(mod->getLogoUrl().toString())));
    }
    case IdRole:
        return mod->getId().toString();
    case FavoriteRole:
        return mod->isFavorite();
    case SelectRole:
        return mod->isSelected();
    case DescriptionRole:
        return mod->getDescription().toString();
    case DependenciesRole:
        return mod->getDependencies();
    case DisabledRole:
        return mod->isDisabled();
    default:
        return {};
    }
}

QHash<int, QByteArray> LocalModListModel::roleNames() const {
    using namespace Qt::StringLiterals;
    QHash<int, QByteArray> names;
    names.insert(NameRole, "modName"_ba);
    names.insert(VersionRole, "modVersion"_ba);
    names.insert(AuthorRole, "modAuthor"_ba);
    names.insert(UpdateVersionRole, "modUpdateVersion"_ba);
    names.insert(TagsRole, "modTags"_ba);
    names.insert(UrlRole, "modUrl"_ba);
    names.insert(SideRole, "modSide"_ba);
    names.insert(IconRole, "modThumbnail"_ba);
    names.insert(IdRole, "modId"_ba);
    names.insert(FavoriteRole, "isFavoriteMod"_ba);
    names.insert(SelectRole, "isModSelected"_ba);
    names.insert(DescriptionRole, "modDescription"_ba);
    names.insert(DependenciesRole, "modDependencies"_ba);
    names.insert(DisabledRole, "isModDisabled"_ba);
    return names;
}

QModelIndex LocalModListModel::indexOf(const QString &modId) const {
    const auto it = mIdToRow.constFind(modId);
    return it == mIdToRow.constEnd() ? QModelIndex{} : index(*it, 0);
}

void LocalModListModel::setStore(IModStore *store) {
    if (mStore) {
        qCWarning(cLocalModListModel, "ModStore already set");
        return;
    }
    // GCOVR_EXCL_START
    if (!store) {
        qCFatal(cLocalModListModel, "ModStore is null");
        return;
    }
    // GCOVR_EXCL_STOP

    mStore = store;
    connect(store, &IModStore::modAdded, this, &LocalModListModel::onModAdded);
    connect(store, &IModStore::modUpdated, this, &LocalModListModel::onModUpdated);
    connect(store, &IModStore::modsReloading, this, &LocalModListModel::onModsReloading);
    connect(store, &IModStore::modRemoved, this, &LocalModListModel::onModRemoved);
    connect(store, &IModStore::modDisabledStateChanged, this, &LocalModListModel::onModDisabledStateChanged);
    connect(store, &IModStore::modSelected, this, &LocalModListModel::onModSelected);
    connect(store, &IModStore::modOnlineInfoUpdated, this, &LocalModListModel::onModOnlineInfoUpdated);
    connect(store, &IModStore::modFavoriteStateChanged, this, &LocalModListModel::onModFavoriteStateChanged);
}

void LocalModListModel::setInfoCache(IModInfoCache *infoCache) {
    if (mInfoCache) {
        qCWarning(cLocalModListModel, "ModInfoCache already set");
        return;
    }
    // GCOVR_EXCL_START
    if (!infoCache) {
        qCFatal(cLocalModListModel, "ModInfoCache is null");
        return;
    }
    // GCOVR_EXCL_STOP

    mInfoCache = infoCache;
    connect(mInfoCache, &IModInfoCache::modsDetailsStored, this, &LocalModListModel::onModsDetailsStored);
}

void LocalModListModel::onModAdded(QStringView modId) {
    if (mIdToRow.contains(modId)) {
        qCDebug(cLocalModListModel, "Mod %s is already in the model", qUtf8Printable(modId.toString()));
        return;
    }

    const QString modIdStr = modId.toString();
    const int row = static_cast<int>(mOrder.size());
    beginInsertRows({}, row, row);
    mOrder.append(modIdStr);
    mIdToRow.insert(modIdStr, row);
    endInsertRows();
    qCDebug(cLocalModListModel, "Mod %s inserted at row %d", qUtf8Printable(modIdStr), row);
}

void LocalModListModel::onModUpdated(QStringView modId) {
    const auto it = mIdToRow.constFind(modId);
    if (it == mIdToRow.constEnd()) {
        qCDebug(cLocalModListModel, "Update for mod %s outside the model", qUtf8Printable(modId.toString()));
        return;
    }
    const QModelIndex idx = index(*it);
    // only roles which are read from local zip
    emit dataChanged(
        idx, idx, {NameRole, VersionRole, AuthorRole, SideRole, IconRole, IdRole, DescriptionRole, DependenciesRole});
}

void LocalModListModel::onModsReloading() {
    if (mOrder.isEmpty()) {
        return;
    }
    qCDebug(cLocalModListModel, "Dropping %lld rows for reload", static_cast<long long>(mOrder.size()));
    beginRemoveRows({}, 0, static_cast<int>(mOrder.size() - 1));
    mOrder.clear();
    mIdToRow.clear();
    endRemoveRows();
}

void LocalModListModel::onModRemoved(QStringView modId) {
    const auto it = mIdToRow.constFind(modId);
    if (it == mIdToRow.constEnd()) {
        qCDebug(cLocalModListModel, "Removal of mod %s outside the model", qUtf8Printable(modId.toString()));
        return;
    }

    const int row = *it;
    qCDebug(cLocalModListModel, "Mod %s removed from row %d", qUtf8Printable(modId.toString()), row);
    beginRemoveRows({}, row, row);
    mIdToRow.erase(it);
    mOrder.removeAt(row);
    // rows below the removed one move up by one
    for (qsizetype i = row; i < mOrder.size(); ++i) {
        mIdToRow[mOrder.at(i)] = static_cast<int>(i);
    }
    endRemoveRows();
}

void LocalModListModel::onModsDetailsStored(QSet<QString> storedModsDetails) {
    for (const QString &modId : storedModsDetails) {
        const auto it = mIdToRow.constFind(modId);
        if (it == mIdToRow.constEnd()) {
            qCDebug(cLocalModListModel, "Mod %s details stored outside the model", qUtf8Printable(modId));
            continue;
        }

        const QModelIndex idx = index(*it);
        emit dataChanged(idx, idx, {TagsRole});
    }
}

void LocalModListModel::onModDisabledStateChanged(const QString &modId) {
    const auto it = mIdToRow.constFind(modId);
    if (it == mIdToRow.constEnd()) {
        qCDebug(cLocalModListModel, "Disabled state changed for mod %s outside the model", qUtf8Printable(modId));
        return;
    }
    const QModelIndex idx = index(*it);
    emit dataChanged(idx, idx, {DisabledRole});
}

void LocalModListModel::onModSelected(const QString &modId) {
    const auto it = mIdToRow.constFind(modId);
    if (it == mIdToRow.constEnd()) {
        qCDebug(cLocalModListModel, "Select state changed for mod %s outside the model", qUtf8Printable(modId));
        return;
    }
    const QModelIndex idx = index(*it);
    emit dataChanged(idx, idx, {SelectRole});
}

void LocalModListModel::onModOnlineInfoUpdated(const QString &modId) {
    const auto it = mIdToRow.constFind(modId);
    if (it == mIdToRow.constEnd()) {
        qCDebug(cLocalModListModel, "Online info changed for mod %s outside the model", qUtf8Printable(modId));
        return;
    }
    const QModelIndex idx = index(*it);
    emit dataChanged(idx, idx,
                     {
                         UpdateVersionRole, UrlRole,
                         IconRole // if mod has no local icon, refresh with online icon
                     });
}

void LocalModListModel::onModFavoriteStateChanged(const QString &modId) {
    const auto it = mIdToRow.constFind(modId);
    if (it == mIdToRow.constEnd()) {
        qCDebug(cLocalModListModel, "Favorite state changed for mod %s outside the model", qUtf8Printable(modId));
        return;
    }
    const QModelIndex idx = index(*it);
    emit dataChanged(idx, idx, {FavoriteRole});
}
} // namespace vsmm