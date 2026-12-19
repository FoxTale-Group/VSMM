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

#include <LocalModListModel.hpp>
#include <ModEntryTestUtils.hpp>
#include <ModInfoCache.hpp>
#include <RealComponents.hpp>

#include <QAbstractItemModelTester>
#include <QFile>
#include <QLoggingCategory>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace vsmm::test;
using Roles = vsmm::LocalModListModel::Roles;
using LoadType = vsmm::ModStore::ModLoadType;

namespace {
// every test starts without stored details
void removeDatabaseFiles() {
    const QString db = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/modinfocache.db"_L1;
    for (const auto suffix : {""_L1, "-wal"_L1, "-shm"_L1}) {
        QFile::remove(db + suffix);
    }
}

// first and last row of a rowsInserted/rowsRemoved emission, parent must be the root
[[nodiscard]] QPair<int, int> rowRange(const QList<QVariant> &args) {
    QTest::qVerify(!args.at(0).value<QModelIndex>().isValid(), "parent is root", "", __FILE__, __LINE__);
    return {args.at(1).toInt(), args.at(2).toInt()};
}

// top-left and bottom-right row of a dataChanged emission
[[nodiscard]] QPair<int, int> changedRows(const QList<QVariant> &args) {
    return {args.at(0).value<QModelIndex>().row(), args.at(1).value<QModelIndex>().row()};
}
} // namespace

class LocalModListModelIntegrationTest : public QObject {
    Q_OBJECT

    // only the model logs, the other components are pinned by their own suites
    static void onlyModelLogs() {
        QLoggingCategory::setFilterRules(u"*=false\nlocalmodlistmodel=true\nlocalmodlistmodel.debug=false"_s);
    }

    std::unique_ptr<RealComponents> mApp;
    std::unique_ptr<vsmm::ModInfoCache> mCache;
    std::unique_ptr<vsmm::LocalModListModel> mModel;
    std::unique_ptr<QAbstractItemModelTester> mTester;

    [[nodiscard]] vsmm::ModStore &store() const { return mApp->store(); }
    [[nodiscard]] QDir modsDir() const { return mApp->modsDir(); }
    [[nodiscard]] QDir stagingDir() const { return mApp->stagingDir(); }

    void addMod(const QDir &from, const QString &id, const QString &version, LoadType loadType = LoadType::Init) {
        store().add(localInfo(id, version, writeStubZip(from, u"%1-%2.zip"_s.arg(id, version))), loadType);
    }

    void addThree() {
        addMod(modsDir(), u"carryon"_s, u"1.0.0"_s);
        addMod(modsDir(), u"betterruins"_s, u"1.0.0"_s);
        addMod(modsDir(), u"animalcages"_s, u"1.0.0"_s);
    }

    [[nodiscard]] QVariant role(int row, int role) const { return mModel->data(mModel->index(row), role); }

    // what the view would show, top to bottom
    [[nodiscard]] QStringList ids() const {
        QStringList ids;
        for (int row = 0; row < mModel->rowCount(QModelIndex{}); ++row) {
            ids.append(role(row, Roles::IdRole).toString());
        }
        return ids;
    }

  private slots:
    void initTestCase() {
        // the version comes from a fake game exe, a POSIX shell script
        SKIP_WITHOUT_POSIX_SHELL();
        QCoreApplication::setOrganizationName(RealComponents::TEST_ORG_NAME);
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY2(QSettings{}.fileName().contains("qttest"_L1), qPrintable(QSettings{}.fileName()));
    }

    void cleanupTestCase() { QStandardPaths::setTestModeEnabled(false); }

