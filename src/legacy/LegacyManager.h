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

#ifndef MM_LEGACYMANAGER_H
#define MM_LEGACYMANAGER_H

#include "CoreTypes.h"
#include "KnownAddress.h"
#include "FileTransferRecord.h"
#include "FileTransferState.h"
#include "LegacyConnectionSocketConfig.h"
#include "LegacyDirectory.h"
#include "LegacyFileTransferServer.h"
#include "KnownAddressRetention.h"
#include "Message.h"
#include "NetworkAddress.h"

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QUuid>

class LegacyConnection;

/**
 * @class LegacyManager
 * @brief Owns every live connection to an old BeeBEEP 5.x peer and presents them to NetworkManager the way its native connections are presented to Core.
 *
 * A child of NetworkManager on the network thread, so it shares the TCP
 * listener, the discovery socket and the blocked-address list, which stay
 * NetworkManager's: this class never listens, never reads a datagram and
 * never checks a block itself. NetworkManager hands it inbound descriptors
 * LegacyInboundSniffer judged legacy (adoptInbound()) and addresses announced
 * by an old `BEE-BEEP` datagram (connectTo()), and forwards its signals as
 * its own.
 *
 * **peerConnected() carries an empty NetworkAddress, on purpose**: Core
 * already treats a peer with no dialable address as one it must not
 * gossip to others (they would dial it natively and fail) nor persist as
 * a known native address, which is exactly right for a legacy peer, with
 * no legacy-specific code in Core for it.
 *
 * Duplicate connections to the same legacy peer keep the one that became
 * ready first; the later one is closed silently, since the old protocol
 * has no way to tell the peer why. *
 * Owns the LegacyDirectory every connection shares, and so `beelegacy.db`:
 * openDirectory() runs on the network thread, the one QSqlDatabase
 * connection must be used from, and stop() closes it there.
 */
class LegacyManager : public QObject
{
  Q_OBJECT
public:
  /**
   * @param config Template for every connection: local HELLO, network password, timing. listenerPort is overridden by setListenPort().
   * @param default_group_uuid BEEP's group uuid (the native default chat).
   * @param parent The QObject owner; the manager is deleted with it.
   */
  LegacyManager( const LegacyConnectionSocketConfig& config, const QUuid& default_group_uuid, QObject* parent = nullptr );
  ~LegacyManager() override;

  /** @brief The TCP port this host listens on, announced in every later HELLO. */
  void setListenPort( quint16 listen_port ) noexcept;

  /**
   * @brief Where openDirectory() finds `beelegacy.db`; called before the manager moves to its thread.
   * @param database_path Path to the file (":memory:" for tests); empty keeps the directory in memory only.
   * @param database_password The password beebeep.db was opened with.
   */
  void setDirectoryDatabase( const QString& database_path, const QByteArray& database_password );

  /**
   * @brief The rules the remembered addresses are judged by when the directory opens (LegacyDirectory::setAddressRetention()); called before the manager moves to its thread.
   */
  void setAddressRetention( const KnownAddressRetention& retention, const QDateTime& now );

  /** @brief Another download folder chosen: downloads not started yet go there (LegacyFileTransferServer::setDownloadFolderPath()). */
  void setFileTransferDownloadFolder( const QString& download_folder_path );

  /**
   * @brief Creates and starts the file transfer engine: the old file port's listener, its records from the directory's database when open.
   *
   * Called by NetworkManager::start() right after openDirectory(); every
   * connection created from then on hands attachments to the engine.
   */
  void startFileTransfer();

  /**
   * @brief NetworkManager::departPresence()'s share: the old file port closes and its transfers stop, until returnPresence().
   *
   * **Deliberately dark too**: the suspend's Bye tells every peer this
   * installation is gone, and a system asleep may still wake in the dark
   * with the network up; the file port would then serve a 5.x peer asking
   * for a file it was offered. The running transfers go without a report,
   * as at stop(): Core pauses their rows when the peers go. The records
   * stay, so the return listens again on the port the offers name.
   */
  void departPresence();

