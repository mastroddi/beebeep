//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#ifndef MM_WINDOWSREGISTRYKEY_H
#define MM_WINDOWSREGISTRYKEY_H

#include <QSettings>
#include <QString>
#include <QVariant>

#include <memory>

/**
 * @namespace WindowsRegistryKey
 * @brief Windows: a registry key opened to be read, only when it is there -- the one way BeeBEEP reads a key that is not its own.
 *
 * **Deliberately asked of Windows first**: QSettings given a key's whole
 * path opens it to write and creates it when it is not there, even for one
 * value(). What BeeBEEP looks for at every start (an old BeeBEEP, the
 * WebView2 runtime) would leave an empty key on every computer that never
 * had it.
 */
namespace WindowsRegistryKey
{

/**
 * @brief Opens key, a whole path: `HKEY_CURRENT_USER\\...` or `HKEY_LOCAL_MACHINE\\...`.
 * @param key The whole path, one of the two roots above.
 * @param format QSettings::NativeFormat, or the 64-bit or 32-bit view (Registry64Format, Registry32Format).
 * @return Null when the key is not there or may not be read, or for another root: nothing was created.
 */
[[nodiscard]] std::unique_ptr<QSettings> openToRead( const QString& key, QSettings::Format format = QSettings::NativeFormat );

/** @brief One value of key, as openToRead() opens it; invalid when the key or the value is not there. */
[[nodiscard]] QVariant valueOf( const QString& key, const QString& name, QSettings::Format format = QSettings::NativeFormat );

} // namespace WindowsRegistryKey

#endif // MM_WINDOWSREGISTRYKEY_H
