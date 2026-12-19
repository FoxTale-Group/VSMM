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

#include "LocalModSortFilterModelTestUtils.hpp"

#include <LocalModSortFilterModel.hpp>

#include <QLoggingCategory>
#include <QMetaEnum>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace vsmm::test;
using Status = vsmm::LocalModSortFilterModel::FilterStatus;
using Roles = vsmm::LocalModListModel::Roles;

namespace {
// four mods whose zip order is neither alphabetical nor case-consistent
[[nodiscard]] QStringList unsortedNames() {
    return {u"zebra Utils"_s, u"Carry On"_s, u"animal Cages"_s, u"Better Ruins"_s};
}

// one status per mod, animal Cages has none
void flagStatuses(SourceModelStub &source) {
    source.setFlag(u"Carry On"_s, Roles::UpdateVersionRole, true);
    source.setFlag(u"Better Ruins"_s, Roles::DisabledRole, true);
    source.setFlag(u"zebra Utils"_s, Roles::FavoriteRole, true);
}
} // namespace

class LocalModSortFilterModelUnitTest : public QObject {
    Q_OBJECT

  private slots:
    // the proxy has no logs, keep the rest quiet
    void init() { QLoggingCategory::setFilterRules(u"*=false"_s); }

    void freshProxyIsEmptyAndUnfiltered() {
        const vsmm::LocalModSortFilterModel proxy;

        QVERIFY(proxy.filterRegularExpression().pattern().isEmpty());
        QCOMPARE(proxy.rowCount(QModelIndex{}), 0);
    }

    // the filter can be typed before the first scan hands the view a source model
    void filterSetBeforeTheSourceModelSurvives() {
        vsmm::LocalModSortFilterModel proxy;

        proxy.setFilterFixedString(u"carry"_s);

        QCOMPARE(proxy.rowCount(QModelIndex{}), 0);

        // and it applies to the model attached afterwards
        SourceModelStub source{unsortedNames()};
        proxy.setSourceModel(&source);

        QCOMPARE(visibleNames(proxy), QStringList({u"Carry On"_s}));
    }

    void sortsByNameCaseInsensitively_data() {
        QTest::addColumn<QStringList>("names");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("mixed-case") << unsortedNames()
                                    << QStringList(
                                           {u"animal Cages"_s, u"Better Ruins"_s, u"Carry On"_s, u"zebra Utils"_s});
        QTest::newRow("case-only-difference")
            << QStringList({u"carry on"_s, u"CARRY"_s}) << QStringList({u"CARRY"_s, u"carry on"_s});
        QTest::newRow("already-sorted") << QStringList({u"a"_s, u"b"_s}) << QStringList({u"a"_s, u"b"_s});
        QTest::newRow("single-row") << QStringList({u"Carry On"_s}) << QStringList({u"Carry On"_s});
        QTest::newRow("empty") << QStringList{} << QStringList{};
    }

    // sorting happens when the source is attached, no explicit sort() call from the outside
    void sortsByNameCaseInsensitively() {
        QFETCH(const QStringList, names);
        QFETCH(const QStringList, expected);

        SourceModelStub source{names};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        QCOMPARE(visibleNames(proxy), expected);
    }

    // a mod scanned later must not land at the bottom, dynamic sorting is what puts it in place
    void rowAddedLaterLandsSorted() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        source.append(u"Bees"_s);

