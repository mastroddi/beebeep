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

#ifndef MM_OFFICECONTROLLER_H
#define MM_OFFICECONTROLLER_H

#include "CoreTypes.h"

#include <QObject>
#include <QString>
#include <QVariantList>

class CoreClient;

/**
 * @class OfficeController
 * @brief QML-facing view of Settings > Office -- the master switch, the circles' pause, the administrator's lock -- the Users list's offer about it, and the "add everyone connected" act.
 *
 * Reads the state Core published last; every change is posted to Core and
 * comes back as officeChanged() after the state that holds it. The
 * network password's own switch and field stay AppController's
 * (updateNetworkPassword()): one place for the password.
 *
 * **Deliberately compared at every publication**: the offer's evidence
 * (computers heard, peers out of sight, nobody online) has no one signal,
 * so the published values are compared with the last ones told.
 */
class OfficeController : public QObject
{
  Q_OBJECT
  /** @brief The master switch as it reads: on while the administrator locks Office. */
  Q_PROPERTY( bool enabled READ isEnabled NOTIFY officeChanged )
  /** @brief True while the administrator's `[Office] Locked` holds Office on: the switches shown with the administrator's mark. */
  Q_PROPERTY( bool locked READ isLocked NOTIFY officeChanged )
  /** @brief The circles' own switch as stored: true while paused, the names kept. */
  Q_PROPERTY( bool circlesPaused READ areCirclesPaused NOTIFY officeChanged )
  /** @brief True when the circles' switch cannot change: Office locked, or the administrator sets the circles. */
  Q_PROPERTY( bool circlesPauseLocked READ isCirclesPauseLocked NOTIFY officeChanged )
  /** @brief True while the network password applies now: its own switch and the master, or this run's --network-password. */
  Q_PROPERTY( bool passwordApplies READ passwordApplies NOTIFY officeChanged )
  /** @brief The Users list's offer, by word: "" none, "off" turn Office off, "on" turn it on, "circles" use the circles again. */
  Q_PROPERTY( QString offer READ offer NOTIFY offerChanged )
  /** @brief How many peopleToAdd() lists now: the "add everyone connected" button is enabled with one or more. */
  Q_PROPERTY( int peopleToAddCount READ peopleToAddCount NOTIFY peopleToAddChanged )

public:
  explicit OfficeController( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] bool isEnabled() const noexcept;
  [[nodiscard]] bool isLocked() const noexcept;
  [[nodiscard]] bool areCirclesPaused() const noexcept;
  [[nodiscard]] bool isCirclesPauseLocked() const noexcept;
  [[nodiscard]] bool passwordApplies() const noexcept;
  [[nodiscard]] QString offer() const;
  [[nodiscard]] int peopleToAddCount() const;

  /** @brief Turns the master switch on or off; false, and nothing posted, while locked or when nothing changes. */
  Q_INVOKABLE bool setEnabled( bool enabled );

  /** @brief Pauses the circles or takes them up again; false, and nothing posted, while circlesPauseLocked or when nothing changes. */
  Q_INVOKABLE bool setCirclesPaused( bool paused );

  /** @brief Does what offer() offers: the master on or off, or the circles in use again; false when there is no offer. */
  Q_INVOKABLE bool acceptOffer();

  /**
   * @brief The people connected now, while the password applies, who are not contacts: each `{ userId, name }`, by name.
   *
   * **Connected, not merely known**: a person online on a link of ours,
   * which under the network password only its holders can open; a person
   * reached through a relay, or blocked, is not listed.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList peopleToAdd() const;

  /** @brief Makes each of user_ids a contact by hand, as the person's own button does; returns how many were asked. */
  Q_INVOKABLE int addAsContacts( const QVariantList& user_ids );

signals:
  void officeChanged();
  void offerChanged();
  void peopleToAddChanged();

private:
  /** @brief Compares the published values with the last told, and tells what changed. */
  void compareWithLastTold();

  CoreClient& m_coreClient;
  bool m_toldEnabled{ true };
  bool m_toldLocked{ false };
  bool m_toldCirclesPaused{ false };
  bool m_toldCirclesPauseLocked{ false };
  bool m_toldPasswordApplies{ false };
  QString m_toldOffer;
  int m_toldPeopleToAddCount{ 0 };
};

#endif // MM_OFFICECONTROLLER_H
