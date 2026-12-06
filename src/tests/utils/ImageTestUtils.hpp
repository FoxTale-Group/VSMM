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

#include <QBuffer>
#include <QColor>
#include <QImage>
#include <QQuickImageResponse>
#include <QQuickTextureFactory>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include <memory>

namespace vsmm::test {
using namespace Qt::StringLiterals;

// a solid image encoded as png, built in memory so nothing binary is checked in
[[nodiscard]] inline QByteArray pngBytes(const QSize size = QSize{8, 8}, const QColor color = Qt::red) {
    QImage image{size, QImage::Format_ARGB32};
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer{&bytes};
    // not Q_ASSERT, that would abort the run and behave differently in release builds
    QTest::qVerify(buffer.open(QIODevice::WriteOnly), "buffer.open(WriteOnly)", "", __FILE__, __LINE__);
    QTest::qVerify(image.save(&buffer, "PNG"), "image.save(PNG)", "", __FILE__, __LINE__);
    return bytes;
}

// the id LocalModListModel::IconRole builds minus the image://modicon/ prefix, modKey is the mod id plus @version
[[nodiscard]] inline QString iconId(const QString &modKey, const QString &logoUrl, const QString &zipPath = {}) {
    return u"%1?file=%2&url=%3"_s.arg(modKey, QString::fromLatin1(QUrl::toPercentEncoding(zipPath)),
                                      QString::fromLatin1(QUrl::toPercentEncoding(logoUrl)));
}

// what a response holds once it finished, textureFactory() hands its factory to the caller
struct ResponseResult {
    QImage mImage;
    QString mError;
};

[[nodiscard]] inline ResponseResult resultOf(const QQuickImageResponse *response) {
    const std::unique_ptr<QQuickTextureFactory> factory{response->textureFactory()};
    return {.mImage = factory ? factory->image() : QImage{}, .mError = response->errorString()};
}

// waits for finished unless the response already has its answer
[[nodiscard]] inline ResponseResult resultOnceFinished(QQuickImageResponse *response) {
    QSignalSpy finished{response, &QQuickImageResponse::finished};
    if (ResponseResult done = resultOf(response); !done.mImage.isNull() || !done.mError.isEmpty()) {
        return done;
    }
    QTest::qVerify(finished.wait(), "response finished", "", __FILE__, __LINE__);
    return resultOf(response);
}

// an id without a zip fails to open it once, then falls back to the logo
inline void ignoreMissingZip(const int times = 1) {
    for (int i = 0; i < times; ++i) {
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression{u"^Failed to open zip archive : "_s});
    }
}

// the provider hands ownership of the response to the engine, here the test owns it
using ResponsePtr = std::unique_ptr<QQuickImageResponse>;
} // namespace vsmm::test
