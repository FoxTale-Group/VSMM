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

#include "ModStoreTestUtils.hpp"

#include <ConfigMock.hpp>
#include <GameMngrMock.hpp>
#include <ModStore.hpp>

#include <QLoggingCategory>
#include <QMetaProperty>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <cstdint>
#include <memory>
#include <optional>

using namespace Qt::StringLiterals;
using namespace vsmm::test;

class ModStoreUnitTest : public QObject {
    Q_OBJECT

    static constexpr auto GAME_VERSION = "1.22.5";

    // which store call a data row makes
    enum UpdateCall : std::uint8_t { One, All, Selected };

    // a QString, updateOnline and find take one, and QStringView cannot be built from a latin1 literal
    [[nodiscard]] static QString modId() { return u"carryon"_s; }

    // only this component logs, and no tracing unless a test asks for it
    static void onlyStoreLogs() { QLoggingCategory::setFilterRules(u"*=false\nmodstore=true\nmodstore.debug=false"_s); }

    std::unique_ptr<QTemporaryDir> mTempDir;
    std::unique_ptr<vsmm::ConfigMock> mConfig;
    std::unique_ptr<vsmm::GameMngrMock> mGameMngr;
    std::unique_ptr<vsmm::ModStore> mStore;

    [[nodiscard]] QDir modsDir() const { return QDir{mTempDir->filePath(u"mods"_s)}; }
    // stands in for wherever a zip is picked up from, a download or a second mods folder
    [[nodiscard]] QDir stagingDir() const { return QDir{mTempDir->filePath(u"staging"_s)}; }

    void setComponents() {
        mStore->setConfig(mConfig.get());
        mStore->setGameMngr(mGameMngr.get());
    }

    void addMod(const QDir &from, const QString &id, const QString &version,
                vsmm::ModStore::ModLoadType loadType = vsmm::ModStore::ModLoadType::Init) {
        mStore->add(localInfo(id, version, writeStubZip(from, u"%1-%2.zip"_s.arg(id, version))), loadType);
    }

    // the online answer the API would give for a mod that has a newer release for this game version
    [[nodiscard]] static vsmm::ModOnlineInfo withNewerRelease() {
        return onlineInfo({release(u"1.1.0"_s, {u"1.22.0"_s})});
    }
    // a release older than what is installed, so the mod reads as current
    [[nodiscard]] static vsmm::ModOnlineInfo withoutNewerRelease() {
        return onlineInfo({release(u"0.9.0"_s, {u"1.22.0"_s})});
    }

    // per-mod update results in emit order, as the update model sees them
    void trackUpdateResults(QStringList &events) {
        connect(mStore.get(), &vsmm::ModStore::modUpdateInstalling, this,
                [&events](QStringView id) { events.append(u"installing:"_s + id); });
        connect(mStore.get(), &vsmm::ModStore::modUpdateFinished, this,
                [&events](QStringView id) { events.append(u"finished:"_s + id); });
        connect(mStore.get(), &vsmm::ModStore::modUpdateFailed, this,
                [&events](QStringView id, const QString &reason) { events.append(u"failed:%1:%2"_s.arg(id, reason)); });
    }