  /** @brief Undoes departPresence(): the old file port listens again, by LegacyFileTransferServer::start()'s order of ports. */
  void returnPresence();

  /** @return The file transfer engine, or null before startFileTransfer(). */
  [[nodiscard]] inline LegacyFileTransferServer* fileTransferServer() const noexcept { return mp_fileTransferServer; }

  /**
   * @brief Opens the directory's database on the calling thread, which must be the one this manager lives on, then emits savedOldGenerationPeersLoaded() and savedAddressesLoaded().
   *
   * Without a path, or when the database cannot be opened, the directory
   * runs in memory only and nothing saved is announced.
   */
  void openDirectory();

  /**
   * @brief Copies `beelegacy.db` to target_path for a backup (LegacyDatabase::snapshotInto()), on the calling thread, which must be the one this manager lives on.
   *
   * Consistent by itself: the copy is one read of the one connection, and
   * nothing else writes the file.
   * @param target_path A file that does not exist yet.
   * @return True when the copy is whole; false when the directory runs in memory only (no file to copy) or the copy failed.
   */
  [[nodiscard]] bool snapshotDirectoryInto( const QString& target_path );

  /**
   * @brief Closes every connection to peer_uuid, chat and file transfer, and forgets its offers: that identity proved itself natively.
   *
   * No peerDisconnected(): the caller knows whether the user is still
   * reachable another way. @return The user ids whose ready chat connection was closed.
   */
  QList<VNumber> closeEverythingWith( const QUuid& peer_uuid );

  /** @brief Tells the directory that peer_uuid proved a native identity now, so it is a new-generation user (LegacyDirectory::noteNativePeer()). */
  void noteNativePeer( const QUuid& peer_uuid );

  /** @brief LegacyDirectory::partInstallation(): peer_uuid is a native peer's alone. */
  void partInstallation( const QUuid& peer_uuid );

  /** @brief Tells the directory the OS account a native peer announced as the source of its uuid (LegacyDirectory::noteNativeAccount()). */
  void noteNativeAccount( const QUuid& peer_uuid, const QString& account_name, const QString& domain_name );

  /** @brief Tells the directory the hash of this person's own 5.x installation, which alone is ourselves (LegacyDirectory::setLocalUser()); empty when not known. **Before the thread starts.** */
  void setOwnInstallation( const QString& user_hash );

  /** @brief LegacyDirectory::setSavedUserNames(), read by openDirectory(). **Before the thread starts.** */
  void setSavedUserNames( const QHash<QUuid, QString>& names );

  /** @brief LegacyDirectory::noteUserName(): the name a user goes by now. */
  void noteUserName( const QUuid& user_uuid, const QString& name );

  /** @brief Forgets network_address as a legacy address, once it answered natively. */
  void forgetAddress( const NetworkAddress& network_address );

  /** @brief Learns that a BeeBEEP 5.x installation is on this machine: found at start, or imported (isOldGenerationHere()). */
  inline void noteInstallationHere() noexcept { m_installationHere = true; }

  /**
   * @brief Checks whether BeeBEEP 5.x is a fact here: an old installation on this machine (noteInstallationHere()), or a 5.x peer ever met (LegacyDirectory::hasMetOldGeneration()).
   *
   * The one judge of whether a search's unicast Announces carry the old
   * `BEE-BEEP` datagram too. Read live: a HELLO of this run counts at once.
   */
  [[nodiscard]] inline bool isOldGenerationHere() const { return m_installationHere || m_directory.hasMetOldGeneration(); }

  /** @return The directory every connection of this manager shares. */
  [[nodiscard]] inline LegacyDirectory& directory() noexcept { return m_directory; }

  /** @brief Adopts an inbound descriptor already judged legacy; the returned connection is this manager's. */
  LegacyConnection* adoptInbound( qintptr socket_descriptor );

