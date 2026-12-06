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

#pragma once

#include <ModEntryExport.hpp>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonObject>
#include <QStringList>
#include <semver.hpp>

namespace vsmm {

struct MODENTRY_EXPORT ModLocalInfo {
    Q_GADGET
    Q_PROPERTY(QString name MEMBER mName)
    Q_PROPERTY(QString id MEMBER mId)
    Q_PROPERTY(QString description MEMBER mDescription)
    Q_PROPERTY(QString side MEMBER mSide)
    Q_PROPERTY(QString version READ versionString)
    Q_PROPERTY(QStringList authors MEMBER mAuthors)
    Q_PROPERTY(QStringList dependencies MEMBER mDependencies)

    Q_PROPERTY(QString error MEMBER mError)

  public:
    QString mName{}, mId{}, mDescription{}, mSide{}, mError{};
    QStringList mAuthors{{QStringLiteral(u"Unknown")}}, mDependencies{};
    semver::version<> mVersion{};
    QFileInfo mFileInfo{};
    [[nodiscard]] QString toString() const {
        return QStringLiteral(u"%1@%2").arg(mId).arg(QString::fromStdString(mVersion.to_string()));
    }
    [[nodiscard]] QString versionString() const { return QString::fromStdString(mVersion.to_string()); }

    // ReSharper disable once CppNonExplicitConversionOperator
    operator QString() const { return toString(); }
};

struct MODENTRY_EXPORT ModRelease {
    qint64 mReleaseId{}, mFileId{}, mDownloads{};
    QString mModIdStr, mFileName, mChangelog;
    semver::version<> mModVersion;
    QDateTime mCreated;
    QUrl mMainFile;
    QList<semver::version<>> mGameVersions; // release "tags"
    bool operator==(const ModRelease &) const = default;

    [[nodiscard]] static std::optional<ModRelease> fromJson(const QJsonObject &release);
};

struct MODENTRY_EXPORT ModScreenshot {
    qint64 mFileId{};
    QUrl mMainFile, mThumbnail;
    QString mFileName;
    QDateTime mCreated;
    bool operator==(const ModScreenshot &) const = default;

    [[nodiscard]] static ModScreenshot fromJson(const QJsonObject &screenshot);
};

struct MODENTRY_EXPORT ModOnlineInfo {
    qint64 mModId{}, mAssetId{}, mDownloads{}, mFollows{}, mComments{}, mTrendingPoints{};
    QString mName, mAuthor, mUrlAlias, mSide, mType, mText;
    QDateTime mCreated, mLastModified, mLastReleased; // server time, parsed as UTC
    QUrl mLogo, mHomepage, mSourceCode, mIssueTracker, mWiki, mTrailerVideo;
    QStringList mTags;
    QList<ModRelease> mReleases;
    QList<ModScreenshot> mScreenshots;
    bool operator==(const ModOnlineInfo &) const = default;

    [[nodiscard]] static ModOnlineInfo fromJson(const QJsonObject &mod);
};

class MODENTRY_EXPORT ModEntry {
  public:
    explicit ModEntry(ModLocalInfo info);

    [[nodiscard]] QString toString() const;

    // ReSharper disable once CppNonExplicitConversionOperator
    operator QString() const { return toString(); }

    [[nodiscard]] QStringView getId() const;
    [[nodiscard]] QStringView getName() const;
    [[nodiscard]] const QStringList &getAuthors() const;
    [[nodiscard]] const semver::version<> &getVersion() const;
    [[nodiscard]] QStringView getSide() const;
    [[nodiscard]] const QFileInfo &getFileInfo() const;
    [[nodiscard]] QStringView getDescription() const;
    [[nodiscard]] const QStringList &getDependencies() const;
    [[nodiscard]] bool isMarkedForUpdate() const;
    [[nodiscard]] bool isFavorite() const;
    void setMarkedForUpdate(bool marked);
    void setFavorite(bool favorite);
    [[nodiscard]] bool isDisabled() const;
    void setDisabled(bool disabled);

    void initOnlineInfo(ModOnlineInfo &&onlineInfo, const semver::version<> &gameVersion, bool cfgIncludePrerelease);

    // Online
    [[nodiscard]] const QUrl &getUrl() const;
    [[nodiscard]] const ModRelease *getUpdate() const;
    [[nodiscard]] const QUrl &getLogoUrl() const;

  private:
    [[nodiscard]] std::optional<ModRelease> findLatestRelease(const QList<ModRelease> &releases,
                                                              const semver::version<> &gameVersion,
                                                              bool cfgIncludePrerelease) const;

    ModLocalInfo mLocalInfo;
    QUrl mUrl;
    QUrl mLogoUrl;
    bool mMarkedForUpdate{false};
    bool mFavorite{false};
    std::optional<ModRelease> mLatestVersion;
    bool mDisabled{false};
};
} // namespace vsmm
