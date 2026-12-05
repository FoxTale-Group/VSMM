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

#include <InterfacesExport.hpp>
#include <ModEntry.hpp>
#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <optional>

namespace vsmm {
class INTERFACES_EXPORT IModInfoCache : public QObject {
    Q_OBJECT

  public:
    explicit IModInfoCache(QObject *parent = nullptr) : QObject{parent} {}
    ~IModInfoCache() override;
    [[nodiscard]] virtual std::optional<ModOnlineInfo> getModInfo(const QString &modId) const = 0;
    virtual void storeModsDetails(QHash<QString, ModOnlineInfo> onlineModInfos) = 0;
    virtual void storeModList(QByteArray modList) = 0;
    [[nodiscard]] virtual QStringList getModTags(const QString &modId) const = 0;
    // ids of stored details whose lastreleased differs from the stored list
    [[nodiscard]] virtual QStringList staleModIds() const = 0;
    // invalid when no list is stored
    [[nodiscard]] virtual QDateTime modListStoredAt() const = 0;

  signals:
    // every storeModList call, stored is false when nothing was written
    void modListStored(bool stored);

    // ids whose details the writer stored, sent from the writer thread
    void modsDetailsStored(QSet<QString> stored);
};
} // namespace vsmm
