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
#include <ModInfoCacheMock.hpp>
#include <ModStoreMock.hpp>

#include <QAbstractItemModelTester>
#include <QLoggingCategory>
#include <QSet>
#include <QSignalSpy>
#include <QStringListModel>
#include <QTest>

#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;
using namespace vsmm::test;
using Roles = vsmm::LocalModListModel::Roles;

namespace {
constexpr auto GAME_VERSION = "1.22.5";

// the mock never touches the file, so no zip behind it
[[nodiscard]] vsmm::ModEntry mod(const QString &id, const QString &version = u"1.0.0"_s) {
    return vsmm::ModEntry{localInfo(id, version, QFileInfo{})};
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

class LocalModListModelUnitTest : public QObject {
    Q_OBJECT

    // only this component logs, and no tracing unless a test asks for it
    static void onlyModelLogs() {
        QLoggingCategory::setFilterRules(u"*=false\nlocalmodlistmodel=true\nlocalmodlistmodel.debug=false"_s);
    }
    static void enableModelTracing() { QLoggingCategory::setFilterRules(u"*=false\nlocalmodlistmodel=true"_s); }

    std::unique_ptr<vsmm::ModStoreMock> mStore;
    std::unique_ptr<vsmm::ModInfoCacheMock> mCache;
    std::unique_ptr<vsmm::LocalModListModel> mModel;
    std::unique_ptr<QAbstractItemModelTester> mTester;

    [[nodiscard]] QVariant role(int row, int role) const { return mModel->data(mModel->index(row), role); }

    // what the view would show, top to bottom
    [[nodiscard]] QStringList ids() const {
        QStringList ids;
        for (int row = 0; row < mModel->rowCount(QModelIndex{}); ++row) {
            ids.append(role(row, Roles::IdRole).toString());
        }
        return ids;
    }

    void addThree() {
        mStore->add(mod(u"carryon"_s));
        mStore->add(mod(u"betterruins"_s));
        mStore->add(mod(u"animalcages"_s));
    }

    // the loader stores the details before the store gets them
    void applyOnline(const QString &id, vsmm::ModOnlineInfo info) {
        mCache->store(id, info);
        mStore->entry(id).initOnlineInfo(std::move(info), ver(QString::fromLatin1(GAME_VERSION)), false);
        emit mStore->modOnlineInfoUpdated(id);
    }

  private slots:
    void init() {
        onlyModelLogs();

        mStore = std::make_unique<vsmm::ModStoreMock>();
        mCache = std::make_unique<vsmm::ModInfoCacheMock>();
        mModel = std::make_unique<vsmm::LocalModListModel>();
        mModel->setStore(mStore.get());
        mModel->setInfoCache(mCache.get());
        // checks every insert, removal and data() call below against the QAbstractItemModel contract
        mTester = std::make_unique<QAbstractItemModelTester>(mModel.get(),
                                                             QAbstractItemModelTester::FailureReportingMode::QtTest);
    }

    void cleanup() {
        mTester.reset();
        mModel.reset();
        mCache.reset();
        mStore.reset();
    }

    void freshModelIsEmpty() {
        QCOMPARE(mModel->rowCount(QModelIndex{}), 0);

        mStore->add(mod(u"carryon"_s));

        QCOMPARE(mModel->rowCount(QModelIndex{}), 1);
        // a flat list, rows have no children
        QCOMPARE(mModel->rowCount(mModel->index(0)), 0);
    }

    void modelWithoutAStoreReturnsNothing() {
        const vsmm::LocalModListModel model;

        QCOMPARE(model.rowCount(QModelIndex{}), 0);
        QVERIFY(!model.data(QModelIndex{}, Roles::NameRole).isValid());
    }

    // set-once: a second call must not connect the other store, or rows would arrive from it
    void secondStoreIsRefused() {
        vsmm::ModStoreMock other;

        QTest::ignoreMessage(QtWarningMsg, "ModStore already set");
        mModel->setStore(&other);

        other.add(mod(u"ghost"_s));
        QCOMPARE(mModel->rowCount(QModelIndex{}), 0);

        mStore->add(mod(u"carryon"_s));
        QCOMPARE(ids(), QStringList{u"carryon"_s});
    }

    void roleNamesMatchTheQmlContract_data() {
        QTest::addColumn<int>("role");
        QTest::addColumn<QByteArray>("name");

        QTest::newRow("NameRole") << int{Roles::NameRole} << "modName"_ba;
        QTest::newRow("AuthorRole") << int{Roles::AuthorRole} << "modAuthor"_ba;
        QTest::newRow("VersionRole") << int{Roles::VersionRole} << "modVersion"_ba;
        QTest::newRow("UpdateVersionRole") << int{Roles::UpdateVersionRole} << "modUpdateVersion"_ba;
        QTest::newRow("TagsRole") << int{Roles::TagsRole} << "modTags"_ba;
        QTest::newRow("UrlRole") << int{Roles::UrlRole} << "modUrl"_ba;
        QTest::newRow("SideRole") << int{Roles::SideRole} << "modSide"_ba;
        QTest::newRow("IconRole") << int{Roles::IconRole} << "modThumbnail"_ba;
        QTest::newRow("IdRole") << int{Roles::IdRole} << "modId"_ba;
        QTest::newRow("FavoriteRole") << int{Roles::FavoriteRole} << "isFavoriteMod"_ba;
        QTest::newRow("SelectRole") << int{Roles::SelectRole} << "isModSelected"_ba;
        QTest::newRow("DescriptionRole") << int{Roles::DescriptionRole} << "modDescription"_ba;
        QTest::newRow("DependenciesRole") << int{Roles::DependenciesRole} << "modDependencies"_ba;
        QTest::newRow("DisabledRole") << int{Roles::DisabledRole} << "isModDisabled"_ba;
    }

    // the delegates bind to these names, a rename breaks qml silently
    void roleNamesMatchTheQmlContract() {
        QFETCH(const int, role);
        QFETCH(const QByteArray, name);

        QCOMPARE(mModel->roleNames().value(role), name);
    }

    void everyRoleHasAName() {
        QCOMPARE(static_cast<int>(mModel->roleNames().size()), Roles::DisabledRole - Roles::NameRole + 1);
    }

    // sorting belongs to the proxy, the model keeps scan order
    void addedModsKeepScanOrder() {
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};

        mStore->add(mod(u"zebrautils"_s));
        mStore->add(mod(u"animalcages"_s));
        mStore->add(mod(u"moreruins"_s));

        QCOMPARE(ids(), QStringList({u"zebrautils"_s, u"animalcages"_s, u"moreruins"_s}));
        QCOMPARE(inserted.count(), 3);
        for (int row = 0; row < 3; ++row) {
            QCOMPARE(rowRange(inserted.at(row)), qMakePair(row, row));
        }
    }

    // ModStore never announces an id twice, the guard keeps a stray one from duplicating the row
    void duplicateAddIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Mod carryon is already in the model");
        emit mStore->modAdded(u"carryon"_s);

        QCOMPARE(inserted.count(), 0);
        QCOMPARE(ids(), QStringList{u"carryon"_s});
    }

