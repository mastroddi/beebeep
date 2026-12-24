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

#ifndef MM_BLUETOOTHLINKINTERFACE_H
#define MM_BLUETOOTHLINKINTERFACE_H

#include "BluetoothDefaults.h"

#include <QByteArray>
#include <QString>

/**
 * @class BluetoothLinkInterface
 * @brief What BluetoothConnectionSocket and BluetoothManager need from whatever owns the real GATT link: write one chunk, close the link.
 *
 * Deliberately dependency-injected rather than a pure virtual on
 * BluetoothConnectionSocket itself: BluetoothAdvertiser (peripheral role)
 * and BluetoothDiscoverer (central role) each own the real GATT plumbing
 * for potentially many simultaneous links, so they -- not
 * BluetoothConnectionSocket -- must be the ones deciding how a chunk
 * actually reaches the wire (a characteristic notify on the peripheral
 * side, a characteristic write on the central side). A pure virtual would
 * force BluetoothConnectionSocket to be subclassed per role instead,
 * which would break BluetoothConnection's own goal of mirroring
 * Connection exactly as a single concrete class.
 *
 * The reverse direction (bytes arriving) has no interface: whoever owns
 * the real link simply calls BluetoothConnectionSocket::feedIncomingChunk()
 * directly once real GATT bytes are available -- no seam is needed there,
 * since the caller always already knows exactly which
 * BluetoothConnectionSocket a given link's incoming bytes belong to.
 *
 * See BluetoothPeripheralBackendInterface/BluetoothCentralBackendInterface for the
 * (larger) backend interfaces that own instances of this -- kept
 * intentionally separate and minimal here since BluetoothConnectionSocket
 * needs nothing more than this single operation to be fully testable
 * without any real Bluetooth hardware.
 *
 * Beside the `Message` pair, a link may carry the mesh pair
 * (writeMeshChunk(), subscribeMesh(), the observer's onMeshChunkReceived())
 * and, toward a peripheral, a read of its presence (readPresence()).
 * **Deliberately default bodies for those four, for mtu() and deviceKey()**: a link with
 * only the `Message` pair -- a test's loopback --
 * has nothing more to offer, and says so by refusing.
 */
class BluetoothLinkInterface
{
public:
  virtual ~BluetoothLinkInterface() = default;

  /**
   * @brief Writes one already-chunked block of bytes to the real GATT link.
   *
   * **Must never deliver to the peer synchronously within this call.** A
   * real GATT write (QLowEnergyService::writeCharacteristic()) is
   * inherently asynchronous -- the peer only ever observes it on a later
   * event loop turn, on its own process. An implementation (including a
   * test fake) that calls the peer's own feedIncomingChunk() synchronously
   * from inside writeChunk() would let BluetoothConnectionSocket's Hello
   * handshake reenter itself before its own m_isHelloSent/m_isHandshakeCompleted
   * flags are updated, corrupting the handshake -- always defer (e.g.
   * Qt::QueuedConnection) even in a fake used purely for testing.
   *
   * @param chunk Bytes to write; already sized to fit within whatever MTU this link negotiated.
   * @return True if the chunk was handed off successfully.
   */
  virtual bool writeChunk( const QByteArray& chunk ) = 0;

  /**
   * @brief Drops the real GATT link once what was already written had a chance to go out -- BluetoothManager calls it when it removes a connection.
   *
   * **Asynchronous, like writeChunk()**: the backend drops the link after
   * BluetoothDefaults::c_linkCloseDelayMs, so a Bye written just before
   * reaches the peer, and reports it through
   * BluetoothLinkObserverInterface::onLinkClosed() as any link loss. The
   * link object stays valid until then; calling close() twice, or on a link
   * the peer already dropped, is harmless.
   */
  virtual void close() = 0;

  /** @brief The link's negotiated ATT MTU; the default 23 where it is unknown (BluetoothDefaults::chunkSizeForMtu() reads -1 as that too). */
  [[nodiscard]] virtual int mtu() const { return BluetoothDefaults::c_defaultAttMtu; }

  /**
   * @brief Writes one write's worth of a mesh frame (BluetoothMeshFraming::chunks()) on the mesh characteristics.
   *
   * Asynchronous, as writeChunk(): never delivered to the peer within the call.
   * @return False when the link has no mesh characteristics.
   */
  virtual bool writeMeshChunk( const QByteArray& chunk ) { Q_UNUSED( chunk ); return false; }

  /**
   * @brief Subscribes this central to the peer's mesh notify characteristic; both sides learn it through BluetoothLinkObserverInterface::onMeshSubscribed().
   *
   * **Deliberately asked, never done at discovery**: the peripheral takes
   * the subscription for "this link is kept for the mesh", and pushes its
   * store on it. A link dialed to read a presence and hang up never asks.
   * @return False when there is nothing to subscribe: a link this side did not dial, or a peer with no mesh pair.
   */
  virtual bool subscribeMesh() { return false; }

  /**
   * @brief Reads the peer's presence characteristic; the value arrives later through BluetoothLinkObserverInterface::onPresenceRead().
   * @return False when there is nothing to read: a link this side did not dial, or a peer with no presence characteristic.
   */
  virtual bool readPresence() { return false; }

  /**
   * @brief The device at the other end: on a link this side dialed, the key BluetoothLinkObserverInterface::onBeaconHeard() gave it; on one it accepted, the central's address, when the platform names it.
   *
   * Empty when unknown: a peripheral on a platform that names no address
   * (iOS, macOS). **The two are one key only where a device keeps one
   * address**: a public address, as a PC's; a phone dialing with a
   * private address that rotates names another one than the one it is
   * heard at.
   */
  [[nodiscard]] virtual QString deviceKey() const { return QString(); }

  /**
   * @brief Whether a frame written now goes out soon; BluetoothLinkObserverInterface::onLinkTakesFrames() says when it is so again.
   *
   * False only on a link that lets its writes out by the clock
   * (BluetoothNotifyPacer). **A frame written all the same is kept, never
   * refused**: it is the writer that waits, so what matters more can still
   * go first.
   */
  [[nodiscard]] virtual bool takesFrames() const { return true; }

  /** @brief The peer closed saying it missed some of our chunks: a link that paces its writes slows down. */
  virtual void notePeerMissedChunks() {}

  /** @brief On an accepted link: another central is at its other end, and the platform never said the first one went. What this link learnt of the first (its MTU, its address) is forgotten. */
  virtual void centralReplaced() {}
};

#endif // MM_BLUETOOTHLINKINTERFACE_H
