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

#include <FileTestUtils.hpp>
#include <ModEntryTestUtils.hpp>

#include <QDir>
#include <QFile>
#include <QProperty>
#include <QTest>

#ifndef Q_OS_WIN
#include <unistd.h>
#endif

// a read-only dir does not stop a write on Windows, and root ignores the mode bits everywhere
#ifdef Q_OS_WIN
#ifdef _MSC_VER
#pragma warning(disable : 4702)
#endif
#define SKIP_WITHOUT_DIR_PERMISSIONS() QSKIP("Directory permissions do not block writes on Windows")
#else
#define SKIP_WITHOUT_DIR_PERMISSIONS()                                                                                 \
    do {                                                                                                               \
        if (geteuid() == 0) {                                                                                          \
            QSKIP("Running as root, directory permissions do not block writes");                                       \
        }                                                                                                              \
    } while (false)
#endif

namespace vsmm::test {
using namespace Qt::StringLiterals;

// counts the changes of a bindable property, the same way qml observes it
class ChangeCounter {
  public:
    template <typename T>
    explicit ChangeCounter(QBindable<T> bindable) : mNotifier{bindable.addNotifier([this] { ++mCount; })} {}
    ChangeCounter(const ChangeCounter &) = delete;
    ChangeCounter &operator=(const ChangeCounter &) = delete;
    ChangeCounter(ChangeCounter &&) = delete;
    ChangeCounter &operator=(ChangeCounter &&) = delete;
    ~ChangeCounter() = default;

    [[nodiscard]] int count() const { return mCount; }

  private:
    int mCount{0};
    QPropertyNotifier mNotifier;
};

// the host may have no trash for this filesystem, probe it with a scratch file
[[nodiscard]] inline bool trashWorksIn(const QDir &dir) {
    const QString path = dir.absoluteFilePath(u"trash-probe.tmp"_s);
    if (!writeFile(path, "probe")) {
        return false;
    }
    if (QFile::moveToTrash(path)) {
        return true;
    }
    QFile::remove(path);
    return false;
}
} // namespace vsmm::test
