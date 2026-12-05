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

#include <GameMngrMock.hpp>
#include <HttpClientMock.hpp>
#include <ModEntryTestUtils.hpp>
#include <ModInfoCacheMock.hpp>
#include <ModLoader.hpp>
#include <ModStoreMock.hpp>
#include <ZipTestUtils.hpp>

#include <QJsonDocument>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include <memory>

using namespace Qt::StringLiterals;
using namespace vsmm::test;
using LoadType = vsmm::IModStore::ModLoadType;

namespace {
constexpr auto MOD_ID = "carryon";
constexpr auto GAME_VERSION = "1.22.5";

enum class BrokenZip : std::uint8_t { NotAZip, Missing, NoModInfo, Encrypted };

[[nodiscard]] QJsonObject modInfo(const QString &id = QString::fromLatin1(MOD_ID)) {
    return {{"modid"_L1, id},
            {"name"_L1, "Carry On"_L1},
            {"authors"_L1, QJsonArray{"NerdScurvy"_L1, "Ghost"_L1}},
            {"version"_L1, "1.2.3"_L1}};
}

[[nodiscard]] QJsonObject modInfoWith(const QString &key, const QJsonValue &value) {
    QJsonObject info = modInfo();
    info[key] = value;
    return info;
}

[[nodiscard]] QJsonObject modInfoWithout(const QString &key) {
    QJsonObject info = modInfo();
    info.remove(key);
    return info;
}

[[nodiscard]] QByteArray toJson(const QJsonObject &json) { return QJsonDocument{json}.toJson(QJsonDocument::Compact); }

// statuscode is a string in the body, the transport status is always 200
[[nodiscard]] QByteArray apiResponse(const QJsonObject &mod = modJson()) {
    return toJson({{"statuscode"_L1, "200"_L1}, {"mod"_L1, mod}});
}

[[nodiscard]] QUrl apiUrl(const QString &id = QString::fromLatin1(MOD_ID)) {
    return QUrl{u"https://mods.vintagestory.at/api/mod/%1"_s.arg(id)};
}

const QUrl MOD_LIST_URL{u"https://mods.vintagestory.at/api/mods"_s};

[[nodiscard]] QRegularExpression exactly(const QString &text) {
    return QRegularExpression{u"^%1$"_s.arg(QRegularExpression::escape(text))};
}

// the API hands out the file name of the newer release, the loader saves the download under it
[[nodiscard]] vsmm::ModEntry modWithUpdate(const QString &fileName, const QString &id = QString::fromLatin1(MOD_ID)) {
    QJsonObject newer = release(u"1.1.0"_s, {u"1.22.0"_s});
    newer["filename"_L1] = fileName;
    vsmm::ModEntry mod{localInfo(id, u"1.0.0"_s, QFileInfo{})};
    mod.initOnlineInfo(onlineInfo({newer}), ver(QString::fromLatin1(GAME_VERSION)), false);
    return mod;
}
} // namespace

