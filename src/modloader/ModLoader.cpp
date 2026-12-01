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

#include "ModLoader.hpp"
#include "constants.hpp"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>

#include <algorithm>

#include <ZipArchive.hpp>
#include <semver.hpp>
#include <utility>

Q_STATIC_LOGGING_CATEGORY(cModLoader, "modloader");

namespace {
using namespace Qt::StringLiterals;
QUrl GetModUrlApi(const QUrl &apiUrl, QAnyStringView modId) { return u"%1mod/%2"_s.arg(apiUrl.toString(), modId); }
QUrl GetModListUrlApi(const QUrl &apiUrl) { return u"%1mods"_s.arg(apiUrl.toString()); }
} // namespace

namespace vsmm {
ModLoader::ModLoader(QObject *parent) : QObject{parent} {
    mThreadPoolExtractZips.setMaxThreadCount(std::min(4, QThread::idealThreadCount()));
    mThreadPoolProcessUpdate.setMaxThreadCount(std::min(4, QThread::idealThreadCount()));

    connect(&mModListRefresher, &QTimer::timeout, this, &ModLoader::fetchModList);
}

bool ModLoader::initModsList() {
    // GCOVR_EXCL_START
    if (!mGameMngr) {
        qCFatal(cModLoader, "GameMngr is not set");
    }
    // GCOVR_EXCL_STOP

    QList<QDir> modsDirs = mGameMngr->getModsDirs();

    if (modsDirs.isEmpty()) {
        if (!mModsLoadingInProgress.loadRelaxed()) {
            emit allModsReloaded();
        }
        qCCritical(cModLoader, "No mods dirs found");
        return false;
    }

    int scanned{0};
    for (const auto &modsDir : modsDirs) {
        if (!modsDir.exists()) {
            qCWarning(cModLoader, "Mods path %s does not exist", qUtf8Printable(modsDir.path()));
            continue;
        }

        auto entries = modsDir.entryInfoList({IModStore::MOD_FILE_PATTERN}, IModStore::MOD_FILE_TYPES);

        qCDebug(cModLoader, "Scanning %s: %lld zips", qUtf8Printable(modsDir.path()),
                static_cast<long long>(entries.size()));
        scanned += static_cast<int>(entries.size());

        for (auto &entry : entries) {
            load(std::move(entry));
        }
    }

    qCInfo(cModLoader, "Scan started for %d mods across %lld dirs", scanned, static_cast<long long>(modsDirs.size()));

    if (!mModsLoadingInProgress.loadRelaxed()) {
        emit allModsReloaded();
    }
    return true;
}

void ModLoader::setHttpClient(IHttpClient *httpClient) {
    if (mHttpClient) {
        qCWarning(cModLoader, "HttpClient already set");
        return;
    }
    // GCOVR_EXCL_START
    if (!httpClient) {
        qCFatal(cModLoader, "HttpClient is null");
        return;
    }
    // GCOVR_EXCL_STOP

    mHttpClient = httpClient;
}

void ModLoader::setInfoCache(IModInfoCache *infoCache) {
    if (mInfoCache) {
        qCWarning(cModLoader, "ModInfoCache already set");
        return;
    }
    // GCOVR_EXCL_START
    if (!infoCache) {
        qCFatal(cModLoader, "ModInfoCache is null");
        return;
    }
    // GCOVR_EXCL_STOP

    mInfoCache = infoCache;
    connect(mInfoCache, &IModInfoCache::modListStored, this, &ModLoader::onModListStored);

    const QDateTime storedAt = mInfoCache->modListStoredAt();
    const auto age = QDateTime::currentDateTimeUtc() - storedAt;
    if (!storedAt.isValid() || age >= LIST_MAX_AGE) {
        fetchModList();
        return;
    }
    mModListRefresher.start(LIST_MAX_AGE - age);
}

void ModLoader::setGameMngr(IGameMngr *gameMngr) {
    if (mGameMngr) {
        qCWarning(cModLoader, "GameMngr already set");
        return;
    }
    // GCOVR_EXCL_START
    if (!gameMngr) {
        qCFatal(cModLoader, "GameMngr is null");
        return;
    }
    // GCOVR_EXCL_STOP

    mGameMngr = gameMngr;
}

void ModLoader::setStore(IModStore *store) {
    if (mStore) {
        qCWarning(cModLoader, "ModStore already set");
        return;
    }
    // GCOVR_EXCL_START
    if (!store) {
        qCFatal(cModLoader, "ModStore is null");
        return;
    }
    // GCOVR_EXCL_STOP

    mStore = store;
    connect(mStore, &IModStore::modsReloading, this, &ModLoader::onModsReloading);
    connect(mStore, &IModStore::modUpdateRequested, this, &ModLoader::onModUpdateRequested);
    connect(mStore, &IModStore::modFileFound, this, [this](const QString &path) { load(QFileInfo{path}); });
    connect(this, &ModLoader::allModsReloaded, mStore, &IModStore::onModsReloaded);
}

void ModLoader::setApiUrl(QUrl apiUrl) { mApiUrl = std::move(apiUrl); }

void ModLoader::load(QFileInfo &&fileInfo) {
    incrementModsLoadingInProgress();
    load_(std::move(fileInfo), IModStore::ModLoadType::Init);
}
void ModLoader::load(const QUrl &filePath) {
    incrementModsLoadingInProgress();
    load_(QFileInfo{filePath.toLocalFile()}, IModStore::ModLoadType::GUI);
}

ModLocalInfo ModLoader::readLocalInfo(const QUrl &filePath) {
    auto localInfo = getLocalInfoFromZip(QFileInfo{filePath.toLocalFile()});
    if (!localInfo) {
        qCWarning(cModLoader, "%s", qUtf8Printable(localInfo.error()));
        return {.mError = std::move(localInfo).error()};
    }
    return std::move(localInfo).value();
}

void ModLoader::onModUpdateRequested(QStringList modIds) {
    incrementModsLoadingInProgress(modIds.size());

    for (const auto &id : modIds) {
        const ModEntry *mod = mStore->find(id);

        // Should never happen, but check just in case
        if (!mod) {
            qCCritical(cModLoader, "Mod with id %s not found", qUtf8Printable(id));
            decrementModsLoadingInProgress(false);
            continue;
        }

        const auto latestRelease = mod->getLatestVersion();
        if (!latestRelease) {
            qCCritical(cModLoader, "Mod %s has no update", qUtf8Printable(id));
            decrementModsLoadingInProgress(false);
            continue;
        }

        // copied, the entry is replaced once the update is installed
        ModRelease latestVersion = *latestRelease;
        const QUrl url = latestVersion.mMainFile;
        qCDebug(cModLoader, "Downloading %s %s from %s", qUtf8Printable(id),
                latestVersion.mModVersion.to_string().c_str(), qUtf8Printable(url.toString()));
        mHttpClient->sendGet(
            url, this, DOWNLOAD_CONTENT_TYPE,
            [this, id = id, latestVersion = std::move(latestVersion)](QByteArray data) mutable {
                onModUpdateRetrieved(std::move(data), std::move(latestVersion), std::move(id));
            },
            [this, id = id](QString error) mutable {
                qCWarning(cModLoader, "Failed to retrieve update for %s: %s", qUtf8Printable(id),
                          qUtf8Printable(error));
                mStore->onModUpdateFailed(std::move(id), std::move(error));
                decrementModsLoadingInProgress();
            },
            [this, id](qint64 received, qint64 total) { mStore->onModUpdateProgress(id, received, total); });
    }

    // inform ModStore, so it would set mWorkPending = false if no other loads are pending
    if (!mModsLoadingInProgress.loadRelaxed()) {
        qCDebug(cModLoader, "Nothing left in progress");
        emit allModsReloaded();
    }
}

void ModLoader::onModUpdateRetrieved(QByteArray data, ModRelease latestVersion, QString modId) {
    mThreadPoolProcessUpdate.start([this, latestVersion = std::move(latestVersion), data = std::move(data),
                                    modId = std::move(modId)] mutable {
        QFile modUpdateFile{QStandardPaths::writableLocation(QStandardPaths::TempLocation) + QDir::separator() +
                            latestVersion.mFileName};
        if (!modUpdateFile.open(QIODeviceBase::WriteOnly | QIODeviceBase::Truncate)) {
            qCWarning(cModLoader, "Failed to create file for mod update %s", qUtf8Printable(latestVersion.mFileName));
            reportUpdateFailed(std::move(modId), u"Failed to create the update file"_s);
            return;
        }
        if (modUpdateFile.write(data) != data.size()) {
            qCWarning(cModLoader, "Failed to write mod update data to %s", qUtf8Printable(modUpdateFile.fileName()));
            reportUpdateFailed(std::move(modId), u"Failed to write the update file"_s);
            return;
        }
        modUpdateFile.close();
        qCDebug(cModLoader, "Saved update for %s to %s (%lld bytes)", qUtf8Printable(modId),
                qUtf8Printable(modUpdateFile.fileName()), static_cast<long long>(data.size()));
        QFileInfo fileInfo{modUpdateFile.fileName()};
        QMetaObject::invokeMethod(
            this,
            [this, fileInfo, modId = std::move(modId)] mutable {
                load_(std::move(fileInfo), IModStore::ModLoadType::Update, std::move(modId));
            },
            Qt::QueuedConnection);
    });
}

void ModLoader::reportUpdateFailed(QString modId, QString reason) {
    // report about failure is before the decrement, so the failure reaches the store before allModsReloaded is emitted
    QMetaObject::invokeMethod(
        this,
        [this, modId = std::move(modId), reason = std::move(reason)] mutable {
            mStore->onModUpdateFailed(std::move(modId), std::move(reason));
            decrementModsLoadingInProgress();
        },
        Qt::QueuedConnection);
}

void ModLoader::incrementModsLoadingInProgress(qint64 count) { mModsLoadingInProgress.fetchAndAddRelaxed(count); }

void ModLoader::decrementModsLoadingInProgress(bool notify) {
    if (mModsLoadingInProgress.fetchAndSubRelaxed(1) == 1 && notify) {
        qCDebug(cModLoader, "Nothing left in progress");
        QMetaObject::invokeMethod(this, [this] { emit allModsReloaded(); }, Qt::QueuedConnection);
    }
}

void ModLoader::onModsReloading() { initModsList(); }

void ModLoader::load_(QFileInfo fileInfo, IModStore::ModLoadType modLoadType, QString updatedModId) {
    mThreadPoolExtractZips.start([this, fileInfo, modLoadType, updatedModId = std::move(updatedModId)] mutable {
        auto localInfo = getLocalInfoFromZip(fileInfo);

        if (localInfo) {
            QMetaObject::invokeMethod(
                this,
                [this, modInfo_ = std::move(localInfo).value(), modLoadType, updatedModId] mutable {
                    // Copy id for info retrieval
                    QString modId = modInfo_.mId;

                    if (modLoadType == IModStore::ModLoadType::Update && modId != updatedModId) {
                        mStore->onModUpdateFailed(
                            updatedModId, u"Different updated mod got: %1 expected: %2"_s.arg(modId, updatedModId));
                        decrementModsLoadingInProgress();
                        return;
                    }

                    // Auto disable new version if old one is disabled
                    if (mGameMngr->getDisabledMods().contains(modId)) {
                        mGameMngr->addDisabledMod(modId, QString::fromStdString(modInfo_.mVersion.to_string()));
                    }

                    mStore->add(std::move(modInfo_), modLoadType);
                    fetchOnlineInfo(modId);
                },
                Qt::QueuedConnection);
            return;
        }
        qCWarning(cModLoader, "%s", qUtf8Printable(std::move(localInfo).error()));
        if (modLoadType == IModStore::ModLoadType::Update) {
            reportUpdateFailed(std::move(updatedModId), u"Downloaded update is not a valid mod"_s);
            return;
        }
        QMetaObject::invokeMethod(this, [this] { decrementModsLoadingInProgress(); }, Qt::QueuedConnection);
    });
}

void ModLoader::fetchOnlineInfo(const QString &modId) {
    // only set while a list download runs
    if (mHoldLookups) {
        mWaitingForList.append(modId);
        return;
    }
    cachedOrRequestedInfo(modId);
}

void ModLoader::cachedOrRequestedInfo(const QString &modId) {
    // GCOVR_EXCL_START
    if (!mInfoCache) {
        qCFatal(cModLoader, "ModInfoCache is not set");
    }
    // GCOVR_EXCL_STOP

    if (auto cached = mInfoCache->getModInfo(modId); cached) {
        qCDebug(cModLoader, "Using cached info for %s", qUtf8Printable(modId));
        mStore->updateOnline(modId, std::move(*cached));
        decrementModsLoadingInProgress();
        return;
    }
    mHttpClient->sendGet(
        GetModUrlApi(mApiUrl, modId), this, ONLINE_CONTENT_TYPE,
        [this, modId](QByteArray data) mutable {
            if (auto onlineInfo = createOnlineModEntry(data, modId); onlineInfo) {
                mInfoCache->setModInfo(modId, *onlineInfo);
                mStore->updateOnline(modId, std::move(*onlineInfo));
            }
            decrementModsLoadingInProgress();
        },
        [this, modId](QString error) {
            qCWarning(cModLoader, "Error retrieving info for %s: %s", qUtf8Printable(modId),
                      qUtf8Printable(std::move(error)));
            decrementModsLoadingInProgress();
        },
        [modId](const long long received, const long long total) {
            if (total < 0) {
                return;
            }
            qCDebug(cModLoader, "Downloading mod %s info for %lld of %lld", qUtf8Printable(modId), received, total);
        });
}

void ModLoader::fetchModList() {
    mHoldLookups = true;
    qCDebug(cModLoader, "Downloading the mod list");
    mHttpClient->sendGet(
        GetModListUrlApi(mApiUrl), this, ONLINE_CONTENT_TYPE,
        [this](QByteArray data) { mInfoCache->storeModList(std::move(data)); },
        [this](QString error) {
            qCWarning(cModLoader, "Error retrieving the mod list: %s", qUtf8Printable(std::move(error)));
            onModListStored();
        },
        [](const long long received, const long long total) {
            if (total < 0) {
                return;
            }
            qCDebug(cModLoader, "Downloading mod list %lld of %lld", received, total);
        });
}

void ModLoader::onModListStored() {
    mModListRefresher.start(LIST_MAX_AGE);
    mHoldLookups = false;

    for (const QString &modId : mWaitingForList) {
        // a reload during the wait removed it from the store
        if (mStore->find(modId)) {
            cachedOrRequestedInfo(modId);
        } else {
            decrementModsLoadingInProgress();
        }
    }

    mWaitingForList.clear();
}

std::expected<ModLocalInfo, QString> ModLoader::getLocalInfoFromZip(QFileInfo fileInfo) {
    const QString absoluteFilePath = fileInfo.absoluteFilePath();
    ZipArchive zipArchive(absoluteFilePath);

    if (const auto opened = zipArchive.open(); !opened) {
        return std::unexpected{opened.error()};
    }

    const auto zipFileId = zipArchive.getFileIndex("modinfo.json");
    if (!zipFileId) {
        return std::unexpected{zipFileId.error()};
    }

    const auto fileBuffer = zipArchive.getFileContent(*zipFileId);
    if (!fileBuffer) {
        return std::unexpected{fileBuffer.error()};
    }
    return parseLocalJson(*fileBuffer, std::move(fileInfo));
}

std::expected<ModLocalInfo, QString> ModLoader::parseLocalJson(const QByteArray &jsonByteArray, QFileInfo &&fileInfo) {
    ModLocalInfo info;
    info.mFileInfo = std::move(fileInfo);

    QJsonParseError errorCode{.error = QJsonParseError::NoError};
    QJsonObject json = QJsonDocument::fromJson(jsonByteArray, &errorCode).object();
    if (errorCode.error != QJsonParseError::NoError) {
        return std::unexpected{u"Failed to parse modinfo.json from zip file %1: %2 at %3"_s.arg(
            info.mFileInfo.absoluteFilePath(), errorCode.errorString(), QString::number(errorCode.offset))};
    }
    for (const auto &[key, value] : json.asKeyValueRange()) {
        auto lowercaseKey = key.toString().toLower();

        if (lowercaseKey == LOCAL_JSON_VERSION_KEY) {
            if (const auto result = semver::parse(value.toString().toStdString(), info.mVersion); !result) {
                return std::unexpected{u"Failed to parse modinfo.json from zip file %1: invalid version \"%2\""_s.arg(
                    info.mFileInfo.absoluteFilePath(), value.toVariant().toString())};
            }
        } else if (lowercaseKey == LOCAL_JSON_MODID_KEY && value.isString()) {
            info.mId = value.toString();
        } else if (lowercaseKey == LOCAL_JSON_NAME_KEY && value.isString()) {
            info.mName = value.toString();
        } else if (lowercaseKey == LOCAL_JSON_AUTHORS_KEY && value.isArray()) {
            QStringList authors;
            for (const auto &author : value.toArray()) {
                if (author.isString()) {
                    authors.append(author.toString());
                }
            }
            if (!authors.isEmpty()) {
                info.mAuthors = std::move(authors);
            }
        } else if (lowercaseKey == LOCAL_JSON_DESC_KEY && value.isString()) {
            info.mDescription = value.toString();
        } else if (lowercaseKey == LOCAL_JSON_SIDE_KEY && value.isString()) {
            info.mSide = value.toString();
        } else if (lowercaseKey == LOCAL_JSON_DEPS_KEY && value.isObject()) {
            for (const auto &[depName, depVersion] : value.toObject().asKeyValueRange()) {
                if (!depVersion.isString()) {
                    continue;
                }
                const auto version = depVersion.toString();
                // if version is empty, use "*" as the version
                info.mDependencies.append(depName.toString() + '@' + (version.isEmpty() ? u"*"_s : version));
            }
        }
    }

    if (info.mId.isEmpty() || info.mName.isEmpty()) {
        return std::unexpected{u"Failed to parse modinfo.json from zip file %1: missing or invalid modid or name"_s.arg(
            info.mFileInfo.absoluteFilePath())};
    }

    return info;
}

std::optional<ModOnlineInfo> ModLoader::createOnlineModEntry(const QByteArray &jsonByteArray, QAnyStringView modId) {
    QJsonParseError parseError{.error = QJsonParseError::NoError};
    auto responseJsonObj = QJsonDocument::fromJson(jsonByteArray, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        qCWarning(cModLoader, "Failed to parse online info for %s: %s at %d", qUtf8Printable(modId.toString()),
                  qUtf8Printable(parseError.errorString()), parseError.offset);
        return {};
    }

    if (!responseJsonObj.isObject()) {
        qCWarning(cModLoader, "Retrieved invalid response for %s: not an object", qUtf8Printable(modId.toString()));
        return {};
    }

    auto responseObj = responseJsonObj.object();

    // extra check for statuscode in json response
    if (responseObj[ONLINE_STATUSCODE_JSON_KEY].toStringView() != "200"_L1) {
        qCInfo(cModLoader, "Cannot retrieve online info for %s: status %s", qUtf8Printable(modId.toString()),
               qUtf8Printable(responseObj[ONLINE_STATUSCODE_JSON_KEY].toString()));
        return {};
    }

    if (!responseObj[ONLINE_JSON_ROOT_KEY].isObject()) {
        qCWarning(cModLoader, "Retrieved invalid response for %s: no mod object", qUtf8Printable(modId.toString()));
        return {};
    }

    return ModOnlineInfo::fromJson(responseObj[ONLINE_JSON_ROOT_KEY].toObject());
}
} // namespace vsmm