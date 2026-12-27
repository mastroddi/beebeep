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

#ifndef MM_RCFILE_H
#define MM_RCFILE_H

#include "RcFileLine.h"
#include "RcKey.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

/**
 * @class RcFile
 * @brief beebeep.rc as this version reads it: read once, a 5.x file translated, never written.
 *
 * **The form**: a file with `[Policy] Version` is this generation's (a
 * format number, not the app's: keys only grow, so any positive number is
 * read the same); a file without it is a 5.x one. In a 5.x file each key
 * LegacyRcKeys calls used is translated into this version's key and read
 * as if written so; a key of this version written in the same file wins
 * over the translated one. In a file of this version a 5.x key is unknown,
 * never translated.
 *
 * Every reader of the rc (RcPolicy, PluginHost) reads through it, so a
 * 5.x file reaches each of them alike.
 * lines() keeps what was made of each key written, in the file's order, for
 * the log and the support file.
 *
 * **A path is read as written**: a backslash in it is a backslash, never
 * an ini's escape; one or two of them between two folders are the same.
 *
 * **Deliberately read only**: QSettings is asked for values and never
 * given one, so an administrator's file -- its comments, its line endings,
 * its 5.x keys -- stays as written.
 */
class RcFile
{
public:
  /** @brief The file's form. */
  enum class Format
  {
    Missing,  /**< No file, or no path. */
    Legacy5x, /**< No `[Policy] Version`. */
    Current   /**< A `[Policy] Version`. */
  };

  /** @brief Reads rc_file_path; a missing or empty path is Format::Missing, holding nothing. */
  [[nodiscard]] static RcFile read( const QString& rc_file_path );
  /**
   * @brief The same with a path read through the ini's escapes, as versions up to 6.0.1 did: "D:\Data\{account}" as "D:ataaccount}".
   *
   * Only to find the folder such a version used (RcPolicy::misreadDataFolder()); nothing else reads the rc this way.
   */
  [[nodiscard]] static RcFile readWithEscapedPaths( const QString& rc_file_path );

  [[nodiscard]] inline const QString& filePath() const noexcept { return m_filePath; }
  [[nodiscard]] inline Format format() const noexcept { return m_format; }
  /** @brief `[Policy] Version` as a positive number; 0 for a 5.x file, a missing one, or a Version that is no positive number (then a warning). */
  [[nodiscard]] inline int formatVersion() const noexcept { return m_formatVersion; }

  /** @brief Whether key is set, written or translated; without regard to case, as on Windows. */
  [[nodiscard]] bool contains( const RcKey& key ) const;
  /** @brief key's value, written or translated; invalid when not set. */
  [[nodiscard]] QVariant value( const RcKey& key ) const;
  /** @brief The same, for a key built at run time ("Messages/<name>", "Plugins/<id>/<key>"). */
  [[nodiscard]] bool contains( const QString& path ) const;
  /** @brief The same, for a key built at run time. */
  [[nodiscard]] QVariant value( const QString& path ) const;

  /** @brief One line per key written, in the file's order. */
  [[nodiscard]] inline const QList<RcFileLine>& lines() const noexcept { return m_lines; }
  /**
   * @brief Each line as the log and the support file say it: "rc [Section] Key=value: what was made of it", "rc (5.x) ..." for a 5.x key.
   *
   * A key marked secret in its table, or one whose name sounds so, says
   * `<removed>`; a path, a personal field, a key nobody knows (a secret's
   * name mistyped) and a line joined with the next say `<set>` or `<empty>`
   * -- the log travels with a request for help as the support file does.
   */
  [[nodiscard]] QStringList describedLines() const;

  /** @brief The form in words: "a 5.x file", "format version 1", "format version unreadable", "no file". */
  [[nodiscard]] QString formWords() const;

  /**
   * @brief A 5.x file sets an option this version does not use to something else than what 5.x wrote by default: the notice's question.
   *
   * Not used, used only with a partner the file does not set, or with no
   * meaning here -- and its value not the 5.x default (a key whose
   * default hung on the platform counts at any value). **Deliberately
   * never a file of this version**: its unknown keys are a newer
   * version's, said in the log alone.
   */
  [[nodiscard]] bool holdsUnusedLegacyOption() const;

  /** @brief What was read but could not be taken as written (a Version that is no number). */
  [[nodiscard]] inline const QStringList& warnings() const noexcept { return m_warnings; }

private:
  [[nodiscard]] static RcFile read( const QString& rc_file_path, bool paths_as_written );
  void translate5x( const QHash<QString, QVariant>& written, QHash<QString, RcFileLine>& legacy_lines );

  QString m_filePath;
  Format m_format{ Format::Missing };
  int m_formatVersion{ 0 };
  QHash<QString, QVariant> m_values; // lower-case "section/key" -> value, the written and the translated
  QList<RcFileLine> m_lines;
  QStringList m_warnings;
};

#endif // MM_RCFILE_H
