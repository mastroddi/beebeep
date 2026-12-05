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


#ifndef MM_CIRCLELIST_H
#define MM_CIRCLELIST_H

#include "CircleName.h"
#include "CircleRefusal.h"

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

class QDataStream;

/**
 * @class CircleList
 * @brief The circles of one installation: names unique by key, in the order they were added, with their wire form.
 *
 * **Bounded by its wire form**: the list travels inside the Announce,
 * which must stay one unfragmented datagram, so add() refuses the name
 * that would take the wire form over c_maxWireBytes -- ten names of
 * twenty Latin letters fit, five of twenty Chinese characters but not
 * six. **Deliberately well inside the datagram**: with the longest
 * display name and the fullest list the Announce leaves some 170 bytes
 * free under the bound, for the fields later formats will append.
 *
 * **The wire form**: a quint16 count, then each name as a quint16
 * length and its UTF-8 bytes (text(), the spelling its owner wrote).
 * Lengths and count are wider than today's bounds need, so that a later
 * build may raise the bounds without a new format.
 *
 * **A reader bounds what it keeps, never fails on it**: readFrom() reads
 * any list whole; a wire form over c_maxWireBytes is then ignored as a
 * list (the peer reads as having no circles), a name the rules refuse
 * or a repeated one is skipped. Only a truncated stream is an error.
 */
class CircleList
{
public:
  /** @brief The most the wire form may take, count and lengths included. */
  static constexpr int c_maxWireBytes = 320;

  /**
   * @brief The most circles a person may join, whatever their length: addNew()'s bound.
   *
   * **Deliberately a count beside the bytes**: an Announce carries one
   * CircleToken per circle, so ten short names cost what ten long ones do.
   * **Deliberately only for a new circle**: a list kept from before the
   * bound (a profile, an rc, a peer's) is read whole by add(); only its
   * first ten are announced (announced()), the rest are kept and shown,
   * never dropped.
   */
  static constexpr int c_maxCount = 10;

  CircleList() = default;

  /** @brief True when there are no circles. */
  [[nodiscard]] inline bool isEmpty() const noexcept { return m_names.isEmpty(); }
  /** @brief The number of circles. */
  [[nodiscard]] inline qsizetype size() const noexcept { return m_names.size(); }
  /** @brief The circles, in the order added. */
  [[nodiscard]] inline const QList<CircleName>& names() const noexcept { return m_names; }
  /** @brief The circles' spellings, in the order added -- what is shown and stored. */
  [[nodiscard]] QStringList texts() const;

  /**
   * @brief Adds a circle at the end.
   * @param text The name as written; cleaned and checked by CircleName.
   * @return CircleRefusal::None when added, else why not: the name's own reason, AlreadyListed or ListFull.
   */
  CircleRefusal add( const QString& text );

  /** @brief Why add( text ) would refuse it, or CircleRefusal::None; the list is not changed. */
  [[nodiscard]] CircleRefusal check( const QString& text ) const;

  /**
   * @brief add() for a circle a person or the console joins: ListFull once the list holds c_maxCount, however short the name.
   * @return CircleRefusal::None when added, else why not.
   */
  CircleRefusal addNew( const QString& text );

  /** @brief Why addNew( text ) would refuse it, or CircleRefusal::None; the list is not changed. */
  [[nodiscard]] CircleRefusal checkNew( const QString& text ) const;

  /** @brief The first c_maxCount circles: those an Announce carries a token for, and that decide sight. */
  [[nodiscard]] CircleList announced() const;

  /** @brief Removes the circle whose key is text's; false when there was none. */
  bool remove( const QString& text );

  /** @brief True when a circle has text's key. */
  [[nodiscard]] bool contains( const QString& text ) const;

  /** @brief True when the two lists have at least one circle in common. */
  [[nodiscard]] bool shares( const CircleList& other ) const;

  /** @brief The circles of this list that other holds too, in this list's order and spelling -- what a contact's detail shows of its circles. */
  [[nodiscard]] CircleList sharedWith( const CircleList& other ) const;

  /** @brief The bytes writeTo() writes. */
  [[nodiscard]] int wireSize() const;

  /** @brief Writes the wire form (see the class comment) to stream. */
  void writeTo( QDataStream& stream ) const;

  /**
   * @brief Reads a wire form written by writeTo(), from any build.
   * @param stream Positioned at the count.
   * @param ignored Set to true when a list was read whole but is over c_maxWireBytes, and so returned empty.
   * @return The list; empty when ignored. The stream's status says whether it was truncated.
   */
  [[nodiscard]] static CircleList readFrom( QDataStream& stream, bool* ignored = nullptr );

  /** @brief Equal when the two hold the same circles by key, in the same order. */
  [[nodiscard]] bool operator==( const CircleList& other ) const noexcept;

private:
  QList<CircleName> m_names;
};

Q_DECLARE_METATYPE( CircleList )

#endif // MM_CIRCLELIST_H
