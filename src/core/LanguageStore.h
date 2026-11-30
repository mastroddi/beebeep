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

#ifndef MM_LANGUAGESTORE_H
#define MM_LANGUAGESTORE_H

#include <QString>

class QSettings;

/**
 * @namespace LanguageStore
 * @brief The `[Language]` settings: which translation to load, and the folder whose `.qm` files win over the bundled ones.
 *
 * Read once by CoreBootstrap before anything is translated, written by the
 * GUI's Language screen (LanguageListModel). **Deliberately applied at the
 * next start only**: one TranslationLoader serves the whole process, C++
 * `tr()` strings in models and notifications do not retranslate live, and
 * a half-translated screen is worse than a restart note.
 */
namespace LanguageStore
{

/**
 * @brief The chosen locale, a Qt locale name such as "it" or "zh_CN"; empty means follow the system.
 * @param settings Backing store; must already be open/usable.
 */
[[nodiscard]] QString locale( const QSettings& settings );

/**
 * @brief Records locale as the language of the next start; empty goes back to following the system.
 * @param settings Backing store; must already be open/usable.
 * @param locale A Qt locale name, or empty.
 */
void saveLocale( QSettings& settings, const QString& locale );

/**
 * @brief The translations folder as stored, empty meaning the default one; see effectiveTranslationsFolder().
 * @param settings Backing store; must already be open/usable.
 */
[[nodiscard]] QString translationsFolder( const QSettings& settings );

/**
 * @brief Records folder_path as the translations folder of the next start; empty goes back to the default one.
 * @param settings Backing store; must already be open/usable.
 * @param folder_path An absolute path, or empty.
 */
void saveTranslationsFolder( QSettings& settings, const QString& folder_path );

/**
 * @brief The folder TranslationLoader looks in first: the stored one, or `<data folder>/translations`.
 *
 * The data folder is the one holding settings' own file, as everywhere
 * else in CoreBootstrap. A relative stored path is taken relative to it.
 * The folder is never created here: it need not exist.
 * @param settings Backing store; must already be open/usable.
 * @return An absolute, clean path.
 */
[[nodiscard]] QString effectiveTranslationsFolder( const QSettings& settings );

} // namespace LanguageStore

#endif // MM_LANGUAGESTORE_H