  /**
   * @brief Dials a legacy peer, unless a connection to network_address is already open or opening.
   * @param network_address The peer's chat address (host and TCP port).
   * @param last_declared The circles the peer at that address last declared, as Core saved them; empty when unknown.
   */
  void connectTo( const NetworkAddress& network_address, const CircleList& last_declared = CircleList() );

  /**
   * @brief Our circles changed: every later HELLO carries them, and every peer met whose workgroups they no longer accept is closed.
   *
   * **Our half only, as at a HELLO**: a peer that would no longer accept
   * us keeps its link -- the old client judges only at a HELLO, and the
   * reconnection 5.x made on every change is not repeated. Nothing is done
   * when the circles are the ones already in use.
   */
  void setLocalCircles( const CircleList& circles );

  /** @return True if a connection to network_address is open or opening. */
  [[nodiscard]] bool hasConnectionTo( const NetworkAddress& network_address ) const;

  /** @brief Closes and forgets connection, emitting nothing. */
  void removeConnection( LegacyConnection* connection );

  /** @return False unless a ready connection to user_id exists and took the message. */
  bool sendMessage( VNumber user_id, const Message& message );

  void disconnectPeer( VNumber user_id );
  void disconnectAllPeers();

  /** @brief Closes everything without emitting peerDisconnected(), as NetworkManager::stop() does, and closes the directory's database. */
  void stop();

  void onTickEvent();

  [[nodiscard]] inline int connectionCount() const noexcept { return static_cast<int>( m_connections.size() ); }

  /**
   * @brief 5.x connections with host (dialed or accepted) whose handshake or identity is not done, and requests on the
   *        file port from host not taken yet: what the per-host handshake cap counts.
   * @param host A normalized address (NetworkAddress::normalizedHostAddress()).
   */
  [[nodiscard]] qsizetype notReadyFrom( const QHostAddress& host ) const;
  /** @brief Accepted 5.x connections not ready, and requests on the file port not taken yet, from every host together. */
  [[nodiscard]] qsizetype notReadyInboundCount() const;

  /** @brief The file port's door (LegacyFileTransferServer::setAdmission()), kept for a server made later. */
  void setFileTransferAdmission( LegacyFileTransferServer::Admission admission );

public slots:
  /** @brief Core's answer to identityResolutionRequested(): ID_INVALID refuses the connection. */
  void resolveIdentity( LegacyConnection* connection, VNumber user_id );

signals:
  void identityResolutionRequested( const QUuid& peer_uuid, LegacyConnection* connection, const NetworkAddress& peer_address );
  void newMessage( VNumber user_id, const Message& message );
  void peerConnected( VNumber user_id, const NetworkAddress& network_address, bool was_outbound_dial );
  void peerDisconnected( VNumber user_id );

  /**
   * @brief Emitted right before peerConnected() with the peer's real, dialable legacy address, which peerConnected() leaves empty.
   *
   * The address is also saved in the directory by then, to be dialed again
   * at the next start. sends_receipts is false for a 5.x below the
   * delivery receipt (LegacyCodec::c_receivedProtocolVersion), which never
   * acknowledges a message.
   */
  void peerAddressConfirmed( VNumber user_id, const NetworkAddress& network_address, bool sends_receipts );

  /**
   * @brief The users last met as old-generation peers in earlier runs (LegacyDirectory::oldGenerationPeerUuids()), emitted once by openDirectory() when there are any, before savedAddressesLoaded().
   *
   * Meant for Core, which knows them as 5.x peers while they are offline --
   * a fact of the user, unlike an address, which only says where to dial.
   */
  void savedOldGenerationPeersLoaded( const QList<QUuid>& user_uuids );

  /** @brief LegacyDirectory::setSharedAccountsListener(): the account uuids that name more than one 5.x person. */
  void sharedAccountsKnown( const QList<QUuid>& account_uuids );

