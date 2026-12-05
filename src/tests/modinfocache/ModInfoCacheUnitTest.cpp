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

#include <FileTestUtils.hpp>
#include <ModEntryTestUtils.hpp>
#include <ModInfoCache.hpp>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSet>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTest>
#include <QTimeZone>

#include <chrono>
#include <memory>
#include <optional>

using namespace Qt::StringLiterals;
using namespace vsmm::test;

namespace {

// the file ModInfoCache opens, under the test mode cache dir
[[nodiscard]] QString dbPath() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/modinfocache.db"_s;
}

[[nodiscard]] QDateTime utc(QDate date, QTime time) { return QDateTime{date, time, QTimeZone::UTC}; }

// for rows the cache api cannot write (old fetch times, an older schema), returns the first error or an empty string
[[nodiscard]] QString execRaw(const QStringList &statements) {
    const QString connection = u"modinfocache-test"_s;
    QString error;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
        db.setDatabaseName(dbPath());
        if (!db.open()) {
            error = db.lastError().text();
        }
        QSqlQuery query{db};
        for (const QString &statement : statements) {
            if (!error.isEmpty()) {
                break;
            }
            if (!query.exec(statement)) {
                error = u"%1: %2"_s.arg(statement, query.lastError().text());
            }
        }
    }
    QSqlDatabase::removeDatabase(connection);
    return error;
}

// first column of the first row, or an invalid QVariant
[[nodiscard]] QVariant queryRaw(const QString &statement) {
    const QString connection = u"modinfocache-test"_s;
    QVariant value;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, connection);
        db.setDatabaseName(dbPath());
        QSqlQuery query{db};
        if (db.open() && query.exec(statement) && query.next()) {
            value = query.value(0);
        }
    }
    QSqlDatabase::removeDatabase(connection);
    return value;
}

[[nodiscard]] vsmm::ModRelease release(const QString &version, const QStringList &gameVersions, qint64 releaseId) {
    vsmm::ModRelease release;
    release.mReleaseId = releaseId;
    release.mFileId = releaseId * 2;
    release.mDownloads = 2394;
    release.mModIdStr = u"carryon"_s;
    release.mFileName = u"CarryOn_v%1.zip"_s.arg(version);
    release.mChangelog = u"<p>changes in %1</p>"_s.arg(version);
    release.mModVersion = ver(version);
    release.mCreated = utc({2026, 10, 14}, {13, 43, 4});
    release.mMainFile = QUrl{u"https://moddbcdn.vintagestory.at/CarryOn_v%1.zip"_s.arg(version)};
    for (const QString &gameVersion : gameVersions) {
        release.mGameVersions.append(ver(gameVersion));
    }
    return release;
}

// every field set, so a column that is not written or not read shows up as a difference
[[nodiscard]] vsmm::ModOnlineInfo fullInfo(const QDateTime &lastReleased = utc({2026, 10, 14}, {14, 48, 50})) {
    vsmm::ModScreenshot screenshot;
    screenshot.mFileId = 8045;
    screenshot.mMainFile = QUrl{u"https://moddbcdn.vintagestory.at/CarryOnLogo2.png"_s};
    screenshot.mThumbnail = QUrl{u"https://moddbcdn.vintagestory.at/CarryOnLogo2_55_60.png"_s};
    screenshot.mFileName = u"CarryOnLogo2.png"_s;
    // inside the central european daylight saving gap, so a local time conversion would move it
    screenshot.mCreated = utc({2026, 3, 29}, {2, 30, 0});

    vsmm::ModOnlineInfo info;
    info.mModId = 890;
    info.mAssetId = 4405;
    info.mDownloads = 1097804;
    info.mFollows = 8001;
    info.mComments = 769;
    info.mTrendingPoints = -1;
    info.mName = u"Carry On"_s;
    info.mAuthor = u"NerdScurvy"_s;
    info.mUrlAlias = u"carryon"_s;
    info.mSide = u"both"_s;
    info.mType = u"mod"_s;
    info.mText = u"<p>Pick up chests</p>"_s;
    info.mCreated = utc({2022, 10, 22}, {1, 30, 37});
    info.mLastModified = utc({2026, 10, 21}, {17, 55, 19});
    info.mLastReleased = lastReleased;
    info.mLogo = QUrl{u"https://moddbcdn.vintagestory.at/CarryOnLogo.png"_s};
    info.mHomepage = QUrl{u"https://example.org/carryon"_s};
    info.mSourceCode = QUrl{u"https://github.com/NerdScurvy/CarryOn"_s};
    info.mIssueTracker = QUrl{u"https://github.com/NerdScurvy/CarryOn/issues"_s};
    info.mWiki = QUrl{u"https://wiki.vintagestory.at/CarryOn"_s};
    info.mTrailerVideo = QUrl{u"https://www.youtube.com/watch?v=carryon"_s};
    info.mTags = {u"Storage"_s, u"QoL"_s};
    // api order, not version order, and build metadata that semver's == ignores
    info.mReleases = {release(u"2.0.0-rc.1+build.7"_s, {u"1.22.0"_s, u"1.22.1"_s}, 61180),
                      release(u"1.14.3"_s, {u"1.21.0"_s}, 60001)};
    info.mScreenshots = {screenshot};
    return info;
}

