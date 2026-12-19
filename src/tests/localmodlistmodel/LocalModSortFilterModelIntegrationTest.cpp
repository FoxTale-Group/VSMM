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

#include <LocalModSortFilterModel.hpp>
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

namespace {
// every test starts without stored details
void removeDatabaseFiles() {
    const QString db = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/modinfocache.db"_L1;
    for (const auto suffix : {""_L1, "-wal"_L1, "-shm"_L1}) {
        QFile::remove(db + suffix);
    }
}
} // namespace

class LocalModSortFilterModelIntegrationTest : public QObject {
    Q_OBJECT

    // the proxy has no logs, the rest is pinned by the other suites
    static void silenceLogs() { QLoggingCategory::setFilterRules(u"*=false"_s); }

    std::unique_ptr<RealComponents> mApp;
    std::unique_ptr<vsmm::ModInfoCache> mCache;
    std::unique_ptr<vsmm::LocalModSortFilterModel> mProxy;
    std::unique_ptr<QAbstractItemModelTester> mProxyTester;

    [[nodiscard]] vsmm::ModStore &store() const { return mApp->store(); }

    void addMods(const QStringList &ids) const {
        for (const auto &id : ids) {
            store().add(localInfo(id, u"1.0.0"_s, writeStubZip(mApp->modsDir(), u"%1.zip"_s.arg(id))),
                        vsmm::ModStore::ModLoadType::Init);
        }
    }

    // a newer zip of an installed mod whose modinfo carries another name
    void updateWithName(const QString &id, const QString &name) const {
        auto info = localInfo(id, u"1.1.0"_s, writeStubZip(mApp->stagingDir(), u"%1-1.1.0.zip"_s.arg(id)));
        info.mName = name;
        store().add(std::move(info), vsmm::ModStore::ModLoadType::Update);
    }

    // what the view would show, top to bottom
    [[nodiscard]] QStringList names() const {
        QStringList names;
        for (int row = 0; row < mProxy->rowCount(QModelIndex{}); ++row) {
            names.append(mProxy->data(mProxy->index(row, 0), vsmm::LocalModListModel::NameRole).toString());
        }
        return names;
    }

  private slots:
    void initTestCase() {
        // the store needs a game version, which comes from a fake game exe, a POSIX shell script
        SKIP_WITHOUT_POSIX_SHELL();
        QCoreApplication::setOrganizationName(RealComponents::TEST_ORG_NAME);
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY2(QSettings{}.fileName().contains("qttest"_L1), qPrintable(QSettings{}.fileName()));
    }

    void cleanupTestCase() { QStandardPaths::setTestModeEnabled(false); }

