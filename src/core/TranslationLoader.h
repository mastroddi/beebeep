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

#ifndef MM_TRANSLATIONLOADER_H
#define MM_TRANSLATIONLOADER_H

#include <QLocale>
#include <QObject>
#include <QString>
#include <QTranslator>

/**
 * @class TranslationLoader
 * @brief Loads `<stem>_<locale>.qm` -- from the translations folder first, from `:/translations` second -- and installs it on the running QCoreApplication, replacing the previous one.
 *
 * **Deliberately in core, not the GUI**: `installTranslator()` is a
 * `QCoreApplication` API and core itself has `tr()` strings (Core
 * notifications, NetworkManager, ServiceHost), so a headless node wants
 * translations too. The `.qm` files stay in each executable's
 * resources. **Deliberately a fixed file stem, not
 * `applicationName()`**: every executable ships the same
 * `beebeep_<locale>.qm` files whatever its application name is.
 * **Deliberately the `QLocale` overload of `QTranslator::load()`**: its
 * own fallback chain over `QLocale::uiLanguages()` finds
 * `beebeep_zh_CN.qm` from `zh_Hans_CN`, `beebeep_pt.qm` from `pt_PT`,
 * and follows the OS's preferred-language list when handed
 * `QLocale::system()`. **The folder wins over the bundled file** so a
 * translator can test their own `.qm` without building BeeBEEP; a
 * folder that does not exist is simply skipped, never an error.
 * **Deliberately skips a `.qm` with no translated string**: every
 * language ships its `.qm` from the day its `.ts` exists, empty until
 * someone translates it, and an empty one installed would report a
 * language the screen is not in -- an Arabic system would mirror the
 * layout around English text.
 */
class TranslationLoader : public QObject
{
  Q_OBJECT
public:
  /**
   * @brief Constructs a loader for `<file_stem>_<locale>.qm`; nothing is installed yet.
   * @param file_stem The file name before `_<locale>.qm`.
   * @param parent Optional QObject parent.
   */
  explicit TranslationLoader( const QString& file_stem = QStringLiteral( "beebeep" ), QObject* parent = nullptr );

  /** @brief Removes the installed translator, if any. */
  ~TranslationLoader() override;

  /**
   * @brief The folder setLanguage() looks in before the bundled `:/translations`; empty (the default) means the resource only.
   *
   * Takes effect at the next setLanguage().
   * @param folder_path An absolute path; it need not exist.
   */
  void setSearchFolder( const QString& folder_path );

  /** @brief The folder set by setSearchFolder(), or empty. */
  [[nodiscard]] inline QString searchFolder() const;

  /**
   * @brief Removes the currently installed translation, then loads and installs the one for locale.
   *
   * **A catalogue's own code loads its own file first**: "es" is Latin
   * American Spanish here, and QLocale( "es" ) is es_ES, whose chain would
   * reach beebeep_es_ES first; only a code with no file of its own follows
   * the chain (es_MX to es).
   * @param locale Locale identifier, e.g. "it_IT" (Qt's own fallback chain tries "it" too).
   * @return True if a translation was found and installed; false leaves no translation installed.
   */
  bool setLanguage( const QString& locale );

  /**
   * @brief As above, for a QLocale -- `QLocale::system()` follows the OS's whole preferred-language list.
   * @param locale The locale whose `uiLanguages()` are tried in order.
   * @return True if a translation was found and installed; false leaves no translation installed.
   */
  bool setLanguage( const QLocale& locale );

  /** @brief The language the installed translation declares (`QTranslator::language()`, e.g. "it", "zh_CN"), or empty if none is installed. */
  [[nodiscard]] inline QString language() const;

  /**
   * @brief The locale of BeeBEEP's language: the translation's language, with the region asked for (or the system's) when they share it.
   *
   * en_IN on beebeep_en.qm stays en_IN, not the bare "en" (en_US); none
   * installed means the source's English (the system's own English if it is
   * one); a name Qt has no data for, the system's; a `.qm` that declares no
   * language, the locale it was loaded for. The layout direction reads it too.
   *
   * **Only for what is written in words in that language** -- the month
   * names and a date in full: BeeBEEP set to Italian on an English
   * system writes "21 marzo 1975". Deliberately never
   * `QLocale::setDefault()`: numbers, the messages' times, the first day
   * of the week stay the system's. Qt's own locale data holds the months
   * and the long date format of every language BeeBEEP ships, so no
   * string is added for the translators.
   */
  [[nodiscard]] QLocale locale() const;

  /** @brief The path of the installed `.qm` (a folder file or a `:/translations` resource), or empty if none is installed. */
  [[nodiscard]] inline QString source() const;

private:
  /** @brief Loads the file named for code itself, the search folder first; false when neither place has it (or it is untranslated). */
  [[nodiscard]] bool loadExactFile( const QString& code );
  /** @brief Installs what m_translator holds, for locale; false (logged) when Qt refuses it. */
  [[nodiscard]] bool installLoaded( const QLocale& locale );
  /** @brief True, logged, when the file m_translator just loaded holds no translated string at all. */
  [[nodiscard]] bool isUntranslated() const;

  /** @brief Removes the installed translator and forgets its language and source. */
  void uninstall();

  QString m_fileStem;
  QString m_searchFolder;
  QTranslator m_translator;
  QString m_language;
  QString m_source;
  QLocale m_requestedLocale; /**< What setLanguage() was asked for, kept for its region (locale()). */
  bool m_installed = false;

};

inline QString TranslationLoader::searchFolder() const { return m_searchFolder; }
inline QString TranslationLoader::language() const { return m_language; }
inline QString TranslationLoader::source() const { return m_source; }

#endif // MM_TRANSLATIONLOADER_H
