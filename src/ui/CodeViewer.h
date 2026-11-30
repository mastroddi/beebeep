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


#ifndef MM_CODEVIEWER_H
#define MM_CODEVIEWER_H

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

class QSettings;

/**
 * @class CodeViewer
 * @brief What the code's screens ask of C++: the viewer's search, tinted lines, file name and saving, its text size remembered, and when code is long enough to go as a file.
 *
 * The viewer's calls are answered from their arguments: the screen holds
 * the code and the query. **The chat's own search rule** (ChatTextSearch:
 * case and accents ignored, at least its minimum length), so a word found
 * in the chat is found in its code the same way. Two numbers live in
 * `beebeep6.ini`'s `[Chat]`, UI-local as `[Screenshot]`'s:
 * `CodeViewerFontStep`, the viewer's text a step smaller or larger than
 * the body's, remembered; and `CodeAsFileThreshold`, from how many
 * characters the code screen offers "Send as a file" -- read once, a
 * parameter an administrator or a test sets, never a literal in QML. A
 * third, `CodeRecentLanguages`, holds the last languages code was sent in
 * (recentLanguages()), first in the code screen's list -- **only names of
 * ChatTextFormat::knownLanguages()**, never one typed freely, since
 * nothing would let the person take a typed one back.
 */
class CodeViewer : public QObject
{
  Q_OBJECT
  Q_PROPERTY( int minimumQueryLength READ minimumQueryLength CONSTANT )
  Q_PROPERTY( int fontStep READ fontStep WRITE setFontStep NOTIFY fontStepChanged )
  Q_PROPERTY( int minFontStep READ minFontStep CONSTANT )
  Q_PROPERTY( int maxFontStep READ maxFontStep CONSTANT )
  Q_PROPERTY( int codeAsFileThreshold READ codeAsFileThreshold CONSTANT )
  Q_PROPERTY( int languageMaxLength READ languageMaxLength CONSTANT )
  Q_PROPERTY( QStringList knownLanguages READ knownLanguages CONSTANT )
  Q_PROPERTY( QStringList recentLanguages READ recentLanguages NOTIFY recentLanguagesChanged )

public:
  /** @brief The default of CodeAsFileThreshold: below the message's own ceiling, where a block stops being a good way to read code. */
  static constexpr int c_defaultCodeAsFileThreshold = 4000;
  /** @brief How many recent languages are remembered: enough for one person's usual ones, few enough to sit above the list. */
  static constexpr int c_maxRecentLanguages = 5;

  /**
   * @brief Reads the two numbers from settings, which may be null (a test, or no settings): the defaults then, nothing remembered.
   * @param settings `beebeep6.ini`; not owned, outlives this object.
   * @param parent Owner; null for a parentless object.
   */
  explicit CodeViewer( QSettings* settings = nullptr, QObject* parent = nullptr );

  /** @brief The fewest characters a search looks for: fewer find nothing. */
  [[nodiscard]] static int minimumQueryLength() noexcept;

  /** @brief The viewer's text, in points more or less than the body's; 0 the body's own. */
  [[nodiscard]] int fontStep() const noexcept { return m_fontStep; }
  /** @brief Sets fontStep(), kept within its bounds and remembered. */
  void setFontStep( int step );
  [[nodiscard]] static int minFontStep() noexcept;
  [[nodiscard]] static int maxFontStep() noexcept;

  /** @brief From how many characters a code is offered as a file: `[Chat] CodeAsFileThreshold`, within 1 and the message's ceiling. */
  [[nodiscard]] int codeAsFileThreshold() const noexcept { return m_codeAsFileThreshold; }

  /** @brief The longest language name the code screen's field takes (ChatTextFormat::c_maxLanguageLength). */
  [[nodiscard]] static int languageMaxLength() noexcept;
  /** @brief The languages the code screen's field offers (ChatTextFormat::knownLanguages()); any other name may still be typed. */
  [[nodiscard]] static QStringList knownLanguages();
  /** @brief The languages code was last sent in, the latest first, at most c_maxRecentLanguages: names of knownLanguages() only. */
  [[nodiscard]] QStringList recentLanguages() const { return m_recentLanguages; }
  /**
   * @brief Puts language first among recentLanguages() and remembers it -- when it is a name of the list (an alias counts: "py" is Python); a name typed freely is never kept.
   * @param language What the code was sent with, as written.
   */
  Q_INVOKABLE void noteLanguageUsed( const QString& language );

  /** @brief How many times code holds query, counted line by line as the viewer tints them; 0 for a query too short. */
  [[nodiscard]] Q_INVOKABLE int matchCount( const QString& code, const QString& query ) const;

  /**
   * @brief line as rich text, escaped, with every match of query on match_color; the plain line escaped when nothing matches.
   *
   * **Escaped whole**: a "<" in code is a "<", never a tag. Blanks are
   * kept (white-space: pre), so the tinted line lines up with the plain
   * one above and below it.
   */
  [[nodiscard]] Q_INVOKABLE QString richLine( const QString& line, const QString& query, const QColor& match_color ) const;

  /** @brief The name offered to "Save as...": "snippet." and the extension the language suggests (ChatTextFormat::fileExtensionFor()). */
  [[nodiscard]] Q_INVOKABLE QString fileNameFor( const QString& language ) const;

  /**
   * @brief Writes code as UTF-8 to file_url, replacing what was there: the person chose the name in the system's dialog.
   * @return True when every byte was written.
   */
  Q_INVOKABLE bool saveTo( const QUrl& file_url, const QString& code );

signals:
  void fontStepChanged();
  void recentLanguagesChanged();

private:
  QSettings* mp_settings;
  int m_fontStep;
  int m_codeAsFileThreshold;
  QStringList m_recentLanguages;
};

#endif // MM_CODEVIEWER_H