        QCOMPARE(visibleNames(proxy),
                 QStringList({u"animal Cages"_s, u"Bees"_s, u"Better Ruins"_s, u"Carry On"_s, u"zebra Utils"_s}));
    }

    // the online info replaces the zip name, so a row can be renamed after it was placed
    void renamedRowIsResorted() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        source.rename(0, u"aaa Utils"_s); // "zebra Utils" moves from last to first

        QCOMPARE(visibleNames(proxy),
                 QStringList({u"aaa Utils"_s, u"animal Cages"_s, u"Better Ruins"_s, u"Carry On"_s}));
    }

    void removedRowLeavesTheProxy() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        source.removeAt(1); // "Carry On"

        QCOMPARE(visibleNames(proxy), QStringList({u"animal Cages"_s, u"Better Ruins"_s, u"zebra Utils"_s}));
    }

    void filterMatchesNameSubstringCaseInsensitively_data() {
        QTest::addColumn<QString>("filterText");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("empty-accepts-all")
            << QString{} << QStringList({u"animal Cages"_s, u"Better Ruins"_s, u"Carry On"_s, u"zebra Utils"_s});
        QTest::newRow("prefix") << u"Carry"_s << QStringList({u"Carry On"_s});
        QTest::newRow("lowercase-matches-capital") << u"carry"_s << QStringList({u"Carry On"_s});
        QTest::newRow("uppercase-matches-lowercase") << u"ZEBRA"_s << QStringList({u"zebra Utils"_s});
        QTest::newRow("mid-word") << u"nima"_s << QStringList({u"animal Cages"_s});
        // matches are kept in sorted order, not in match order
        QTest::newRow("several-matches") << u"a"_s << QStringList({u"animal Cages"_s, u"Carry On"_s, u"zebra Utils"_s});
        QTest::newRow("space") << u"l C"_s << QStringList({u"animal Cages"_s});
        QTest::newRow("no-match") << u"nothing"_s << QStringList{};
        // a regex dot would match every name
        QTest::newRow("dot-is-literal") << u"."_s << QStringList{};
        // an unescaped bracket would be an invalid pattern
        QTest::newRow("bracket-is-literal") << u"("_s << QStringList{};
    }

    void filterMatchesNameSubstringCaseInsensitively() {
        QFETCH(const QString, filterText);
        QFETCH(const QStringList, expected);

        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        proxy.setFilterFixedString(filterText);

        QCOMPARE(visibleNames(proxy), expected);
    }

    void clearingTheFilterRestoresEveryRow() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterFixedString(u"carry"_s);
        QCOMPARE(proxy.rowCount(QModelIndex{}), 1);

        proxy.setFilterFixedString(QString{});

        QCOMPARE(visibleNames(proxy),
                 QStringList({u"animal Cages"_s, u"Better Ruins"_s, u"Carry On"_s, u"zebra Utils"_s}));
    }

    // a scan running behind an already typed search must respect it
    void filterAppliesToRowsAddedAfterwards() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterFixedString(u"ruins"_s);

        source.append(u"More Ruins"_s);
        source.append(u"Carry On Too"_s);

        QCOMPARE(visibleNames(proxy), QStringList({u"Better Ruins"_s, u"More Ruins"_s}));
    }

    // renaming into and out of the filter has to move the row in and out of the view
    void renamedRowIsRefiltered() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterFixedString(u"ruins"_s);
        QCOMPARE(visibleNames(proxy), QStringList({u"Better Ruins"_s}));

        source.rename(1, u"Carry On Ruins"_s);
        QCOMPARE(visibleNames(proxy), QStringList({u"Better Ruins"_s, u"Carry On Ruins"_s}));

        source.rename(3, u"Plain Ruins"_s); // "Better Ruins" is source row 3
        QCOMPARE(visibleNames(proxy), QStringList({u"Carry On Ruins"_s, u"Plain Ruins"_s}));
    }

    // the search field calls this by name, so the metaobject entry is part of the contract
    void setFilterFixedStringIsInvokable() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        QVERIFY(QMetaObject::invokeMethod(&proxy, "setFilterFixedString", Q_ARG(QString, u"carry"_s)));

        QCOMPARE(visibleNames(proxy), QStringList({u"Carry On"_s}));
    }

    void statusKeepsOnlyMatchingRows_data() {
        QTest::addColumn<int>("status");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("all") << static_cast<int>(Status::All)
                             << QStringList({u"animal Cages"_s, u"Better Ruins"_s, u"Carry On"_s, u"zebra Utils"_s});
        QTest::newRow("updates") << static_cast<int>(Status::Updates) << QStringList({u"Carry On"_s});
        QTest::newRow("enabled") << static_cast<int>(Status::Enabled)
                                 << QStringList({u"animal Cages"_s, u"Carry On"_s, u"zebra Utils"_s});
        QTest::newRow("disabled") << static_cast<int>(Status::Disabled) << QStringList({u"Better Ruins"_s});
        QTest::newRow("favorite") << static_cast<int>(Status::Favorite) << QStringList({u"zebra Utils"_s});
    }

    void statusKeepsOnlyMatchingRows() {
        QFETCH(const int, status);
        QFETCH(const QStringList, expected);
        SourceModelStub source{unsortedNames()};
        flagStatuses(source);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        proxy.setFilterStatus(static_cast<Status>(status));

        QCOMPARE(visibleNames(proxy), expected);
    }

    // the search text still applies on top of the status
    void statusAndTextMustBothMatch() {
        SourceModelStub source{unsortedNames()};
        source.setFlag(u"Carry On"_s, Roles::FavoriteRole, true);
        source.setFlag(u"zebra Utils"_s, Roles::FavoriteRole, true);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        proxy.setFilterStatus(Status::Favorite);
        proxy.setFilterFixedString(u"carry"_s);

        QCOMPARE(visibleNames(proxy), QStringList({u"Carry On"_s}));
    }

    // a mod toggled in the list has to join or leave the filtered view
    void statusChangeInTheSourceIsRefiltered() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterStatus(Status::Disabled);
        QVERIFY(visibleNames(proxy).isEmpty());

        source.setFlag(u"Carry On"_s, Roles::DisabledRole, true);
        QCOMPARE(visibleNames(proxy), QStringList({u"Carry On"_s}));

        source.setFlag(u"Carry On"_s, Roles::DisabledRole, false);
        QVERIFY(visibleNames(proxy).isEmpty());
    }

    // online info arriving or a replaced zip changes only the update version
    void updateVersionChangeInTheSourceIsRefiltered() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterStatus(Status::Updates);
        QVERIFY(visibleNames(proxy).isEmpty());

        source.setFlag(u"Carry On"_s, Roles::UpdateVersionRole, true);
        QCOMPARE(visibleNames(proxy), QStringList({u"Carry On"_s}));

        source.setFlag(u"Carry On"_s, Roles::UpdateVersionRole, false);
        QVERIFY(visibleNames(proxy).isEmpty());
    }

    void backToAllShowsEveryRow() {
        SourceModelStub source{unsortedNames()};
        flagStatuses(source);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterStatus(Status::Disabled);
        QCOMPARE(proxy.rowCount(QModelIndex{}), 1);

        proxy.setFilterStatus(Status::All);

        QCOMPARE(visibleNames(proxy),
                 QStringList({u"animal Cages"_s, u"Better Ruins"_s, u"Carry On"_s, u"zebra Utils"_s}));
    }

    void settingTheSameStatusIsANoOp() {
        SourceModelStub source{unsortedNames()};
        flagStatuses(source);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterStatus(Status::Disabled);
        const QSignalSpy inserted{&proxy, &QAbstractItemModel::rowsInserted};
        const QSignalSpy removed{&proxy, &QAbstractItemModel::rowsRemoved};
        const QSignalSpy layoutChanged{&proxy, &QAbstractItemModel::layoutChanged};
        const QSignalSpy reset{&proxy, &QAbstractItemModel::modelReset};

        proxy.setFilterStatus(Status::Disabled);

        QCOMPARE(inserted.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(layoutChanged.count(), 0);
        QCOMPARE(reset.count(), 0);
        QCOMPARE(visibleNames(proxy), QStringList({u"Better Ruins"_s}));
    }

    // qml refers to the statuses by these names, a rename breaks it silently
    void statusNamesMatchTheQmlContract() {
        const QMetaEnum statuses = QMetaEnum::fromType<Status>();

        QCOMPARE(statuses.keyCount(), 5);
        QCOMPARE(statuses.keyToValue("All"), Status::All);
        QCOMPARE(statuses.keyToValue("Updates"), Status::Updates);
        QCOMPARE(statuses.keyToValue("Enabled"), Status::Enabled);
        QCOMPARE(statuses.keyToValue("Disabled"), Status::Disabled);
        QCOMPARE(statuses.keyToValue("Favorite"), Status::Favorite);
    }

    // the status picker calls this by name, so the metaobject entry is part of the contract
    void setFilterStatusIsInvokable() {
        SourceModelStub source{unsortedNames()};
        flagStatuses(source);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        QVERIFY(QMetaObject::invokeMethod(&proxy, "setFilterStatus", Q_ARG(Status, Status::Favorite)));

        QCOMPARE(visibleNames(proxy), QStringList({u"zebra Utils"_s}));
    }

    // what a bulk action over the shown mods acts on, in view order
    void modIdsFollowTheSortAndBothFilters() {
        SourceModelStub source{unsortedNames()};
        source.setFlag(u"Carry On"_s, Roles::FavoriteRole, true);
        source.setFlag(u"zebra Utils"_s, Roles::FavoriteRole, true);
        source.setFlag(u"animal Cages"_s, Roles::FavoriteRole, true);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        QCOMPARE(proxy.getModIds(), visibleNames(proxy));

        proxy.setFilterStatus(Status::Favorite);
        QCOMPARE(proxy.getModIds(), (QStringList{u"animal Cages"_s, u"Carry On"_s, u"zebra Utils"_s}));

        proxy.setFilterFixedString(u"carry"_s);
        QCOMPARE(proxy.getModIds(), QStringList{u"Carry On"_s});
    }

    void modIdsOfAnEmptyViewAreEmpty() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterStatus(Status::Disabled);

        QVERIFY(proxy.getModIds().isEmpty());
    }

    // qml calls it by name
    void modIdsAreInvokable() {
        SourceModelStub source{unsortedNames()};
        flagStatuses(source);
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        proxy.setFilterStatus(Status::Disabled);
        QStringList ids;

        QVERIFY(QMetaObject::invokeMethod(&proxy, "getModIds", qReturnArg(ids)));

        QCOMPARE(ids, QStringList{u"Better Ruins"_s});
    }

    void rangeModIdsOutsideTheViewAreEmpty_data() {
        QTest::addColumn<int>("toRow");

        QTest::newRow("negative") << -1;
        QTest::newRow("row-count") << 4;
        QTest::newRow("past-row-count") << 5;
    }

    void rangeModIdsOutsideTheViewAreEmpty() {
        QFETCH(const int, toRow);
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        QVERIFY(proxy.getRangeModIds(u"Carry On"_s, toRow).isEmpty());
    }

    // the start is looked up in the proxy's own model, so a stub source never has it
    void rangeModIdsWithoutAKnownStartAreTheClickedRow() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);

        QCOMPARE(proxy.getRangeModIds(u"ghost"_s, 2), QStringList{u"Carry On"_s});
        QCOMPARE(proxy.getRangeModIds(QString{}, 0), QStringList{u"animal Cages"_s});
    }

    // qml calls it by name
    void rangeModIdsAreInvokable() {
        SourceModelStub source{unsortedNames()};
        vsmm::LocalModSortFilterModel proxy;
        proxy.setSourceModel(&source);
        QStringList ids;

        QVERIFY(QMetaObject::invokeMethod(&proxy, "getRangeModIds", qReturnArg(ids), u"ghost"_s, 1));

        QCOMPARE(ids, QStringList{u"Better Ruins"_s});
    }
};

QTEST_GUILESS_MAIN(LocalModSortFilterModelUnitTest)
#include "LocalModSortFilterModelUnitTest.moc"