class ModLoaderUnitTest : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> mDir;
    std::unique_ptr<vsmm::GameMngrMock> mGameMngr;
    std::unique_ptr<vsmm::HttpClientMock> mHttp;
    std::unique_ptr<vsmm::ModStoreMock> mStore;
    std::unique_ptr<vsmm::ModInfoCacheMock> mCache;
    std::unique_ptr<vsmm::ModLoader> mLoader;
    std::unique_ptr<QSignalSpy> mFinished;
    QString mUpdateFileName;

    [[nodiscard]] QString modsPath(const QString &fileName) const {
        return QDir{mDir->path()}.absoluteFilePath(fileName);
    }

    // empty when libzip could not write the fixture
    [[nodiscard]] static QString writeZip(const QString &path, const QList<Entry> &entries) {
        return writeArchive(path, entries) ? QFileInfo{path}.absoluteFilePath() : QString{};
    }

    [[nodiscard]] QString writeMod(const QString &fileName, const QByteArray &modInfoJson) const {
        return writeZip(modsPath(fileName), {{"modinfo.json", modInfoJson}});
    }

    [[nodiscard]] QString writeMod(const QString &fileName = u"carryon.zip"_s) const {
        return writeMod(fileName, toJson(modInfo()));
    }

    // rebuilds the loader, setInfoCache downloads the list unless listStoredAt is younger than 30 min
    void setCache(QDateTime listStoredAt = {}) {
        mFinished.reset();
        mLoader.reset();
        mCache = std::make_unique<vsmm::ModInfoCacheMock>();
        mCache->setListStoredAt(std::move(listStoredAt));
        mLoader = std::make_unique<vsmm::ModLoader>();
        mLoader->setHttpClient(mHttp.get());
        mLoader->setGameMngr(mGameMngr.get());
        mLoader->setStore(mStore.get());
        mLoader->setInfoCache(mCache.get());
        mFinished = std::make_unique<QSignalSpy>(mLoader.get(), &vsmm::ModLoader::allModsReloaded);
    }

    // carryon scanned with a cache, it waits for the list, which is request 0
    [[nodiscard]] bool scanWaitingForTheList() {
        setCache();
        if (writeMod().isEmpty()) {
            return false;
        }
        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 1 dirs");
        if (!mLoader->initModsList()) {
            return false;
        }
        return QTest::qWaitFor([this] { return mStore->addCalls().size() == 1; }) && mHttp->callCount() == 1 &&
               mHttp->call(0).mUrl == MOD_LIST_URL;
    }

    // carryon with an update in the store and requested, true once its download started
    [[nodiscard]] bool startUpdate(const QString &fileName) {
        mStore->add(modWithUpdate(fileName));
        mStore->requestUpdate({QString::fromLatin1(MOD_ID)});
        return mHttp->callCount() == 1;
    }

    // the single failure the store got, for the requested mod
    [[nodiscard]] static QList<vsmm::ModStoreMock::FailedCall> failedWith(const QString &reason) {
        return {{QString::fromLatin1(MOD_ID), reason}};
    }

  private slots:
    // only this component logs, no tracing
    static void initTestCase() {
        QLoggingCategory::setFilterRules(u"*=false\nmodloader=true\nmodloader.debug=false"_s);
    }

    void init() {
        mDir = std::make_unique<QTemporaryDir>();
        QVERIFY(mDir->isValid());
        mUpdateFileName = u"vsmm-modloader-%1.zip"_s.arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

        mGameMngr = std::make_unique<vsmm::GameMngrMock>();
        mGameMngr->setModsDirs({QDir{mDir->path()}});
        mHttp = std::make_unique<vsmm::HttpClientMock>();
        mStore = std::make_unique<vsmm::ModStoreMock>();
        // a fresh stored list, no download, every mod misses the cache
        setCache(QDateTime::currentDateTimeUtc());
    }

    void cleanup() {
        // waits for the worker pools
        mLoader.reset();
        mFinished.reset();
        mCache.reset();
        mStore.reset();
        mHttp.reset();
        mGameMngr.reset();
        mDir.reset();
    }

    void secondHttpClientIsIgnored() {
        vsmm::HttpClientMock other;
        QTest::ignoreMessage(QtWarningMsg, "HttpClient already set");
        mLoader->setHttpClient(&other);

        const QString zip = writeMod();
        QVERIFY(!zip.isEmpty());
        mLoader->load(QFileInfo{zip});

        QTRY_COMPARE(mHttp->callCount(), 1);
        QCOMPARE(other.callCount(), 0);
    }

    void secondGameMngrIsIgnored() {
        vsmm::GameMngrMock other;
        QTest::ignoreMessage(QtWarningMsg, "GameMngr already set");
        mLoader->setGameMngr(&other);

        // the other one has no dirs, scanning it would fail
        QTest::ignoreMessage(QtInfoMsg, "Scan started for 0 mods across 1 dirs");
        QVERIFY(mLoader->initModsList());
    }

    void secondStoreIsIgnored() {
        vsmm::ModStoreMock other;
        QTest::ignoreMessage(QtWarningMsg, "ModStore already set");
        mLoader->setStore(&other);

        other.reload();
        QCOMPARE(mFinished->count(), 0);

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 0 mods across 1 dirs");
        mStore->reload();
        QCOMPARE(mFinished->count(), 1);
        QCOMPARE(mStore->reloadedCount(), 1);
        QCOMPARE(other.reloadedCount(), 0);
    }

    void storeReloadRescansTheModsDirs() {
        QVERIFY(!writeMod().isEmpty());

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 1 dirs");
        mStore->reload();

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        QCOMPARE(mStore->addCalls().at(0).mInfo.mId, QString::fromLatin1(MOD_ID));
    }

    void noModsDirsIsReported() {
        mGameMngr->setModsDirs({});

        QTest::ignoreMessage(QtCriticalMsg, "No mods dirs found");
        QVERIFY(!mLoader->initModsList());

        QCOMPARE(mFinished->count(), 1);
        QCOMPARE(mStore->reloadedCount(), 1);
    }

    void noModsDirsWaitsForPendingLoads() {
        QVERIFY(!writeMod().isEmpty());
        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});
        QTRY_COMPARE(mHttp->callCount(), 1);
        mGameMngr->setModsDirs({});

        QTest::ignoreMessage(QtCriticalMsg, "No mods dirs found");
        QVERIFY(!mLoader->initModsList());
        QCOMPARE(mFinished->count(), 0);

        QVERIFY(mHttp->succeed(0, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void missingModsDirIsSkipped() {
        const QDir missing{modsPath(u"missing"_s)};
        mGameMngr->setModsDirs({missing, QDir{mDir->path()}});
        QVERIFY(!writeMod().isEmpty());

        QTest::ignoreMessage(QtWarningMsg, qPrintable(u"Mods path %1 does not exist"_s.arg(missing.path())));
        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 2 dirs");
        QVERIFY(mLoader->initModsList());

        QTRY_COMPARE(mStore->addCalls().size(), 1);
    }

    void emptyModsDirFinishesAtOnce() {
        QTest::ignoreMessage(QtInfoMsg, "Scan started for 0 mods across 1 dirs");
        QVERIFY(mLoader->initModsList());

        QCOMPARE(mFinished->count(), 1);
        QCOMPARE(mHttp->callCount(), 0);
    }

    void onlyZipFilesAreLoaded() {
        const QString zip = writeMod();
        QVERIFY(!zip.isEmpty());
        QVERIFY(writeStubZip(QDir{mDir->path()}, u"notes.txt"_s).exists());
        QVERIFY(QDir{mDir->path()}.mkdir(u"folder.zip"_s));

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 1 dirs");
        QVERIFY(mLoader->initModsList());

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        QCOMPARE(mStore->addCalls().at(0).mInfo.mFileInfo.absoluteFilePath(), zip);
    }

    void everyModsDirIsScanned() {
        QDir root{mDir->path()};
        QVERIFY(root.mkdir(u"first"_s));
        QVERIFY(root.mkdir(u"second"_s));
        mGameMngr->setModsDirs({QDir{modsPath(u"first"_s)}, QDir{modsPath(u"second"_s)}});
        QVERIFY(!writeMod(u"first/carryon.zip"_s).isEmpty());
        QVERIFY(!writeMod(u"second/betterruins.zip"_s, toJson(modInfo(u"betterruins"_s))).isEmpty());

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 2 mods across 2 dirs");
        QVERIFY(mLoader->initModsList());

        QTRY_COMPARE(mStore->addCalls().size(), 2);
        QStringList ids{mStore->addCalls().at(0).mInfo.mId, mStore->addCalls().at(1).mInfo.mId};
        ids.sort();
        QCOMPARE(ids, (QStringList{u"betterruins"_s, u"carryon"_s}));
    }

    void finishesOnlyAfterTheLastMod() {
        QVERIFY(!writeMod().isEmpty());
        QVERIFY(!writeMod(u"betterruins.zip"_s, toJson(modInfo(u"betterruins"_s))).isEmpty());

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 2 mods across 1 dirs");
        QVERIFY(mLoader->initModsList());
        QTRY_COMPARE(mHttp->callCount(), 2);
        QCOMPARE(mFinished->count(), 0);

        QVERIFY(mHttp->succeed(0, apiResponse()));
        QCOMPARE(mFinished->count(), 0);

        QVERIFY(mHttp->succeed(1, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
        QCOMPARE(mStore->onlineCalls().size(), 2);
    }

    // one cache write for the whole scan, once the last mod is done
    void fetchedDetailsAreStoredOnceAfterTheLastMod() {
        QVERIFY(!writeMod().isEmpty());
        QVERIFY(!writeMod(u"betterruins.zip"_s, toJson(modInfo(u"betterruins"_s))).isEmpty());

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 2 mods across 1 dirs");
        QVERIFY(mLoader->initModsList());
        QTRY_COMPARE(mHttp->callCount(), 2);

        QVERIFY(mHttp->succeed(0, apiResponse()));
        QVERIFY(mCache->storedBatches().isEmpty());

        QVERIFY(mHttp->succeed(1, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
        const QHash<QString, vsmm::ModOnlineInfo> fetched{{u"betterruins"_s, onlineInfo()},
                                                          {u"carryon"_s, onlineInfo()}};
        QCOMPARE(mCache->storedBatches(), QList{fetched});
    }

    void validZipIsAddedWithItsLocalInfo() {
        const QString zip = writeMod();
        QVERIFY(!zip.isEmpty());

        mLoader->load(QFileInfo{zip});

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        const auto &[info, loadType] = mStore->addCalls().at(0);
        QCOMPARE(loadType, LoadType::Init);
        QCOMPARE(info.mId, QString::fromLatin1(MOD_ID));
        QCOMPARE(info.mName, u"Carry On"_s);
        QCOMPARE(info.mAuthors, QStringList({u"NerdScurvy"_s, u"Ghost"_s}));
        QCOMPARE(str(info.mVersion), u"1.2.3"_s);
        QCOMPARE(info.mFileInfo.absoluteFilePath(), zip);
        // optional keys are absent from the fixture
        QCOMPARE(info.mDescription, u"None"_s);
        QCOMPARE(info.mSide, u"both"_s);
        QVERIFY(info.mDependencies.isEmpty());
        QVERIFY(info.mError.isEmpty());

        QCOMPARE(mHttp->callCount(), 1);
        QCOMPARE(mHttp->call(0).mUrl, apiUrl());
        QCOMPARE(mHttp->call(0).mContentType, u"application/json"_s);
        QCOMPARE(mHttp->call(0).mContext, mLoader.get());
        QCOMPARE(mFinished->count(), 0);
    }

    void infoIsRequestedFromTheConfiguredApiUrl() {
        mLoader->setApiUrl(QUrl{u"http://127.0.0.1:1/api/"_s});
        QVERIFY(!writeMod().isEmpty());

        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});

        QTRY_COMPARE(mHttp->callCount(), 1);
        QCOMPARE(mHttp->call(0).mUrl, QUrl{u"http://127.0.0.1:1/api/mod/carryon"_s});
    }

    void loadFromGuiUsesTheGuiType() {
        const QString zip = writeMod();
        QVERIFY(!zip.isEmpty());

        mLoader->load(QUrl::fromLocalFile(zip));

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        QCOMPARE(mStore->addCalls().at(0).mLoadType, LoadType::GUI);
        QCOMPARE(mStore->addCalls().at(0).mInfo.mFileInfo.absoluteFilePath(), zip);
    }

    // the game disables by id@version, a newly loaded version would otherwise come back enabled
    void aDisabledModStaysDisabledInTheLoadedVersion() {
        mGameMngr->setDisabledMods({QString::fromLatin1(MOD_ID)});
        QVERIFY(!writeMod().isEmpty());

        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        QCOMPARE(mGameMngr->addedDisabledMods(), QStringList{u"carryon@1.2.3"_s});
    }

    void anEnabledModIsLeftEnabled() {
        mGameMngr->setDisabledMods({u"betterruins"_s});
        QVERIFY(!writeMod().isEmpty());

        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        QVERIFY(mGameMngr->addedDisabledMods().isEmpty());
    }

    static void unreadableZipIsReported_data() {
        QTest::addColumn<BrokenZip>("broken");
        QTest::addColumn<QString>("pattern");

        QTest::newRow("not-a-zip") << BrokenZip::NotAZip << u"Failed to open archive %1: .+"_s;
        QTest::newRow("missing-file") << BrokenZip::Missing << u"Failed to open archive %1: .+"_s;
        QTest::newRow("no-modinfo") << BrokenZip::NoModInfo
                                    << u"Failed to locate entry modinfo\\.json in archive %1: .+"_s;
        QTest::newRow("encrypted-modinfo") << BrokenZip::Encrypted << u"Failed to open entry 0 in archive %1: .+"_s;
    }

    void unreadableZipIsReported() {
        QFETCH(BrokenZip, broken);
        QFETCH(QString, pattern);

        const QString zip = modsPath(u"carryon.zip"_s);
        if (broken == BrokenZip::NotAZip) {
            QVERIFY(writeStubZip(QDir{mDir->path()}, u"carryon.zip"_s).exists());
        } else if (broken == BrokenZip::NoModInfo) {
            QVERIFY(!writeZip(zip, {{"readme.txt", "hello"}}).isEmpty());
        } else if (broken == BrokenZip::Encrypted && !writeEncryptedArchive(zip, {"modinfo.json", toJson(modInfo())})) {
            QSKIP("libzip was built without encryption support");
        }

        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression{u"^%1$"_s.arg(pattern.arg(QRegularExpression::escape(zip)))});
        mLoader->load(QFileInfo{zip});

        // QSignalSpy is not thread-safe (Qt::DirectConnection), so join the pool, so the spy is safe to read
        mLoader.reset();
        QCOMPARE(mFinished->count(), 1);
        QVERIFY(mStore->addCalls().isEmpty());
        QCOMPARE(mHttp->callCount(), 0);
    }

    static void invalidModInfoIsReported_data() {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<QString>("reason");

        const QString missingKey = u"missing or invalid modid or name"_s;
        QTest::newRow("invalid-json") << "{\"modid\": "_ba << u".+ at \\d+"_s;
        QTest::newRow("array-root") << "[]"_ba << missingKey;
        QTest::newRow("bad-version") << toJson(modInfoWith(u"version"_s, u"one.two"_s))
                                     << u"invalid version \"one\\.two\""_s;
        QTest::newRow("non-string-version") << toJson(modInfoWith(u"version"_s, 1)) << u"invalid version \"1\""_s;
        QTest::newRow("missing-modid") << toJson(modInfoWithout(u"modid"_s)) << missingKey;
        QTest::newRow("non-string-modid") << toJson(modInfoWith(u"modid"_s, 1)) << missingKey;
        QTest::newRow("missing-name") << toJson(modInfoWithout(u"name"_s)) << missingKey;
        QTest::newRow("non-string-name") << toJson(modInfoWith(u"name"_s, 1)) << missingKey;
    }

    void invalidModInfoIsReported() {
        QFETCH(QByteArray, json);
        QFETCH(QString, reason);

        const QString zip = writeMod(u"carryon.zip"_s, json);
        QVERIFY(!zip.isEmpty());

        const QString message = u"Failed to parse modinfo.json from zip file %1"_s.arg(zip);
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression{u"^%1: %2$"_s.arg(QRegularExpression::escape(message), reason)});
        mLoader->load(QFileInfo{zip});

        // QSignalSpy is not thread-safe (Qt::DirectConnection), so join the pool, so the spy is safe to read
        mLoader.reset();
        QCOMPARE(mFinished->count(), 1);
        QVERIFY(mStore->addCalls().isEmpty());
    }

    void modInfoKeysAreCaseInsensitive() {
        const QJsonObject json{{"ModID"_L1, "carryon"_L1},
                               {"NAME"_L1, "Carry On"_L1},
                               {"Authors"_L1, QJsonArray{"NerdScurvy"_L1}},
                               {"Version"_L1, "1.2.3"_L1},
                               {"Description"_L1, "Carry chests"_L1},
                               {"SIDE"_L1, "Client"_L1},
                               {"Dependencies"_L1, QJsonObject{{"game"_L1, "1.22.0"_L1}}}};
        QVERIFY(!writeMod(u"carryon.zip"_s, toJson(json)).isEmpty());

        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        const auto &info = mStore->addCalls().at(0).mInfo;
        QCOMPARE(info.mId, u"carryon"_s);
        QCOMPARE(info.mName, u"Carry On"_s);
        QCOMPARE(info.mAuthors, QStringList{u"NerdScurvy"_s});
        QCOMPARE(str(info.mVersion), u"1.2.3"_s);
        QCOMPARE(info.mDescription, u"Carry chests"_s);
        QCOMPARE(info.mSide, u"client"_s);
        QCOMPARE(info.mDependencies, QStringList{u"game@1.22.0"_s});
    }

    // authors is optional in modinfo, a mod without usable ones still loads
    static void unusableAuthorsFallBackToUnknown_data() {
        QTest::addColumn<QJsonObject>("json");

        QTest::newRow("missing") << modInfoWithout(u"authors"_s);
        QTest::newRow("empty") << modInfoWith(u"authors"_s, QJsonArray{});
        QTest::newRow("non-array") << modInfoWith(u"authors"_s, u"NerdScurvy"_s);
        QTest::newRow("only-non-strings") << modInfoWith(u"authors"_s, QJsonArray{1, QJsonValue::Null});
    }

    void unusableAuthorsFallBackToUnknown() {
        QFETCH(QJsonObject, json);
        const QString zip = writeMod(u"carryon.zip"_s, toJson(json));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QVERIFY(info.mError.isEmpty());
        QCOMPARE(info.mId, QString::fromLatin1(MOD_ID));
        QCOMPARE(info.mAuthors, QStringList{u"Unknown"_s});
    }

    void nonStringAuthorsAreSkipped() {
        const QJsonArray authors{"NerdScurvy"_L1, 1, QJsonValue::Null, "Ghost"_L1};
        const QString zip = writeMod(u"carryon.zip"_s, toJson(modInfoWith(u"authors"_s, authors)));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QCOMPARE(info.mAuthors, QStringList({u"NerdScurvy"_s, u"Ghost"_s}));
    }

    void optionalModInfoKeysAreRead() {
        QJsonObject json = modInfo();
        json["description"_L1] = "Carry chests"_L1;
        json["side"_L1] = "Server"_L1;
        json["dependencies"_L1] = QJsonObject{{"game"_L1, "1.22.0"_L1}, {"survival"_L1, "1.22.0"_L1}};
        const QString zip = writeMod(u"carryon.zip"_s, toJson(json));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QCOMPARE(info.mDescription, u"Carry chests"_s);
        QCOMPARE(info.mSide, u"server"_s);
        QCOMPARE(info.mDependencies, QStringList({u"game@1.22.0"_s, u"survival@1.22.0"_s}));
    }

    static void sideBecomesTheApiWord_data() {
        QTest::addColumn<QJsonObject>("json");
        QTest::addColumn<QString>("side");

        QTest::newRow("universal") << modInfoWith(u"side"_s, u"Universal"_s) << u"both"_s;
        QTest::newRow("universal-lowercase") << modInfoWith(u"side"_s, u"universal"_s) << u"both"_s;
        QTest::newRow("client") << modInfoWith(u"side"_s, u"Client"_s) << u"client"_s;
        QTest::newRow("client-lowercase") << modInfoWith(u"side"_s, u"client"_s) << u"client"_s;
        QTest::newRow("server-uppercase") << modInfoWith(u"side"_s, u"SERVER"_s) << u"server"_s;
        QTest::newRow("missing") << modInfoWithout(u"side"_s) << u"both"_s;
        QTest::newRow("unknown-word") << modInfoWith(u"side"_s, u"everywhere"_s) << u"both"_s;
        QTest::newRow("empty") << modInfoWith(u"side"_s, u""_s) << u"both"_s;
        QTest::newRow("non-string") << modInfoWith(u"side"_s, QJsonArray{"Client"_L1}) << u"both"_s;
    }

    // the list and its badge colors use the api words, the game treats a missing side as universal
    void sideBecomesTheApiWord() {
        QFETCH(QJsonObject, json);
        QFETCH(QString, side);
        const QString zip = writeMod(u"carryon.zip"_s, toJson(json));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QVERIFY(info.mError.isEmpty());
        QCOMPARE(info.mSide, side);
    }

    // empty version means any version, the dependency is still required
    void emptyDependencyVersionBecomesAnyVersion() {
        const QJsonObject deps{{"game"_L1, ""_L1}, {"survival"_L1, "*"_L1}};
        const QString zip = writeMod(u"carryon.zip"_s, toJson(modInfoWith(u"dependencies"_s, deps)));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QCOMPARE(info.mDependencies, QStringList({u"game@*"_s, u"survival@*"_s}));
    }

    void nonStringDependencyVersionsAreSkipped() {
        const QJsonObject deps{{"game"_L1, "1.22.0"_L1}, {"oldlib"_L1, 1}, {"otherlib"_L1, QJsonValue::Null}};
        const QString zip = writeMod(u"carryon.zip"_s, toJson(modInfoWith(u"dependencies"_s, deps)));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QCOMPARE(info.mDependencies, QStringList{u"game@1.22.0"_s});
    }

    static void invalidOptionalKeysKeepTheirDefaults_data() {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("value");

        QTest::newRow("non-string-description") << u"description"_s << QJsonValue{1};
        QTest::newRow("non-object-dependencies") << u"dependencies"_s << QJsonValue{u"game"_s};
    }

    void invalidOptionalKeysKeepTheirDefaults() {
        QFETCH(QString, key);
        QFETCH(QJsonValue, value);
        const QString zip = writeMod(u"carryon.zip"_s, toJson(modInfoWith(key, value)));
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QVERIFY(info.mError.isEmpty());
        QCOMPARE(info.mDescription, u"None"_s);
        QVERIFY(info.mDependencies.isEmpty());
    }

    // qml reads it before installing, so nothing reaches the store or the API
    void readLocalInfoOnlyReadsTheZip() {
        const QString zip = writeMod();
        QVERIFY(!zip.isEmpty());

        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QVERIFY(info.mError.isEmpty());
        QCOMPARE(info.mId, QString::fromLatin1(MOD_ID));
        QCOMPARE(info.mName, u"Carry On"_s);
        QCOMPARE(info.versionString(), u"1.2.3"_s);
        QCOMPARE(info.mFileInfo.absoluteFilePath(), zip);
        QVERIFY(mStore->addCalls().isEmpty());
        QCOMPARE(mHttp->callCount(), 0);
    }

    void readLocalInfoReturnsTheErrorOfAnUnreadableZip() {
        QVERIFY(writeStubZip(QDir{mDir->path()}, u"carryon.zip"_s).exists());
        const QString zip = modsPath(u"carryon.zip"_s);
        const QRegularExpression pattern{u"^Failed to open archive %1: .+$"_s.arg(QRegularExpression::escape(zip))};

        QTest::ignoreMessage(QtWarningMsg, pattern);
        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QVERIFY2(pattern.match(info.mError).hasMatch(), qPrintable(info.mError));
        QVERIFY(info.mId.isEmpty());
    }

    void readLocalInfoReturnsTheErrorOfAnInvalidModInfo() {
        const QString zip = writeMod(u"carryon.zip"_s, toJson(modInfoWithout(u"modid"_s)));
        QVERIFY(!zip.isEmpty());
        const QString message =
            u"Failed to parse modinfo.json from zip file %1: missing or invalid modid or name"_s.arg(zip);

        QTest::ignoreMessage(QtWarningMsg, qPrintable(message));
        const auto info = vsmm::ModLoader::readLocalInfo(QUrl::fromLocalFile(zip));

        QCOMPARE(info.mError, message);
        QVERIFY(info.mId.isEmpty());
    }

    void onlineInfoIsHandedToTheStore() {
        QVERIFY(!writeMod().isEmpty());
        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});
        QTRY_COMPARE(mHttp->callCount(), 1);

        QVERIFY(mHttp->succeed(0, apiResponse()));

        QCOMPARE(mStore->onlineCalls().size(), 1);
        QCOMPARE(mStore->onlineCalls().at(0).mId, QString::fromLatin1(MOD_ID));
        QCOMPARE(mStore->onlineCalls().at(0).mOnlineInfo, onlineInfo());
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void onlineInfoFailureIsReported() {
        QVERIFY(!writeMod().isEmpty());
        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});
        QTRY_COMPARE(mHttp->callCount(), 1);

        QTest::ignoreMessage(QtWarningMsg, "Error retrieving info for carryon: timeout");
        QVERIFY(mHttp->fail(0, u"timeout"_s));

        QVERIFY(mStore->onlineCalls().isEmpty());
        QTRY_COMPARE(mFinished->count(), 1);
    }

    static void badOnlineInfoIsSkipped_data() {
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<QRegularExpression>("message");

        QTest::newRow("invalid-json")
            << "{\"statuscode\": "_ba
            << QRegularExpression{u"^Error retrieving info for carryon: Failed to parse response: .+ at \\d+$"_s};
        QTest::newRow("not-an-object") << "[]"_ba
                                       << exactly(
                                              u"Error retrieving info for carryon: Retrieved invalid JSON object"_s);
        QTest::newRow("status-404") << toJson({{"statuscode"_L1, "404"_L1}})
                                    << exactly(u"Error retrieving info for carryon: Invalid status code (404)"_s);
        // only a string "200" counts, a number reads as status 0
        QTest::newRow("numeric-statuscode") << toJson({{"statuscode"_L1, 200}, {"mod"_L1, modJson()}})
                                            << exactly(u"Error retrieving info for carryon: Invalid status code (0)"_s);
        QTest::newRow("no-mod-object") << toJson({{"statuscode"_L1, "200"_L1}, {"mod"_L1, "carryon"_L1}})
                                       << exactly(u"Retrieved invalid response for carryon: no mod object"_s);
    }

    void badOnlineInfoIsSkipped() {
        QFETCH(QByteArray, body);
        QFETCH(QRegularExpression, message);

        QVERIFY(!writeMod().isEmpty());
        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});
        QTRY_COMPARE(mHttp->callCount(), 1);

        QTest::ignoreMessage(QtWarningMsg, message);
        QVERIFY(mHttp->succeed(0, body));

        QVERIFY(mStore->onlineCalls().isEmpty());
        QTRY_COMPARE(mFinished->count(), 1);
    }

    static void notFoundModWaitsForTheNextStoredList_data() {
        QTest::addColumn<bool>("listArrives");
        QTest::addColumn<bool>("stored");
        QTest::addColumn<qsizetype>("lookups");

        QTest::newRow("no-list") << false << false << qsizetype{1};
        QTest::newRow("failed-list") << true << false << qsizetype{1};
        QTest::newRow("stored-list") << true << true << qsizetype{2};
    }

    // a 404 skips the mod on later scans until a newer list may have it
    void notFoundModWaitsForTheNextStoredList() {
        QFETCH(const bool, listArrives);
        QFETCH(const bool, stored);
        QFETCH(const qsizetype, lookups);
        QVERIFY(!writeMod().isEmpty());
        mLoader->load(QFileInfo{modsPath(u"carryon.zip"_s)});
        QTRY_COMPARE(mHttp->callCount(), 1);
        QTest::ignoreMessage(QtWarningMsg, "Error retrieving info for carryon: Invalid status code (404)");
        QVERIFY(mHttp->succeed(0, toJson({{"statuscode"_L1, "404"_L1}})));
        QTRY_COMPARE(mFinished->count(), 1);
        if (listArrives) {
            mCache->emitListStored(stored);
        }

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 1 dirs");
        mStore->reload();

        QTRY_COMPARE(mStore->addCalls().size(), 2);
        QCOMPARE(mCache->getCalls().size(), lookups);
        QCOMPARE(mHttp->callCount(), lookups);
        if (lookups == 2) {
            QVERIFY(mHttp->succeed(1, apiResponse()));
            QCOMPARE(mStore->onlineCalls().size(), 1);
        }
        QTRY_COMPARE(mFinished->count(), 2);
    }

    void emptyBatchWaitsForPendingUpdates() {
        QVERIFY(startUpdate(mUpdateFileName));

        mStore->requestUpdate({});
        QCOMPARE(mFinished->count(), 0);

        QTest::ignoreMessage(QtWarningMsg, "Failed to retrieve update for carryon: timeout");
        QVERIFY(mHttp->fail(0, u"timeout"_s));
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void batchDownloadsEveryModAsZip() {
        const vsmm::ModEntry first = modWithUpdate(mUpdateFileName);
        const vsmm::ModEntry second = modWithUpdate(u"other-"_s + mUpdateFileName, u"betterruins"_s);
        mStore->add(first);
        mStore->add(second);

        mStore->requestUpdate({QString::fromLatin1(MOD_ID), u"betterruins"_s});

        QCOMPARE(mHttp->callCount(), 2);
        QCOMPARE(mHttp->call(0).mUrl, first.getLatestVersion()->mMainFile);
        QCOMPARE(mHttp->call(1).mUrl, second.getLatestVersion()->mMainFile);
        for (qsizetype i = 0; i < mHttp->callCount(); ++i) {
            QCOMPARE(mHttp->call(i).mContentType, u"application/zip"_s);
            QCOMPARE(mHttp->call(i).mContext, mLoader.get());
        }
        // each download goes to a file named after its release, both in the same dir
        QCOMPARE(QFileInfo{mHttp->call(0).mPath}.fileName(), mUpdateFileName);
        QCOMPARE(QFileInfo{mHttp->call(1).mPath}.fileName(), u"other-"_s + mUpdateFileName);
        QCOMPARE(QFileInfo{mHttp->call(0).mPath}.absolutePath(), QFileInfo{mHttp->call(1).mPath}.absolutePath());
        QCOMPARE(mFinished->count(), 0);

        QTest::ignoreMessage(QtWarningMsg, "Failed to retrieve update for carryon: timeout");
        QVERIFY(mHttp->fail(0, u"timeout"_s));
        QTest::ignoreMessage(QtWarningMsg, "Failed to retrieve update for betterruins: timeout");
        QVERIFY(mHttp->fail(1, u"timeout"_s));
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void updateDownloadProgressIsReportedForTheMod() {
        QVERIFY(startUpdate(mUpdateFileName));

        QVERIFY(mHttp->progress(0, 512, 2048));
        QVERIFY(mHttp->progress(0, 2048, 2048));

        QCOMPARE(mStore->progressCalls().size(), 2);
        QCOMPARE(mStore->progressCalls().at(0).mId, QString::fromLatin1(MOD_ID));
        QCOMPARE(mStore->progressCalls().at(0).mReceived, 512);
        QCOMPARE(mStore->progressCalls().at(0).mTotal, 2048);
        // the same callback runs on every tick, the id must survive the first one
        QCOMPARE(mStore->progressCalls().at(1).mId, QString::fromLatin1(MOD_ID));
        QCOMPARE(mStore->progressCalls().at(1).mReceived, 2048);
    }

    void missingModInBatchIsSkipped() {
        QTest::ignoreMessage(QtCriticalMsg, "Mod with id ghost not found");
        mStore->requestUpdate({u"ghost"_s});

        QCOMPARE(mHttp->callCount(), 0);
        QCOMPARE(mFinished->count(), 1);
    }

    void modWithoutUpdateInBatchIsSkipped() {
        // no online info, so no latest release
        mStore->add(vsmm::ModEntry{localInfo(QString::fromLatin1(MOD_ID), u"1.0.0"_s, QFileInfo{})});

        QTest::ignoreMessage(QtCriticalMsg, "Mod carryon has no update");
        mStore->requestUpdate({QString::fromLatin1(MOD_ID)});

        QCOMPARE(mHttp->callCount(), 0);
        QCOMPARE(mFinished->count(), 1);
    }

    void missingModDoesNotEndTheRestOfTheBatch() {
        mStore->add(modWithUpdate(mUpdateFileName));

        QTest::ignoreMessage(QtCriticalMsg, "Mod with id ghost not found");
        mStore->requestUpdate({u"ghost"_s, QString::fromLatin1(MOD_ID)});
        QCOMPARE(mHttp->callCount(), 1);
        QCOMPARE(mFinished->count(), 0);

        QTest::ignoreMessage(QtWarningMsg, "Failed to retrieve update for carryon: timeout");
        QVERIFY(mHttp->fail(0, u"timeout"_s));
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void updateDownloadFailureIsReported() {
        QVERIFY(startUpdate(mUpdateFileName));

        QTest::ignoreMessage(QtWarningMsg, "Failed to retrieve update for carryon: timeout");
        QVERIFY(mHttp->fail(0, u"timeout"_s));

        QTRY_COMPARE(mFinished->count(), 1);
        QVERIFY(mStore->addCalls().isEmpty());
        QCOMPARE(mStore->failedCalls(), failedWith(u"timeout"_s));
    }

    void downloadedUpdateIsLoaded() {
        const QString zip = writeMod();
        QVERIFY(!zip.isEmpty());
        QFile zipFile{zip};
        QVERIFY(zipFile.open(QIODevice::ReadOnly));

        QVERIFY(startUpdate(mUpdateFileName));
        QVERIFY(mHttp->succeedDownload(0, zipFile.readAll()));

        QTRY_COMPARE(mStore->addCalls().size(), 1);
        QCOMPARE(mStore->addCalls().at(0).mLoadType, LoadType::Update);
        QCOMPARE(mStore->addCalls().at(0).mInfo.mFileInfo.absoluteFilePath(),
                 QFileInfo{mHttp->call(0).mPath}.absoluteFilePath());

        QCOMPARE(mHttp->callCount(), 2);
        QCOMPARE(mHttp->call(1).mUrl, apiUrl());
        QCOMPARE(mFinished->count(), 0);
        QVERIFY(mHttp->succeed(1, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
        QVERIFY(mStore->failedCalls().isEmpty());
    }

    // the downloads live in a dir of the loader's own, not loose in the temp dir
    void updateDownloadsAreRemovedWithTheLoader() {
        QVERIFY(startUpdate(mUpdateFileName));
        const QString path = mHttp->call(0).mPath;
        const QString dir = QFileInfo{path}.absolutePath();
        QVERIFY(QFileInfo{dir}.isDir());
        QVERIFY(dir != QDir::tempPath());
        QFile download{path};
        QVERIFY(download.open(QIODevice::WriteOnly));
        QVERIFY(download.write("zip bytes") > 0);
        download.close();

        mFinished.reset();
        mLoader.reset();

        QVERIFY(!QFileInfo::exists(path));
        QVERIFY(!QFileInfo::exists(dir));
    }

    // the zip never names a mod, so the failure goes to the one that was requested
    void brokenUpdateZipIsReportedForTheRequestedMod() {
        QVERIFY(startUpdate(mUpdateFileName));

        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression{u"%1"_s.arg(QRegularExpression::escape(mUpdateFileName))});
        QVERIFY(mHttp->succeedDownload(0, "zip bytes"_ba));

        // QSignalSpy is not thread-safe (Qt::DirectConnection), so join the pool, so the spy is safe to read
        mLoader.reset();
        QCOMPARE(mFinished->count(), 1);
        QVERIFY(mStore->addCalls().isEmpty());
        QCOMPARE(mStore->failedCalls(), failedWith(u"Downloaded update is not a valid mod"_s));
    }

    void updateZipOfAnotherModFails() {
        const QString zip = writeMod(u"betterruins.zip"_s, toJson(modInfo(u"betterruins"_s)));
        QVERIFY(!zip.isEmpty());
        QFile zipFile{zip};
        QVERIFY(zipFile.open(QIODevice::ReadOnly));
        // a disabled other mod must not get the new version disabled too
        mGameMngr->setDisabledMods({u"betterruins"_s});

        QVERIFY(startUpdate(mUpdateFileName));
        QVERIFY(mHttp->succeedDownload(0, zipFile.readAll()));

        // QSignalSpy is not thread-safe (Qt::DirectConnection), so join the pool, so the spy is safe to read
        mLoader.reset();
        QCOMPARE(mFinished->count(), 1);
        QVERIFY(mStore->addCalls().isEmpty());
        QCOMPARE(mHttp->callCount(), 1);
        QVERIFY(mGameMngr->addedDisabledMods().isEmpty());
        QCOMPARE(mStore->failedCalls(), failedWith(u"Different updated mod got: betterruins expected: carryon"_s));
    }

    void secondInfoCacheIsIgnored() {
        QVERIFY(scanWaitingForTheList());
        vsmm::ModInfoCacheMock other;
        QTest::ignoreMessage(QtWarningMsg, "ModInfoCache already set");
        mLoader->setInfoCache(&other);

        other.emitListStored(true);
        QVERIFY(mCache->getCalls().isEmpty());

        mCache->emitListStored(true);
        QCOMPARE(mCache->getCalls(), QStringList{QString::fromLatin1(MOD_ID)});
    }

    void firstScanLooksUpModsOnlyAfterTheListIsStored() {
        QVERIFY(scanWaitingForTheList());
        QCOMPARE(mHttp->call(0).mContentType, u"application/json"_s);

        QVERIFY(mHttp->succeed(0, "[list]"));
        QCOMPARE(mCache->storedLists(), QList<QByteArray>{"[list]"});
        QVERIFY(mCache->getCalls().isEmpty());

        mCache->emitListStored(true);
        QCOMPARE(mCache->getCalls(), QStringList{QString::fromLatin1(MOD_ID)});
        // the loader requests a miss and stores it for the next scan
        QCOMPARE(mHttp->callCount(), 2);
        QCOMPARE(mHttp->call(1).mUrl, apiUrl());
        QVERIFY(mHttp->succeed(1, apiResponse()));
        const QHash<QString, vsmm::ModOnlineInfo> fetched{{QString::fromLatin1(MOD_ID), onlineInfo()}};
        QCOMPARE(mCache->storedBatches(), QList{fetched});
        QCOMPARE(mStore->onlineCalls().size(), 1);
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void cachedInfoIsNotRequested() {
        QVERIFY(scanWaitingForTheList());
        mCache->store(QString::fromLatin1(MOD_ID), onlineInfo());

        mCache->emitListStored(true);

        QCOMPARE(mStore->onlineCalls().size(), 1);
        QCOMPARE(mStore->onlineCalls().at(0).mOnlineInfo, onlineInfo());
        QCOMPARE(mHttp->callCount(), 1);
        QVERIFY(mCache->storedBatches().isEmpty());
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void failedListStillUsesTheCache() {
        QVERIFY(scanWaitingForTheList());
        mCache->store(QString::fromLatin1(MOD_ID), onlineInfo());

        QTest::ignoreMessage(QtWarningMsg, "Error retrieving the mod list: timeout");
        QVERIFY(mHttp->fail(0, u"timeout"_s));

        QVERIFY(mCache->storedLists().isEmpty());
        QCOMPARE(mStore->onlineCalls().size(), 1);
        QTRY_COMPARE(mFinished->count(), 1);
    }

    static void rescanDoesNotDownloadTheList_data() {
        QTest::addColumn<bool>("stored");

        QTest::newRow("stored") << true;
        QTest::newRow("not-stored") << false;
    }

    void rescanDoesNotDownloadTheList() {
        QFETCH(const bool, stored);
        QVERIFY(scanWaitingForTheList());
        mCache->store(QString::fromLatin1(MOD_ID), onlineInfo());
        mCache->emitListStored(stored);
        QTRY_COMPARE(mFinished->count(), 1);

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 1 dirs");
        mStore->reload();

        // no wait, the lookup comes right after the zip is read
        QTRY_COMPARE(mFinished->count(), 2);
        QCOMPARE(mHttp->callCount(), 1);
        QCOMPARE(mCache->getCalls().size(), 2);
    }

    static void storedListIsDownloadedOnlyWhenOld_data() {
        QTest::addColumn<int>("ageMinutes");
        QTest::addColumn<bool>("downloaded");

        QTest::newRow("fresh") << 29 << false;
        QTest::newRow("old") << 31 << true;
    }

    void storedListIsDownloadedOnlyWhenOld() {
        QFETCH(const int, ageMinutes);
        QFETCH(const bool, downloaded);

        setCache(QDateTime::currentDateTimeUtc().addSecs(-60LL * ageMinutes));

        QCOMPARE(mHttp->callCount(), downloaded ? 1 : 0);
        if (downloaded) {
            QCOMPARE(mHttp->call(0).mUrl, MOD_LIST_URL);
        }
    }

    void reloadDuringTheWaitLooksUpEachLoad() {
        QVERIFY(scanWaitingForTheList());

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 1 mods across 1 dirs");
        mStore->reload();
        QTRY_COMPARE(mStore->addCalls().size(), 2);
        // the loader reuses the running download
        QCOMPARE(mHttp->callCount(), 1);

        mCache->emitListStored(true);
        QCOMPARE(mCache->getCalls(), (QStringList{QString::fromLatin1(MOD_ID), QString::fromLatin1(MOD_ID)}));
        QVERIFY(mHttp->succeed(1, apiResponse()));
        QCOMPARE(mFinished->count(), 0);
        QVERIFY(mHttp->succeed(2, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
    }

    void modRemovedDuringTheWaitIsNotLookedUp() {
        QVERIFY(scanWaitingForTheList());
        QVERIFY(QFile::remove(modsPath(u"carryon.zip"_s)));

        QTest::ignoreMessage(QtInfoMsg, "Scan started for 0 mods across 1 dirs");
        mStore->reload();
        mCache->emitListStored(true);

        QVERIFY(mCache->getCalls().isEmpty());
        QTRY_COMPARE(mFinished->count(), 1);
    }

    static void storedListRefreshesChangedInstalledMods_data() {
        QTest::addColumn<bool>("succeeds");

        QTest::newRow("success") << true;
        QTest::newRow("failure") << false;
    }

    // carryon keeps the counter above zero, so a counted refresh would finish the scan early
    void storedListRefreshesChangedInstalledMods() {
        QFETCH(const bool, succeeds);
        QVERIFY(scanWaitingForTheList());
        mStore->add(vsmm::ModEntry{localInfo(u"other"_s, u"1.0.0"_s, QFileInfo{})});
        mCache->setStaleIds({u"other"_s, u"ghost"_s});

        mCache->emitListStored(true);

        QCOMPARE(mHttp->callCount(), 3);
        QCOMPARE(mHttp->call(1).mUrl, apiUrl());
        QCOMPARE(mHttp->call(2).mUrl, apiUrl(u"other"_s));
        QList<QHash<QString, vsmm::ModOnlineInfo>> batches;
        if (succeeds) {
            QVERIFY(mHttp->succeed(2, apiResponse()));
            QCOMPARE(mStore->onlineCalls().size(), 1);
            QCOMPARE(mStore->onlineCalls().at(0).mId, u"other"_s);
            // no allModsReloaded follows a background refresh, so it is stored at once
            batches.append({{u"other"_s, onlineInfo()}});
        } else {
            QTest::ignoreMessage(QtWarningMsg, "Error retrieving info for other: timeout");
            QVERIFY(mHttp->fail(2, u"timeout"_s));
            QVERIFY(mStore->onlineCalls().isEmpty());
        }
        QCOMPARE(mCache->storedBatches(), batches);
        QCOMPARE(mFinished->count(), 0);
        QVERIFY(mHttp->succeed(1, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
        batches.append({{QString::fromLatin1(MOD_ID), onlineInfo()}});
        QCOMPARE(mCache->storedBatches(), batches);
    }

    void failedListRefreshesNothing() {
        QVERIFY(scanWaitingForTheList());
        mStore->add(vsmm::ModEntry{localInfo(u"other"_s, u"1.0.0"_s, QFileInfo{})});
        mCache->setStaleIds({u"other"_s});

        mCache->emitListStored(false);

        QCOMPARE(mHttp->callCount(), 2);
        QCOMPARE(mHttp->call(1).mUrl, apiUrl());
    }

    void waitingModIsLookedUpOnce() {
        QVERIFY(scanWaitingForTheList());
        mCache->setStaleIds({QString::fromLatin1(MOD_ID)});

        mCache->emitListStored(true);

        QCOMPARE(mCache->getCalls(), QStringList{QString::fromLatin1(MOD_ID)});
        QCOMPARE(mHttp->callCount(), 2);
        QVERIFY(mHttp->succeed(1, apiResponse()));
        QTRY_COMPARE(mFinished->count(), 1);
    }
};

QTEST_GUILESS_MAIN(ModLoaderUnitTest)
#include "ModLoaderUnitTest.moc"