  /**
   * @brief The users no 5.x installation can be named for (LegacyDirectory::leftToNobody()), emitted by openDirectory() the one time an earlier version's file is read, when there are any.
   *
   * Meant for Core: what still waits for them is not sent to anybody.
   */
  void savedUsersLeftToNobody( const QList<QUuid>& user_uuids );

  /** @brief native_uuid, met natively for the first time, is derived from the 5.x installation legacy_uuid's row is bound to: the same person, upgraded. */
  void upgradedInstallationMet( const QUuid& native_uuid, const QUuid& legacy_uuid );

  /**
   * @brief The addresses saved in earlier runs, emitted once by openDirectory() when there are any.
   *
   * Meant for Core, which dials the ones that pass its filters (known
   * user, not blocked) through NetworkManager::connectToLegacyAddress().
   */
  void savedAddressesLoaded( const QList<KnownAddress>& addresses );

  /**
   * @brief A legacy dial not from discovery reached the address but never completed the HELLO pair.
   *
   * The shape of an address that no longer speaks the old protocol, above
   * all an old peer upgraded to the new client (which refuses a legacy
   * HELLO). A peer that is simply offline, whose TCP connection is never
   * established, does not emit this, nor does a 5.x refused for its
   * network password (outboundRefusedForPassword()).
   * The address is forgotten in the directory before this is emitted.
   */
  void outboundHandshakeRefused( const NetworkAddress& network_address );

  /**
   * @brief A legacy dial reached a 5.x whose HELLO carries another network password's hash, and refused it.
   *
   * **Deliberately not outboundHandshakeRefused()**: the peer answered as a
   * 5.x, so it is one -- its address stays saved in the directory and is
   * not tried natively. A 5.x refused when it dials in emits
   * inboundRefusedForPassword() instead.
   */
  void outboundRefusedForPassword( const NetworkAddress& network_address );

  /** @brief A 5.x dialed in with another network password's hash in its HELLO, and was refused; network_address is where it dialed from. */
  void inboundRefusedForPassword( const NetworkAddress& network_address );

  /**
   * @brief A link with an old peer ended out of sight, or never began: not a failure, nothing is forgotten or retried.
   * @param by_peer False when our circles refused its workgroups (at its HELLO, or since); true when it aborted right after our HELLO while sharing none of our circles by what it last declared.
   */
  void linkEndedOutOfSight( bool by_peer );

  /** @brief LegacyFileTransferServer::transferStateChanged(), forwarded; meant for Core through NetworkManager. */
  void fileTransferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state );
  /** @brief LegacyFileTransferServer::transferProgress(), forwarded. */
  void fileTransferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, qint64 bytes_transferred );
  /** @brief LegacyFileTransferServer::uploadBytesRequested(), forwarded: an old peer waits for a file BeeBEEP made, from the vault. */
  void fileUploadBytesRequested( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, bool convert_to_wav );
  /** @brief LegacyFileTransferServer::transferCompleted(), forwarded. */
  void fileTransferCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QString& local_path );
  /** @brief LegacyFileTransferServer::transferReceivedInMemory(), forwarded: a 5.x's voice note, whole, answered through fileTransferServer()->settleReceivedInMemory(). */
  void fileReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes );

private slots:
  void onIdentityAnnounced( const QUuid& peer_uuid );
  void onConnectionClosed();

private:
  LegacyConnection* createConnection();
  void closeAndForget( LegacyConnection* connection, bool announce_disconnect );

  LegacyConnectionSocketConfig m_config;
  QUuid m_defaultGroupUuid;
  QString m_directoryDatabasePath;
  QByteArray m_directoryDatabasePassword;
  LegacyDirectory m_directory;
  QString m_fileTransferDownloadFolderPath;
  bool m_installationHere{ false };
  LegacyFileTransferServer* mp_fileTransferServer{ nullptr };
  LegacyFileTransferServer::Admission m_fileTransferAdmission;
  QList<LegacyConnection*> m_connections;
};

#endif // MM_LEGACYMANAGER_H