    void init() {
        silenceLogs();

        mApp = std::make_unique<RealComponents>();
        QVERIFY(mApp->start());
        removeDatabaseFiles();
        mCache = std::make_unique<vsmm::ModInfoCache>();
        // connected the way App does it
        mProxy = std::make_unique<vsmm::LocalModSortFilterModel>();
        mProxy->setStore(&store());
        mProxy->setInfoCache(mCache.get());
        mProxyTester = std::make_unique<QAbstractItemModelTester>(
            mProxy.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void cleanup() {
        mProxyTester.reset();
        mProxy.reset();
        mCache.reset();
        removeDatabaseFiles();
        mApp.reset();
    }

    // the model keeps scan order, the proxy is what sorts
    void scannedModsAreSortedByLocalName() {
        addMods({u"zebrautils"_s, u"carryon"_s, u"animalcages"_s});

        QCOMPARE(names(), QStringList({u"animalcages (local)"_s, u"carryon (local)"_s, u"zebrautils (local)"_s}));
    }

    // an update renames a mod after the proxy placed it, the store to model to proxy chain has to move it
    void updatedNameResortsTheRow() {
        addMods({u"ddd"_s, u"eee"_s, u"zzz"_s});
        QCOMPARE(names().last(), u"zzz (local)"_s);

        updateWithName(u"zzz"_s, u"Carry On"_s);

        QCOMPARE(names(), QStringList({u"Carry On"_s, u"ddd (local)"_s, u"eee (local)"_s}));
    }

    void filterMatchesTheUpdatedName() {
        addMods({u"ddd"_s, u"zzz"_s});
        mProxy->setFilterFixedString(u"carry"_s);
        QVERIFY(names().isEmpty());

        updateWithName(u"zzz"_s, u"Carry On"_s);

        QCOMPARE(names(), QStringList{u"Carry On"_s});
    }

    // the online name is never shown, so it cannot move or filter a row
    void onlineInfoKeepsTheLocalName() {
        addMods({u"ddd"_s, u"zzz"_s});
        mProxy->setFilterFixedString(u"carry"_s);

        store().updateOnline(u"zzz"_s, onlineInfo());

        QVERIFY(names().isEmpty());
        mProxy->setFilterFixedString({});
        QCOMPARE(names(), QStringList({u"ddd (local)"_s, u"zzz (local)"_s}));
    }

    // a scan running behind an already typed search must respect it
    void filterAppliesToModsScannedLater() {
        mProxy->setFilterFixedString(u"ruins"_s);

        addMods({u"moreruins"_s, u"carryon"_s, u"betterruins"_s});

        QCOMPARE(names(), QStringList({u"betterruins (local)"_s, u"moreruins (local)"_s}));
    }

    void removedModLeavesTheProxy() {
        addMods({u"zebrautils"_s, u"carryon"_s, u"animalcages"_s});

        store().remove(u"carryon"_s);

        QCOMPARE(names(), QStringList({u"animalcages (local)"_s, u"zebrautils (local)"_s}));
    }

    // the search field keeps its text across a rescan, so the refilled list must honor it
    void filterSurvivesAReloadAndRescan() {
        mProxy->setFilterFixedString(u"ruins"_s);
        addMods({u"moreruins"_s, u"carryon"_s, u"betterruins"_s});

        emit mApp->gameMngr().modsDirsChanged();

        QVERIFY(names().isEmpty());
        addMods({u"moreruins"_s, u"carryon"_s, u"betterruins"_s});
        QCOMPARE(names(), QStringList({u"betterruins (local)"_s, u"moreruins (local)"_s}));
    }

    // setInfoCache() passes the cache to the internal source model so stored tags reach the proxy
    void tagsFromInfoCacheReachTheProxy() {
        addMods({u"zebrautils"_s, u"carryon"_s});
        const QSignalSpy changed{mProxy.get(), &QAbstractItemModel::dataChanged};

        mCache->storeModsDetails({{u"carryon"_s, onlineInfo()}});

        QTRY_COMPARE(changed.count(), 1);
        QCOMPARE(mProxy->data(mProxy->index(0, 0), vsmm::LocalModListModel::TagsRole).toStringList(),
                 QStringList({u"Storage"_s, u"QoL"_s}));
    }

    // disabling in the game reaches the filtered view through store, model and proxy
    void modDisabledInTheGameMovesBetweenStatusViews() {
        addMods({u"carryon"_s, u"bees"_s});
        mProxy->setFilterStatus(vsmm::LocalModSortFilterModel::Disabled);
        QVERIFY(names().isEmpty());

        mApp->gameMngr().addDisabledMod(u"carryon"_s, u"1.0.0"_s);
        QCOMPARE(names(), QStringList{u"carryon (local)"_s});

        mProxy->setFilterStatus(vsmm::LocalModSortFilterModel::Enabled);
        QCOMPARE(names(), QStringList{u"bees (local)"_s});

        mApp->gameMngr().removeDisabledMod(u"carryon"_s);
        QCOMPARE(names(), QStringList({u"bees (local)"_s, u"carryon (local)"_s}));
    }

    void rangeModIdsSpanFromTheStartMod_data() {
        QTest::addColumn<QString>("startId");
        QTest::addColumn<int>("toRow");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("downwards") << u"bbb"_s << 3 << QStringList({u"bbb"_s, u"ccc"_s, u"ddd"_s});
        QTest::newRow("upwards") << u"ddd"_s << 1 << QStringList({u"bbb"_s, u"ccc"_s, u"ddd"_s});
        QTest::newRow("same-row") << u"ccc"_s << 2 << QStringList{u"ccc"_s};
    }

    // rows are view rows, scan order differs on purpose
    void rangeModIdsSpanFromTheStartMod() {
        QFETCH(const QString, startId);
        QFETCH(const int, toRow);
        QFETCH(const QStringList, expected);
        addMods({u"ddd"_s, u"aaa"_s, u"ccc"_s, u"bbb"_s});

        QCOMPARE(mProxy->getRangeModIds(startId, toRow), expected);
    }

    void rangeModIdsWithAHiddenOrRemovedStartAreTheClickedRow() {
        addMods({u"aaa"_s, u"bbb"_s, u"ccc"_s});
        mProxy->setFilterFixedString(u"ccc"_s);

        QCOMPARE(mProxy->getRangeModIds(u"aaa"_s, 0), QStringList{u"ccc"_s});

        mProxy->setFilterFixedString({});
        store().remove(u"aaa"_s);

        QCOMPARE(mProxy->getRangeModIds(u"aaa"_s, 1), QStringList{u"ccc"_s});
    }
};

QTEST_GUILESS_MAIN(LocalModSortFilterModelIntegrationTest)
#include "LocalModSortFilterModelIntegrationTest.moc"
