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

#include "ModInfoCache.hpp"
#include "ModInfoCacheSql.hpp"
#include "ModInfoCacheValues.hpp"
#include "ModListWriter.hpp"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QLoggingCategory>
#include <QScopeGuard>
#include <QSqlError>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QStringList>
#include <QTimeZone>
#include <QUrl>
#include <QVariant>

#include <expected>
#include <optional>

Q_STATIC_LOGGING_CATEGORY(cModInfoCache, "modinfocache");

using namespace Qt::StringLiterals;
using namespace vsmm::modinfocache;

namespace {
// SQLITE_CORRUPT or SQLITE_NOTADB, extended codes keep the base code in the low byte
[[nodiscard]] bool isCorrupt(const QSqlError &error) {
    const int code = error.nativeErrorCode().toInt() & 0xff;
    return code == 11 || code == 26;
}
} // namespace

namespace vsmm {
ModInfoCache::ModInfoCache(QObject *parent) : IModInfoCache{parent} {
    // SQLite allows only one writer at a time
    mWriter.setMaxThreadCount(1);

    mDatabase = QSqlDatabase::addDatabase(u"QSQLITE"_s, CONNECTION_NAME);
    mDatabase.setDatabaseName(mDbLocation);

    // cached api data only, a broken file is deleted and built again
    if (const auto result = setUp(); !result && isCorrupt(result.error())) {
        qCWarning(cModInfoCache, "Recreating the broken database %s", qUtf8Printable(mDbLocation));
        mDatabase.close();
        for (const auto suffix : {""_L1, "-wal"_L1, "-shm"_L1}) {
            QFile::remove(mDbLocation + suffix);
        }
        std::ignore = setUp();
    }
}

std::expected<void, QSqlError> ModInfoCache::setUp() {
    if (!QDir{}.mkpath(QFileInfo{mDbLocation}.absolutePath())) {
        qCWarning(cModInfoCache, "Failed to create directory for database %s", qUtf8Printable(mDbLocation));
        return std::unexpected(QSqlError{});
    }

    if (!mDatabase.open()) {
        qCWarning(cModInfoCache, "Failed to open database %s: %s", qUtf8Printable(mDbLocation),
                  qUtf8Printable(mDatabase.lastError().text()));
        return std::unexpected(mDatabase.lastError());
    }

    QSqlQuery query{mDatabase};
    if (!query.exec(u"PRAGMA journal_mode = WAL"_s) || !query.next() || query.value(0).toString() != "wal"_L1) {
        qCWarning(cModInfoCache, "Cannot switch %s to WAL", qUtf8Printable(mDbLocation));
        return std::unexpected(query.lastError());
    }

    // damaged pages pass the pragma above and only fail a later read
    if (!query.exec(u"PRAGMA quick_check"_s) || !query.next() || query.value(0).toString() != "ok"_L1) {
        qCWarning(cModInfoCache, "Integrity check of %s failed", qUtf8Printable(mDbLocation));
        return std::unexpected(QSqlError{{}, {}, QSqlError::StatementError, u"11"_s});
    }

    // GCOVR_EXCL_START
    if (!query.exec(u"PRAGMA synchronous = NORMAL"_s)) {
        qCWarning(cModInfoCache, "Cannot lower the sync level of %s", qUtf8Printable(mDbLocation));
    }
    // GCOVR_EXCL_STOP

    // GCOVR_EXCL_START
    if (!query.exec(u"PRAGMA user_version"_s) || !query.next()) {
        qCWarning(cModInfoCache, "Cannot read the schema version: %s", qUtf8Printable(query.lastError().text()));
        return std::unexpected(query.lastError());
    }
    // GCOVR_EXCL_STOP

    // rebuild the cache when its version differs
    if (query.value(0).toInt() != CACHE_VERSION && !resetSchema(query)) {
        return std::unexpected(query.lastError());
    }

    // GCOVR_EXCL_START
    if (!query.exec(u"PRAGMA foreign_keys = ON"_s)) {
        qCWarning(cModInfoCache, "Cannot enable foreign keys: %s", qUtf8Printable(query.lastError().text()));
        return std::unexpected(query.lastError());
    }
    // GCOVR_EXCL_STOP

    if (!query.prepare(u"DELETE FROM mod_details WHERE fetched_at < :oldest"_s)) {
        qCWarning(cModInfoCache, "Cannot prune old mod details: %s", qUtf8Printable(query.lastError().text()));
        return std::unexpected(query.lastError());
    }
    query.bindValue(u":oldest"_s, QDateTime::currentSecsSinceEpoch() - PRUNE_AFTER.count());
    // GCOVR_EXCL_START
    if (!query.exec()) {
        qCWarning(cModInfoCache, "Cannot prune old mod details: %s", qUtf8Printable(query.lastError().text()));
        return std::unexpected(query.lastError());
    }
    // GCOVR_EXCL_STOP

    if (!createStatements()) {
        return std::unexpected(QSqlError{});
    }

    qCInfo(cModInfoCache, "Database opened successfully");
    return {};
}

ModInfoCache::~ModInfoCache() {
    mWriter.waitForDone();
    mStatements = {};
    mDatabase.close();
    mDatabase = {};
    QSqlDatabase::removeDatabase(CONNECTION_NAME);
}

std::optional<ModOnlineInfo> ModInfoCache::getModInfo(const QString &modId) const {
    if (!getQuery(QueryType::Details)) {
        return std::nullopt;
    }

    QSqlQuery &details = *getQuery(QueryType::Details);
    QSqlQuery &tags = *getQuery(QueryType::Tags);
    QSqlQuery &screenshots = *getQuery(QueryType::Screenshots);
    QSqlQuery &releases = *getQuery(QueryType::Releases);
    QSqlQuery &releaseVersions = *getQuery(QueryType::ReleaseVersions);

    const auto finishAllQueries = qScopeGuard([&] {
        details.finish();
        tags.finish();
        screenshots.finish();
        releases.finish();
        releaseVersions.finish();
    });

    const auto execQuery = [&modId](QSqlQuery &query) {
        query.bindValue(u":mod_id"_s, modId);
        if (!query.exec()) {
            qCWarning(cModInfoCache, "Cannot read details of %s: %s", qUtf8Printable(modId),
                      qUtf8Printable(query.lastError().text()));
            return false;
        }
        return true;
    };

    // not stored or different lastreleased
    if (!execQuery(details) || !details.next()) {
        return std::nullopt;
    }

    ModOnlineInfo info;
    info.mModId = details.value("modid"_L1).toLongLong();
    info.mAssetId = details.value("assetid"_L1).toLongLong();
    info.mName = details.value("name"_L1).toString();
    info.mAuthor = details.value("author"_L1).toString();
    info.mUrlAlias = details.value("urlalias"_L1).toString();
    info.mSide = details.value("side"_L1).toString();
    info.mType = details.value("type"_L1).toString();
    info.mText = details.value("text"_L1).toString();
    info.mLogo = QUrl{details.value("logofile"_L1).toString()};
    info.mHomepage = QUrl{details.value("homepageurl"_L1).toString()};
    info.mSourceCode = QUrl{details.value("sourcecodeurl"_L1).toString()};
    info.mIssueTracker = QUrl{details.value("issuetrackerurl"_L1).toString()};
    info.mWiki = QUrl{details.value("wikiurl"_L1).toString()};
    info.mTrailerVideo = QUrl{details.value("trailervideourl"_L1).toString()};
    info.mDownloads = details.value("downloads"_L1).toLongLong();
    info.mFollows = details.value("follows"_L1).toLongLong();
    info.mComments = details.value("comments"_L1).toLongLong();
    info.mTrendingPoints = details.value("trendingpoints"_L1).toLongLong();
    info.mCreated = dateOrInvalid(details.value("created"_L1));
    info.mLastModified = dateOrInvalid(details.value("lastmodified"_L1));
    info.mLastReleased = dateOrInvalid(details.value("lastreleased"_L1));

    if (!execQuery(tags)) {
        return std::nullopt;
    }
    const int tagName = tags.record().indexOf("tag"_L1);
    while (tags.next()) {
        info.mTags.append(tags.value(tagName).toString());
    }

    if (!execQuery(screenshots)) {
        return std::nullopt;
    }

    const QSqlRecord screenshotColumns = screenshots.record();
    const int screenshotFileId = screenshotColumns.indexOf("fileid"_L1);
    const int screenshotMainFile = screenshotColumns.indexOf("mainfile"_L1);
    const int screenshotFileName = screenshotColumns.indexOf("filename"_L1);
    const int screenshotThumbnail = screenshotColumns.indexOf("thumbnailfilename"_L1);
    const int screenshotCreated = screenshotColumns.indexOf("created"_L1);
    while (screenshots.next()) {
        ModScreenshot screenshot;
        screenshot.mFileId = screenshots.value(screenshotFileId).toLongLong();
        screenshot.mMainFile = QUrl{screenshots.value(screenshotMainFile).toString()};
        screenshot.mFileName = screenshots.value(screenshotFileName).toString();
        screenshot.mThumbnail = QUrl{screenshots.value(screenshotThumbnail).toString()};
        screenshot.mCreated = dateOrInvalid(screenshots.value(screenshotCreated));
        info.mScreenshots.append(std::move(screenshot));
    }

    if (!execQuery(releases)) {
        return std::nullopt;
    }
    const QSqlRecord releaseColumns = releases.record();
    const int releasePosition = releaseColumns.indexOf("position"_L1);
    const int releaseId = releaseColumns.indexOf("releaseid"_L1);
    const int releaseModIdStr = releaseColumns.indexOf("modidstr"_L1);
    const int releaseModVersion = releaseColumns.indexOf("modversion"_L1);
    const int releaseFileName = releaseColumns.indexOf("filename"_L1);
    const int releaseMainFile = releaseColumns.indexOf("mainfile"_L1);
    const int releaseFileId = releaseColumns.indexOf("fileid"_L1);
    const int releaseDownloads = releaseColumns.indexOf("downloads"_L1);
    const int releaseCreated = releaseColumns.indexOf("created"_L1);
    const int releaseChangelog = releaseColumns.indexOf("changelog"_L1);

    // stored position to index in mReleases
    QHash<qint64, qsizetype> releaseIndex;
    while (releases.next()) {
        auto version = parseVersion(releases.value(releaseModVersion), modId);
        if (!version) {
            continue;
        }
        ModRelease release;
        release.mReleaseId = releases.value(releaseId).toLongLong();
        release.mModIdStr = releases.value(releaseModIdStr).toString();
        release.mModVersion = std::move(version).value();
        release.mFileName = releases.value(releaseFileName).toString();
        release.mMainFile = QUrl{releases.value(releaseMainFile).toString()};
        release.mFileId = releases.value(releaseFileId).toLongLong();
        release.mDownloads = releases.value(releaseDownloads).toLongLong();
        release.mCreated = dateOrInvalid(releases.value(releaseCreated));
        release.mChangelog = releases.value(releaseChangelog).toString();
        releaseIndex.insert(releases.value(releasePosition).toLongLong(), info.mReleases.size());
        info.mReleases.append(std::move(release));
    }

    if (!execQuery(releaseVersions)) {
        return std::nullopt;
    }
    const QSqlRecord versionColumns = releaseVersions.record();
    const int versionReleasePosition = versionColumns.indexOf("release_position"_L1);
    const int versionGameVersion = versionColumns.indexOf("gameversion"_L1);
    while (releaseVersions.next()) {
        const auto index = releaseIndex.constFind(releaseVersions.value(versionReleasePosition).toLongLong());
        // check that the release version above parsed
        if (index == releaseIndex.constEnd()) {
            continue;
        }
        if (auto version = parseVersion(releaseVersions.value(versionGameVersion), modId)) {
            info.mReleases[*index].mGameVersions.append(std::move(version).value());
        }
    }

    qCDebug(cModInfoCache, "Read details of %s from the cache", qUtf8Printable(modId));
    return info;
}

void ModInfoCache::storeModsDetails(QHash<QString, ModOnlineInfo> onlineModInfos) {
    if (!getQuery(QueryType::Details)) {
        return;
    }

    mWriter.start([this, dbPath = mDbLocation, onlineModInfos = std::move(onlineModInfos)] {
        if (QSet<QString> storedModsDetails = writeModsDetails(dbPath, onlineModInfos); !storedModsDetails.isEmpty()) {
            emit modsDetailsStored(std::move(storedModsDetails));
        }
    });
}

void ModInfoCache::storeModList(QByteArray modList) {
    if (!getQuery(QueryType::Details)) {
        emit modListStored(false);
        return;
    }

    mWriter.start([this, dbPath = mDbLocation, modList = std::move(modList)] {
        const auto entries = parseModList(modList);
        const bool stored = entries && writeModList(dbPath, *entries);
        emit modListStored(stored);
    });
}

QStringList ModInfoCache::getModTags(const QString &modId) const {
    if (!getQuery(QueryType::Tags)) {
        return {};
    }

    QSqlQuery &tags = *getQuery(QueryType::Tags);
    const auto finishQuery = qScopeGuard([&tags] { tags.finish(); });
    tags.bindValue(u":mod_id"_s, modId);
    if (!tags.exec()) {
        qCWarning(cModInfoCache, "Cannot read tags of %s: %s", qUtf8Printable(modId),
                  qUtf8Printable(tags.lastError().text()));
        return {};
    }

    QStringList result;
    while (tags.next()) {
        result.append(tags.value(0).toString());
    }
    return result;
}

QStringList ModInfoCache::staleModIds() const {
    if (!getQuery(QueryType::Details)) {
        return {};
    }

    QSqlQuery query{mDatabase};
    if (!query.exec(u"SELECT d.mod_id FROM mod_details d"
                    " JOIN mod_list_ids i ON i.mod_id = d.mod_id"
                    " JOIN mod_list l ON l.modid = i.modid"
                    " WHERE NOT coalesce(l.lastreleased = d.lastreleased, 0)"_s)) {
        qCWarning(cModInfoCache, "Cannot read stale mod ids: %s", qUtf8Printable(query.lastError().text()));
        return {};
    }

    QStringList result;
    while (query.next()) {
        result.append(query.value(0).toString());
    }
    return result;
}

QDateTime ModInfoCache::modListStoredAt() const {
    if (!getQuery(QueryType::Details)) {
        return {};
    }

    QSqlQuery query{mDatabase};
    if (!query.exec(u"SELECT stored_at FROM mod_list_stored"_s)) {
        qCWarning(cModInfoCache, "Cannot read when the mod list was stored: %s",
                  qUtf8Printable(query.lastError().text()));
        return {};
    }
    return query.next() ? QDateTime::fromSecsSinceEpoch(query.value(0).toLongLong(), QTimeZone::UTC) : QDateTime{};
}

bool ModInfoCache::resetSchema(QSqlQuery &query) {
    const auto fail = [this, &query] {
        qCWarning(cModInfoCache, "Cannot reset the schema of %s: %s", qUtf8Printable(mDbLocation),
                  qUtf8Printable(query.lastError().text()));
        mDatabase.rollback();
        return false;
    };

    // GCOVR_EXCL_START
    if (!query.exec(u"SELECT name FROM sqlite_schema WHERE type = 'table' AND name NOT LIKE 'sqlite_%'"_s)) {
        return fail();
    }
    // GCOVR_EXCL_STOP
    QStringList tables;
    while (query.next()) {
        tables.append(query.value(0).toString());
    }
    query.finish();

    // GCOVR_EXCL_START
    if (!mDatabase.transaction()) {
        return fail();
    }
    // GCOVR_EXCL_STOP

    for (const QString &table : tables) {
        // GCOVR_EXCL_START
        if (!query.exec(u"DROP TABLE %1"_s.arg(table))) {
            return fail();
        }
        // GCOVR_EXCL_STOP
    }
    for (const QLatin1StringView statement : SCHEMA) {
        if (!query.exec(QString{statement})) {
            return fail();
        }
    }
    // GCOVR_EXCL_START
    if (!query.exec(u"PRAGMA user_version = %1"_s.arg(CACHE_VERSION))) {
        return fail();
    }
    if (!mDatabase.commit()) {
        return fail();
    }
    // GCOVR_EXCL_STOP
    qCInfo(cModInfoCache, "Created schema %d in %s", CACHE_VERSION, qUtf8Printable(mDbLocation));
    return true;
}

bool ModInfoCache::createStatements() {
    static_assert(READ_QUERIES.size() == std::to_underlying(QueryType::Count));

    for (std::size_t i = 0; i < mStatements.size(); i++) {
        mStatements[i] = std::make_unique<QSqlQuery>(mDatabase);
        if (!mStatements[i]->prepare(READ_QUERIES[i])) {
            qCWarning(cModInfoCache, "Cannot prepare query %zu: %s", i,
                      qUtf8Printable(mStatements[i]->lastError().text()));
            mStatements = {};
            return false;
        }
    }

    return true;
}

const std::unique_ptr<QSqlQuery> &ModInfoCache::getQuery(QueryType queryType) const {
    return mStatements[static_cast<std::size_t>(queryType)];
}
} // namespace vsmm