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

#ifndef MM_LOGDAYEXCERPT_H
#define MM_LOGDAYEXCERPT_H

#include <QByteArray>
#include <QList>
#include <QString>

#include <array>
#include <deque>

/**
 * @class LogDayExcerpt
 * @brief A day's log cut to a size, keeping what a reader needs first and not merely what was written last.
 *
 * **Deliberately not all that the day holds**: a debug or info line of a category outside PanicLogCategories, or of none, is
 * left out whatever the room and only counted, because Qt writes there the texts it draws. Warnings stay, but for
 * the few categories whose warnings hold what a person opened (PanicLogCategories::isLeftOutWhole()).
 *
 * **Deliberately not the newest bytes**: a category that writes at each frame would leave only its last seconds. What is kept, in this order, until the size is reached:
 * the first lines of the day and of its last run (the line that names the build and what follows it), then BeeBEEP's
 * own lines, then the others' warnings, then the rest, each of the three from the newest back. What is kept stays in the
 * file's order, with a line saying what is missing and where.
 *
 * **A line without a category is not BeeBEEP's**: every message of BeeBEEP has one, while Qt writes some of its own debugging
 * without, by the thousand. A line that is not a message at all, a stack trace, is BeeBEEP's.
 *
 * **Read once, a line at a time, never whole**: a day can pass a gigabyte. In memory stay at most three times the size asked
 * for, plus the first lines; text() then cuts to any smaller size without reading the file again.
 */
class LogDayExcerpt
{
public:
  /**
   * @brief Reads the day's log at path; a file that cannot be opened reads as an empty one.
   * @param path The day's log. The bytes written to it after the reading began are not read.
   * @param max_bytes The largest size text() will be asked for.
   */
  LogDayExcerpt( const QString& path, qint64 max_bytes );

  /** @brief The day's log in at most max_bytes, whole but for the lines left out when it fits; max_bytes past the constructor's counts as the constructor's. */
  [[nodiscard]] QByteArray text( qint64 max_bytes ) const;
  /** @brief Whether text( max_bytes ) leaves out something for its size; the lines left out for their category do not count. */
  [[nodiscard]] bool isCutAt( qint64 max_bytes ) const noexcept { return !fits( qMin( max_bytes, m_maxBytes ) ); }

private:
  /** @brief A line with its end, or a part of a very long one. */
  struct Piece
  {
    qint64 index = 0; ///< its place in the file, from 0
    QByteArray bytes;
  };

  /** @brief What goes in first: the order is the priority. */
  enum Kind
  {
    Ours = 0,     ///< of a category of BeeBEEP's, or not a message at all: a stack trace
    OtherWarning, ///< anybody else's, at warning or above
    OtherChatter, ///< the debug and info of the categories of Qt's in the list
    NumKinds,     ///< how many are kept
    LeftOut = NumKinds ///< debug and info of any other category, or of none, and all of the few left out whole: never kept
  };

  [[nodiscard]] static Kind kindOf( const QByteArray& line ) noexcept;
  /** @brief Whether line is the one that names the build, the first of each run. */
  [[nodiscard]] static bool isRunHeader( const QByteArray& line );
  void keep( Kind kind, const Piece& piece );
  [[nodiscard]] bool fits( qint64 limit ) const noexcept;

  qint64 m_maxBytes = 0;
  qint64 m_size = 0;                                 ///< the bytes read, those left out for their category not counted
  qint64 m_leftOutLines = 0;                         ///< the lines left out for their category
  qint64 m_pieceCount = 0;
  QList<Piece> m_dayStart;                           ///< the day's first lines
  QList<Piece> m_lastRunStart;                       ///< the last run's first lines
  std::array<std::deque<Piece>, NumKinds> m_newest; ///< each kind's newest, m_maxBytes at most
  std::array<qint64, NumKinds> m_newestBytes{};
};

#endif // MM_LOGDAYEXCERPT_H
