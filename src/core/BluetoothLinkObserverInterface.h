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

#ifndef MM_BLUETOOTHLINKOBSERVERINTERFACE_H
#define MM_BLUETOOTHLINKOBSERVERINTERFACE_H

#include "BluetoothSearchProblem.h"

#include <QBluetoothUuid>
#include <QByteArray>
#include <QString>

class BluetoothLinkInterface;

/**
 * @class BluetoothLinkObserverInterface
 * @brief The events a Bluetooth backend (peripheral or central role) reports: the GATT links it establishes, and a search it could not run.
 *
 * One shared interface for both roles (see BluetoothPeripheralBackendInterface/
 * BluetoothCentralBackendInterface): once a link
 * exists, "a link appeared," "bytes arrived on it," and "it went away" are
 * exactly the same three facts regardless of which side dialed out --
 * only the *actions* available to establish a link differ between the two
 * roles, not what gets reported once one exists. Whoever implements this
 * (BluetoothAdvertiser or BluetoothDiscoverer, phases 4b/4c) is expected
 * to create a BluetoothConnection for a newly established link and feed
 * received chunks into its own feedIncomingChunk().
 *
 * A link is identified by reference for the lifetime of the callback --
 * stable enough to key a map from link to the BluetoothConnection that
 * owns it, but never assumed to remain valid after onLinkClosed() returns.
 */
class BluetoothLinkObserverInterface
{
public:
  virtual ~BluetoothLinkObserverInterface() = default;

  /**
   * @brief Reports that a new GATT link is ready to exchange bytes.
   * @param link The newly established link, usable immediately (e.g. as the BluetoothLinkInterface a BluetoothConnection is constructed with).
   */
  virtual void onLinkEstablished( BluetoothLinkInterface& link ) = 0;

  /**
   * @brief Reports that a chunk of raw bytes arrived on an already-established link.
   * @param link Which link the chunk arrived on.
   * @param chunk Raw bytes exactly as they arrived off the GATT link.
   */
  virtual void onChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk ) = 0;

  /**
   * @brief Reports that a previously established link is gone.
   * @param link The link that closed; must not be used again after this call.
   */
  virtual void onLinkClosed( BluetoothLinkInterface& link ) = 0;

  /**
   * @brief Reports that the backend's half of the search is off the air, and why -- at once or later.
   *
   * **Deliberately here, beside the links**: most causes come late (a scan
   * that started reports a powered-off adapter a moment after), when no
   * call is left to return them; the observer is what is still listening.
   * Only for the search: an error about one dialed peer is not reported.
   * @param problem Why; never BluetoothSearchProblem::None.
   */
  virtual void onSearchProblem( BluetoothSearchProblem problem ) = 0;

  // **Deliberately default bodies below**: what a backend adds beside the
  // Message link; an observer that has no use for one ignores it.

  /** @brief A write of the mesh characteristics arrived on link: one chunk for BluetoothMeshFraming::feed(). */
  virtual void onMeshChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk ) { Q_UNUSED( link ); Q_UNUSED( chunk ); }

  /**
   * @brief The mesh notify characteristic's subscription on link is confirmed: its Client Characteristic Configuration written, by this central (BluetoothLinkInterface::subscribeMesh()) or by the peer's.
   *
   * A link whose peer has no mesh pair never reports it, nor a link whose central never asked.
   */
  virtual void onMeshSubscribed( BluetoothLinkInterface& link ) { Q_UNUSED( link ); }

  /**
   * @brief On an accepted link: its central subscribed to the Message notify characteristic, so a notification written now reaches it.
   *
   * Only where the peripheral stack says so (Android, Apple): Qt's BlueZ
   * D-Bus peripheral never does, and there the mesh pair's subscription,
   * which our central asks after the Message pair's, stands for it.
   */
  virtual void onMessageSubscribed( BluetoothLinkInterface& link ) { Q_UNUSED( link ); }

  /**
   * @brief A write on link was lost after it was handed to the stack (BluetoothGattWriter::watchWriteErrors()): a chunk of one of its streams is missing.
   * @param link The link the write was lost on.
   * @param characteristic The characteristic it was written into, when known (BluetoothGattWriteQueue); null otherwise.
   */
  virtual void onWriteLost( BluetoothLinkInterface& link, const QBluetoothUuid& characteristic ) { Q_UNUSED( link ); Q_UNUSED( characteristic ); }

  /** @brief BluetoothLinkInterface::takesFrames() is true again on link: what waited for it may go. */
  virtual void onLinkTakesFrames( BluetoothLinkInterface& link ) { Q_UNUSED( link ); }

  /**
   * @brief The ATT MTU of link was negotiated after the link was reported: BluetoothLinkInterface::mtu() reads the new value from now on.
   *
   * **Deliberately its own event**: the exchange often ends after
   * onLinkEstablished() (Android asks for it once connected), and a link
   * sized only then would keep the default 20-byte writes for its life.
   */
  virtual void onLinkMtuChanged( BluetoothLinkInterface& link ) { Q_UNUSED( link ); }

  /** @brief The presence read by BluetoothLinkInterface::readPresence() arrived; empty when the read failed. */
  virtual void onPresenceRead( BluetoothLinkInterface& link, const QByteArray& value ) { Q_UNUSED( link ); Q_UNUSED( value ); }

  /**
   * @brief The scan heard a device advertising the BeeBEEP service, with a signal.
   * @param device_key The device's address, or the identifier iOS and macOS give in its place.
   * @param beacon_id Its scan response's beacon id (BluetoothBeaconId); empty when it carries none (an iPhone, a build before it).
   * @param rssi The signal, dBm.
   */
  virtual void onBeaconHeard( const QString& device_key, const QByteArray& beacon_id, int rssi ) { Q_UNUSED( device_key ); Q_UNUSED( beacon_id ); Q_UNUSED( rssi ); }

  /**
   * @brief While a search dials on sight, asked right after onBeaconHeard(): whether this device is dialed now.
   *
   * False when the observer reads its presence first (it dials the read
   * itself, and the read's link carries the connection), or when it
   * refused this search already. The default dials every device heard.
   */
  [[nodiscard]] virtual bool dialsOnSight( const QString& device_key, const QByteArray& beacon_id ) { Q_UNUSED( device_key ); Q_UNUSED( beacon_id ); return true; }

  /** @brief A dial never became a link: refused, unanswered, or the peer lacks the BeeBEEP service. device_key as BluetoothCentralBackendInterface::dial() was given it. */
  virtual void onDialFailed( const QString& device_key ) { Q_UNUSED( device_key ); }

  /**
   * @brief A dial reached the device and found no BeeBEEP service there, on a stack that may have dialed it over classic Bluetooth: BlueZ alone.
   *
   * BlueZ picks the transport itself, and a Mac it knows answers on classic
   * Bluetooth, where nobody serves BeeBEEP; the device's own dial, over Low
   * Energy, works. Other backends report onDialFailed().
   */
  virtual void onDialFoundNoService( const QString& device_key ) { onDialFailed( device_key ); }

  /**
   * @brief Whether device_key holds a link of its own to this side that carries something: a backend whose disconnect ends the device's every link asks it before letting a failed dial go.
   */
  [[nodiscard]] virtual bool isCarriedByItsOwnLink( const QString& device_key ) const { Q_UNUSED( device_key ); return false; }
};

#endif // MM_BLUETOOTHLINKOBSERVERINTERFACE_H
