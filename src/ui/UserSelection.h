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

#ifndef MM_USERSELECTION_H
#define MM_USERSELECTION_H

#include "CoreTypes.h"

#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

class CoreClient;
class QAbstractItemModel;
class UserListModel;

/**
 * @class UserSelection
 * @brief The Users list's selection: who is ticked, and what an action on them does (UserSelectionAction).
 *
 * Started empty from the list's menu, or with one row from its own menu;
 * a tap ticks or unticks a row, Shift extends from the last one toggled,
 * Select all ticks the rows shown. **Ticks survive a filter or a search**:
 * hidden rows stay ticked and counted, as few hidden behaviours as possible.
 *
 * **Deliberately two worlds, the Blocked list and the others**: in the
 * Blocked list only the blocked are selectable and the one action is
 * Unblock; elsewhere a blocked person is never selectable. Crossing
 * between them ends the selection, so that no action ever meets a person
 * of the other world. A person who leaves the list, or whose block
 * changes, leaves the selection.
 */
class UserSelection : public QObject
{
  Q_OBJECT
  /** @brief Whether the list is selecting: the bar shows, even with nobody ticked yet. */
  Q_PROPERTY( bool active READ isActive NOTIFY activeChanged )
  /** @brief How many are ticked, hidden rows too. */
  Q_PROPERTY( int count READ count NOTIFY changed )
  /** @brief Bumped at each change of the ticks: what a row's binding to contains() reads. */
  Q_PROPERTY( int revision READ revision NOTIFY changed )
  /** @brief Whether the list shows the Blocked pill: who is selectable, and which action the bar offers. */
  Q_PROPERTY( bool blockedList READ isBlockedList WRITE setBlockedList NOTIFY blockedListChanged )

public:
  /**
   * @param users The people, whose facts decide each verdict and whose setContact() acts; must outlive this object.
   * @param shown The Users list's rows as shown, with a "userId" role: Select all and Shift's range; must outlive this object.
   * @param client The door to Core, for Unblock; must outlive this object.
   * @param parent Optional QObject parent.
   */
  UserSelection( UserListModel& users, QAbstractItemModel& shown, CoreClient& client, QObject* parent = nullptr );

  [[nodiscard]] bool isActive() const noexcept;
  [[nodiscard]] int count() const noexcept;
  [[nodiscard]] int revision() const noexcept;
  [[nodiscard]] bool isBlockedList() const noexcept;
  void setBlockedList( bool blocked_list );

  /** @brief Starts selecting: empty for ID_INVALID, else with user_id ticked when it is selectable. */
  Q_INVOKABLE void start( VNumber user_id = ID_INVALID );
  /** @brief Ends selecting, nobody ticked. */
  Q_INVOKABLE void end();

  [[nodiscard]] Q_INVOKABLE bool contains( VNumber user_id ) const;
  /** @brief Whether user_id may be ticked here: known, and blocked exactly when the list is the Blocked one. */
  [[nodiscard]] Q_INVOKABLE bool isSelectable( VNumber user_id ) const;

  /** @brief Ticks or unticks user_id, starting the selection if needed; user_id becomes Shift's anchor. */
  Q_INVOKABLE void toggle( VNumber user_id );
  /** @brief Shift: ticks every selectable row shown from the anchor to user_id; toggle() without an anchor shown. */
  Q_INVOKABLE void extendTo( VNumber user_id );
  /**
   * @brief A row clicked or tapped: the selection's when it runs, or with Ctrl (toggle()) or Shift (extendTo()) held.
   * @return Whether the click was the selection's; false: the row's own (its chat).
   *
   * **Deliberately the modifiers of the click itself**, read here: a row's
   * click carries none, and a handler of its own for Ctrl never sees the
   * press the list's flick takes first.
   */
  Q_INVOKABLE bool click( VNumber user_id );

  /** @brief Select all: ticks every selectable row shown now, starting the selection if needed. */
  Q_INVOKABLE void selectShown();

  /**
   * @brief Starts the selection with the rows shown whose name is one of names: the console's gui_show, for the screenshots.
   *
   * **Deliberately by the names the picture shows**, never by an id the
   * screenshot script cannot know.
   */
  Q_INVOKABLE void selectNamed( const QStringList& names );

  /** @brief How many of the ticked action applies to now (UserSelectionAction::verdictOf()). */
  [[nodiscard]] Q_INVOKABLE int applicableCount( int action ) const;
  /** @brief Why action's button is disabled with people ticked: none of them it applies to; empty otherwise. */
  [[nodiscard]] Q_INVOKABLE QString disabledReason( int action ) const;

  /**
   * @brief What action would do, as its confirmation says it.
   * @return `userIds` (whom it applies to, in the order ticked), `count`, `names` (theirs, cut short: shortNames())
   *   and `skipped` (one sentence per reason, naming whom).
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap plan( int action ) const;

  /**
   * @brief Does action for user_ids, those it still applies to now, then ends the selection.
   *
   * **Deliberately the ids the confirmation named**: whoever was ticked or
   * changed meanwhile is not acted on unseen.
   */
  Q_INVOKABLE void apply( int action, const QVariantList& user_ids );

  /**
   * @brief names as a confirmation shows them: three or fewer whole, in the language's list form; more cut short.
   *
   * "Luca, Laura and 4 others": the first two, then the count of the rest.
   */
  [[nodiscard]] Q_INVOKABLE static QString shortNames( const QStringList& names );

signals:
  void activeChanged();
  void changed();
  void blockedListChanged();

private:
  /** @brief Drops whoever left the list or is no longer selectable here. */
  void prune();

  /** @brief The id of the shown row row, ID_INVALID when none. */
  [[nodiscard]] VNumber shownIdAt( int row ) const;
  /** @brief The shown row of user_id, -1 when hidden. */
  [[nodiscard]] int shownRowOf( VNumber user_id ) const;

  /** @brief Adds user_id, unless ticked already; no notice. @return Whether it was added. */
  bool tick( VNumber user_id );
  void announce();

  UserListModel& m_users;
  QAbstractItemModel& m_shown;
  CoreClient& m_client;
  /** The ticked, in the order ticked: the confirmation's names follow it. */
  QList<VNumber> m_ids;
  VNumber m_anchor = ID_INVALID;
  int m_revision = 0;
  bool m_active = false;
  bool m_blockedList = false;
};

#endif // MM_USERSELECTION_H