    // the loader is done with the scan, true when no work is left
    [[nodiscard]] bool finishScan() {
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mods reloaded: %1 installed, %2 with updates"_s
                                                       .arg(mStore->modsCount())
                                                       .arg(mStore->modUpdatesCount())));
        mStore->onModsReloaded();
        return !mStore->isWorkPending();
    }

    // the reload a mods dir change starts, it lists the known zips and arms the watch
    void watchModsDirs() {
        setComponents();
        QTest::ignoreMessage(QtInfoMsg, "Reloading mods");
        emit mGameMngr->modsDirsChanged();
    }

    // ids from a per-mod signal, sorted because the store has no fixed order
    [[nodiscard]] static QStringList sortedIds(const QSignalSpy &spy) {
        QStringList ids;
        for (const QList<QVariant> &args : spy) {
            ids.append(args.at(0).toString());
        }
        ids.sort();
        return ids;
    }

    [[nodiscard]] static QStringList foundPaths(const QSignalSpy &found) {
        QStringList paths;
        for (const QList<QVariant> &args : found) {
            paths.append(args.at(0).toString());
        }
        return paths;
    }

    // a scan that kept the newer zip and dropped the older one
    void scanBothVersions() {
        const QFileInfo newer = writeStubZip(modsDir(), u"carryon-2.0.0.zip"_s);
        const QFileInfo older = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        watchModsDirs();
        mStore->add(localInfo(modId(), u"2.0.0"_s, newer), vsmm::ModStore::ModLoadType::Init);
        QTest::ignoreMessage(QtInfoMsg,
                             qPrintable(u"Mod carryon@1.0.0 already has newer version in mods folder %1"_s.arg(
                                 modsDir().absolutePath())));
        mStore->add(localInfo(modId(), u"1.0.0"_s, older), vsmm::ModStore::ModLoadType::Init);
    }

  private slots:
    void init() {
        onlyStoreLogs();

        mTempDir = std::make_unique<QTemporaryDir>();
        QVERIFY(mTempDir->isValid());
        QVERIFY(QDir{mTempDir->path()}.mkpath(u"mods"_s));
        QVERIFY(QDir{mTempDir->path()}.mkpath(u"staging"_s));

        mConfig = std::make_unique<vsmm::ConfigMock>();
        mGameMngr = std::make_unique<vsmm::GameMngrMock>();
        mStore = std::make_unique<vsmm::ModStore>();

        // primed before connecting, modsDirsChanged would otherwise reload the store mid-setup
        mGameMngr->setModsDirs({modsDir()});
        mGameMngr->setGameVersion(ver(GAME_VERSION));
    }

    void cleanup() {
        mStore.reset();
        mGameMngr.reset();
        mConfig.reset();
        mTempDir.reset();
    }

    void freshStoreIsEmptyAndWaitsForTheFirstScan() {
        QCOMPARE(mStore->modsCount(), 0);
        QCOMPARE(mStore->modUpdatesCount(), 0);
        QVERIFY(!mStore->contains(modId()));
        QVERIFY(mStore->find(modId()) == nullptr);
        // nothing has been scanned yet, so the GUI must not offer a reload
        QVERIFY(mStore->isWorkPending());
    }

    // set-once: a second call must not rewire, or reloads would arrive from a stale manager
    void secondGameMngrIsRefused() {
        setComponents();
        vsmm::GameMngrMock other;

        QTest::ignoreMessage(QtWarningMsg, "GameMngr already set");
        mStore->setGameMngr(&other);

        QSignalSpy reloading{mStore.get(), &vsmm::ModStore::modsReloading};
        other.setModsDirs({stagingDir()});
        QCOMPARE(reloading.count(), 0);

        QTest::ignoreMessage(QtInfoMsg, "Reloading mods");
        mGameMngr->setModsDirs({modsDir()});
        QCOMPARE(reloading.count(), 1);
    }

    void secondConfigIsRefused() {
        setComponents();
        vsmm::ConfigMock other;

        QTest::ignoreMessage(QtWarningMsg, "Config already set");
        mStore->setConfig(&other);
    }

    // a mod picked in the GUI comes from outside the mods dir, the store installs it
    void guiAddCopiesTheZipIntoTheModsDirAndPointsTheEntryAtIt() {
        setComponents();
        QStringList added;
        connect(mStore.get(), &vsmm::ModStore::modAdded, this,
                [&added](QStringView id) { added.append(id.toString()); });
        const ChangeCounter changed{mStore->bindableInstalledCount()};

        const QFileInfo zip = writeStubZip(stagingDir(), u"carryon-1.0.0.zip"_s);
        QVERIFY(zip.exists());
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::GUI);

        QCOMPARE(added, QStringList{modId()});
        QCOMPARE(changed.count(), 1);
        QCOMPARE(mStore->modsCount(), 1);
        QCOMPARE(mStore->property("installedModsCount").toInt(), 1);
        const vsmm::ModEntry *mod = mStore->find(modId());
        QVERIFY(mod != nullptr);
        QCOMPARE(str(mod->getVersion()), u"1.0.0"_s);
        QVERIFY(modsDir().exists(u"carryon-1.0.0.zip"_s));
        // the entry names the copy the store owns, remove() deletes whatever it points at
        QCOMPARE(mod->getFileInfo().absoluteFilePath(), modsDir().absoluteFilePath(u"carryon-1.0.0.zip"_s));
    }

    void modWithoutAnIdIsRefused() {
        setComponents();
        const QFileInfo zip = writeStubZip(stagingDir(), u"nameless.zip"_s);
        QTest::ignoreMessage(QtWarningMsg,
                             qPrintable(u"Refusing mod without an id from %1"_s.arg(zip.absoluteFilePath())));

        mStore->add(localInfo(QString{}, u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::GUI);

        QCOMPARE(mStore->modsCount(), 0);
        QVERIFY(!modsDir().exists(u"nameless.zip"_s));
    }

    // no mods dir means nowhere to put the zip, so the entry is dropped rather than stored unbacked
    void guiAddIsRefusedWhenNoModsDirIsConfigured() {
        mGameMngr->setModsDirs({});
        setComponents();
        QTest::ignoreMessage(QtCriticalMsg, "No mods dir to add carryon@1.0.0 to");

        addMod(stagingDir(), modId(), u"1.0.0"_s, vsmm::ModStore::ModLoadType::GUI);

        QCOMPARE(mStore->modsCount(), 0);
    }

    // another mod already owns the file name, the zip still has to land inside the mods dir
    void guiAddUsesAUniqueNameWhenTheFileNameIsTaken() {
        setComponents();
        QVERIFY(writeStubZip(modsDir(), u"mod.zip"_s).exists());
        const QFileInfo zip = writeStubZip(stagingDir(), u"mod.zip"_s);

        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::GUI);

        QVERIFY(mStore->contains(modId()));
        const QFileInfo installed = mStore->find(modId())->getFileInfo();
        QCOMPARE(installed.absolutePath(), modsDir().absolutePath());
        QVERIFY(installed.exists());
        // the other mod's zip is untouched, the new one sits beside it under a generated name
        QVERIFY(installed.fileName() != u"mod.zip"_s);
        QCOMPARE(modsDir().entryList(QStringList{u"*.zip"_s}, QDir::Files).size(), 2);
    }

    // a scanned zip is already installed, the init path must not touch the disk at all
    void initStoresTheScannedZipWhereItWasFound() {
        setComponents();
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);

        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);

        QCOMPARE(mStore->find(modId())->getFileInfo().absoluteFilePath(), zip.absoluteFilePath());
        // no second copy under a generated name either
        QCOMPARE(modsDir().entryList(QStringList{u"*.zip"_s}, QDir::Files), QStringList{u"carryon-1.0.0.zip"_s});
    }

    // an entry pointing at a file that was never installed would delete the user's own copy on remove()
    void guiAddIsDroppedWhenTheZipCannotBeInstalled() {
        SKIP_WITHOUT_DIR_PERMISSIONS();
        setComponents();
        const QFileInfo zip = writeStubZip(stagingDir(), u"carryon-1.0.0.zip"_s);
        QVERIFY(QFile::setPermissions(modsDir().absolutePath(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        QTest::ignoreMessage(QtCriticalMsg, qPrintable(u"Failed to copy mod carryon@1.0.0 to %1"_s.arg(
                                                modsDir().absoluteFilePath(u"carryon-1.0.0.zip"_s))));

        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::GUI);

        // restored before the assertions, cleanup has to be able to delete the dir
        QVERIFY(QFile::setPermissions(modsDir().absolutePath(),
                                      QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QVERIFY(!mStore->contains(modId()));
        QCOMPARE(mStore->modsCount(), 0);
    }

    // two versions of one mod can sit in the mods folder, the newer one already in the store wins
    void olderDuplicateIsIgnored() {
        setComponents();
        addMod(modsDir(), modId(), u"1.2.0"_s);
        QStringList updated;
        connect(mStore.get(), &vsmm::ModStore::modUpdated, this,
                [&updated](QStringView id) { updated.append(id.toString()); });

        QTest::ignoreMessage(QtInfoMsg,
                             qPrintable(u"Mod carryon@1.0.0 already has newer version in mods folder %1"_s.arg(
                                 modsDir().absolutePath())));
        addMod(modsDir(), modId(), u"1.0.0"_s);

        QCOMPARE(mStore->modsCount(), 1);
        QCOMPARE(str(mStore->find(modId())->getVersion()), u"1.2.0"_s);
        QVERIFY(updated.isEmpty());
    }

    // the scan finds both versions in the folder, the entry follows the newer zip and no file moves
    void initReplacesTheEntryWithTheNewerZipWithoutTouchingDisk() {
        setComponents();
        const QFileInfo older = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        mStore->add(localInfo(modId(), u"1.0.0"_s, older), vsmm::ModStore::ModLoadType::Init);

        QStringList updated;
        connect(mStore.get(), &vsmm::ModStore::modUpdated, this,
                [&updated](QStringView id) { updated.append(id.toString()); });

        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(modsDir(), modId(), u"1.1.0"_s);

        QCOMPARE(updated, QStringList{modId()});
        QCOMPARE(mStore->modsCount(), 1);
        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(str(mod->getVersion()), u"1.1.0"_s);
        QCOMPARE(mod->getFileInfo().absoluteFilePath(), modsDir().absoluteFilePath(u"carryon-1.1.0.zip"_s));
        // a scan never deletes, the superseded zip is still there for the next one to find
        QVERIFY(QFile::exists(older.absoluteFilePath()));
    }

    // favorites are read once when the config is set, long before the scan finds the mod
    void favoriteFromTheConfigIsAppliedWhenTheModShowsUp() {
        mConfig->setFavorites({modId()});
        setComponents();

        addMod(modsDir(), modId(), u"1.0.0"_s);

        QVERIFY(mStore->find(modId())->isFavorite());
    }

    void setFavoriteWritesTheWholeSetBackToTheConfig() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        const QSignalSpy changed{mStore.get(), &vsmm::ModStore::modFavoriteStateChanged};

        mStore->setFavorite(modId(), true);

        QVERIFY(mStore->find(modId())->isFavorite());
        QCOMPARE(mConfig->getFavorites(), QStringList{modId()});
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.at(0).at(0).toString(), modId());

        mStore->setFavorite(modId(), false);

        QVERIFY(!mStore->find(modId())->isFavorite());
        QVERIFY(mConfig->getFavorites().isEmpty());
    }

    void onlineInfoForAnUnknownModIsRefused() {
        setComponents();
        const QString unknown = u"ghost"_s;
        QTest::ignoreMessage(QtWarningMsg, "Online info for unknown mod ghost");

        mStore->updateOnline(unknown, withNewerRelease());

        QCOMPARE(mStore->modsCount(), 0);
    }

    void updateOnlineLayersTheApiInfoOnTheInstalledMod() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        const QSignalSpy updated{mStore.get(), &vsmm::ModStore::modUpdated};
        const QSignalSpy onlineUpdated{mStore.get(), &vsmm::ModStore::modOnlineInfoUpdated};
        const ChangeCounter changed{mStore->bindableUpdatesCount()};

        mStore->updateOnline(modId(), withNewerRelease());

        const vsmm::ModEntry *mod = mStore->find(modId());
        QVERIFY(mod->getUpdate());
        QCOMPARE(str(mod->getUpdate()->mModVersion), u"1.1.0"_s);
        // the name read out of the zip stays
        QCOMPARE(mod->getName(), u"carryon (local)"_s);
        QCOMPARE(mStore->modUpdatesCount(), 1);
        QCOMPARE(mStore->property("updatesCount").toInt(), 1);
        // only the online roles refresh, the local ones did not change
        QCOMPARE(updated.count(), 0);
        QCOMPARE(onlineUpdated.count(), 1);
        QCOMPARE(onlineUpdated.at(0).at(0).toString(), modId());
        QCOMPARE(changed.count(), 1);
    }

    // the trap: an unknown game version reads as 0.1.0, nothing matches it and every mod looks current
    void unknownGameVersionSilentlyDisablesUpdateDetection() {
        mGameMngr->setGameVersion(std::nullopt);
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);

        mStore->updateOnline(modId(), withNewerRelease());

        QVERIFY(!mStore->find(modId())->getUpdate());
        QCOMPARE(mStore->modUpdatesCount(), 0);
    }

    void prereleasesCountAsUpdatesOnlyWhenTheConfigSaysSo_data() {
        QTest::addColumn<bool>("includePrerelease");
        QTest::addColumn<bool>("expectedUpdate");

        QTest::newRow("prerelease-included") << true << true;
        QTest::newRow("prerelease-excluded") << false << false;
    }

    void prereleasesCountAsUpdatesOnlyWhenTheConfigSaysSo() {
        QFETCH(const bool, includePrerelease);
        QFETCH(const bool, expectedUpdate);

        vsmm::GeneralSettings general;
        general.includeModPrerelease = includePrerelease;
        mConfig->setGeneral(general);
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);

        mStore->updateOnline(modId(), onlineInfo({release(u"1.1.0-rc.1"_s, {u"1.22.0"_s})}));

        QCOMPARE(mStore->find(modId())->getUpdate() != nullptr, expectedUpdate);
    }

    // the mods dirs changing is what drives a rescan, the store drops everything it holds
    void modsDirChangeReloadsTheStore() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        QVERIFY(finishScan());
        mStore->updateOnline(modId(), withNewerRelease());
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        const ChangeCounter updates{mStore->bindableUpdatesCount()};
        const ChangeCounter enabled{mStore->bindableEnabledCount()};
        const ChangeCounter installed{mStore->bindableInstalledCount()};
        QSignalSpy reloading{mStore.get(), &vsmm::ModStore::modsReloading};
        const ChangeCounter work{mStore->bindableWorkPending()};

        QTest::ignoreMessage(QtInfoMsg, "Reloading mods");
        mGameMngr->setModsDirs({modsDir(), stagingDir()});

        QCOMPARE(reloading.count(), 1);
        QCOMPARE(work.count(), 1);
        QCOMPARE(mStore->modsCount(), 0);
        QVERIFY(mStore->isWorkPending());
        QCOMPARE(selected.count(), 1);
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
        QCOMPARE(updates.count(), 1);
        QCOMPARE(mStore->property("updatesCount").toInt(), 0);
        QCOMPARE(enabled.count(), 1);
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 0);
        QCOMPARE(installed.count(), 1);
        QCOMPARE(mStore->property("installedModsCount").toInt(), 0);
    }

    void everyScanClearsWorkOnceItEnds() {
        setComponents();
        const ChangeCounter work{mStore->bindableWorkPending()};

        for (int scan = 0; scan < 3; ++scan) {
            QTest::ignoreMessage(QtInfoMsg, "Reloading mods");
            emit mGameMngr->modsDirsChanged();
            QVERIFY(mStore->isWorkPending());
            QTest::ignoreMessage(QtInfoMsg, "Mods reloaded: 0 installed, 0 with updates");
            mStore->onModsReloaded();
            QVERIFY(!mStore->isWorkPending());
        }

        // work is pending from the start, so the first reload changes nothing
        QCOMPARE(work.count(), 5);
    }

    void updateWithNothingToDoLeavesWorkClear_data() {
        QTest::addColumn<bool>("newer");
        QTest::addColumn<int>("call");
        QTest::addColumn<QString>("id");
        QTest::addColumn<int>("type");
        QTest::addColumn<QString>("message");

        QTest::newRow("unknown-id") << true << int{One} << u"ghost"_s << int{QtWarningMsg}
                                    << u"Mod ghost is not available for update"_s;
        QTest::newRow("no-update") << false << int{One} << modId() << int{QtWarningMsg}
                                   << u"Mod carryon is not available for update"_s;
        QTest::newRow("all-current") << false << int{All} << QString{} << int{QtInfoMsg} << u"No mods to update"_s;
        // carryon is outdated but not marked
        QTest::newRow("nothing-selected") << true << int{Selected} << QString{} << int{QtInfoMsg}
                                          << u"No mods to update"_s;
    }

    void updateWithNothingToDoLeavesWorkClear() {
        QFETCH(const bool, newer);
        QFETCH(const int, call);
        QFETCH(const QString, id);
        QFETCH(const int, type);
        QFETCH(const QString, message);

        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), newer ? withNewerRelease() : withoutNewerRelease());
        QVERIFY(finishScan());
        QSignalSpy requested{mStore.get(), &vsmm::ModStore::modUpdateRequested};
        const ChangeCounter workChanged{mStore->bindableWorkPending()};
        QTest::ignoreMessage(static_cast<QtMsgType>(type), qPrintable(message));

        if (call == One) {
            mStore->update(id);
        } else if (call == All) {
            mStore->updateAll();
        } else {
            mStore->updateSelected();
        }

        QCOMPARE(requested.count(), 0);
        QCOMPARE(workChanged.count(), 0);
        QVERIFY(!mStore->isWorkPending());
    }

    // a scan or another batch is running, a second batch would reset the first one's progress
    void updateWhileWorkIsPendingDoesNothing() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        mStore->selectMod(modId(), true);
        QVERIFY(mStore->isWorkPending());
        QSignalSpy requested{mStore.get(), &vsmm::ModStore::modUpdateRequested};

        QTest::ignoreMessage(QtWarningMsg, "Cannot update now, other work is pending");
        mStore->update(modId());
        QTest::ignoreMessage(QtWarningMsg, "Cannot update now, other work is pending");
        mStore->updateAll();
        QTest::ignoreMessage(QtWarningMsg, "Cannot update now, other work is pending");
        mStore->updateSelected();

        QCOMPARE(requested.count(), 0);
    }

    void updateRequestsTheModAndSetsWorkPending() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        QVERIFY(finishScan());
        QSignalSpy requested{mStore.get(), &vsmm::ModStore::modUpdateRequested};

        QTest::ignoreMessage(QtInfoMsg, "Update requested for (1): carryon");
        mStore->update(modId());

        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toStringList(), QStringList{modId()});
        QVERIFY(mStore->isWorkPending());
    }

    void updateAllRequestsOnlyTheOutdatedModsInOneBatch() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        mStore->updateOnline(u"bees"_s, withoutNewerRelease());
        addMod(modsDir(), u"betterruins"_s, u"1.0.0"_s);
        mStore->updateOnline(u"betterruins"_s, withNewerRelease());
        QVERIFY(finishScan());
        QSignalSpy requested{mStore.get(), &vsmm::ModStore::modUpdateRequested};
        const ChangeCounter workChangedSignal{mStore->bindableWorkPending()};

        QTest::ignoreMessage(QtInfoMsg, "Update requested for (2): betterruins, carryon");
        mStore->updateAll();

        QVERIFY(mStore->isWorkPending());
        QCOMPARE(workChangedSignal.count(), 1);
        QCOMPARE(requested.count(), 1);
        // sorted by id
        QCOMPARE(requested.at(0).at(0).toStringList(), (QStringList{u"betterruins"_s, modId()}));
    }

    void updateSelectedRequestsOnlyTheMarkedOutdatedMods() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        mStore->updateOnline(u"bees"_s, withNewerRelease());
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
        QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        QVERIFY(finishScan());

        const ChangeCounter workChangedSignal{mStore->bindableWorkPending()};
        const QSignalSpy updated{mStore.get(), &vsmm::ModStore::modUpdated};

        mStore->selectMod(modId(), true);

        QCOMPARE(selected.count(), 1);
        QCOMPARE(selected.at(0).at(0).toString(), modId());
        // only the selection role refreshes
        QCOMPARE(updated.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);

        QSignalSpy requested{mStore.get(), &vsmm::ModStore::modUpdateRequested};

        QTest::ignoreMessage(QtInfoMsg, "Update requested for (1): carryon");
        mStore->updateSelected();

        QVERIFY(mStore->isWorkPending());
        QCOMPARE(workChangedSignal.count(), 1);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toStringList(), QStringList{modId()});
    }

    // the loader reports through the store, the update model only listens to the store
    void loaderReportsAreReEmitted() {
        setComponents();
        QList<QList<QVariant>> progress;
        connect(mStore.get(), &vsmm::ModStore::modUpdateProgress, this,
                [&progress](QStringView id, qint64 received, qint64 total) {
                    progress.append({id.toString(), received, total});
                });
        QStringList failed;
        connect(mStore.get(), &vsmm::ModStore::modUpdateFailed, this,
                [&failed](QStringView id, const QString &reason) { failed.append(id.toString() + u':' + reason); });
        QSignalSpy loaded{mStore.get(), &vsmm::ModStore::modsLoaded};

        mStore->onModUpdateProgress(modId(), 10, 100);
        QTest::ignoreMessage(QtWarningMsg, "Update of carryon failed: timeout");
        mStore->onModUpdateFailed(modId(), u"timeout"_s);
        QTest::ignoreMessage(QtInfoMsg, "Mods reloaded: 0 installed, 0 with updates");
        mStore->onModsReloaded();

        QCOMPARE(progress, (QList<QList<QVariant>>{{modId(), qint64{10}, qint64{100}}}));
        QCOMPARE(failed, QStringList{u"carryon:timeout"_s});
        QCOMPARE(loaded.count(), 1);
    }

    void modsNotFavouriteIfDoesntExist() {
        setComponents();

        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->setFavorite("testMod", true);

        QVERIFY(!mConfig->getFavorites().contains("testMod"));
    }

    // installing a mod that is already known is an update, not a second copy
    void guiInstallOfAKnownModReplacesItLikeAnUpdate() {
        // the trash path is the config's call, and a test must not depend on the host having a trash
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        setComponents();
        const QFileInfo installed = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        QStringList added;
        connect(mStore.get(), &vsmm::ModStore::modAdded, this,
                [&added](QStringView id) { added.append(id.toString()); });
        QStringList updated;
        connect(mStore.get(), &vsmm::ModStore::modUpdated, this,
                [&updated](QStringView id) { updated.append(id.toString()); });

        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(stagingDir(), modId(), u"1.1.0"_s, vsmm::ModStore::ModLoadType::GUI);

        // one entry, updated rather than added a second time
        QCOMPARE(mStore->modsCount(), 1);
        QVERIFY(added.isEmpty());
        QCOMPARE(updated, QStringList{modId()});
        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(str(mod->getVersion()), u"1.1.0"_s);
        QCOMPARE(mod->getFileInfo().absoluteFilePath(), modsDir().absoluteFilePath(u"carryon-1.1.0.zip"_s));
        QVERIFY(QFile::exists(installed.absoluteFilePath()));
        // the selection survives the new entry
        QVERIFY(mod->isSelected());
        QCOMPARE(selected.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    void guiInstallOfAnOlderVersionThanInstalledIsIgnored() {
        setComponents();
        addMod(modsDir(), modId(), u"1.1.0"_s);
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        QTest::ignoreMessage(QtWarningMsg, "Got newer or the same version of mod carryon@1.0.0, ignoring");

        addMod(stagingDir(), modId(), u"1.0.0"_s, vsmm::ModStore::ModLoadType::GUI);

        QCOMPARE(mStore->modsCount(), 1);
        QCOMPARE(str(mStore->find(modId())->getVersion()), u"1.1.0"_s);
        QVERIFY(!modsDir().exists(u"carryon-1.0.0.zip"_s));
        QCOMPARE(selected.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    // with the flag on the superseded zip goes to the trash and the update keeps its own name
    void updateWithDeleteOldVersionOnTrashesTheSupersededZip() {
        if (!trashWorksIn(stagingDir())) {
            QSKIP("No trash for this filesystem");
        }
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = true;
        mConfig->setGeneral(general);
        setComponents();
        const QFileInfo installed{modsDir().absoluteFilePath(u"carryon-1.0.0.zip"_s)};
        QVERIFY(writeFile(installed.absoluteFilePath(), "old"));
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        const QString download = stagingDir().absoluteFilePath(u"carryon-1.1.0.zip"_s);
        QVERIFY(writeFile(download, "new"));

        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        mStore->add(localInfo(modId(), u"1.1.0"_s, QFileInfo{download}), vsmm::ModStore::ModLoadType::Update);

        QCOMPARE(modsDir().entryList(QStringList{u"*.zip"_s}, QDir::Files), QStringList{u"carryon-1.1.0.zip"_s});
        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(mod->getFileInfo().absoluteFilePath(), modsDir().absoluteFilePath(u"carryon-1.1.0.zip"_s));
        QCOMPARE(readFile(mod->getFileInfo().absoluteFilePath()), QByteArray{"new"});
    }

    // the generated name is temporary, trashing the old zip frees the wanted one and the update takes it
    void updateReclaimsTheWantedNameAfterTheOldZipIsTrashed() {
        if (!trashWorksIn(stagingDir())) {
            QSKIP("No trash for this filesystem");
        }
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = true;
        mConfig->setGeneral(general);
        setComponents();
        const QFileInfo installed{modsDir().absoluteFilePath(u"carryon.zip"_s)};
        QVERIFY(writeFile(installed.absoluteFilePath(), "old"));
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        const QString download = stagingDir().absoluteFilePath(u"carryon.zip"_s);
        QVERIFY(writeFile(download, "new"));
        QTest::ignoreMessage(QtWarningMsg, qPrintable(u"Mod carryon@1.1.0 update has the same filename as %1"_s.arg(
                                               installed.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");

        mStore->add(localInfo(modId(), u"1.1.0"_s, QFileInfo{download}), vsmm::ModStore::ModLoadType::Update);

        QCOMPARE(modsDir().entryList(QStringList{u"*.zip"_s}, QDir::Files), QStringList{u"carryon.zip"_s});
        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(mod->getFileInfo().absoluteFilePath(), installed.absoluteFilePath());
        QCOMPARE(readFile(mod->getFileInfo().absoluteFilePath()), QByteArray{"new"});
    }

    void updateDownloadForAnUnknownModIsRefused() {
        setComponents();
        QStringList events;
        trackUpdateResults(events);
        QTest::ignoreMessage(QtWarningMsg, "Update downloaded for unknown mod carryon");

        addMod(stagingDir(), modId(), u"1.1.0"_s, vsmm::ModStore::ModLoadType::Update);

        QCOMPARE(mStore->modsCount(), 0);
        QCOMPARE(events, QStringList{u"failed:carryon:Downloaded mod is not installed"_s});
    }

    // the download is not trusted to be newer, the API decides that and the store checks it
    void updateDownloadThatIsNotNewerIsIgnored() {
        setComponents();
        addMod(modsDir(), modId(), u"1.1.0"_s);
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        QStringList events;
        trackUpdateResults(events);
        QTest::ignoreMessage(QtWarningMsg, "Got newer or the same version of mod carryon@1.0.0, ignoring");

        addMod(stagingDir(), modId(), u"1.0.0"_s, vsmm::ModStore::ModLoadType::Update);

        QCOMPARE(str(mStore->find(modId())->getVersion()), u"1.1.0"_s);
        // the stale download never reaches the mods dir
        QVERIFY(!modsDir().exists(u"carryon-1.0.0.zip"_s));
        QCOMPARE(events,
                 (QStringList{u"installing:carryon"_s, u"failed:carryon:Installed version is the same or newer"_s}));
        QCOMPARE(selected.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    void updateDownloadThatCannotBeCopiedIsReported() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        QStringList events;
        trackUpdateResults(events);
        // the download is gone before the store copies it
        const QFileInfo download{stagingDir().absoluteFilePath(u"carryon-1.1.0.zip"_s)};
        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        QTest::ignoreMessage(QtWarningMsg, qPrintable(u"Failed to copy mod carryon@1.1.0 to %1"_s.arg(
                                               modsDir().absoluteFilePath(u"carryon-1.1.0.zip"_s))));

        mStore->add(localInfo(modId(), u"1.1.0"_s, download), vsmm::ModStore::ModLoadType::Update);

        QCOMPARE(str(mStore->find(modId())->getVersion()), u"1.0.0"_s);
        QCOMPARE(events, (QStringList{u"installing:carryon"_s,
                                      u"failed:carryon:Failed to copy the update into the mods folder"_s}));
        QCOMPARE(selected.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    void updateInstallsTheDownloadBesideTheOldZipAndRepointsTheEntry() {
        // the trash path is the config's call, and a test must not depend on the host having a trash
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        setComponents();
        const QFileInfo installed = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        QStringList updated;
        connect(mStore.get(), &vsmm::ModStore::modUpdated, this,
                [&updated](QStringView id) { updated.append(id.toString()); });
        QStringList events;
        trackUpdateResults(events);

        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(stagingDir(), modId(), u"1.1.0"_s, vsmm::ModStore::ModLoadType::Update);

        QCOMPARE(updated, QStringList{modId()});
        QCOMPARE(events, (QStringList{u"installing:carryon"_s, u"finished:carryon"_s}));
        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(str(mod->getVersion()), u"1.1.0"_s);
        // the download lands next to the zip it supersedes, and the entry follows it
        QCOMPARE(mod->getFileInfo().absoluteFilePath(), modsDir().absoluteFilePath(u"carryon-1.1.0.zip"_s));
        QVERIFY(QFile::exists(installed.absoluteFilePath()));
        // still selected, the next bulk action includes it again
        QVERIFY(mod->isSelected());
        QCOMPARE(selected.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    // a mod whose zip name has no version downloads onto its own file name
    void updateWithACollidingFileNameLandsUnderAUniqueName() {
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        setComponents();
        const QFileInfo installed = writeStubZip(modsDir(), u"carryon.zip"_s);
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        const QFileInfo download = writeStubZip(stagingDir(), u"carryon.zip"_s);
        QTest::ignoreMessage(QtWarningMsg, qPrintable(u"Mod carryon@1.1.0 update has the same filename as %1"_s.arg(
                                               installed.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");

        mStore->add(localInfo(modId(), u"1.1.0"_s, download), vsmm::ModStore::ModLoadType::Update);

        QVERIFY(mStore->contains(modId()));
        const QFileInfo stored = mStore->find(modId())->getFileInfo();
        QVERIFY(stored.exists());
        QCOMPARE(stored.absolutePath(), modsDir().absolutePath());
        QVERIFY(stored.fileName() != u"carryon.zip"_s);
        QVERIFY(stored.fileName().endsWith(u".zip"_s));
        // the old zip is untouched, deleteOldModVersion is off
        QVERIFY(QFile::exists(installed.absoluteFilePath()));
    }

    void removeAnnouncesBeforeTheEntryIsGoneAndDeletesTheZip() {
        setComponents();
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        // the list model and the icon cache drop their rows first, so the entry must still be there
        bool presentWhileAnnounced{false};
        connect(mStore.get(), &vsmm::ModStore::modRemoved, this, [this, &presentWhileAnnounced](QStringView id) {
            presentWhileAnnounced = mStore->contains(id.toString());
        });
        const ChangeCounter changed{mStore->bindableInstalledCount()};

        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");
        mStore->remove(modId());

        QVERIFY(presentWhileAnnounced);
        QVERIFY(!mStore->contains(modId()));
        QCOMPARE(mStore->modsCount(), 0);
        QCOMPARE(changed.count(), 1);
        QVERIFY(!QFile::exists(zip.absoluteFilePath()));
        QCOMPARE(selected.count(), 1);
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
    }

    // the row stays rather than pointing at a file the store failed to delete
    void removeKeepsTheModWhenTheZipCannotBeDeleted() {
        setComponents();
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(QFile::remove(zip.absoluteFilePath()));
        mStore->selectMod(modId(), true);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        const ChangeCounter selected{mStore->bindableModsSelected()};
        int announced{0};
        connect(mStore.get(), &vsmm::ModStore::modRemoved, this, [&announced](QStringView) { ++announced; });

        QTest::ignoreMessage(QtCriticalMsg, qPrintable(u"Failed to delete %1"_s.arg(zip.absoluteFilePath())));
        mStore->remove(modId());

        QCOMPARE(announced, 0);
        QVERIFY(mStore->contains(modId()));
        QCOMPARE(mStore->modsCount(), 1);
        QCOMPARE(selected.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    void removalOfAnUnknownModIsRefused() {
        setComponents();
        const ChangeCounter selected{mStore->bindableModsSelected()};
        QTest::ignoreMessage(QtWarningMsg, "Removal requested for unknown mod ghost");

        mStore->remove(u"ghost"_s);

        QCOMPARE(mStore->modsCount(), 0);
        QCOMPARE(selected.count(), 0);
    }

    // a second click on the same star changes nothing and leaves the config alone
    void setFavoriteWithTheSameStateWritesNothing() {
        mConfig->setFavorites({modId()});
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        // tells a skipped write apart from a rewrite of the same set
        mConfig->setFavorites({u"marker"_s});
        const QSignalSpy changed{mStore.get(), &vsmm::ModStore::modFavoriteStateChanged};

        mStore->setFavorite(modId(), true);

        QCOMPARE(changed.count(), 0);
        QCOMPARE(mConfig->getFavorites(), QStringList{u"marker"_s});
    }

    void setSelectedFavoriteAppliesToTheSelectedModsOnly() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        addMod(modsDir(), u"rivers"_s, u"1.0.0"_s);
        mStore->selectMods({modId(), u"bees"_s}, true);
        const QSignalSpy changed{mStore.get(), &vsmm::ModStore::modFavoriteStateChanged};

        mStore->setSelectedFavorite(true);

        QCOMPARE(sortedIds(changed), (QStringList{u"bees"_s, modId()}));
        QVERIFY(mStore->find(modId())->isFavorite());
        QVERIFY(mStore->find(u"bees"_s)->isFavorite());
        QVERIFY(!mStore->find(u"rivers"_s)->isFavorite());
        QStringList favorites = mConfig->getFavorites();
        favorites.sort();
        QCOMPARE(favorites, (QStringList{u"bees"_s, modId()}));

        mStore->setSelectedFavorite(false);

        QCOMPARE(changed.count(), 4);
        QVERIFY(!mStore->find(modId())->isFavorite());
        QVERIFY(!mStore->find(u"bees"_s)->isFavorite());
        QVERIFY(mConfig->getFavorites().isEmpty());
    }

    void setSelectedFavoriteWithoutAChangeWritesNothing_data() {
        QTest::addColumn<bool>("selected");

        QTest::newRow("nothing-selected") << false;
        QTest::newRow("already-favorite") << true;
    }

    void setSelectedFavoriteWithoutAChangeWritesNothing() {
        QFETCH(const bool, selected);
        mConfig->setFavorites({modId()});
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        if (selected) {
            mStore->selectMod(modId(), true);
        }
        // tells a skipped write apart from a rewrite of the same set
        mConfig->setFavorites({u"marker"_s});
        const QSignalSpy changed{mStore.get(), &vsmm::ModStore::modFavoriteStateChanged};

        mStore->setSelectedFavorite(true);

        QCOMPARE(changed.count(), 0);
        QVERIFY(!mStore->find(u"bees"_s)->isFavorite());
        QCOMPARE(mConfig->getFavorites(), QStringList{u"marker"_s});
    }

    void unselectingAModLowersTheCount() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->selectMod(modId(), true);
        const QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        const ChangeCounter count{mStore->bindableModsSelected()};

        mStore->selectMod(modId(), false);

        QCOMPARE(sortedIds(selected), QStringList{modId()});
        QVERIFY(!mStore->find(modId())->isSelected());
        QCOMPARE(count.count(), 1);
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
    }

    // a repeated click must not count the mod twice
    void selectingTheSameStateAgainChangesNothing() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->selectMod(modId(), true);
        const QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        const ChangeCounter count{mStore->bindableModsSelected()};

        mStore->selectMod(modId(), true);

        QCOMPARE(selected.count(), 0);
        QCOMPARE(count.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    void selectingAnUnknownModChangesNothing() {
        setComponents();
        const QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        const ChangeCounter count{mStore->bindableModsSelected()};

        mStore->selectMod(u"ghost"_s, true);

        QCOMPARE(selected.count(), 0);
        QCOMPARE(count.count(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
    }

    void selectModsSelectsOnlyTheListedMods() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        addMod(modsDir(), u"rivers"_s, u"1.0.0"_s);
        const QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        const ChangeCounter count{mStore->bindableModsSelected()};

        mStore->selectMods({modId(), u"bees"_s, u"ghost"_s}, true);

        QCOMPARE(sortedIds(selected), (QStringList{u"bees"_s, modId()}));
        QVERIFY(!mStore->find(u"rivers"_s)->isSelected());
        QCOMPARE(mStore->property("modsSelected").toInt(), 2);
        // one notification for the whole batch
        QCOMPARE(count.count(), 1);
    }

    // an empty shift+click range must not turn into select all
    void selectModsWithoutIdsChangesNothing() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        mStore->selectMod(modId(), true);
        const QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        const ChangeCounter count{mStore->bindableModsSelected()};

        mStore->selectMods({}, true);
        mStore->selectMods({}, false);

        QCOMPARE(selected.count(), 0);
        QCOMPARE(count.count(), 0);
        QVERIFY(mStore->find(modId())->isSelected());
        QVERIFY(!mStore->find(u"bees"_s)->isSelected());
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
    }

    void selectModsAllAppliesToEveryMod() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        addMod(modsDir(), u"rivers"_s, u"1.0.0"_s);
        mStore->selectMod(modId(), true);
        QSignalSpy selected{mStore.get(), &vsmm::ModStore::modSelected};
        const ChangeCounter count{mStore->bindableModsSelected()};

        mStore->selectModsAll(true);

        // carryon was selected already, only the others change
        QCOMPARE(sortedIds(selected), (QStringList{u"bees"_s, u"rivers"_s}));
        QCOMPARE(mStore->property("modsSelected").toInt(), 3);
        QCOMPARE(count.count(), 1);

        selected.clear();
        mStore->selectModsAll(false);

        QCOMPARE(sortedIds(selected), (QStringList{u"bees"_s, modId(), u"rivers"_s}));
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
        QCOMPARE(count.count(), 2);
    }

    // the loader can send the same mod again, for a duplicate zip or a background refresh
    void repeatedOnlineInfoCountsTheUpdateOnce() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        const ChangeCounter changed{mStore->bindableUpdatesCount()};

        mStore->updateOnline(modId(), withNewerRelease());
        mStore->updateOnline(modId(), withNewerRelease());

        QCOMPARE(mStore->property("updatesCount").toInt(), 1);
        QCOMPARE(changed.count(), 1);
    }

    void onlineInfoWithoutTheUpdateLowersTheCount() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        const ChangeCounter changed{mStore->bindableUpdatesCount()};

        mStore->updateOnline(modId(), withoutNewerRelease());

        QVERIFY(!mStore->find(modId())->getUpdate());
        QCOMPARE(mStore->property("updatesCount").toInt(), 0);
        QCOMPARE(changed.count(), 1);
    }

    void replacedModDropsItsUpdateAndKeepsItsSelection_data() {
        QTest::addColumn<int>("loadType");

        QTest::newRow("init") << static_cast<int>(vsmm::ModStore::ModLoadType::Init);
        QTest::newRow("gui") << static_cast<int>(vsmm::ModStore::ModLoadType::GUI);
        QTest::newRow("update") << static_cast<int>(vsmm::ModStore::ModLoadType::Update);
    }

    void replacedModDropsItsUpdateAndKeepsItsSelection() {
        QFETCH(const int, loadType);
        // the trash path is the config's call, and a test must not depend on the host having a trash
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        mStore->selectMod(modId(), true);
        const QSignalSpy onlineUpdated{mStore.get(), &vsmm::ModStore::modOnlineInfoUpdated};
        const ChangeCounter updates{mStore->bindableUpdatesCount()};
        const ChangeCounter selected{mStore->bindableModsSelected()};

        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(stagingDir(), modId(), u"1.1.0"_s, static_cast<vsmm::ModStore::ModLoadType>(loadType));

        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(str(mod->getVersion()), u"1.1.0"_s);
        // the new entry has no online info yet, the view drops the old one
        QVERIFY(!mod->getUpdate());
        QCOMPARE(sortedIds(onlineUpdated), QStringList{modId()});
        QCOMPARE(mStore->property("updatesCount").toInt(), 0);
        QCOMPARE(updates.count(), 1);
        QVERIFY(mod->isSelected());
        QCOMPARE(mStore->property("modsSelected").toInt(), 1);
        QCOMPARE(selected.count(), 0);
    }

    void removeDropsTheModFromEveryCount() {
        mGameMngr->setDisabledMods({u"bees"_s});
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        mStore->updateOnline(modId(), withNewerRelease());
        mStore->selectMod(modId(), true);

        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");
        mStore->remove(modId());

        QCOMPARE(mStore->property("installedModsCount").toInt(), 1);
        QCOMPARE(mStore->property("updatesCount").toInt(), 0);
        QCOMPARE(mStore->property("modsSelected").toInt(), 0);
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 0);

        // a disabled mod was never in the enabled count
        QTest::ignoreMessage(QtInfoMsg, "Mod bees deleted");
        mStore->remove(u"bees"_s);

        QCOMPARE(mStore->property("installedModsCount").toInt(), 0);
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 0);
    }

    void bindablePropertiesAreReadOnly_data() {
        QTest::addColumn<QByteArray>("name");

        QTest::newRow("installedModsCount") << "installedModsCount"_ba;
        QTest::newRow("updatesCount") << "updatesCount"_ba;
        QTest::newRow("workPending") << "workPending"_ba;
        QTest::newRow("modsSelected") << "modsSelected"_ba;
        QTest::newRow("enabledModsCount") << "enabledModsCount"_ba;
    }

    // qml has no change signal for these, it observes them through the bindable
    void bindablePropertiesAreReadOnly() {
        QFETCH(const QByteArray, name);
        const QMetaObject *meta = mStore->metaObject();
        const QMetaProperty property = meta->property(meta->indexOfProperty(name.constData()));

        QVERIFY(property.isValid());
        QVERIFY(property.isBindable());
        QVERIFY(!property.isWritable());
        QVERIFY(property.bindable(mStore.get()).isReadOnly());
    }

    void enabledCountLeavesOutModsDisabledInTheGame() {
        setComponents();
        mGameMngr->setDisabledMods({modId()});
        const ChangeCounter changed{mStore->bindableEnabledCount()};

        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        addMod(modsDir(), u"rivers"_s, u"1.0.0"_s);

        // the disabled one leaves the count as it is
        QCOMPARE(changed.count(), 2);
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 2);
    }

    void disabledModsChangeNotifiesTheEnabledCount() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 1);
        const ChangeCounter changed{mStore->bindableEnabledCount()};

        mGameMngr->setDisabledMods({modId()});

        QCOMPARE(changed.count(), 1);
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 0);
    }

    void newModDisabledInTheGameStartsDisabled_data() {
        QTest::addColumn<int>("loadType");

        QTest::newRow("init") << static_cast<int>(vsmm::ModStore::ModLoadType::Init);
        QTest::newRow("gui") << static_cast<int>(vsmm::ModStore::ModLoadType::GUI);
    }

    void newModDisabledInTheGameStartsDisabled() {
        QFETCH(const int, loadType);
        mGameMngr->setDisabledMods({modId()});
        setComponents();

        addMod(stagingDir(), modId(), u"1.0.0"_s, static_cast<vsmm::ModStore::ModLoadType>(loadType));
        addMod(stagingDir(), u"bees"_s, u"1.0.0"_s, static_cast<vsmm::ModStore::ModLoadType>(loadType));

        QVERIFY(mStore->find(modId())->isDisabled());
        QVERIFY(!mStore->find(u"bees"_s)->isDisabled());
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 1);
    }

    void replacedModKeepsItsDisabledState_data() {
        QTest::addColumn<int>("loadType");

        QTest::newRow("init") << static_cast<int>(vsmm::ModStore::ModLoadType::Init);
        QTest::newRow("gui") << static_cast<int>(vsmm::ModStore::ModLoadType::GUI);
        QTest::newRow("update") << static_cast<int>(vsmm::ModStore::ModLoadType::Update);
    }

    // every path builds a fresh entry, the state must survive it
    void replacedModKeepsItsDisabledState() {
        QFETCH(const int, loadType);
        // the trash path is the config's call, and a test must not depend on the host having a trash
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        mGameMngr->setDisabledMods({modId()});
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);

        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(stagingDir(), modId(), u"1.1.0"_s, static_cast<vsmm::ModStore::ModLoadType>(loadType));

        const vsmm::ModEntry *mod = mStore->find(modId());
        QCOMPARE(str(mod->getVersion()), u"1.1.0"_s);
        QVERIFY(mod->isDisabled());
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 0);
    }

    // only mods whose state flips are announced, the count once for the whole change
    void disabledModsChangeAnnouncesOnlyTheFlippedMods() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        addMod(modsDir(), u"bees"_s, u"1.0.0"_s);
        addMod(modsDir(), u"rivers"_s, u"1.0.0"_s);
        mGameMngr->setDisabledMods({modId()});
        const QSignalSpy flipped{mStore.get(), &vsmm::ModStore::modDisabledStateChanged};
        const ChangeCounter counted{mStore->bindableEnabledCount()};

        mGameMngr->setDisabledMods({u"bees"_s});

        QStringList ids;
        for (const QList<QVariant> &args : flipped) {
            ids.append(args.at(0).toString());
        }
        // the store has no fixed order
        ids.sort();
        QCOMPARE(ids, (QStringList{u"bees"_s, modId()}));
        QCOMPARE(counted.count(), 1);
        QVERIFY(!mStore->find(modId())->isDisabled());
        QVERIFY(mStore->find(u"bees"_s)->isDisabled());
        QVERIFY(!mStore->find(u"rivers"_s)->isDisabled());
        QCOMPARE(mStore->property("enabledModsCount").toInt(), 2);
    }

    // the game rewrote its list without flipping an installed mod
    void disabledModsChangeWithoutAFlipStaysQuiet() {
        setComponents();
        addMod(modsDir(), modId(), u"1.0.0"_s);
        mGameMngr->setDisabledMods({modId()});
        const QSignalSpy flipped{mStore.get(), &vsmm::ModStore::modDisabledStateChanged};
        const ChangeCounter counted{mStore->bindableEnabledCount()};

        mGameMngr->setDisabledMods({modId(), u"ghost"_s});

        QCOMPARE(flipped.count(), 0);
        QCOMPARE(counted.count(), 0);
        QVERIFY(mStore->find(modId())->isDisabled());
    }

    // only the new zip goes to the loader, known zips and other files stay quiet
    void newZipInAWatchedDirIsAnnounced() {
        const QFileInfo known = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, known), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const QString added = modsDir().absoluteFilePath(u"bees-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(added)));

        QVERIFY(writeFile(modsDir().absoluteFilePath(u"notes.txt"_s), "not a mod"));
        QVERIFY(writeStubZip(modsDir(), u"bees-1.0.0.zip"_s).exists());

        QTRY_COMPARE(foundPaths(found), QStringList{added});
        QVERIFY(mStore->contains(modId()));
        // the loader ends it once the zip is read
        QVERIFY(mStore->isWorkPending());
    }

    // removed before the load, so an older zip in its place still becomes the entry
    void rewrittenZipDropsItsEntryAndIsAnnouncedAgain() {
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon.zip"_s);
        QVERIFY(backdate(zip.absoluteFilePath()));
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QSignalSpy removed{mStore.get(), &vsmm::ModStore::modRemoved};
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(zip.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        QVERIFY(writeFile(zip.absoluteFilePath(), "older build"));

        QTRY_COMPARE(foundPaths(found), QStringList{zip.absoluteFilePath()});
        QCOMPARE(removed.count(), 1);
        QVERIFY(!mStore->contains(modId()));
        QVERIFY(mStore->isWorkPending());

        mStore->add(localInfo(modId(), u"0.9.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QCOMPARE(str(mStore->find(modId())->getVersion()), u"0.9.0"_s);
    }

    // only the size tells this zip apart, the new zip makes the rescan happen on windows too
    void replacedZipWithTheSameMtimeIsAnnouncedAgain() {
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon.zip"_s);
        const QDateTime modified = zip.lastModified();
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const QString added = modsDir().absoluteFilePath(u"rivers-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(zip.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(added)));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        QVERIFY(writeFile(zip.absoluteFilePath(), "a bigger stub than before"));
        {
            QFile file{zip.absoluteFilePath()};
            QVERIFY(file.open(QIODevice::ReadWrite));
            QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
        }
        QCOMPARE(QFileInfo{zip.absoluteFilePath()}.lastModified(), modified);
        QVERIFY(writeStubZip(modsDir(), u"rivers-1.0.0.zip"_s).exists());

        const QStringList expected{zip.absoluteFilePath(), added};
        QTRY_COMPARE(foundPaths(found), expected);
        QVERIFY(!mStore->contains(modId()));
    }

    void deletedZipDropsItsEntryWithoutALoad() {
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QSignalSpy removed{mStore.get(), &vsmm::ModStore::modRemoved};
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was removed"_s.arg(zip.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        QVERIFY(QFile::remove(zip.absoluteFilePath()));

        QTRY_VERIFY(!mStore->contains(modId()));
        QCOMPARE(removed.count(), 1);
        QVERIFY(found.isEmpty());
        QVERIFY(!mStore->isWorkPending());
    }

    // the copy is a known zip already, the loader must not read it a second time
    void guiInstallIsNotAnnouncedByTheWatcher() {
        watchModsDirs();
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        addMod(stagingDir(), u"bees"_s, u"1.0.0"_s, vsmm::ModStore::ModLoadType::GUI);
        // a later zip shows the tracker checked the dir
        const QString later = modsDir().absoluteFilePath(u"rivers-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(later)));

        QVERIFY(writeStubZip(modsDir(), u"rivers-1.0.0.zip"_s).exists());

        QTRY_COMPARE(foundPaths(found), QStringList{later});
        QVERIFY(mStore->contains(u"bees"_s));
    }

    void installedUpdateIsNotAnnouncedByTheWatcher() {
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        const QFileInfo installed = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(stagingDir(), modId(), u"1.1.0"_s, vsmm::ModStore::ModLoadType::Update);
        const QString later = modsDir().absoluteFilePath(u"rivers-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(later)));

        QVERIFY(writeStubZip(modsDir(), u"rivers-1.0.0.zip"_s).exists());

        QTRY_COMPARE(foundPaths(found), QStringList{later});
        QCOMPARE(str(mStore->find(modId())->getVersion()), u"1.1.0"_s);
    }

    void reloadWatchesOnlyTheNewModsDirs() {
        watchModsDirs();
        QTest::ignoreMessage(QtInfoMsg, "Reloading mods");
        mGameMngr->setModsDirs({stagingDir()});
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const QString staged = stagingDir().absoluteFilePath(u"bees-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(staged)));

        QVERIFY(writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s).exists());
        QVERIFY(writeStubZip(stagingDir(), u"bees-1.0.0.zip"_s).exists());

        QTRY_COMPARE(foundPaths(found), QStringList{staged});
    }

    // a mods dir missing at the reload has no known zips, the install still goes through
    void guiInstallIntoAModsDirCreatedAfterTheReload() {
        const QDir later{mTempDir->filePath(u"later"_s)};
        mGameMngr->setModsDirs({later});
        watchModsDirs();
        QVERIFY(QDir{}.mkpath(later.absolutePath()));

        addMod(stagingDir(), u"bees"_s, u"1.0.0"_s, vsmm::ModStore::ModLoadType::GUI);

        QVERIFY(mStore->contains(u"bees"_s));
        QVERIFY(later.exists(u"bees-1.0.0.zip"_s));
    }

    // the parent sees the dir appear, the second zip shows the dir got its own watch
    void modsDirCreatedAfterTheReloadIsWatched() {
        const QDir later{mTempDir->filePath(u"later"_s)};
        mGameMngr->setModsDirs({later});
        watchModsDirs();
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const QString first = later.absoluteFilePath(u"bees-1.0.0.zip"_s);
        const QString second = later.absoluteFilePath(u"rivers-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(first)));
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(second)));

        QVERIFY(QDir{}.mkpath(later.absolutePath()));
        QVERIFY(writeStubZip(later, u"bees-1.0.0.zip"_s).exists());
        QTRY_COMPARE(foundPaths(found), QStringList{first});

        QVERIFY(writeStubZip(later, u"rivers-1.0.0.zip"_s).exists());
        const QStringList expected{first, second};
        QTRY_COMPARE(foundPaths(found), expected);
    }

    void recreatedModsDirIsWatchedAgain_data() {
        QTest::addColumn<bool>("moveAway");
        QTest::newRow("deleted") << false;
        // a file manager delete moves the dir to the trash, the old watches follow it there
        QTest::newRow("moved-away") << true;
    }

    // the zip comes back under its old name, so its watch has to be a new one too
    void recreatedModsDirIsWatchedAgain() {
        QFETCH(bool, moveAway);
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const QString added = modsDir().absoluteFilePath(u"rivers-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was removed"_s.arg(zip.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(zip.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(added)));
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(zip.absoluteFilePath())));

        if (moveAway) {
            QVERIFY(QDir{mTempDir->path()}.rename(u"mods"_s, u"staging/mods"_s));
        } else {
            QVERIFY(modsDir().removeRecursively());
        }
        QTRY_VERIFY(!mStore->contains(modId()));

        QVERIFY(QDir{}.mkpath(modsDir().absolutePath()));
        QVERIFY(writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s).exists());
        QVERIFY(backdate(zip.absoluteFilePath()));
        QTRY_COMPARE(foundPaths(found), QStringList{zip.absoluteFilePath()});

        // only the new dir watch sees this one
        QVERIFY(writeStubZip(modsDir(), u"rivers-1.0.0.zip"_s).exists());
        QTRY_COMPARE(foundPaths(found), (QStringList{zip.absoluteFilePath(), added}));

        // only the new zip watch sees this one
        QVERIFY(writeFile(zip.absoluteFilePath(), "rewritten in place"));
        QTRY_COMPARE(foundPaths(found), (QStringList{zip.absoluteFilePath(), added, zip.absoluteFilePath()}));
    }

    // a rescan of one dir must not drop the zip watches of the other
    void rewrittenZipsInTwoModsDirsAreBothAnnounced() {
        mGameMngr->setModsDirs({modsDir(), stagingDir()});
        const QFileInfo first = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        const QFileInfo second = writeStubZip(stagingDir(), u"bees-1.0.0.zip"_s);
        QVERIFY(backdate(first.absoluteFilePath()));
        QVERIFY(backdate(second.absoluteFilePath()));
        watchModsDirs();
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const QString added = stagingDir().absoluteFilePath(u"rivers-1.0.0.zip"_s);
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was added"_s.arg(added)));
        for (const QFileInfo &zip : {first, second}) {
            QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(zip.absoluteFilePath())));
            QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(zip.absoluteFilePath())));
        }

        QVERIFY(writeStubZip(stagingDir(), u"rivers-1.0.0.zip"_s).exists());
        QTRY_COMPARE(foundPaths(found), QStringList{added});

        // one at a time, a rescan from one rewrite would also catch the other
        QStringList expected{added};
        for (const QFileInfo &zip : {first, second}) {
            // the second rewrite needs the watch the first rescan put back
            for (const QByteArray contents : {"rewritten in place", "rewritten in place again"}) {
                QVERIFY(writeFile(zip.absoluteFilePath(), contents));
                expected.append(zip.absoluteFilePath());
                QTRY_COMPARE(foundPaths(found), expected);
            }
        }
    }

    void duplicateZipComesBackWhenTheNewerZipIsDeleted_data() {
        QTest::addColumn<bool>("newerFirst");
        QTest::newRow("newer-scanned-first") << true;
        QTest::newRow("older-scanned-first") << false;
    }

    // the older zip lost at the scan, it is the mod again once the newer one is gone
    void duplicateZipComesBackWhenTheNewerZipIsDeleted() {
        QFETCH(bool, newerFirst);
        const QFileInfo older = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        const QFileInfo newer = writeStubZip(modsDir(), u"carryon-2.0.0.zip"_s);
        watchModsDirs();
        if (newerFirst) {
            QTest::ignoreMessage(QtInfoMsg,
                                 qPrintable(u"Mod carryon@1.0.0 already has newer version in mods folder %1"_s.arg(
                                     modsDir().absolutePath())));
            mStore->add(localInfo(modId(), u"2.0.0"_s, newer), vsmm::ModStore::ModLoadType::Init);
            mStore->add(localInfo(modId(), u"1.0.0"_s, older), vsmm::ModStore::ModLoadType::Init);
        } else {
            QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@2.0.0, replacing");
            mStore->add(localInfo(modId(), u"1.0.0"_s, older), vsmm::ModStore::ModLoadType::Init);
            mStore->add(localInfo(modId(), u"2.0.0"_s, newer), vsmm::ModStore::ModLoadType::Init);
        }
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was removed"_s.arg(newer.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        QVERIFY(QFile::remove(newer.absoluteFilePath()));

        QTRY_COMPARE(foundPaths(found), QStringList{older.absoluteFilePath()});
        QVERIFY(!mStore->contains(modId()));
        QVERIFY(mStore->isWorkPending());
    }

    // both dirs change in one look, the newer entry goes after the known zips are updated, so no zip loads twice
    void changedDuplicateInAnotherDirIsAnnouncedOnce() {
        mGameMngr->setModsDirs({modsDir(), stagingDir()});
        const QFileInfo newer = writeStubZip(modsDir(), u"carryon-2.0.0.zip"_s);
        const QFileInfo older = writeStubZip(stagingDir(), u"carryon-1.0.0.zip"_s);
        QVERIFY(backdate(older.absoluteFilePath()));
        watchModsDirs();
        mStore->add(localInfo(modId(), u"2.0.0"_s, newer), vsmm::ModStore::ModLoadType::Init);
        QTest::ignoreMessage(QtInfoMsg,
                             qPrintable(u"Mod carryon@1.0.0 already has newer version in mods folder %1"_s.arg(
                                 modsDir().absolutePath())));
        mStore->add(localInfo(modId(), u"1.0.0"_s, older), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was removed"_s.arg(newer.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(older.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        QVERIFY(QFile::remove(newer.absoluteFilePath()));
        QVERIFY(writeFile(older.absoluteFilePath(), "rebuilt"));

        QTRY_COMPARE(foundPaths(found), QStringList{older.absoluteFilePath()});
    }

    void removeBringsBackTheDuplicateZip() {
        scanBothVersions();
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        const ChangeCounter work{mStore->bindableWorkPending()};
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        mStore->remove(modId());

        QCOMPARE(foundPaths(found), QStringList{modsDir().absoluteFilePath(u"carryon-1.0.0.zip"_s)});
        QVERIFY(mStore->isWorkPending());
        QCOMPARE(work.count(), 1);
    }

    // gone from disk before its turn, so there is nothing for the loader to read
    void deletedDuplicateZipIsNotAnnounced() {
        scanBothVersions();
        QVERIFY(finishScan());
        QVERIFY(QFile::remove(modsDir().absoluteFilePath(u"carryon-1.0.0.zip"_s)));
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        mStore->remove(modId());

        QVERIFY(found.isEmpty());
        QVERIFY(!mStore->isWorkPending());
    }

    // one look can load a zip twice, a later rewrite still goes to the loader once
    void zipLoadedTwiceIsAnnouncedOnceWhenRewritten() {
        const QFileInfo zip = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        QVERIFY(backdate(zip.absoluteFilePath()));
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QTest::ignoreMessage(QtInfoMsg,
                             qPrintable(u"Mod carryon@1.0.0 already has newer version in mods folder %1"_s.arg(
                                 modsDir().absolutePath())));
        mStore->add(localInfo(modId(), u"1.0.0"_s, zip), vsmm::ModStore::ModLoadType::Init);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QTest::ignoreMessage(QtInfoMsg, qPrintable(u"Mod file %1 was changed"_s.arg(zip.absoluteFilePath())));
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        QVERIFY(writeFile(zip.absoluteFilePath(), "new build"));

        QTRY_COMPARE(foundPaths(found), QStringList{zip.absoluteFilePath()});
    }

    // with deleteOldModVersion off the old zip stays, and is the mod again once the update is removed
    void oldZipKeptByAnUpdateComesBackWhenTheUpdateIsRemoved() {
        vsmm::GeneralSettings general;
        general.deleteOldModVersion = false;
        mConfig->setGeneral(general);
        const QFileInfo installed = writeStubZip(modsDir(), u"carryon-1.0.0.zip"_s);
        watchModsDirs();
        mStore->add(localInfo(modId(), u"1.0.0"_s, installed), vsmm::ModStore::ModLoadType::Init);
        QTest::ignoreMessage(QtInfoMsg, "Got newer version of mod carryon@1.1.0, replacing");
        addMod(stagingDir(), modId(), u"1.1.0"_s, vsmm::ModStore::ModLoadType::Update);
        QVERIFY(finishScan());
        QSignalSpy found{mStore.get(), &vsmm::ModStore::modFileFound};
        QTest::ignoreMessage(QtInfoMsg, "Mod carryon deleted");

        mStore->remove(modId());

        QCOMPARE(foundPaths(found), QStringList{modsDir().absoluteFilePath(u"carryon-1.0.0.zip"_s)});
    }
};

QTEST_GUILESS_MAIN(ModStoreUnitTest)
#include "ModStoreUnitTest.moc"