[[nodiscard]] QJsonObject listEntry(qint64 modId, const QStringList &ids, const QJsonValue &lastReleased) {
    QJsonObject entry{{"modid"_L1, modId},
                      {"assetid"_L1, modId * 5},
                      {"name"_L1, u"Mod %1"_s.arg(modId)},
                      {"modidstrs"_L1, QJsonArray::fromStringList(ids)},
                      {"tags"_L1, QJsonArray{"Storage"_L1, "QoL"_L1}}};
    if (!lastReleased.isUndefined()) {
        entry.insert("lastreleased"_L1, lastReleased);
    }
    return entry;
}

[[nodiscard]] QByteArray listReply(const QJsonArray &mods) {
    return QJsonDocument{QJsonObject{{"statuscode"_L1, "200"_L1}, {"mods"_L1, mods}}}.toJson(QJsonDocument::Compact);
}

constexpr auto CARRYON_RELEASED = "2026-10-14 14:48:50";

} // namespace

class ModInfoCacheUnitTest : public QObject {
    Q_OBJECT

    std::unique_ptr<vsmm::ModInfoCache> mCache;

    // the connection name is fixed, so create an instance only once the previous one is gone
    void reopen() {
        mCache.reset();
        mCache = std::make_unique<vsmm::ModInfoCache>();
    }

    static void removeDatabaseFiles() {
        for (const QString &suffix : {u""_s, u"-wal"_s, u"-shm"_s}) {
            QFile::remove(dbPath() + suffix);
        }
    }

    // hands a reply to the worker and waits for its answer, check QTest::currentTestFailed() after it
    void storeList(const QByteArray &reply, bool expectedStored) {
        std::optional<bool> stored;
        QObject receiver;
        connect(mCache.get(), &vsmm::IModInfoCache::modListStored, &receiver,
                [&stored](bool result) { stored = result; });
        mCache->storeModList(reply);
        QTRY_VERIFY(stored.has_value());
        QCOMPARE(*stored, expectedStored);
    }

    // the writer runs one task at a time in order, so the answer to an empty list comes after the details write
    [[nodiscard]] bool storeDetails(QHash<QString, vsmm::ModOnlineInfo> details) {
        mCache->storeModsDetails(std::move(details));
        QTest::ignoreMessage(QtWarningMsg, "Mod list reply has no mods, keeping the stored list");
        storeList(listReply({}), false);
        return !QTest::currentTestFailed();
    }

  private slots:
    void initTestCase() {
        QLoggingCategory::setFilterRules(
            u"*=false\nmodinfocache=true\nmodinfocache.info=false\nmodinfocache.debug=false\n"
            u"modinfocache.writer=true\nmodinfocache.writer.info=false\nmodinfocache.writer.debug=false"_s);
        QStandardPaths::setTestModeEnabled(true);
        QVERIFY2(dbPath().contains("qttest"_L1), qPrintable(dbPath()));
    }

    void cleanupTestCase() { QStandardPaths::setTestModeEnabled(false); }

    void init() {
        removeDatabaseFiles();
        reopen();
    }

    void cleanup() {
        mCache.reset();
        removeDatabaseFiles();
    }

    // details

    void emptyCacheMisses() { QVERIFY(!mCache->getModInfo(u"carryon"_s)); }