    // a newer zip of a known mod replaces the entry, the row stays and only refreshes
    void replacedModUpdatesItsRowInPlace() {
        addThree();
        const QSignalSpy inserted{mModel.get(), &QAbstractItemModel::rowsInserted};
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        mStore->add(mod(u"betterruins"_s, u"1.1.0"_s));

        QCOMPARE(inserted.count(), 0);
        // local roles from the new zip, then the online ones the new entry does not have yet
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(changed.at(0).at(2).value<QList<int>>(),
                 QList<int>({Roles::NameRole, Roles::VersionRole, Roles::AuthorRole, Roles::SideRole, Roles::IconRole,
                             Roles::IdRole, Roles::DescriptionRole, Roles::DependenciesRole}));
        QCOMPARE(changedRows(changed.at(1)), qMakePair(1, 1));
        QCOMPARE(changed.at(1).at(2).value<QList<int>>(),
                 QList<int>({Roles::UpdateVersionRole, Roles::UrlRole, Roles::IconRole}));
        QCOMPARE(ids(), QStringList({u"carryon"_s, u"betterruins"_s, u"animalcages"_s}));
        QCOMPARE(role(1, Roles::VersionRole).toString(), u"1.1.0"_s);
    }

    void removeDropsOnlyThatRow_data() {
        QTest::addColumn<QString>("removed");
        QTest::addColumn<int>("row");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("first") << u"carryon"_s << 0 << QStringList({u"betterruins"_s, u"animalcages"_s});
        QTest::newRow("middle") << u"betterruins"_s << 1 << QStringList({u"carryon"_s, u"animalcages"_s});
        QTest::newRow("last") << u"animalcages"_s << 2 << QStringList({u"carryon"_s, u"betterruins"_s});
    }

