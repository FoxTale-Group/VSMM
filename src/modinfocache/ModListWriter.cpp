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

#include "ModListWriter.hpp"
#include "ModInfoCacheSql.hpp"
#include "ModInfoCacheValues.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

#include <expected>

Q_STATIC_LOGGING_CATEGORY(cModInfoCacheWriter, "modinfocache.writer");

using namespace Qt::StringLiterals;

namespace {
constexpr QLatin1StringView WORKER_CONNECTION_NAME{"modinfocache-worker"};

std::expected<QSqlDatabase, QString> prepareWriterConnection(const QString &dbPath) {
    QSqlDatabase db = QSqlDatabase::addDatabase(u"QSQLITE"_s, WORKER_CONNECTION_NAME);
    db.setDatabaseName(dbPath);
    // GCOVR_EXCL_START
    if (!db.open()) {
        return std::unexpected{u"Cannot open %1 for writer: %2"_s.arg(dbPath, db.lastError().text())};
    }
    // GCOVR_EXCL_STOP

    // GCOVR_EXCL_START
    if (QSqlQuery query{db}; !query.exec(u"PRAGMA foreign_keys = ON"_s) ||
                             !query.exec(u"PRAGMA synchronous = NORMAL"_s) || !db.transaction()) {
        return std::unexpected{u"Cannot set database for writing: %1"_s.arg(query.lastError().text())};
    }
    // GCOVR_EXCL_STOP

    return db;
}
} // namespace

