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
#ifndef MM_ADDEDADDRESSESCONTROLLER_H
#define MM_ADDEDADDRESSESCONTROLLER_H

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class CoreClient;

/**
 * @class AddedAddressesController
 * @brief The "Add users" page's list of added addresses, and the adding of a network; a computer is ManualConnectController's.
 *
 * **Asked of Core while the page is open, never published**: who answers
 * at each address changes with every link, and nothing else in the
 * interface shows it. What may change it asks again, once for a burst.
 *
 * **Codes, not texts**: the page owns its words.
 */
class AddedAddressesController : public QObject
{
  Q_OBJECT
  /** @brief True while the page is open: only then is the list kept up to date. */
  Q_PROPERTY( bool active READ isActive WRITE setActive NOTIFY activeChanged )
  /**
   * @brief The rows in order: the added ones, the hosts file's, the administrator's.
   *
   * Each a map: `line` (what remove() takes), `title` (the address as
   * written), `network` (a network, not a computer), `origin` and `state`
   * (AddedAddressRow's words), `userName` (with "online" and "notOnline"),
   * `onlineUsers` (with "network").
   */
  Q_PROPERTY( QVariantList rows READ rows NOTIFY changed )
  /** @brief False where the administrator lets no network be added: the page then has no Network tab. */
  Q_PROPERTY( bool networksAllowed READ areNetworksAllowed NOTIFY changed )

public:
  /**
   * @param client Must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit AddedAddressesController( CoreClient& client, QObject* parent = nullptr );

  [[nodiscard]] inline bool isActive() const noexcept { return m_active; }
  void setActive( bool active );
  [[nodiscard]] inline const QVariantList& rows() const noexcept { return m_rows; }
  [[nodiscard]] inline bool areNetworksAllowed() const noexcept { return m_networksAllowed; }

  /** @brief Whether text can only mean a network (AddressFieldReader::isOnlyNetwork()): the page then moves to its tab. */
  [[nodiscard]] Q_INVOKABLE bool isOnlyNetwork( const QString& text ) const;

  /**
   * @brief Where adding text as a network would look, and for how long.
   * @return `first` and `last` address and about how many `seconds` the banner will say; empty when text is no network that can be added.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap networkReach( const QString& text ) const;

  /** @brief Adds text as a network and searches it: networkAdded() or networkRefused() follows. */
  Q_INVOKABLE void addNetwork( const QString& text );

  /** @brief Takes a row off the list. @param line The row's `line`. */
  Q_INVOKABLE void remove( const QString& line );

signals:
  void activeChanged();
  void changed();
  void networkAdded();
  /** @brief Not added: AddressFieldReader::refusalName(); or "networkNotStarted": added, and tried by the start. */
  void networkRefused( const QString& refusal );

private:
  /** @brief Asks Core for the list, soon: a burst of changes asks once. */
  void refreshSoon();
  void refresh();

  CoreClient& m_client;
  QTimer m_refreshTimer;
  QVariantList m_rows;
  bool m_networksAllowed{ true };
  bool m_active{ false };
};

#endif // MM_ADDEDADDRESSESCONTROLLER_H