    void removeDropsOnlyThatRow() {
        QFETCH(const QString, removed);
        QFETCH(const int, row);
        QFETCH(const QStringList, expected);
        addThree();
        const QSignalSpy removedRows{mModel.get(), &QAbstractItemModel::rowsRemoved};

        mStore->remove(removed);

        QCOMPARE(ids(), expected);
        QCOMPARE(removedRows.count(), 1);
        QCOMPARE(rowRange(removedRows.at(0)), qMakePair(row, row));
    }

    // rows below a removal shift up, a stale id-to-row map would point updates and removals at the wrong row
    void removeReindexesTheRowsBelow() {
        addThree();
        mStore->remove(u"betterruins"_s);
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};
        const QSignalSpy removedRows{mModel.get(), &QAbstractItemModel::rowsRemoved};

        mStore->update(u"animalcages"_s);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));

        mStore->remove(u"animalcages"_s);
        QCOMPARE(removedRows.count(), 1);
        QCOMPARE(rowRange(removedRows.at(0)), qMakePair(1, 1));
        QCOMPARE(ids(), QStringList{u"carryon"_s});
    }

    void removalOfUnknownIdIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy removing{mModel.get(), &QAbstractItemModel::rowsAboutToBeRemoved};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Removal of mod ghost outside the model");
        emit mStore->modRemoved(u"ghost"_s);

        QCOMPARE(removing.count(), 0);
        QCOMPARE(ids(), QStringList{u"carryon"_s});
    }

    // one bulk removal, not one per row
    void reloadDropsEveryRow() {
        addThree();
        const QSignalSpy removedRows{mModel.get(), &QAbstractItemModel::rowsRemoved};

        mStore->reload();

        QCOMPARE(mModel->rowCount(QModelIndex{}), 0);
        QCOMPARE(removedRows.count(), 1);
        QCOMPARE(rowRange(removedRows.at(0)), qMakePair(0, 2));
    }

    // beginRemoveRows(0, -1) would be a contract violation
    void reloadOfAnEmptyModelEmitsNothing() {
        const QSignalSpy removing{mModel.get(), &QAbstractItemModel::rowsAboutToBeRemoved};

        mStore->reload();

        QCOMPARE(removing.count(), 0);
    }

    // a rescan brings back the same ids, a leftover id-to-row entry would reject them as duplicates
    void modsCanBeReaddedAfterAReload() {
        mStore->add(mod(u"carryon"_s));
        mStore->add(mod(u"betterruins"_s));
        mStore->reload();

        mStore->add(mod(u"betterruins"_s));
        mStore->add(mod(u"carryon"_s));

        QCOMPARE(ids(), QStringList({u"betterruins"_s, u"carryon"_s}));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};
        mStore->update(u"carryon"_s);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
    }

    void tracingReportsRowChanges() {
        enableModelTracing();

        QTest::ignoreMessage(QtDebugMsg, "Mod carryon inserted at row 0");
        QTest::ignoreMessage(QtDebugMsg, "Mod betterruins inserted at row 1");
        QTest::ignoreMessage(QtDebugMsg, "Mod animalcages inserted at row 2");
        addThree();

        QTest::ignoreMessage(QtDebugMsg, "Mod carryon removed from row 0");
        mStore->remove(u"carryon"_s);

        QTest::ignoreMessage(QtDebugMsg, "Dropping 2 rows for reload");
        mStore->reload();
    }

    // set-once: a second call must not swap where the tags come from
    void secondInfoCacheIsRefused() {
        vsmm::ModInfoCacheMock other;
        vsmm::ModOnlineInfo info;
        info.mTags = {u"Storage"_s};
        mCache->store(u"carryon"_s, info);
        info.mTags = {u"Other"_s};
        other.store(u"carryon"_s, info);

        QTest::ignoreMessage(QtWarningMsg, "ModInfoCache already set");
        mModel->setInfoCache(&other);
        mStore->add(mod(u"carryon"_s));

        QCOMPARE(role(0, Roles::TagsRole).toStringList(), QStringList{u"Storage"_s});
    }

    void localOnlyModShowsLocalInfo() {
        auto info = localInfo(u"carryon"_s, u"1.2.3"_s, QFileInfo{});
        info.mSide = u"client"_s;
        info.mDescription = u"Pick up chests"_s;
        info.mDependencies = {u"game@1.22.0"_s, u"survival@*"_s};
        mStore->add(vsmm::ModEntry{std::move(info)});

        QCOMPARE(role(0, Roles::NameRole).toString(), u"carryon (local)"_s);
        QCOMPARE(role(0, Roles::AuthorRole).toStringList(), QStringList{u"local author"_s});
        QCOMPARE(role(0, Roles::VersionRole).toString(), u"1.2.3"_s);
        QCOMPARE(role(0, Roles::IdRole).toString(), u"carryon"_s);
        QCOMPARE(role(0, Roles::SideRole).toString(), u"client"_s);
        QCOMPARE(role(0, Roles::DescriptionRole).toString(), u"Pick up chests"_s);
        QCOMPARE(role(0, Roles::DependenciesRole).toStringList(), QStringList({u"game@1.22.0"_s, u"survival@*"_s}));
        QVERIFY(role(0, Roles::TagsRole).toStringList().isEmpty());
        QVERIFY(role(0, Roles::UrlRole).toUrl().isEmpty());
        QCOMPARE(role(0, Roles::FavoriteRole).toBool(), false);
        QCOMPARE(role(0, Roles::SelectRole).toBool(), false);
        // empty means no update
        QCOMPARE(role(0, Roles::UpdateVersionRole).typeId(), QMetaType::QString);
        QVERIFY(role(0, Roles::UpdateVersionRole).toString().isEmpty());

        // no logo url yet, the provider still reads the icon from the zip
        const QVariant icon = role(0, Roles::IconRole);
        QCOMPARE(icon.typeId(), QMetaType::QString);
        QCOMPARE(icon.toString(), u"image://modicon/carryon@1.2.3?file=&url="_s);
    }

    // online info adds the link, tags and update, what is shown about the mod stays local
    void onlineInfoKeepsTheLocalInfo() {
        auto local = localInfo(u"carryon"_s, u"1.0.0"_s, QFileInfo{});
        local.mSide = u"client"_s;
        mStore->add(vsmm::ModEntry{std::move(local)});
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        applyOnline(u"carryon"_s, onlineInfo({release(u"1.1.0"_s, {u"1.22.0"_s})}));

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(0, 0));
        // the icon too, a mod without a local icon shows the online logo
        QCOMPARE(changed.at(0).at(2).value<QList<int>>(),
                 QList<int>({Roles::UpdateVersionRole, Roles::UrlRole, Roles::IconRole}));

        QCOMPARE(role(0, Roles::NameRole).toString(), u"carryon (local)"_s);
        QCOMPARE(role(0, Roles::AuthorRole).toStringList(), QStringList{u"local author"_s});
        QCOMPARE(role(0, Roles::VersionRole).toString(), u"1.0.0"_s);
        QCOMPARE(role(0, Roles::SideRole).toString(), u"client"_s);
        QCOMPARE(role(0, Roles::TagsRole).toStringList(), QStringList({u"Storage"_s, u"QoL"_s}));
        QCOMPARE(role(0, Roles::UrlRole).toUrl(), QUrl{u"https://mods.vintagestory.at/carryon"_s});
        QCOMPARE(role(0, Roles::UpdateVersionRole).toString(), u"1.1.0"_s);
    }

    // same id format ModImageProvider parses, see iconId() in its test
    void iconRoleBuildsTheProviderId() {
        // the space must survive the round trip through the id
        const QFileInfo zip{u"/mods/carry on.zip"_s};
        mStore->add(vsmm::ModEntry{localInfo(u"carryon"_s, u"1.0.0"_s, zip)});
        vsmm::ModOnlineInfo info = onlineInfo();
        info.mLogo = QUrl{u"https://mods.vintagestory.at/files/asset/4405/logo.png"_s};

        applyOnline(u"carryon"_s, std::move(info));

        // the version is part of the id, so an update in place still makes qml ask again
        QCOMPARE(
            role(0, Roles::IconRole).toString(),
            u"image://modicon/carryon@1.0.0?file=%1&url=https%3A%2F%2Fmods.vintagestory.at%2Ffiles%2Fasset%2F4405%2Flogo.png"_s
                .arg(QString::fromLatin1(QUrl::toPercentEncoding(zip.absoluteFilePath()))));
    }

    void favoriteChangeRefreshesOnlyItsRow() {
        addThree();
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        mStore->entry(u"betterruins"_s).setFavorite(true);
        emit mStore->modFavoriteStateChanged(u"betterruins"_s);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(changed.at(0).at(2).value<QList<int>>(), QList<int>{Roles::FavoriteRole});
        QCOMPARE(role(1, Roles::FavoriteRole).toBool(), true);
        QCOMPARE(role(0, Roles::FavoriteRole).toBool(), false);
    }

    void favoriteChangeOutsideTheModelIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Favorite state changed for mod ghost outside the model");
        emit mStore->modFavoriteStateChanged(u"ghost"_s);

        QCOMPARE(changed.count(), 0);
    }

    // the delegate binds to this role, so the checkbox survives being scrolled out and recycled
    void selectionChangeRefreshesOnlyItsRow() {
        addThree();
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        mStore->entry(u"betterruins"_s).setSelected(true);
        emit mStore->modSelected(u"betterruins"_s);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(changed.at(0).at(2).value<QList<int>>(), QList<int>{Roles::SelectRole});
        QCOMPARE(role(1, Roles::SelectRole).toBool(), true);
        QCOMPARE(role(0, Roles::SelectRole).toBool(), false);
    }

    void selectionChangeOutsideTheModelIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Select state changed for mod ghost outside the model");
        emit mStore->modSelected(u"ghost"_s);

        QCOMPARE(changed.count(), 0);
    }

    // the proxy maps this to a view row for shift+click
    void indexOfFindsTheModRow() {
        addThree();

        const QModelIndex idx = mModel->indexOf(u"betterruins"_s);

        QVERIFY(idx.isValid());
        QCOMPARE(idx.model(), mModel.get());
        QCOMPARE(idx.row(), 1);
    }

    void indexOfFollowsRemovedRows() {
        addThree();

        mStore->remove(u"carryon"_s);

        QCOMPARE(mModel->indexOf(u"animalcages"_s).row(), 1);
        QVERIFY(!mModel->indexOf(u"carryon"_s).isValid());
    }

    void indexOfAnUnknownModIsInvalid() {
        addThree();

        QVERIFY(!mModel->indexOf(u"ghost"_s).isValid());
        QVERIFY(!mModel->indexOf(QString{}).isValid());
    }

    void onlineInfoOutsideTheModelIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Online info changed for mod ghost outside the model");
        emit mStore->modOnlineInfoUpdated(u"ghost"_s);

        QCOMPARE(changed.count(), 0);
    }

    // the enable switch in the delegate binds to this role
    void disabledStateChangeRefreshesOnlyItsRow() {
        addThree();
        QCOMPARE(role(1, Roles::DisabledRole).toBool(), false);
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        mStore->entry(u"betterruins"_s).setDisabled(true);
        emit mStore->modDisabledStateChanged(u"betterruins"_s);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(1, 1));
        QCOMPARE(changed.at(0).at(2).value<QList<int>>(), QList<int>{Roles::DisabledRole});
        QCOMPARE(role(1, Roles::DisabledRole).toBool(), true);
        QCOMPARE(role(0, Roles::DisabledRole).toBool(), false);
    }

    void disabledStateChangeOutsideTheModelIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Disabled state changed for mod ghost outside the model");
        emit mStore->modDisabledStateChanged(u"ghost"_s);

        QCOMPARE(changed.count(), 0);
    }

    void unknownRoleIsInvalid() {
        mStore->add(mod(u"carryon"_s));

        QVERIFY(!role(0, Qt::DisplayRole).isValid());
        QVERIFY(!role(0, Roles::DisabledRole + 1).isValid());
    }

    void invalidIndexIsInvalid() {
        mStore->add(mod(u"carryon"_s));

        QVERIFY(!mModel->data(QModelIndex{}, Roles::NameRole).isValid());
    }

    // index() refuses rows past the end, only an index from another model gets that far
    void foreignRowBeyondTheModelIsInvalid() {
        mStore->add(mod(u"carryon"_s));
        const QStringListModel foreign{QStringList(6, u"x"_s)};
        const QModelIndex beyond = foreign.index(5);
        QVERIFY(beyond.isValid());

        QVERIFY(!mModel->data(beyond, Roles::NameRole).isValid());
    }

    // ModStore::reload empties the store before the model drops its rows, so rows can outlive their entry
    void rowWhoseModLeftTheStoreIsInvalid() {
        emit mStore->modAdded(u"ghost"_s);

        QCOMPARE(mModel->rowCount(QModelIndex{}), 1);
        QVERIFY(!role(0, Roles::NameRole).isValid());
        QVERIFY(!role(0, Roles::IdRole).isValid());
    }

    void updateOutsideTheModelIsIgnored() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg, "Update for mod ghost outside the model");
        emit mStore->modUpdated(u"ghost"_s);

        QCOMPARE(changed.count(), 0);
    }

    // tags come from the cache, so the rows refresh once the writer has stored them
    void storedDetailsRefreshTheTags() {
        addThree();
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};

        emit mCache->modsDetailsStored({u"animalcages"_s, u"carryon"_s});

        QCOMPARE(changed.count(), 2);
        // a set has no fixed order
        QList rows{changedRows(changed.at(0)), changedRows(changed.at(1))};
        std::ranges::sort(rows);
        QCOMPARE(rows, (QList{qMakePair(0, 0), qMakePair(2, 2)}));
        for (const QList<QVariant> &args : changed) {
            QCOMPARE(args.at(2).value<QList<int>>(), QList<int>{Roles::TagsRole});
        }
    }

    void storedDetailsOutsideTheModelAreSkipped() {
        mStore->add(mod(u"carryon"_s));
        const QSignalSpy changed{mModel.get(), &QAbstractItemModel::dataChanged};
        // a set has no fixed order, pick an unknown id that comes before carryon
        QSet<QString> stored;
        for (int i = 0; i < 100 && (stored.isEmpty() || *stored.cbegin() == u"carryon"_s); ++i) {
            stored = {u"ghost%1"_s.arg(i), u"carryon"_s};
        }
        QCOMPARE_NE(*stored.cbegin(), u"carryon"_s);

        enableModelTracing();
        QTest::ignoreMessage(QtDebugMsg,
                             qPrintable(u"Mod %1 details stored outside the model"_s.arg(*stored.cbegin())));
        emit mCache->modsDetailsStored(stored);

        QCOMPARE(changed.count(), 1);
        QCOMPARE(changedRows(changed.at(0)), qMakePair(0, 0));
    }
};

QTEST_GUILESS_MAIN(LocalModListModelUnitTest)
#include "LocalModListModelUnitTest.moc"
