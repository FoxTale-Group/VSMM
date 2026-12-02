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

#include <InterfacesExport.hpp>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace vsmm {
class INTERFACES_EXPORT IHttpClient {
  public:
    using SuccessFn = std::function<void(QByteArray &&)>;
    using FailedFn = std::function<void(QString)>;
    using ProgressFn = std::function<void(qint64 received, qint64 total)>;

    virtual ~IHttpClient();
    virtual void sendGet(const QUrl &url, QObject *context, const QString &contentType, SuccessFn successFn,
                         FailedFn failedFn, ProgressFn progressFn) = 0;
    virtual void downloadFile(const QUrl &url, QObject *context, const QString &contentType, const QString &path,
                              SuccessFn successFn, FailedFn failedFn, ProgressFn progressFn) = 0;
};
} // namespace vsmm