    void init() {
        onlyModelLogs();

        mApp = std::make_unique<RealComponents>();
        QVERIFY(mApp->start());
        removeDatabaseFiles();
        mCache = std::make_unique<vsmm::ModInfoCache>();
        mModel = std::make_unique<vsmm::LocalModListModel>();
        mModel->setStore(&store());
        mModel->setInfoCache(mCache.get());
        // checks every insert, removal and data() call below against the QAbstractItemModel contract
        mTester = std::make_unique<QAbstractItemModelTester>(mModel.get(),
                                                             QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void cleanup() {
        mTester.reset();
        mModel.reset();
        mCache.reset();
        removeDatabaseFiles();
        mApp.reset();
    }

    // sorting belongs to the proxy, the model keeps scan order
    void initScanShowsModsInScanOrder() {
        addThree();

        QCOMPARE(ids(), QStringList({u"carryon"_s, u"betterruins"_s, u"animalcages"_s}));
        QCOMPARE(mModel->rowCount(QModelIndex{}), store().modsCount());
        QCOMPARE(role(1, Roles::NameRole).toString(), u"betterruins (local)"_s);
        QCOMPARE(role(1, Roles::VersionRole).toString(), u"1.0.0"_s);
    }

    void olderDuplicateOnInitLeavesTheRowAlone() {
        addMod(modsDir(), u"carryon"_s, u"1.1.0"_s);
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        addMod(stagingDir(), u"carryon"_s, u"1.0.0"_s);

        QCOMPARE(inserted.count(), 0);
        QCOMPARE(changed.count(), 0);
        QCOMPARE(ids(), QStringList{u"carryon"_s});
        QCOMPARE(role(0, Roles::VersionRole).toString(), u"1.1.0"_s);
    }

    // ModStore announces the replacement as an update, so the row stays where it was
    void newerDuplicateOnInitRefreshesTheRowInPlace() {
        addThree();
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        addMod(stagingDir(), u"betterruins"_s, u"1.1.0"_s);

        QCOMPARE(inserted.count(), 0);
        // the local roles, then the online ones the new entry does not have yet
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(changedRows(changed.at(1)), qMakePair(1, 1));
        QCOMPARE(ids(), QStringList({u"carryon"_s, u"betterruins"_s, u"animalcages"_s}));
        QCOMPARE(role(1, Roles::VersionRole).toString(), u"1.1.0"_s);
    }

    void modWithoutAnIdAddsNoRow() {
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};

        store().add(localInfo(QString{}, u"1.0.0"_s, writeStubZip(modsDir(), u"noid.zip"_s)), LoadType::Init);

        QCOMPARE(inserted.count(), 0);
        QCOMPARE(mModel->rowCount(QModelIndex{}), 0);
    }

    // the store installs into the first mods dir GameMngr read from clientsettings
    void guiInstallAddsARow() {
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};

        addMod(stagingDir(), u"carryon"_s, u"1.0.0"_s, LoadType::GUI);

        QCOMPARE(inserted.count(), 1);
        QCOMPARE(rowRange(inserted.at(0)), qMakePair(0, 0));
        QCOMPARE(ids(), QStringList{u"carryon"_s});
        QVERIFY(modsDir().exists(u"carryon-1.0.0.zip"_s));
    }

    void knownModInstallRefreshesItsRow_data() {
        QTest::addColumn<int>("loadType");

        QTest::newRow("gui") << static_cast<int>(LoadType::GUI);
        QTest::newRow("update-download") << static_cast<int>(LoadType::Update);
    }