namespace vsmm::modinfocache {
std::optional<QList<ModListEntry>> parseModList(const QByteArray &modList) {
    QJsonParseError parseError{.error = QJsonParseError::NoError};
    const QJsonObject root = QJsonDocument::fromJson(modList, &parseError).object();
    if (parseError.error != QJsonParseError::NoError) {
        qCWarning(cModInfoCacheWriter, "Cannot parse the mod list: %s at %d", qUtf8Printable(parseError.errorString()),
                  parseError.offset);
        return std::nullopt;
    }
    if (root["statuscode"_L1].toStringView() != "200"_L1 || !root["mods"_L1].isArray()) {
        qCWarning(cModInfoCacheWriter, "Mod list reply has status %s and no mods array",
                  qUtf8Printable(root["statuscode"_L1].toString()));
        return std::nullopt;
    }
    const QJsonArray mods = root["mods"_L1].toArray();
    // dont store empty response
    if (mods.isEmpty()) {
        qCWarning(cModInfoCacheWriter, "Mod list reply has no mods, keeping the stored list");
        return std::nullopt;
    }

    QList<ModListEntry> entries;
    entries.reserve(mods.size());
    for (const auto &value : mods) {
        const QJsonObject mod = value.toObject();
        if (!mod["modid"_L1].isDouble()) {
            qCWarning(cModInfoCacheWriter, "Skipped mod list entry %s without modid",
                      qUtf8Printable(mod["name"_L1].toString()));
            continue;
        }
        ModListEntry entry;
        entry.mModId = mod["modid"_L1].toInteger();
        entry.mAssetId = mod["assetid"_L1].toInteger();
        entry.mDownloads = mod["downloads"_L1].toInteger();
        entry.mFollows = mod["follows"_L1].toInteger();
        entry.mComments = mod["comments"_L1].toInteger();
        entry.mTrendingPoints = mod["trendingpoints"_L1].toInteger();
        entry.mName = mod["name"_L1].toString().trimmed();
        entry.mSummary = mod["summary"_L1].toString().trimmed();
        entry.mAuthor = mod["author"_L1].toString().trimmed();
        entry.mUrlAlias = mod["urlalias"_L1].toString().trimmed();
        entry.mSide = mod["side"_L1].toString();
        entry.mType = mod["type"_L1].toString();
        entry.mLogo = QUrl{mod["logo"_L1].toString()};
        // append 'Z' so the time reads as UTC
        entry.mLastReleased = QDateTime::fromString(mod["lastreleased"_L1].toString() + u'Z', Qt::ISODate);
        for (const auto &id : mod["modidstrs"_L1].toArray()) {
            if (id.isString()) {
                entry.mModIdStrs.append(id.toString());
            }
        }
        for (const auto &tag : mod["tags"_L1].toArray()) {
            if (tag.isString()) {
                entry.mTags.append(tag.toString());
            }
        }
        entries.append(std::move(entry));
    }
    // every entry lacked a modid, the same as an empty list
    if (entries.isEmpty()) {
        qCWarning(cModInfoCacheWriter, "Mod list reply has no usable mods, keeping the stored list");
        return std::nullopt;
    }
    return entries;
}

QSet<QString> writeModsDetails(const QString &dbPath, const QHash<QString, ModOnlineInfo> &modsDetails) {
    const auto removeConnection = qScopeGuard([] { QSqlDatabase::removeDatabase(WORKER_CONNECTION_NAME); });

    std::expected<QSqlDatabase, QString> connResult = prepareWriterConnection(dbPath);

    if (!connResult) {
        qCCritical(cModInfoCacheWriter, "%s", qUtf8Printable(connResult.error()));
        return {};
    }

    // no move ctor or operator for QSqlDatabase
    QSqlDatabase &db = connResult.value();

    const auto fail = [&db](const QSqlQuery &failed) -> QSet<QString> {
        qCCritical(cModInfoCacheWriter, "Cannot store mod details: %s", qUtf8Printable(failed.lastError().text()));
        db.rollback();
        return {};
    };

    QSqlQuery deleteDetails{db};
    deleteDetails.prepare(QUERY_DELETE_DETAILS);
    QSqlQuery details{db};
    details.prepare(QUERY_INSERT_DETAILS);
    QSqlQuery tag{db};
    tag.prepare(QUERY_INSERT_TAG);
    QSqlQuery screenshot{db};
    screenshot.prepare(QUERY_INSERT_SCREENSHOT);
    QSqlQuery release{db};
    release.prepare(QUERY_INSERT_RELEASE);
    QSqlQuery releaseVersion{db};
    releaseVersion.prepare(QUERY_INSERT_RELEASE_VERSION);

    // the failed query, nullptr when every row was written
    const auto writeDetails = [&](const QString &modId, const ModOnlineInfo &modInfo) -> const QSqlQuery * {
        deleteDetails.bindValue(u":mod_id"_s, modId);
        if (!deleteDetails.exec()) {
            return &deleteDetails;
        }

        details.bindValue(u":mod_id"_s, modId);
        details.bindValue(u":modid"_s, modInfo.mModId);
        details.bindValue(u":assetid"_s, modInfo.mAssetId);
        details.bindValue(u":name"_s, modInfo.mName);
        details.bindValue(u":author"_s, modInfo.mAuthor);
        details.bindValue(u":urlalias"_s, modInfo.mUrlAlias);
        details.bindValue(u":side"_s, modInfo.mSide);
        details.bindValue(u":type"_s, modInfo.mType);
        details.bindValue(u":text"_s, modInfo.mText);
        details.bindValue(u":logofile"_s, modInfo.mLogo.toString());
        details.bindValue(u":homepageurl"_s, modInfo.mHomepage.toString());
        details.bindValue(u":sourcecodeurl"_s, modInfo.mSourceCode.toString());
        details.bindValue(u":issuetrackerurl"_s, modInfo.mIssueTracker.toString());
        details.bindValue(u":wikiurl"_s, modInfo.mWiki.toString());
        details.bindValue(u":trailervideourl"_s, modInfo.mTrailerVideo.toString());
        details.bindValue(u":downloads"_s, modInfo.mDownloads);
        details.bindValue(u":follows"_s, modInfo.mFollows);
        details.bindValue(u":comments"_s, modInfo.mComments);
        details.bindValue(u":trendingpoints"_s, modInfo.mTrendingPoints);
        details.bindValue(u":created"_s, epochOrNull(modInfo.mCreated));
        details.bindValue(u":lastmodified"_s, epochOrNull(modInfo.mLastModified));
        details.bindValue(u":lastreleased"_s, epochOrNull(modInfo.mLastReleased));
        details.bindValue(u":fetched_at"_s, QDateTime::currentSecsSinceEpoch());
        if (!details.exec()) {
            return &details;
        }

        for (qsizetype position = 0; position < modInfo.mTags.size(); ++position) {
            tag.bindValue(u":mod_id"_s, modId);
            tag.bindValue(u":position"_s, position);
            tag.bindValue(u":tag"_s, modInfo.mTags.at(position));
            if (!tag.exec()) {
                return &tag;
            }
        }

        for (qsizetype position = 0; position < modInfo.mScreenshots.size(); ++position) {
            const ModScreenshot &shot = modInfo.mScreenshots.at(position);
            screenshot.bindValue(u":mod_id"_s, modId);
            screenshot.bindValue(u":position"_s, position);
            screenshot.bindValue(u":fileid"_s, shot.mFileId);
            screenshot.bindValue(u":mainfile"_s, shot.mMainFile.toString());
            screenshot.bindValue(u":filename"_s, shot.mFileName);
            screenshot.bindValue(u":thumbnailfilename"_s, shot.mThumbnail.toString());
            screenshot.bindValue(u":created"_s, epochOrNull(shot.mCreated));
            if (!screenshot.exec()) {
                return &screenshot;
            }
        }

        for (qsizetype position = 0; position < modInfo.mReleases.size(); ++position) {
            const ModRelease &modRelease = modInfo.mReleases.at(position);
            release.bindValue(u":mod_id"_s, modId);
            release.bindValue(u":position"_s, position);
            release.bindValue(u":releaseid"_s, modRelease.mReleaseId);
            release.bindValue(u":modidstr"_s, modRelease.mModIdStr);
            release.bindValue(u":modversion"_s, versionText(modRelease.mModVersion));
            release.bindValue(u":filename"_s, modRelease.mFileName);
            release.bindValue(u":mainfile"_s, modRelease.mMainFile.toString());
            release.bindValue(u":fileid"_s, modRelease.mFileId);
            release.bindValue(u":downloads"_s, modRelease.mDownloads);
            release.bindValue(u":created"_s, epochOrNull(modRelease.mCreated));
            release.bindValue(u":changelog"_s, modRelease.mChangelog);
            if (!release.exec()) {
                return &release;
            }

            for (qsizetype versionPosition = 0; versionPosition < modRelease.mGameVersions.size(); ++versionPosition) {
                releaseVersion.bindValue(u":mod_id"_s, modId);
                releaseVersion.bindValue(u":release_position"_s, position);
                releaseVersion.bindValue(u":position"_s, versionPosition);
                releaseVersion.bindValue(u":gameversion"_s, versionText(modRelease.mGameVersions.at(versionPosition)));
                if (!releaseVersion.exec()) {
                    return &releaseVersion;
                }
            }
        }
        return nullptr;
    };

    QSet<QString> storedMods;
    QSqlQuery query{db};
    // only failed mod is rolled back
    for (const auto &[modId, modInfo] : modsDetails.asKeyValueRange()) {
        // GCOVR_EXCL_START
        if (!query.exec(u"SAVEPOINT mod"_s)) {
            return fail(query);
        }
        // GCOVR_EXCL_STOP

        if (const QSqlQuery *failed = writeDetails(modId, modInfo); failed) {
            qCWarning(cModInfoCacheWriter, "Cannot store details of %s: %s", qUtf8Printable(modId),
                      qUtf8Printable(failed->lastError().text()));
            // GCOVR_EXCL_START
            if (!query.exec(u"ROLLBACK TO mod"_s)) {
                return fail(query);
            }
            // GCOVR_EXCL_STOP
        } else {
            storedMods.insert(modId);
        }

        // GCOVR_EXCL_START
        if (!query.exec(u"RELEASE mod"_s)) {
            return fail(query);
        }
        // GCOVR_EXCL_STOP
    }

    // GCOVR_EXCL_START
    if (!db.commit()) {
        qCCritical(cModInfoCacheWriter, "Cannot commit mod details: %s", qUtf8Printable(db.lastError().text()));
        db.rollback();
        return {};
    }
    // GCOVR_EXCL_STOP
    qCInfo(cModInfoCacheWriter, "Stored details of %lld of %lld mods", static_cast<long long>(storedMods.size()),
           static_cast<long long>(modsDetails.size()));

    return storedMods;
}

bool writeModList(const QString &dbPath, const QList<ModListEntry> &entries) {
    const auto removeConnection = qScopeGuard([] { QSqlDatabase::removeDatabase(WORKER_CONNECTION_NAME); });

    std::expected<QSqlDatabase, QString> connResult = prepareWriterConnection(dbPath);

    if (!connResult) {
        qCCritical(cModInfoCacheWriter, "%s", qUtf8Printable(connResult.error()));
        return false;
    }

    // no move ctor or operator for QSqlDatabase
    QSqlDatabase &db = connResult.value();

    const auto fail = [&db](const QSqlQuery &failed) {
        qCCritical(cModInfoCacheWriter, "Cannot store the mod list: %s", qUtf8Printable(failed.lastError().text()));
        db.rollback();
        return false;
    };

    QSqlQuery query{db};
    for (const QString &table : {u"mod_list_tags"_s, u"mod_list_ids"_s, u"mod_list"_s, u"mod_list_stored"_s}) {
        if (!query.exec(u"DELETE FROM %1"_s.arg(table))) {
            return fail(query);
        }
    }

    QSqlQuery insertMod{db};
    insertMod.prepare(u"INSERT INTO mod_list (modid, assetid, name, summary, author, urlalias, side, type, logo,"
                      " downloads, follows, comments, trendingpoints, lastreleased)"
                      " VALUES (:modid, :assetid, :name, :summary, :author, :urlalias, :side, :type, :logo,"
                      " :downloads, :follows, :comments, :trendingpoints, :lastreleased)"_s);

    QSqlQuery insertId{db};
    insertId.prepare(u"INSERT OR IGNORE INTO mod_list_ids (mod_id, modid) VALUES (:mod_id, :modid)"_s);

    QSqlQuery insertTag{db};
    insertTag.prepare(u"INSERT INTO mod_list_tags (modid, position, tag) VALUES (:modid, :position, :tag)"_s);

    for (const ModListEntry &entry : entries) {
        insertMod.bindValue(u":modid"_s, entry.mModId);
        insertMod.bindValue(u":assetid"_s, entry.mAssetId);
        insertMod.bindValue(u":name"_s, entry.mName);
        insertMod.bindValue(u":summary"_s, entry.mSummary);
        insertMod.bindValue(u":author"_s, entry.mAuthor);
        insertMod.bindValue(u":urlalias"_s, entry.mUrlAlias);
        insertMod.bindValue(u":side"_s, entry.mSide);
        insertMod.bindValue(u":type"_s, entry.mType);
        insertMod.bindValue(u":logo"_s, entry.mLogo.toString());
        insertMod.bindValue(u":downloads"_s, entry.mDownloads);
        insertMod.bindValue(u":follows"_s, entry.mFollows);
        insertMod.bindValue(u":comments"_s, entry.mComments);
        insertMod.bindValue(u":trendingpoints"_s, entry.mTrendingPoints);
        insertMod.bindValue(u":lastreleased"_s, epochOrNull(entry.mLastReleased));
        if (!insertMod.exec()) {
            return fail(insertMod);
        }
        for (const QString &id : entry.mModIdStrs) {
            insertId.bindValue(u":mod_id"_s, id);
            insertId.bindValue(u":modid"_s, entry.mModId);
            if (!insertId.exec()) {
                return fail(insertId);
            }
        }
        for (qsizetype position = 0; position < entry.mTags.size(); ++position) {
            insertTag.bindValue(u":modid"_s, entry.mModId);
            insertTag.bindValue(u":position"_s, position);
            insertTag.bindValue(u":tag"_s, entry.mTags.at(position));
            if (!insertTag.exec()) {
                return fail(insertTag);
            }
        }
    }

    query.prepare(u"INSERT INTO mod_list_stored (stored_at) VALUES (:stored_at)"_s);
    query.bindValue(u":stored_at"_s, QDateTime::currentSecsSinceEpoch());
    if (!query.exec()) {
        return fail(query);
    }

    // GCOVR_EXCL_START
    if (!db.commit()) {
        qCCritical(cModInfoCacheWriter, "Cannot commit the mod list: %s", qUtf8Printable(db.lastError().text()));
        db.rollback();
        return false;
    }
    // GCOVR_EXCL_STOP
    qCInfo(cModInfoCacheWriter, "Stored %lld mods from the mod list", static_cast<long long>(entries.size()));
    return true;
}
} // namespace vsmm::modinfocache