    void storedDetailsReadBackEqual() {
        const vsmm::ModOnlineInfo info = fullInfo();

        QVERIFY(storeDetails({{u"carryon"_s, info}}));
        const auto stored = mCache->getModInfo(u"carryon"_s);

        QVERIFY(stored);
        // separate compares first, a failing ModOnlineInfo compare cannot print which field differs
        QVERIFY(stored->mScreenshots == info.mScreenshots);
        QVERIFY(stored->mReleases == info.mReleases);
        QVERIFY(*stored == info);
        // semver's == ignores build metadata, the text does not
        QCOMPARE(str(stored->mReleases.at(0).mModVersion), u"2.0.0-rc.1+build.7"_s);
        QCOMPARE(str(stored->mReleases.at(0).mGameVersions.at(1)), u"1.22.1"_s);
        QCOMPARE(stored->mScreenshots.at(0).mCreated.timeSpec(), Qt::UTC);
    }

    void secondStoreReplacesTheChildRows() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        vsmm::ModOnlineInfo smaller = fullInfo();
        smaller.mReleases = {release(u"1.14.3"_s, {u"1.21.0"_s}, 60001)};
        smaller.mTags = {u"QoL"_s};
        smaller.mScreenshots.clear();

        QVERIFY(storeDetails({{u"carryon"_s, smaller}}));

