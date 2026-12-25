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
#ifndef MM_FIRSTKEYREVIEWCONTROLLER_H
#define MM_FIRSTKEYREVIEWCONTROLLER_H

#include "CoreTypes.h"
#include "FirstKeyToConfirm.h"

#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantList>

class CoreClient;

/**
 * @class FirstKeyReviewController
 * @brief The review of the 5.x colleagues who moved to the new BeeBEEP: one row each, their answers, "Confirm all".
 *
 * Each row is a first key waiting for the person (Core::firstKeysToConfirm()):
 * the colleague's name, when the key came, from where, and whether their
 * BeeBEEP 5.x is online right now from elsewhere (flagged). It answers one
 * row as the chat's bar does ("It's <name>", "Not <name>") and confirms
 * every row not flagged at once (Core::confirmAllFirstKeys()). The top bar
 * reads count and firstName.
 *
 * **Deliberately asked, not mirrored**: whether a 5.x client is online and
 * from where lives only in Core, so the rows are asked again at each
 * Core::firstKeysToConfirmChanged(), at a picture and when a name changes.
 */
class FirstKeyReviewController : public QObject
{
  Q_OBJECT
  /**
   * @brief The rows, oldest first: maps of userId, name, since (a date), fromHost, overBluetooth, legacyOnline, legacyOnlineFrom, flagged.
   */
  Q_PROPERTY( QVariantList keys READ keys NOTIFY keysChanged )
  /** @brief How many first keys wait. */
  Q_PROPERTY( int count READ count NOTIFY keysChanged )
  /** @brief The one colleague's name while exactly one key waits; empty otherwise. */
  Q_PROPERTY( QString firstName READ firstName NOTIFY keysChanged )
  /** @brief Whether every row is flagged: "Confirm all" would confirm nobody. */
  Q_PROPERTY( bool allFlagged READ allFlagged NOTIFY keysChanged )

public:
  /**
   * @brief Constructs the controller and asks for the rows at once.
   * @param client The interface's way to Core.
   * @param parent The QObject parent.
   */
  explicit FirstKeyReviewController( CoreClient& client, QObject* parent = nullptr );

  [[nodiscard]] QVariantList keys() const;
  [[nodiscard]] int count() const noexcept;
  [[nodiscard]] QString firstName() const;
  [[nodiscard]] bool allFlagged() const noexcept;

  /** @brief "It's <name>" for user_id's row: Core::confirmE2EKeyChange(). */
  Q_INVOKABLE void confirmKey( VNumber user_id );
  /** @brief "Not <name>" for user_id's row: Core::refuseE2EKeyChange(). */
  Q_INVOKABLE void refuseKey( VNumber user_id );
  /** @brief "Confirm all": every row not flagged confirmed (Core::confirmAllFirstKeys()); a flagged one stays. */
  Q_INVOKABLE void confirmAll();

signals:
  /** @brief The rows changed. */
  void keysChanged();

private:
  /** @brief Asks Core for the rows again; keysChanged() when they differ. */
  void refresh();
  /** @brief The name the interface shows for user_id. */
  [[nodiscard]] QString nameOf( VNumber user_id ) const;

  CoreClient& m_client;
  QList<FirstKeyToConfirm> m_keys;
  QStringList m_names; ///< The name shown for each of m_keys: the person answers about a name, so another one is a change of the row.
};

#endif // MM_FIRSTKEYREVIEWCONTROLLER_H
