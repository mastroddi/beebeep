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

#ifndef MM_SMARTTOPBARS_H
#define MM_SMARTTOPBARS_H

#include <QObject>
#include <QStringList>

/**
 * @class SmartTopBars
 * @brief Decides which of the bars on top of the window show: every live bar, the most serious state, the first notice.
 *
 * The Shell states facts -- each bar says whether it is wanted
 * (setWanted(), its own condition) -- and reads the answer (shownBars). Three
 * kinds, in one fixed table, each kind in its order:
 *
 * - **Live** (a share, a call, a mini app, a ring): every one wanted is
 *   shown. What is shared or heard is never hidden.
 * - **States** (they last while their condition holds): only the most
 *   serious one wanted is shown, and moreStates says how many more are in
 *   force, behind a "+N" chip; toggleStates() unfolds them all in order
 *   and folds them again. The last one beside the first leaving folds them.
 * - **Notices** (said once, closed by the person): only the first one
 *   wanted is shown; closed, the next one comes.
 *
 * Every state and notice can be closed (close(), the bar's cross): it
 * leaves shownBars and the "+N" count, the next one comes in its place,
 * until its condition ends or the process does. A live bar cannot: it is
 * a control, not a message.
 *
 * roomForTip is true only while nothing at all is shown: the tip of the
 * day is the least important thing on the screen and waits for an empty
 * top. A state that comes while another one is shown lands folded, out of
 * sight: stateFolded() tells the Shell, which says it once by its own
 * words, so a screen reader's user learns what a sighted one sees in the
 * number growing.
 *
 * **Deliberately a closed bar comes back when its condition comes back**:
 * setWanted( bar, false ) forgets the close, so a condition that ended and
 * holds again is a new occurrence and is said again -- a lost connection
 * closed this morning is news when it is lost again this afternoon. A bar
 * whose wish flickers for another reason than its condition (hidden under
 * a screen that says the same) keeps its own close instead, in the object
 * that owns its condition.
 *
 * **Deliberately one fixed table, by rank**: a state never hides behind a
 * less serious one, and the order is the proof -- a bar is added only with
 * its place in the table, and setWanted() refuses an id it does not know.
 */
class SmartTopBars : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QStringList shownBars READ shownBars NOTIFY changed )
  Q_PROPERTY( QString shownState READ shownState NOTIFY changed )
  Q_PROPERTY( int moreStates READ moreStates NOTIFY changed )
  Q_PROPERTY( bool statesUnfolded READ statesUnfolded NOTIFY changed )
  Q_PROPERTY( bool roomForTip READ roomForTip NOTIFY changed )

public:
  enum class Kind
  {
    Live,
    State,
    Notice
  };

  explicit SmartTopBars( QObject* parent = nullptr );

  /** @brief Every bar of the table, by its object name: the live bars, the states and the notices, each kind in its order. */
  [[nodiscard]] static QStringList knownBars();
  /** @brief The bars of one kind, in their order: for the states and the notices, the most serious or the first first. */
  [[nodiscard]] static QStringList barsOf( Kind kind );

  /**
   * @brief Whether bar's own condition holds. False for a bar the table does not know: refused, with a warning.
   * @param bar The bar's object name, as knownBars() lists it.
   * @param wanted True while the bar's condition holds, false once it no longer does.
   */
  Q_INVOKABLE bool setWanted( const QString& bar, bool wanted );
  /** @brief True while bar's own condition holds, shown or not. */
  [[nodiscard]] Q_INVOKABLE bool isWanted( const QString& bar ) const;

  /**
   * @brief The person closed bar: not shown nor counted until its condition ends, or until the next start. False for a live bar or one the table does not know: refused, with a warning.
   * @param bar A state's or a notice's object name; closing one not wanted, or closed already, does nothing.
   */
  Q_INVOKABLE bool close( const QString& bar );
  /** @brief True while bar is wanted and closed by the person. */
  [[nodiscard]] Q_INVOKABLE bool isClosed( const QString& bar ) const;

  /** @brief The bars to show now, in the table's order. */
  [[nodiscard]] QStringList shownBars() const;
  /** @brief The most serious state in force, the one the "+N" chip stands beside; empty with none. */
  [[nodiscard]] QString shownState() const;
  /** @brief The states in force beside the one shown folded: the chip's N; 0 with one state or none. */
  [[nodiscard]] int moreStates() const noexcept;
  /** @brief Every state in force is shown, not only the most serious. */
  [[nodiscard]] bool statesUnfolded() const noexcept { return m_statesUnfolded; }
  /** @brief Unfolds the states behind the chip, or folds them again; nothing with one state or none. */
  Q_INVOKABLE void toggleStates();
  /** @brief Nothing at all is shown on top: the tip may come. */
  [[nodiscard]] bool roomForTip() const;

signals:
  /** @brief shownBars, moreStates, statesUnfolded or roomForTip may have changed. */
  void changed();
  /** @brief bar's state came in force behind another, folded: to be said once by its own words. */
  void stateFolded( const QString& bar );

private:
  /** @brief The bars of kind wanted and not closed, in the table's order. */
  [[nodiscard]] QStringList openOf( Kind kind ) const;

  QStringList m_wanted;
  QStringList m_closed; /**< Wanted bars the person closed; a bar leaves it when it is no longer wanted. */
  bool m_statesUnfolded = false;
};

#endif // MM_SMARTTOPBARS_H