        const auto stored = mCache->getModInfo(u"carryon"_s);
        QVERIFY(stored);
        QVERIFY(*stored == smaller);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_releases"_s).toInt(), 1);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_release_versions"_s).toInt(), 1);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_detail_tags"_s).toInt(), 1);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_screenshots"_s).toInt(), 0);
    }

    void detailsSurviveAReopen() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));

        reopen();

        const auto stored = mCache->getModInfo(u"carryon"_s);
        QVERIFY(stored);
        QVERIFY(*stored == fullInfo());
    }

    // modinfo ids and api ids do not always agree on case
    void idCaseDoesNotMatter() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));

        QVERIFY(mCache->getModInfo(u"CarryOn"_s));
    }

    // tags

    void storedTagsReadBackInOrder() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));

        QCOMPARE(mCache->getModTags(u"carryon"_s), QStringList({u"Storage"_s, u"QoL"_s}));
        QCOMPARE(mCache->getModTags(u"CarryOn"_s), QStringList({u"Storage"_s, u"QoL"_s}));
    }

    void unknownModHasNoTags() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));

        QVERIFY(mCache->getModTags(u"betterruins"_s).isEmpty());
    }

    void unreadableTagsTableGivesNoTags() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QCOMPARE(execRaw({u"DROP TABLE mod_detail_tags"_s}), QString{});
        QTest::ignoreMessage(
            QtWarningMsg,
            QRegularExpression{u"^Cannot read tags of carryon: .*no such table: mod_detail_tags( |$)"_s});

        QVERIFY(mCache->getModTags(u"carryon"_s).isEmpty());
    }

    void otherSchemaVersionRebuildsTheDatabase() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        mCache.reset();
        QCOMPARE(execRaw({u"PRAGMA user_version = 0"_s, u"CREATE TABLE old_table (x INTEGER)"_s}), QString{});

        reopen();

        QVERIFY(!mCache->getModInfo(u"carryon"_s));
        QCOMPARE(queryRaw(u"SELECT count(*) FROM sqlite_schema WHERE name = 'old_table'"_s).toInt(), 0);
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QVERIFY(mCache->getModInfo(u"carryon"_s));
    }

    void oldDetailsArePrunedOnOpen() {
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}, {u"betterruins"_s, fullInfo()}}));
        mCache.reset();
        const qint64 oldFetch = QDateTime::currentSecsSinceEpoch() - std::chrono::seconds{std::chrono::days{31}}.count();
        QCOMPARE(execRaw({u"UPDATE mod_details SET fetched_at = %1 WHERE mod_id = 'carryon'"_s.arg(oldFetch)}),
                 QString{});

        reopen();

        QVERIFY(!mCache->getModInfo(u"carryon"_s));
        QVERIFY(mCache->getModInfo(u"betterruins"_s));
        // the cascade takes the child rows with it
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_releases WHERE mod_id = 'carryon'"_s).toInt(), 0);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_release_versions WHERE mod_id = 'carryon'"_s).toInt(), 0);
    }

    void unopenableDatabaseActsAsEmpty() {
        mCache.reset();
        removeDatabaseFiles();
        // a directory where the file should be, so sqlite cannot open it
        QVERIFY(QDir{}.mkpath(dbPath()));
        const auto removeDirectory = qScopeGuard([] { QDir{dbPath()}.removeRecursively(); });

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression{u"^Failed to open database .*modinfocache\\.db: "_s});
        reopen();

        mCache->storeModsDetails({{u"carryon"_s, fullInfo()}});
        QVERIFY(!mCache->getModInfo(u"carryon"_s));
        QVERIFY(mCache->getModTags(u"carryon"_s).isEmpty());
        QVERIFY(mCache->staleModIds().isEmpty());
        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})}), false);
    }

    void brokenFileIsRecreated_data() {
        QTest::addColumn<bool>("damagedPages");
        QTest::addColumn<QString>("firstWarning");

        QTest::newRow("not-a-database") << false << u"^Cannot switch .*modinfocache\\.db to WAL$"_s;
        QTest::newRow("damaged-pages") << true << u"^Integrity check of .*modinfocache\\.db failed$"_s;
    }

    // the cache deletes a broken file and starts empty
    void brokenFileIsRecreated() {
        QFETCH(const bool, damagedPages);
        QFETCH(const QString, firstWarning);
        if (damagedPages) {
            QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
            mCache.reset();
            QByteArray file = readFile(dbPath());
            // pages 3 and 4 are table roots, 0xff is no valid page type
            QVERIFY2(file.size() >= 16384, qPrintable(QString::number(file.size())));
            file.replace(8192, 8192, QByteArray(8192, '\xff'));
            QVERIFY(writeFile(dbPath(), file));
        } else {
            mCache.reset();
            removeDatabaseFiles();
            QVERIFY(writeFile(dbPath(), QByteArray(8192, 'x')));
        }

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression{firstWarning});
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression{u"^Recreating the broken database .*modinfocache\\.db$"_s});
        reopen();

        QVERIFY(!mCache->getModInfo(u"carryon"_s));
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QVERIFY(mCache->getModInfo(u"carryon"_s));
    }

    void cacheDirThatIsAFileActsAsEmpty() {
        mCache.reset();
        removeDatabaseFiles();
        const QString cacheDir = QFileInfo{dbPath()}.absolutePath();
        QVERIFY(QDir{cacheDir}.removeRecursively());
        QVERIFY(writeFile(cacheDir, "not a directory"));
        const auto removeFile = qScopeGuard([&cacheDir] { QFile::remove(cacheDir); });

        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression{u"^Failed to create directory for database .*modinfocache\\.db$"_s});
        reopen();

        mCache->storeModsDetails({{u"carryon"_s, fullInfo()}});
        QVERIFY(!mCache->getModInfo(u"carryon"_s));
    }

    void brokenSchemaLeavesTheCacheEmpty_data() {
        QTest::addColumn<QStringList>("statements");
        QTest::addColumn<QString>("warning");

        QTest::newRow("prune") << QStringList{u"DROP TABLE mod_details"_s}
                               << u"^Cannot prune old mod details: .*no such table: mod_details"_s;
        QTest::newRow("prepare") << QStringList{u"DROP TABLE mod_detail_tags"_s}
                                 << u"^Cannot prepare query 1: .*no such table: mod_detail_tags"_s;
        QTest::newRow("reset") << QStringList{u"DROP TABLE mod_details"_s, u"CREATE VIEW mod_details AS SELECT 1"_s,
                                              u"PRAGMA user_version = 0"_s}
                               << u"^Cannot reset the schema of .*modinfocache\\.db: .*mod_details already exists"_s;
    }

    void brokenSchemaLeavesTheCacheEmpty() {
        QFETCH(const QStringList, statements);
        QFETCH(const QString, warning);
        mCache.reset();
        QCOMPARE(execRaw(statements), QString{});

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression{warning});
        reopen();

        mCache->storeModsDetails({{u"carryon"_s, fullInfo()}});
        QVERIFY(!mCache->getModInfo(u"carryon"_s));
        QVERIFY(mCache->getModTags(u"carryon"_s).isEmpty());
        QVERIFY(mCache->staleModIds().isEmpty());
        QVERIFY(!mCache->modListStoredAt().isValid());
        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})}), false);
    }

    void unreadableDetailsTableMisses_data() {
        QTest::addColumn<QString>("table");

        QTest::newRow("details") << u"mod_details"_s;
        QTest::newRow("tags") << u"mod_detail_tags"_s;
        QTest::newRow("screenshots") << u"mod_screenshots"_s;
        QTest::newRow("releases") << u"mod_releases"_s;
        QTest::newRow("release-versions") << u"mod_release_versions"_s;
    }

    void unreadableDetailsTableMisses() {
        QFETCH(const QString, table);
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QCOMPARE(execRaw({u"DROP TABLE %1"_s.arg(table)}), QString{});
        QTest::ignoreMessage(
            QtWarningMsg,
            QRegularExpression{u"^Cannot read details of carryon: .*no such table: %1( |$)"_s.arg(table)});

        QVERIFY(!mCache->getModInfo(u"carryon"_s));
    }

    void failedDetailsWriteKeepsTheStoredOnes_data() {
        QTest::addColumn<QString>("event");

        QTest::newRow("delete-details") << u"BEFORE DELETE ON mod_details"_s;
        QTest::newRow("insert-details") << u"BEFORE INSERT ON mod_details"_s;
        QTest::newRow("insert-tag") << u"BEFORE INSERT ON mod_detail_tags"_s;
        QTest::newRow("insert-screenshot") << u"BEFORE INSERT ON mod_screenshots"_s;
        QTest::newRow("insert-release") << u"BEFORE INSERT ON mod_releases"_s;
        QTest::newRow("insert-release-version") << u"BEFORE INSERT ON mod_release_versions"_s;
    }

    void failedDetailsWriteKeepsTheStoredOnes() {
        QFETCH(const QString, event);
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QCOMPARE(execRaw({u"CREATE TRIGGER blocked %1 BEGIN SELECT RAISE(ABORT, 'blocked'); END"_s.arg(event)}),
                 QString{});
        vsmm::ModOnlineInfo changed = fullInfo();
        changed.mName = u"Changed"_s;
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression{u"^Cannot store details of carryon: .*blocked"_s});

        QVERIFY(storeDetails({{u"carryon"_s, changed}}));

        const auto stored = mCache->getModInfo(u"carryon"_s);
        QVERIFY(stored);
        QCOMPARE(stored->mName, u"Carry On"_s);
        QCOMPARE(stored->mReleases.size(), 2);
    }

    // only the failed mod is rolled back, the rest of the batch is stored
    void failedModKeepsTheRestOfTheBatch() {
        QCOMPARE(execRaw({u"CREATE TRIGGER blocked BEFORE INSERT ON mod_details WHEN NEW.mod_id = 'carryon'"_s
                          u" BEGIN SELECT RAISE(ABORT, 'blocked'); END"_s}),
                 QString{});
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression{u"^Cannot store details of carryon: .*blocked"_s});
        const QSignalSpy stored{mCache.get(), &vsmm::IModInfoCache::modsDetailsStored};

        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}, {u"betterruins"_s, fullInfo()}}));

        QVERIFY(!mCache->getModInfo(u"carryon"_s));
        QVERIFY(mCache->getModInfo(u"betterruins"_s));
        QCOMPARE(stored.count(), 1);
        QCOMPARE(stored.at(0).at(0).value<QSet<QString>>(), QSet<QString>{u"betterruins"_s});
    }

    void unparsableStoredVersionIsSkipped_data() {
        QTest::addColumn<QString>("statement");
        QTest::addColumn<QList<qsizetype>>("gameVersionCounts");

        QTest::newRow("release") << u"UPDATE mod_releases SET modversion = 'not-a-version' WHERE position = 0"_s
                                 << QList<qsizetype>{1};
        QTest::newRow("game-version") << u"UPDATE mod_release_versions SET gameversion = 'not-a-version'"
                                         u" WHERE release_position = 0 AND position = 0"_s
                                      << QList<qsizetype>{1, 1};
    }

    void unparsableStoredVersionIsSkipped() {
        QFETCH(const QString, statement);
        QFETCH(const QList<qsizetype>, gameVersionCounts);
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QCOMPARE(execRaw({statement}), QString{});
        QTest::ignoreMessage(QtWarningMsg, "carryon: Cannot parse stored version 'not-a-version'");

        const auto stored = mCache->getModInfo(u"carryon"_s);

        QVERIFY(stored);
        QList<qsizetype> counts;
        for (const vsmm::ModRelease &release : stored->mReleases) {
            counts.append(release.mGameVersions.size());
        }
        QCOMPARE(counts, gameVersionCounts);
    }

    // list

    void storedListFillsTheTables() {
        storeList(listReply({listEntry(890, {u"carryon"_s, u"carryonextra"_s}, QJsonValue{CARRYON_RELEASED}),
                             listEntry(12, {u"betterruins"_s}, QJsonValue{"2026-09-30 10:00:00"_L1})}),
                  true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list"_s).toInt(), 2);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list_ids"_s).toInt(), 3);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list_tags"_s).toInt(), 4);
        QCOMPARE(queryRaw(u"SELECT modid FROM mod_list_ids WHERE mod_id = 'carryonextra'"_s).toLongLong(), 890);
    }

    void storedAtFollowsTheStoredList() {
        QVERIFY(!mCache->modListStoredAt().isValid());
        const QByteArray reply = listReply({listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})});
        const qint64 before = QDateTime::currentSecsSinceEpoch();

        storeList(reply, true);
        if (QTest::currentTestFailed()) {
            return;
        }
        const qint64 storedAt = mCache->modListStoredAt().toSecsSinceEpoch();
        QVERIFY(storedAt >= before && storedAt <= QDateTime::currentSecsSinceEpoch());

        // an old time, so a rewrite of it shows
        QCOMPARE(execRaw({u"UPDATE mod_list_stored SET stored_at = 1000"_s}), QString{});
        QTest::ignoreMessage(QtWarningMsg, "Mod list reply has no mods, keeping the stored list");
        storeList(listReply({}), false);
        if (QTest::currentTestFailed()) {
            return;
        }
        QCOMPARE(mCache->modListStoredAt(), QDateTime::fromSecsSinceEpoch(1000, QTimeZone::UTC));

        storeList(reply, true);
        if (QTest::currentTestFailed()) {
            return;
        }
        QVERIFY(mCache->modListStoredAt().toSecsSinceEpoch() >= before);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list_stored"_s).toInt(), 1);
    }

    void newListReplacesTheStoredOne() {
        storeList(listReply({listEntry(1, {u"first"_s}, QJsonValue{CARRYON_RELEASED}),
                             listEntry(2, {u"second"_s}, QJsonValue{CARRYON_RELEASED})}),
                  true);
        if (QTest::currentTestFailed()) {
            return;
        }

        storeList(listReply({listEntry(2, {u"second"_s}, QJsonValue{CARRYON_RELEASED}),
                             listEntry(3, {u"third"_s}, QJsonValue{CARRYON_RELEASED})}),
                  true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QCOMPARE(queryRaw(u"SELECT group_concat(modid) FROM (SELECT modid FROM mod_list ORDER BY modid)"_s).toString(),
                 u"2,3"_s);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list_ids WHERE mod_id = 'first'"_s).toInt(), 0);
    }

    void unusableListKeepsTheStoredOne_data() {
        QTest::addColumn<QByteArray>("reply");
        QTest::addColumn<QStringList>("warnings");
        QTest::newRow("not-json") << QByteArray{"{broken"} << QStringList{u"^Cannot parse the mod list: "_s};
        QTest::newRow("status-404") << QByteArray{R"({"statuscode":"404"})"}
                                    << QStringList{u"^Mod list reply has status 404 and no mods array$"_s};
        QTest::newRow("no-mods-array") << QByteArray{R"({"statuscode":"200"})"}
                                       << QStringList{u"^Mod list reply has status 200 and no mods array$"_s};
        QTest::newRow("empty-mods") << listReply({})
                                    << QStringList{u"^Mod list reply has no mods, keeping the stored list$"_s};
        QTest::newRow("no-usable-mods") << listReply({QJsonObject{{"name"_L1, "Broken"_L1}}})
                                        << QStringList{u"^Skipped mod list entry Broken without modid$"_s,
                                                       u"^Mod list reply has no usable mods, keeping the stored list$"_s};
    }

    void unusableListKeepsTheStoredOne() {
        QFETCH(QByteArray, reply);
        QFETCH(QStringList, warnings);
        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})}), true);
        if (QTest::currentTestFailed()) {
            return;
        }

        for (const QString &warning : warnings) {
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression{warning});
        }
        storeList(reply, false);
        if (QTest::currentTestFailed()) {
            return;
        }

        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list"_s).toInt(), 1);
        QCOMPARE(queryRaw(u"SELECT modid FROM mod_list_ids WHERE mod_id = 'carryon'"_s).toLongLong(), 890);
    }

    void unreadableStoredAtIsInvalid() {
        QCOMPARE(execRaw({u"DROP TABLE mod_list_stored"_s}), QString{});
        QTest::ignoreMessage(
            QtWarningMsg,
            QRegularExpression{u"^Cannot read when the mod list was stored: .*no such table: mod_list_stored"_s});

        QVERIFY(!mCache->modListStoredAt().isValid());
    }

    void failedListWriteKeepsTheStoredOne_data() {
        QTest::addColumn<QString>("event");

        QTest::newRow("delete") << u"BEFORE DELETE ON mod_list"_s;
        QTest::newRow("insert-mod") << u"BEFORE INSERT ON mod_list"_s;
        QTest::newRow("insert-id") << u"BEFORE INSERT ON mod_list_ids"_s;
        QTest::newRow("insert-tag") << u"BEFORE INSERT ON mod_list_tags"_s;
        QTest::newRow("insert-stored-at") << u"BEFORE INSERT ON mod_list_stored"_s;
    }

    void failedListWriteKeepsTheStoredOne() {
        QFETCH(const QString, event);
        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})}), true);
        if (QTest::currentTestFailed()) {
            return;
        }
        QCOMPARE(execRaw({u"CREATE TRIGGER blocked %1 BEGIN SELECT RAISE(ABORT, 'blocked'); END"_s.arg(event)}),
                 QString{});
        QTest::ignoreMessage(QtCriticalMsg, QRegularExpression{u"^Cannot store the mod list: .*blocked"_s});

        storeList(listReply({listEntry(2, {u"second"_s}, QJsonValue{CARRYON_RELEASED})}), false);
        if (QTest::currentTestFailed()) {
            return;
        }

        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list"_s).toInt(), 1);
        QCOMPARE(queryRaw(u"SELECT modid FROM mod_list_ids WHERE mod_id = 'carryon'"_s).toLongLong(), 890);
    }

    void entryWithoutModIdIsSkipped() {
        QTest::ignoreMessage(QtWarningMsg, "Skipped mod list entry Broken without modid");

        storeList(listReply({QJsonObject{{"name"_L1, "Broken"_L1}},
                             listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})}),
                  true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list"_s).toInt(), 1);
    }

    // one string id on two mod pages would break the primary key, so the first page wins
    void sharedModIdKeepsTheFirstMod() {
        storeList(listReply({listEntry(1, {u"shared"_s}, QJsonValue{CARRYON_RELEASED}),
                             listEntry(2, {u"shared"_s, u"other"_s}, QJsonValue{CARRYON_RELEASED})}),
                  true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QCOMPARE(queryRaw(u"SELECT modid FROM mod_list_ids WHERE mod_id = 'shared'"_s).toLongLong(), 1);
        QCOMPARE(queryRaw(u"SELECT count(*) FROM mod_list"_s).toInt(), 2);
    }

    // details against the list

    void detailsHitWhenTheListLacksTheMod() {
        storeList(listReply({listEntry(12, {u"betterruins"_s}, QJsonValue{"2026-09-30 10:00:00"_L1})}), true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));

        QVERIFY(mCache->getModInfo(u"carryon"_s));
    }

    void detailsFollowTheListedLastReleased_data() {
        QTest::addColumn<QString>("listedId");
        QTest::addColumn<QJsonValue>("listed");
        QTest::addColumn<QDateTime>("stored");
        QTest::addColumn<bool>("hit");
        const QDateTime released = utc({2026, 10, 14}, {14, 48, 50});
        QTest::newRow("same") << u"carryon"_s << QJsonValue{CARRYON_RELEASED} << released << true;
        // a release or an edit of its game versions since the details were fetched
        QTest::newRow("newer-in-list") << u"carryon"_s << QJsonValue{"2026-11-07 19:02:11"_L1} << released << false;
        QTest::newRow("second-id-of-the-page")
            << u"carryonextra"_s << QJsonValue{"2026-11-07 19:02:11"_L1} << released << false;
        // NULL = NULL is not true in sql, so a missing date never counts as fresh
        QTest::newRow("both-dates-missing") << u"carryon"_s << QJsonValue{QJsonValue::Undefined} << QDateTime{}
                                            << false;
        QTest::newRow("stored-date-missing") << u"carryon"_s << QJsonValue{CARRYON_RELEASED} << QDateTime{} << false;
    }

    void detailsFollowTheListedLastReleased() {
        QFETCH(QString, listedId);
        QFETCH(QJsonValue, listed);
        QFETCH(QDateTime, stored);
        QFETCH(bool, hit);
        storeList(listReply({listEntry(890, {u"carryon"_s, u"carryonextra"_s}, listed)}), true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QVERIFY(storeDetails({{listedId, fullInfo(stored)}}));

        QCOMPARE(mCache->getModInfo(listedId).has_value(), hit);
    }

    // stale ids

    void emptyCacheHasNoStaleIds() { QVERIFY(mCache->staleModIds().isEmpty()); }

    void staleIdsFollowTheStoredList_data() {
        QTest::addColumn<QString>("storedId");
        QTest::addColumn<QStringList>("listedIds");
        QTest::addColumn<QJsonValue>("listed");
        QTest::addColumn<QDateTime>("stored");
        QTest::addColumn<QStringList>("stale");
        const QDateTime released = utc({2026, 10, 14}, {14, 48, 50});
        const QStringList carryon{u"carryon"_s, u"carryonextra"_s};
        QTest::newRow("same") << u"carryon"_s << carryon << QJsonValue{CARRYON_RELEASED} << released << QStringList{};
        QTest::newRow("newer-in-list") << u"carryon"_s << carryon << QJsonValue{"2026-11-07 19:02:11"_L1} << released
                                       << QStringList{u"carryon"_s};
        QTest::newRow("second-id-of-the-page") << u"carryonextra"_s << carryon << QJsonValue{"2026-11-07 19:02:11"_L1}
                                               << released << QStringList{u"carryonextra"_s};
        // missing dates count as stale, like the details lookup misses on them
        QTest::newRow("listed-date-missing") << u"carryon"_s << carryon << QJsonValue{QJsonValue::Undefined}
                                             << released << QStringList{u"carryon"_s};
        QTest::newRow("stored-date-missing") << u"carryon"_s << carryon << QJsonValue{CARRYON_RELEASED} << QDateTime{}
                                             << QStringList{u"carryon"_s};
        QTest::newRow("both-dates-missing") << u"carryon"_s << carryon << QJsonValue{QJsonValue::Undefined}
                                            << QDateTime{} << QStringList{u"carryon"_s};
        // the details lookup hits for these, so nothing to refresh
        QTest::newRow("not-in-list") << u"carryon"_s << QStringList{u"betterruins"_s}
                                     << QJsonValue{"2026-11-07 19:02:11"_L1} << released << QStringList{};
    }

    void staleIdsFollowTheStoredList() {
        QFETCH(const QString, storedId);
        QFETCH(const QStringList, listedIds);
        QFETCH(const QJsonValue, listed);
        QFETCH(const QDateTime, stored);
        QFETCH(const QStringList, stale);
        storeList(listReply({listEntry(890, listedIds, listed)}), true);
        if (QTest::currentTestFailed()) {
            return;
        }

        QVERIFY(storeDetails({{storedId, fullInfo(stored)}}));

        QCOMPARE(mCache->staleModIds(), stale);
    }

    void unreadableListGivesNoStaleIds() {
        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{"2026-11-07 19:02:11"_L1})}), true);
        if (QTest::currentTestFailed()) {
            return;
        }
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QCOMPARE(execRaw({u"DROP TABLE mod_list"_s}), QString{});
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression{u"^Cannot read stale mod ids: .*no such table: mod_list( |$)"_s});

        QVERIFY(mCache->staleModIds().isEmpty());
    }

    // a select left open would keep the old snapshot, so the read after both writes would miss them
    void writeAfterANewListSucceeds() {
        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{CARRYON_RELEASED})}), true);
        if (QTest::currentTestFailed()) {
            return;
        }
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo()}}));
        QVERIFY(mCache->getModInfo(u"carryon"_s));

        storeList(listReply({listEntry(890, {u"carryon"_s}, QJsonValue{"2026-11-07 19:02:11"_L1})}), true);
        if (QTest::currentTestFailed()) {
            return;
        }

        // the read above must not hold a snapshot from before these writes
        QVERIFY(storeDetails({{u"carryon"_s, fullInfo(utc({2026, 11, 7}, {19, 2, 11}))}}));
        const auto stored = mCache->getModInfo(u"carryon"_s);
        QVERIFY(stored);
        QCOMPARE(stored->mLastReleased, utc({2026, 11, 7}, {19, 2, 11}));
    }
};

QTEST_GUILESS_MAIN(ModInfoCacheUnitTest)
#include "ModInfoCacheUnitTest.moc"
