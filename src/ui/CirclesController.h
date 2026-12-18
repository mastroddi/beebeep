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

#ifndef MM_CIRCLESCONTROLLER_H
#define MM_CIRCLESCONTROLLER_H

#include "CircleRefusal.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class CoreClient;

/**
 * @class CirclesController
 * @brief Settings > Privacy's "Circles" card and its "Add a circle" page: the local circles, their lock, the circles heard on this network, and why a name would be refused.
 *
 * A circle is a name, and people who share one see each other; with no
 * circles an installation sees the others that have none. The list is
 * Core's (Core::circles(), Core::setCircles()); this class only says it
 * in the interface's words.
 *
 * **The wrong value cannot be confirmed**: refusalOf() gives the reason a
 * typed name would be refused as it is typed, in the person's language,
 * and canAdd() is what enables the button. **No list of the others'
 * circles to pick from**: a peer tells us only which of ours it shares.
 *
 * **Locked by the administrator**: when the rc sets the list, locked is
 * true, add() and remove() do nothing and the card shows the list with
 * no way to change it.
 */
class CirclesController : public QObject
{
  Q_OBJECT
  /** @brief The local circles as their owner wrote them, in the order added. */
  Q_PROPERTY( QStringList circles READ circles NOTIFY circlesChanged )
  /** @brief How many of circles are announced and decide sight: the first ones, at most CircleList::c_maxCount; the rest are only kept. */
  Q_PROPERTY( int announcedCount READ announcedCount NOTIFY circlesChanged )
  /** @brief True when the administrator's rc sets the list: shown, not editable. */
  Q_PROPERTY( bool locked READ isLocked NOTIFY circlesChanged )

public:
  /**
   * @brief Follows the published circles.
   * @param core_client Must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit CirclesController( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] QStringList circles() const;
  [[nodiscard]] int announcedCount() const;
  [[nodiscard]] bool isLocked() const noexcept;

  /** @brief Why text cannot be added, in the person's language, to show under the field as it is typed; empty when it can, and for a field still blank. */
  [[nodiscard]] Q_INVOKABLE QString refusalOf( const QString& text ) const;

  /** @brief True when add( text ) would add it: what enables the button. */
  [[nodiscard]] Q_INVOKABLE bool canAdd( const QString& text ) const;

  /**
   * @brief Adds text as the last circle; nothing when locked or refused.
   *
   * Judged on the published circles with CircleList's own rule, then
   * asked of Core, which judges again and logs a refusal.
   * @return True when asked.
   */
  Q_INVOKABLE bool add( const QString& text );

  /**
   * @brief Removes the circle named text (compared by key); nothing when locked.
   * @return True when asked.
   */
  Q_INVOKABLE bool remove( const QString& text );

signals:
  void circlesChanged();

private:
  /** @brief Why text would be refused by the list as it is now: the lock first, then CircleList::check(). */
  [[nodiscard]] CircleRefusal refusalReason( const QString& text ) const;
  /** @brief The interface's own sentence for refusal; text names the refused character. */
  [[nodiscard]] static QString sentenceFor( CircleRefusal refusal, const QString& text );

  CoreClient& m_coreClient;
};

#endif // MM_CIRCLESCONTROLLER_H
