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

#include <IConfig.hpp>
#include <IGameMngr.hpp>
#include <IModStore.hpp>
#include <ModEntry.hpp>
#include <ModStoreExport.hpp>

#include <QHash>
#include <QObject>
#include <QObjectBindableProperty>
#include <QSet>
#include <QString>
#include <QStringList>
#include <qqmlintegration.h>

#include <memory>

namespace vsmm {
namespace modstore {
class ModFilesTracker;
}

class MODSTORE_EXPORT ModStore : public IModStore {
    Q_OBJECT
    QML_NAMED_ELEMENT(ModStore)
    QML_SINGLETON
    Q_PROPERTY(int installedModsCount READ modsCount BINDABLE bindableInstalledCount)
    Q_PROPERTY(int updatesCount READ modUpdatesCount BINDABLE bindableUpdatesCount)
    Q_PROPERTY(bool workPending READ isWorkPending BINDABLE bindableWorkPending)
    Q_PROPERTY(int modsSelected READ modsSelected BINDABLE bindableModsSelected)
    Q_PROPERTY(int enabledModsCount READ enabledModsCount BINDABLE bindableEnabledCount)

  public:
    explicit ModStore(QObject *parent = nullptr);
    ~ModStore() override;

    void setConfig(IConfig *config);
    void setGameMngr(IGameMngr *gameMngr);

    void add(ModLocalInfo localModInfo, ModLoadType loadType) override;
    void updateOnline(const QString &id, ModOnlineInfo onlineInfo) override;
    Q_INVOKABLE void update(const QString &id);
    Q_INVOKABLE void updateAll();
    Q_INVOKABLE void updateSelected();
    Q_INVOKABLE void selectMod(const QString &id, bool select);
    Q_INVOKABLE void selectMods(const QStringList &ids, bool select);
    Q_INVOKABLE void selectModsAll(bool select);
    Q_INVOKABLE void setFavorite(const QString &id, bool favorite);
    Q_INVOKABLE void setSelectedFavorite(bool favorite);
    Q_INVOKABLE void remove(const QString &id);

    [[nodiscard]] bool contains(const QString &id) const;
    [[nodiscard]] const ModEntry *find(const QString &id) const override;
    [[nodiscard]] int modsCount() const;
    [[nodiscard]] int modUpdatesCount() const;
    [[nodiscard]] bool isWorkPending() const;
    [[nodiscard]] int enabledModsCount() const;

    [[nodiscard]] QBindable<int> bindableModsSelected() const;
    [[nodiscard]] QBindable<bool> bindableWorkPending() const;
    [[nodiscard]] QBindable<int> bindableUpdatesCount() const;
    [[nodiscard]] QBindable<int> bindableEnabledCount() const;
    [[nodiscard]] QBindable<int> bindableInstalledCount() const;

  public slots:
    void onModsReloaded() override;
    void onModUpdateProgress(const QString &modId, qint64 received, qint64 total) override;
    void onModUpdateFailed(QString modId, QString reason) override;

  private slots:
    void onModsDirChanged();
    void onModFilesChanged(const QStringList &found, const QStringList &removed);
    void onDisabledModChanged();

  private:
    enum class UpdateType : quint8 { One = 0, Selected, All };

    void update(UpdateType updateType, const QString &modId = {});
    [[nodiscard]] int modsSelected() const;
    void addOnInit(ModLocalInfo localModInfo);
    void addFromGUI(ModLocalInfo localModInfo);
    void updateMod(ModLocalInfo localModInfo);
    void selectMod(ModEntry &mod, bool select);
    [[nodiscard]] bool setFavorite(ModEntry &mod, bool favorite);
    static void toUniqueFileName(QString &name);
    // entry whose zip is at that path
    [[nodiscard]] QHash<QString, ModEntry>::iterator findByFile(const QString &absoluteFilePath);
    // also reloads its duplicates if any
    void removeEntry(QHash<QString, ModEntry>::iterator it);

    QHash<QString, ModEntry> mMods;

    // either update happening or mods are being reloaded
    Q_OBJECT_BINDABLE_PROPERTY_WITH_ARGS(ModStore, bool, mWorkPending, true)

    // count of selected mods
    Q_OBJECT_BINDABLE_PROPERTY(ModStore, int, mModsSelected)

    // count of mods with updates
    Q_OBJECT_BINDABLE_PROPERTY(ModStore, int, mUpdatesCount)

    // count of enabled mods
    Q_OBJECT_BINDABLE_PROPERTY(ModStore, int, mEnabledCount)

    // count of installed mods
    Q_OBJECT_COMPUTED_PROPERTY(ModStore, int, mInstalledCount, &ModStore::modsCount)

    IConfig *mConfig{nullptr};
    IGameMngr *mGameMngr{nullptr};
    QSet<QString> mFavoriteMods;

    std::unique_ptr<modstore::ModFilesTracker> mFilesTracker;
};
} // namespace vsmm
