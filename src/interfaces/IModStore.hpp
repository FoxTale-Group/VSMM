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
#include <QDir>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <cstdint>

namespace vsmm {
class INTERFACES_EXPORT IModStore : public QObject {
    Q_OBJECT

  public:
    enum class ModLoadType : std::uint8_t { Init = 0, GUI, Update };
    // which files in a mods dir are mods, shared by the scan and the watcher
    static constexpr QLatin1StringView MOD_FILE_PATTERN{"*.zip"};
    static constexpr QDir::Filters MOD_FILE_TYPES{QDir::Files | QDir::Readable | QDir::NoDotAndDotDot};

    explicit IModStore(QObject *parent = nullptr) : QObject{parent} {}
    ~IModStore() override;

    virtual void add(ModLocalInfo localModInfo, ModLoadType loadType) = 0;
    virtual void updateOnline(const QString &id, ModOnlineInfo onlineInfo) = 0;
    [[nodiscard]] virtual const ModEntry *find(const QString &id) const = 0;

  signals:
    void modAdded(QStringView modId);            // used by localmodlistmodel
    void modUpdated(QStringView modId);          // used by localmodlistmodel
    void modsReloading();                        // used by localmodlistmodel, modloader & imgprovider
    void modRemoved(QStringView modId);          // used by localmodlistmodel & imgprovider
    void modUpdateRequested(QStringList modIds); // used by modloader & modupdatemodel
    void modUpdateProgress(QStringView modId, qint64 received, qint64 total); // used by modupdatemodel
    void modUpdateInstalling(QStringView modId);                              // used by modupdatemodel
    void modUpdateFinished(QStringView modId);                                // used by modupdatemodel
    void modUpdateFailed(QStringView modId, QString reason);                  // used by modupdatemodel
    void modsLoaded();                                  // loader has nothing left in progress, used by modupdatemodel
    void modFileFound(const QString &path);             // a zip in a mods dir to load, used by modloader
    void modDisabledStateChanged(const QString &modId); // used by localmodlistmodel
    void modSelected(const QString &modId);             // used by localmodlistmodel
    void modOnlineInfoUpdated(const QString &modId);    // used by localmodlistmodel
    void modFavoriteStateChanged(const QString &modId); // used by localmodlistmodel

  public slots:
    virtual void onModsReloaded() = 0;
    virtual void onModUpdateProgress(const QString &modId, qint64 received, qint64 total) = 0;
    virtual void onModUpdateFailed(QString modId, QString reason) = 0;
};
} // namespace vsmm