    // both paths go through ModStore::updateMod, the row refreshes instead of a second one appearing
    void knownModInstallRefreshesItsRow() {
        QFETCH(const int, loadType);
        addThree();
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        addMod(stagingDir(), u"animalcages"_s, u"1.1.0"_s, static_cast<LoadType>(loadType));

        QCOMPARE(inserted.count(), 0);
        // the local roles, then the online ones the new entry does not have yet
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(2, 2));
        QCOMPARE(changedRows(changed.at(1)), qMakePair(2, 2));
        QCOMPARE(mModel->rowCount(QModelIndex{}), 3);
        QCOMPARE(role(2, Roles::VersionRole).toString(), u"1.1.0"_s);
    }

    void staleUpdateLeavesTheRowAlone_data() {
        QTest::addColumn<QString>("version");

        QTest::newRow("same") << u"1.0.0"_s;
        QTest::newRow("older") << u"0.9.0"_s;
    }

    void staleUpdateLeavesTheRowAlone() {
        QFETCH(const QString, version);
        addMod(modsDir(), u"carryon"_s, u"1.0.0"_s);
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        addMod(stagingDir(), u"carryon"_s, version, LoadType::Update);

        QCOMPARE(changed.count(), 0);
        QCOMPARE(role(0, Roles::VersionRole).toString(), u"1.0.0"_s);
    }

    // update detection runs against the version GameMngr read from the game exe
    void onlineInfoRefreshesTheRow() {
        addThree();
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        const vsmm::ModOnlineInfo info = onlineInfo({release(u"1.1.0"_s, {u"1.22.0"_s})});
        // the store gets the details first, the writer stores them later
        mCache->storeModsDetails({{u"carryon"_s, info}});
        store().updateOnline(u"carryon"_s, info);

        // wait for the writer to store the details, 1st signal updateOnline, 2nd cache writer
        QTRY_COMPARE(changed.count(), 2);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(0, 0));
        QCOMPARE(changedRows(changed.at(1)), qMakePair(0, 0));
        QCOMPARE(changed.at(1).at(2).value<QList<int>>(), QList<int>{Roles::TagsRole});
        QCOMPARE(role(0, Roles::NameRole).toString(), u"carryon (local)"_s);
        QCOMPARE(role(0, Roles::TagsRole).toStringList(), QStringList({u"Storage"_s, u"QoL"_s}));
        QVERIFY(role(1, Roles::TagsRole).toStringList().isEmpty());
        QCOMPARE(role(0, Roles::UpdateVersionRole).toString(), u"1.1.0"_s);
        QVERIFY(role(1, Roles::UpdateVersionRole).toString().isEmpty());
    }

    void favoriteFromConfigShowsOnFirstAdd_data() {
        QTest::addColumn<int>("loadType");

        QTest::newRow("init") << static_cast<int>(LoadType::Init);
        QTest::newRow("gui") << static_cast<int>(LoadType::GUI);
    }

    // favorites are read when the config is set, so this one needs a store of its own
    void favoriteFromConfigShowsOnFirstAdd() {
        QFETCH(const int, loadType);
        mApp->config().setFavorites({u"betterruins"_s});
        vsmm::ModStore otherStore;
        otherStore.setConfig(&mApp->config());
        otherStore.setGameMngr(&mApp->gameMngr());
        vsmm::LocalModListModel model;
        model.setStore(&otherStore);
        model.setInfoCache(mCache.get());
        const QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};

        for (const auto &id : {u"carryon"_s, u"betterruins"_s}) {
            otherStore.add(localInfo(id, u"1.0.0"_s, writeStubZip(stagingDir(), u"%1.zip"_s.arg(id))),
                           static_cast<LoadType>(loadType));
        }

        QCOMPARE(model.rowCount(QModelIndex{}), 2);
        QCOMPARE(model.data(model.index(0), Roles::FavoriteRole).toBool(), false);
        QCOMPARE(model.data(model.index(1), Roles::FavoriteRole).toBool(), true);
    }

    void setFavoriteRefreshesTheRow() {
        addThree();
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        store().setFavorite(u"betterruins"_s, true);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(role(1, Roles::FavoriteRole).toBool(), true);
    }

    void favoriteSurvivesAReplacement_data() {
        QTest::addColumn<int>("loadType");

        QTest::newRow("init-newer-duplicate") << static_cast<int>(LoadType::Init);
        QTest::newRow("gui-install") << static_cast<int>(LoadType::GUI);
        QTest::newRow("update-download") << static_cast<int>(LoadType::Update);
    }

    // every path that swaps the entry for a newer zip has to keep the star
    void favoriteSurvivesAReplacement() {
        QFETCH(const int, loadType);
        addThree();
        store().setFavorite(u"animalcages"_s, true);

        addMod(stagingDir(), u"animalcages"_s, u"1.1.0"_s, static_cast<LoadType>(loadType));

        QCOMPARE(role(2, Roles::VersionRole).toString(), u"1.1.0"_s);
        QCOMPARE(role(2, Roles::FavoriteRole).toBool(), true);
    }

    // GameMngr writes clientsettings and the store passes the flip on to the row
    void modDisabledInTheGameRefreshesItsRow() {
        addThree();
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        mApp->gameMngr().addDisabledMod(u"betterruins"_s, u"1.0.0"_s);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(role(1, Roles::DisabledRole).toBool(), true);
        QCOMPARE(store().enabledModsCount(), 2);

        mApp->gameMngr().removeDisabledMod(u"betterruins"_s);

        QCOMPARE(changed.count(), 2);
        QCOMPARE(role(1, Roles::DisabledRole).toBool(), false);
    }

    // the store announces before erasing, so the view can still read the row it is dropping
    void removeDropsTheRowWhileTheEntryIsStillReadable() {
        addThree();
        QString readWhileRemoving;
        connect(mModel.get(), &QAbstractItemModel::rowsAboutToBeRemoved, this,
                [this, &readWhileRemoving](const QModelIndex &, int first, int) {
                    readWhileRemoving = role(first, Roles::IdRole).toString();
                });

        store().remove(u"betterruins"_s);

        QCOMPARE(readWhileRemoving, u"betterruins"_s);
        QCOMPARE(ids(), QStringList({u"carryon"_s, u"animalcages"_s}));
        QCOMPARE(role(1, Roles::NameRole).toString(), u"animalcages (local)"_s);
    }

    // the row stays rather than pointing at a file the store failed to delete
    void failedRemoveKeepsTheRow() {
        addThree();
        QVERIFY(QFile::remove(store().find(u"betterruins"_s)->getFileInfo().absoluteFilePath()));
        const QSignalSpy removing{mModel.get(), &QAbstractItemModel::rowsAboutToBeRemoved};

        store().remove(u"betterruins"_s);

        QCOMPARE(removing.count(), 0);
        QCOMPARE(ids(), QStringList({u"carryon"_s, u"betterruins"_s, u"animalcages"_s}));
    }

    // same announce-before-erase contract as remove, for every row at once
    void reloadEmptiesTheModelAndARescanRefillsIt() {
        addThree();
        const QSignalSpy removedRows{mModel.get(), &QAbstractItemModel::rowsRemoved};
        QStringList readWhileRemoving;
        connect(mModel.get(), &QAbstractItemModel::rowsAboutToBeRemoved, this,
                [this, &readWhileRemoving](const QModelIndex &, int first, int last) {
                    for (int row = first; row <= last; ++row) {
                        readWhileRemoving.append(role(row, Roles::IdRole).toString());
                    }
                });

        emit mApp->gameMngr().modsDirsChanged();

        QCOMPARE(readWhileRemoving, QStringList({u"carryon"_s, u"betterruins"_s, u"animalcages"_s}));
        QCOMPARE(mModel->rowCount(QModelIndex{}), 0);
        QCOMPARE(removedRows.count(), 1);
        QCOMPARE(rowRange(removedRows.at(0)), qMakePair(0, 2));

        addThree();
        QCOMPARE(ids(), QStringList({u"carryon"_s, u"betterruins"_s, u"animalcages"_s}));
    }

    // Settings saving another game config dir goes Config -> GameMngr -> ModStore, the old rows must not linger
    void switchingTheGameConfigEmptiesTheModel() {
        addThree();
        const QDir otherGameDir = mApp->dir(u"other-game"_s);
        QVERIFY(mApp->root().mkpath(u"other-game"_s));
        QVERIFY(writeClientSettings(otherGameDir, clientSettings({stagingDir().absolutePath()})));
        vsmm::PathSettings paths = mApp->config().paths();
        paths.gameConfig = otherGameDir.absolutePath();

        mApp->config().setPaths(paths);

        QTRY_COMPARE(mModel->rowCount(QModelIndex{}), 0);
        QCOMPARE(toPaths(mApp->gameMngr().getModsDirs()), QStringList{stagingDir().absolutePath()});
    }
};

QTEST_GUILESS_MAIN(LocalModListModelIntegrationTest)
#include "LocalModListModelIntegrationTest.moc"
