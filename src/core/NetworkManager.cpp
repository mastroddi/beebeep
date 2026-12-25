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

#include "NetworkManager.h"
#include "PeerCheckProtocol.h"
#include "DialEndClassification.h"
#include "ExclusivePortListener.h"
#include "LinkStaticKeyInterface.h"
#include "LinkRetireProtocol.h"
#include "Log.h"
#include "NetworkStats.h"
#include "NetworkPasswordStore.h"
#include "RedundantLinkSelector.h"
#include "SigningIdentity.h"
#include "SmartHostAddressChoice.h"

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  #include "LegacyConnection.h"
  #include "LegacyFileTransferServer.h"
  #include "LegacyInboundSniffer.h"
  #include "LegacyManager.h"
#endif

#include <QHostAddress>
#include <QHostInfo>
#include <QNetworkInterface>
#include <QPointer>
#include <QRandomGenerator>
#include <QTcpSocket>

#include <openssl/crypto.h>

#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

namespace
{

/** 5.x discoveries waiting for a free old-protocol dial, at most: a flood of datagrams beyond it is not kept, and a real 5.x is heard again at its next datagram. */

/** Ticks a proposer waits for LinkRetireAck before closing the link anyway: long enough for a peer still resolving its other link, short enough that a redundant link does not linger. */
constexpr int c_linkRetireAckTimeoutTicks = 5;

/** Links kept to one peer once redundant ones are retired: more paths than this add nothing a chooser could use, and each costs a socket and keepalives. */
constexpr int c_maxLinksPerPeer = 4;

/** Ticks between RTT probes on each link of a peer with more than one: a busy link never goes idle long enough for the keepalive Ping, and without samples Core could not compare links of one class. */
constexpr int c_rttProbeIntervalTicks = 5;

/** Inbound connections from one remote host allowed to be still handshaking or awaiting identity: a hostile host cannot hold connections open without limit. Generous enough for several instances on one host dialing at once. */
constexpr int c_maxConnectionsInHandshakePerHost = 8;

// A discovery port another program holds is tried again this often: it is freed by that program, never by us.
constexpr int c_discoveryRebindTicks = 10;

/** @brief How often a search's progress is said (searchRunProgressed()). */
constexpr int c_searchReportMsecs = 1000;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
/** Skipped legacy dials remembered as logged, at most: a datagram's source address is untrusted input. A log line, not a tunable. */
constexpr int c_legacyDialSkipsLoggedMax = 1024;
#endif

} // anonymous namespace

NetworkManager::NetworkManager( SecurityManager& security_manager, const LinkStaticKeyInterface& static_key, const QUuid& local_private_uuid,
                                 const Connection::Config& connection_config, QObject* parent )
  : QObject( parent )
  , m_securityManager( security_manager )
  , m_staticKey( static_key )
  , m_localPrivateUuid( local_private_uuid )
  , m_connectionConfig( connection_config )
  , m_bonjour( m_bonjourBackend )
  , m_announcer( local_private_uuid,
                 [ this ]()
                 {
                   if( !m_announceClock.isValid() )
                     m_announceClock.start();
                   return m_announceClock.elapsed();
                 },
                 []( quint32 bound ) { return QRandomGenerator::global()->bounded( bound ); } )
  , m_unicastAnnounce( AnnounceConfig(),
                       [ this ]()
                       {
                         if( !m_announceClock.isValid() )
                           m_announceClock.start();
                         return m_announceClock.elapsed();
                       },
                       []( quint32 bound ) { return QRandomGenerator::global()->bounded( bound ); } )
  , m_dialer( DialConfig(),
              [ this ]()
              {
                // Started on first use: SmartDialer's own constructor is the first reader.
                if( !m_dialClock.isValid() )
                  m_dialClock.start();
                return m_dialClock.elapsed();
              },
              []( quint32 bound ) { return QRandomGenerator::global()->bounded( bound ); } )
  , m_silenceJudge( KeepaliveConfig(),
                    [ this ]()
                    {
                      if( !m_silenceJudgeClock.isValid() )
                        m_silenceJudgeClock.start();
                      return m_silenceJudgeClock.elapsed();
                    },
                    []( quint32 bound ) { return QRandomGenerator::global()->bounded( bound ); } )
{
  setObjectName( "NetworkManager" );

  // m_server/m_broadcaster/m_multicaster are plain value members, not
  // heap-allocated with `this` passed to their constructor, so they have no
  // QObject parent by default -- moveToThread() only ever cascades to real
  // children, so without this they would silently stay behind on whatever
  // thread constructed this NetworkManager instead of moving with it.
  m_server.setParent( this );
  m_broadcaster.setParent( this );
  m_multicaster.setParent( this );
  m_ipv6Announcer.setParent( this );
  m_ipv6Announcer.setObjectName( "NetworkMulticasterIPv6" );
  m_bonjourBackend.setParent( this );
  m_bonjour.setParent( this );
  m_announcer.setParent( this );
  m_dialTimer.setParent( this );
  m_dialTimer.setSingleShot( true );
  connect( &m_dialTimer, &QTimer::timeout, this, &NetworkManager::dispatchDueDials );
  m_unicastAnnounceTimer.setParent( this );
  m_unicastAnnounceTimer.setSingleShot( true );
  connect( &m_unicastAnnounceTimer, &QTimer::timeout, this, &NetworkManager::dispatchUnicastAnnounces );
  m_ownSubnetRunEndTimer.setParent( this );
  m_ownSubnetRunEndTimer.setSingleShot( true );
  connect( &m_ownSubnetRunEndTimer, &QTimer::timeout, this, [ this ]()
  {
    m_ownSubnetRunGoing = false;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "own-subnet run finished:" << m_ownSubnetRunSent << "address(es) asked," << m_ownSubnetRunAnswered << "answered";
    emit ownSubnetRunEnded( m_ownSubnetRunSent, m_ownSubnetRunAnswered );
  } );
  m_searchAnswersTimer.setParent( this );
  m_searchAnswersTimer.setSingleShot( true );
  connect( &m_searchAnswersTimer, &QTimer::timeout, this, [ this ]()
  {
    if( m_searchPhase == SearchRunProgress::Phase::NetworkGone )
      reportSearch( SearchRunProgress::Phase::NothingToAsk ); // the next network never came
    else
      reportSearch( m_ownSubnetRunArmed ? SearchRunProgress::Phase::Waiting : SearchRunProgress::Phase::Ended );
  } );
  m_searchReportTimer.setParent( this );
  m_searchReportTimer.setInterval( c_searchReportMsecs );
  connect( &m_searchReportTimer, &QTimer::timeout, this, [ this ]() { reportSearch( m_searchPhase ); } );

  connect( &m_server, &NetworkServer::incomingSocketDescriptor, this, &NetworkManager::onIncomingSocketDescriptor );
  // Every discovery transport hands its datagrams to the one announcer,
  // which writes back through all of them; an accepted Announce is
  // dedup-then-dial exactly like a Bonjour hit -- both funnel through the
  // same onPeerFound(), which neither knows nor cares which mechanism
  // actually found the peer.
  // Each socket says the port it heard on: a real Announce on our own network was sent from that same port.
  connect( &m_broadcaster, &NetworkBroadcaster::datagramReceived, this,
           [ this ]( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, int interface_index, const QHostAddress& destination_address )
           { onDiscoveryDatagramReceived( datagram, sender_address, sender_port, m_broadcaster.discoveryPort(), interface_index, destination_address ); } );
  connect( &m_multicaster, &NetworkMulticaster::datagramReceived, this,
           [ this ]( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, int interface_index, const QHostAddress& destination_address )
           { onDiscoveryDatagramReceived( datagram, sender_address, sender_port, m_multicaster.discoveryPort(), interface_index, destination_address ); } );
  connect( &m_ipv6Announcer, &NetworkMulticaster::datagramReceived, this,
           [ this ]( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, int interface_index, const QHostAddress& destination_address )
           { onDiscoveryDatagramReceived( datagram, sender_address, sender_port, m_ipv6Announcer.discoveryPort(), interface_index, destination_address ); } );
  m_announcer.setAnswerAdmission( [ this ]( const QHostAddress& host, quint16 source_port, quint16 arrival_port )
                                  { return answersAnnounceFrom( host, source_port, arrival_port ); } );
  connect( &m_announcer, &PresenceAnnouncer::datagramReady, this, &NetworkManager::onDiscoveryDatagramReady );
  connect( &m_announcer, &PresenceAnnouncer::unicastReady, this, &NetworkManager::onDiscoveryUnicastReady );
  connect( &m_announcer, &PresenceAnnouncer::peerAnnounced, this, &NetworkManager::onPeerAnnounced );
  connect( &m_announcer, &PresenceAnnouncer::ownIdsChanged, this, &NetworkManager::ownAnnounceIdsChanged );
  connect( &m_announcer, &PresenceAnnouncer::newHereAnnounced, this, &NetworkManager::onNewHereAnnounced );
  connect( &m_announcer, &PresenceAnnouncer::announceAccepted, this, &NetworkManager::onAnnounceAccepted );
  connect( &m_announcer, &PresenceAnnouncer::otherPasswordHeard, this, &NetworkManager::onOtherPasswordDatagram );
  connect( &m_announcer, &PresenceAnnouncer::ownPasswordHeard, this, &NetworkManager::onOwnPasswordDatagram );
  connect( &m_announcer, &PresenceAnnouncer::byeAccepted, this, &NetworkManager::byeHeard );
  connect( &m_bonjour, &BonjourDiscoverer::peerFound, this, &NetworkManager::onPeerFound );
  connect( &m_bonjour, &BonjourDiscoverer::localNetworkDeniedChanged, this, &NetworkManager::publishLocalNetworkState );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_legacyBeep.setConfig( AnnounceConfig().legacyBeepPeriodSecs, AnnounceConfig().renewalJitterMinPercent, AnnounceConfig().legacyBeepAnswerSourcesMax );
#endif
}

bool NetworkManager::start( quint16 listen_port, quint16 broadcast_port )
{
  if( m_server.isListening() )
  {
    // Started already: a second start would reset its keys and fail to listen again, said as no port over a working network.
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "is already started on TCP port" << m_listenPort << "-- a second start changes nothing";
    return true;
  }
  // Before listen(): no socket of this start exists without the keys it
  // needs, so none ever waits for them -- and this thread serves nothing
  // yet, the one PBKDF2 stalls nobody.
  m_lastStartProblem = NetworkStartProblem::None;
  m_passwordKeys = NetworkPasswordKeys();
  if( m_connectionConfig.isNetworkPasswordUnreadable )
  {
    // Wanted but unreadable is no network: the absent password's open one
    // would admit anyone on a LAN this node was told to keep apart from.
    qCWarning( lcNetwork ) << qPrintable( objectName() )
                           << ( m_connectionConfig.isNetworkPasswordMissing ? "a network password is wanted and none is stored" : "the network password could not be read from the keyring" )
                           << "-- not listening, dialing or announcing";
    m_lastStartProblem = m_connectionConfig.isNetworkPasswordMissing ? NetworkStartProblem::PasswordMissing : NetworkStartProblem::PasswordUnreadable;
    return false;
  }
  if( !m_connectionConfig.networkPassword.isEmpty() )
  {
    bool keys_ok = false;
    if( !m_connectionConfig.networkMasterKey.isEmpty() )
    {
      m_passwordKeys = NetworkPasswordKeys::fromMasterKey( m_connectionConfig.networkMasterKey, &keys_ok ); // kept: no slow step
      // **A kept key the keys refuse is derived again**: the password is
      // here, so nothing but this start can repair it, and a restart would
      // read the same key.
      if( !keys_ok )
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the kept key of the network password cannot be used -- deriving it again from the password";
    }
    Argon2id::Failure failure = Argon2id::Failure::Other;
    if( !keys_ok )
    {
      // None kept, or unusable: the one Argon2id of this password, here and not on the UI's thread, then handed to Core to keep.
      QByteArray master = m_masterKeyDeriver( m_connectionConfig.networkPassword, &failure );
      m_passwordKeys = NetworkPasswordKeys::fromMasterKey( master, &keys_ok ); // a key of the right size the HKDFs refuse is the library's: Other
      if( keys_ok )
        emit networkMasterKeyDerived( master, NetworkPasswordStore::masterKeyCheck( m_connectionConfig.networkPassword ) );
      if( !master.isEmpty() )
        OPENSSL_cleanse( master.data(), static_cast<std::size_t>( master.size() ) );
    }
    if( !keys_ok )
    {
      // Never fall back to clear: that would announce us, and admit
      // anyone, on a LAN this node was told to keep its group apart from.
      // **The want of memory is told apart**: it passes, so the start is
      // tried again (ServiceHost); the library's own failure comes back the same.
      const bool out_of_memory = failure == Argon2id::Failure::OutOfMemory;
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not derive the keys of the network password"
                             << ( out_of_memory ? "(not enough free memory)" : "(the encryption library failed)" ) << "-- not listening, dialing or announcing";
      m_lastStartProblem = out_of_memory ? NetworkStartProblem::PasswordKeysMemory : NetworkStartProblem::PasswordKeys;
      return false;
    }
  }
  m_helloSeal = HelloSeal( m_passwordKeys );
  // **The listen-only key, from the kept master only**: no slow step for
  // what only tells, and nothing if none is kept (a password never applied).
  m_listenOnlyKeys = NetworkPasswordKeys();
  if( m_connectionConfig.networkPassword.isEmpty() && !m_connectionConfig.listenOnlyMasterKey.isEmpty() )
  {
    bool listen_keys_ok = false;
    m_listenOnlyKeys = NetworkPasswordKeys::fromMasterKey( m_connectionConfig.listenOnlyMasterKey, &listen_keys_ok );
    if( !listen_keys_ok )
      m_listenOnlyKeys = NetworkPasswordKeys();
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << ( listen_keys_ok ? "listens for the saved network password, not applied" : "cannot listen for the saved network password: its kept key is unusable" );
  }

  if( !listenWithFallbacks( listen_port ) )
  {
    m_lastStartProblem = NetworkStartProblem::NoPort;
    return false;
  }
  m_listenPort = m_server.serverPort();
  tellListenPort();

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
  {
    mp_legacyManager->openDirectory();
    mp_legacyManager->startFileTransfer();
  }
#endif

  m_broadcastPort = broadcast_port;
  if( !m_isDiscoveryEnabled )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "listening on TCP port" << m_listenPort
                          << "with discovery off -- announcing nothing, and reachable only at an address a peer already has";
    contactHosts();
    return true;
  }

  if( !m_broadcaster.startBroadcasting( m_listenPort, broadcast_port ) )
  {
    // Unlike the TCP port, failing to bind the discovery port is not fatal:
    // this instance is still a fully working listener (and can still dial
    // out itself), it simply will not be found via broadcast and will not
    // find anyone else that way either. **A state the person reads**: the
    // window says it, and the port is tried again on the tick.
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind discovery port" << broadcast_port
                            << "-- another program holds it: this instance will not be discoverable via broadcast until it is free";
    m_lastStartProblem = NetworkStartProblem::DiscoveryPortBusy;
    setDiscoveryPortBusy( true );
  }

  // IPv6 has no broadcast: its first announce is the link-local multicast.
  if( m_preferIPv6 && !m_ipv6Announcer.startMulticastingIPv6( m_listenPort, broadcast_port ) )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind the IPv6 discovery port" << broadcast_port
                            << "-- this instance will not announce itself over IPv6 multicast";

  // After the transports: the start burst's first Announce leaves at once.
  m_announcer.start( m_listenPort, DiscoveryDatagramKey( m_passwordKeys ), DiscoveryDatagramKey( m_listenOnlyKeys ) );

  if( m_listedHosts.announcesOnlyToListed() )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces only to the administrator's list: nothing is broadcast or multicast, Bonjour stays off";
  else if( m_isBonjourEnabled )
    m_bonjour.start( m_listenPort );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "listening on TCP port" << m_listenPort
                        << "-- broadcasting:" << m_broadcaster.isActive() << "-- IPv6 multicast:" << m_ipv6Announcer.isActiveV6()
                        << "-- Bonjour:" << m_bonjour.isActive();
  // After the announcer: the start burst's first Announce is already out,
  // and a `udp` host gets it as soon as it is looked up.
  contactHosts();
  applyLegacyGroupListening();
  return true;
}

bool NetworkManager::listenWithFallbacks( quint16 listen_port )
{
  QString error_string;
  if( !ExclusivePortListener::listen( m_server, QHostAddress::Any, listen_port, &error_string ) )
  {
    // listen_port is typically a caller-persisted "stable" port from a
    // previous run -- if it is no longer available (another process took
    // it, or this is the very first run and it already differs from the
    // well-known default), defaultListenPort() is worth one
    // more explicit try before giving up on any specific port at all: it
    // is likely still free, and landing on it keeps this installation
    // reachable at a predictable address for a peer that only knows the
    // well-known default. Skipped outright if listen_port already *is*
    // that default -- no point retrying the exact same bind that just failed.
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "preferred TCP port" << listen_port
                            << "unavailable (" << qPrintable( error_string ) << "); falling back to default port" << m_defaultListenPort;
    if( listen_port == m_defaultListenPort || !ExclusivePortListener::listen( m_server, QHostAddress::Any, m_defaultListenPort, &error_string ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "default TCP port" << m_defaultListenPort
                              << "unavailable either (" << qPrintable( error_string ) << "); falling back to any available port";
      if( !ExclusivePortListener::listen( m_server, QHostAddress::Any, 0, &error_string ) )
      {
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind any TCP listener port at all:" << qPrintable( error_string );
        return false;
      }
    }
  }
  return true;
}

bool NetworkManager::isBroadcasting() const noexcept
{
  return m_broadcaster.isActive();
}

bool NetworkManager::isMulticasting() const noexcept
{
  return m_multicaster.isActive();
}

bool NetworkManager::isBonjourActive() const noexcept
{
  return m_bonjour.isActive();
}

bool NetworkManager::isAnnouncingOverIPv6() const noexcept
{
  return m_ipv6Announcer.isActiveV6();
}

void NetworkManager::setNetworkStats( NetworkStats* p_network_stats ) noexcept
{
  mp_networkStats = p_network_stats;
  m_announcer.setNetworkStats( p_network_stats );
}

void NetworkManager::setMasterKeyDeriverForTesting( NetworkPasswordKeys::MasterKeyDeriver deriver )
{
  m_masterKeyDeriver = std::move( deriver );
}

void NetworkManager::setTickIntervalMsecs( int interval_msecs ) noexcept
{
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->setTickIntervalMsecs( interval_msecs );
}

void NetworkManager::setBonjourEnabled( bool enabled )
{
  m_isBonjourEnabled = enabled;
  if( !isActive() || !m_isDiscoveryEnabled || m_listedHosts.announcesOnlyToListed() )
    return; // Bonjour publishes us: never with discovery off, nor under AnnounceOnlyToListed

  if( enabled )
    m_bonjour.start( m_listenPort );
  else
    m_bonjour.stop();
}

void NetworkManager::setPreferIPv6( bool prefer_ipv6 )
{
  m_preferIPv6 = prefer_ipv6;
  m_bonjourBackend.setPreferIPv6( prefer_ipv6 );
}

void NetworkManager::stop()
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "stopping;" << m_connections.size() << "connection(s) will be closed";

  // First, while the transports are still open: the Bye pair goes out through them.
  m_announcer.stop();
  m_broadcaster.stopBroadcasting(); // leaves the 5.x group too
  m_multicaster.stopMulticasting();
  m_ipv6Announcer.stopMulticasting();
  m_bonjour.stop();
  m_server.close();
  m_listenPort = 0;
  m_discoveryPortBusy = false; // said again by the next start, if still held
  m_isDark = false;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_legacyBeep.forgetHeard();
  m_legacyInboundRefusedLogged.clear();
#endif
  ++m_hostLookupRound;
  m_listedHosts.forgetLookups();
  m_contactedHosts.forgetLookups();
  m_announceTargets.clear();
  m_unicastAnnouncedAddresses.clear();
  m_ownSubnetRunArmed = false;
  m_unicastAnnounce.stop();
  m_unicastAnnounceTimer.stop();
  cutOwnSubnetRunShort();
  if( m_searchPhase != SearchRunProgress::Phase::None )
    reportSearch( SearchRunProgress::Phase::Cut );
  if( m_otherPasswordHosts.clear() )
    publishOtherPasswordHosts();
  if( m_ownPasswordHosts.clear() )
    publishOwnPasswordHosts();
  if( m_localNetworkReach.clear() )
    publishLocalNetworkReach();

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacySniffer )
    mp_legacySniffer->cancelAll();
  if( mp_legacyManager )
    mp_legacyManager->stop();
#endif

  forgetAllConnectionStats();
  m_dialer.clearQueue();
  armDialTimer();
  resetSilenceJudge();

  qDeleteAll( m_connections );
  m_connections.clear();
  qDeleteAll( m_lingeringConnections );
  m_lingeringConnections.clear();
  m_closingConnections.clear();
  m_closingPeerLinks.clear();
  m_retiringConnections.clear();
  m_retireAckWaitTicks.clear();
  m_pendingRetireAcks.clear();
  m_linkDescriptions.clear();
  m_retiredLinkAddresses.clear();

  // After the sockets, which held copies: the last holders wipe the keys.
  m_helloSeal = HelloSeal();
  m_passwordKeys = NetworkPasswordKeys();
  m_listenOnlyKeys = NetworkPasswordKeys();
}

void NetworkManager::disconnectAllPeers()
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "disconnecting" << m_connections.size() << "connection(s) -- going offline";

  // Every connection goes at once, so its counters and its dial's in-flight
  // slot are settled here: nothing below passes through removeConnection().
  // Queued dials describe the network we are leaving.
  forgetAllConnectionStats();
  m_dialer.clearQueue();
  armDialTimer();
  resetSilenceJudge(); // "me" never outlives the operating system's own word that the network is gone

  const QList<Connection*> connections = m_connections;
  QSet<Connection*> announcing_connections;
  for( Connection* connection : connections )
  {
    if( announcesItsPeer( connection ) )
      announcing_connections.insert( connection );
  }
  const QHash<Connection*, PeerLink> link_descriptions = m_linkDescriptions;
  m_connections.clear();
  m_closingConnections.clear();
  m_closingPeerLinks.clear();
  m_retiringConnections.clear();
  m_retireAckWaitTicks.clear();
  m_pendingRetireAcks.clear();
  m_linkDescriptions.clear();
  m_retiredLinkAddresses.clear();

  // Once per peer, however many links it had: a losing duplicate never
  // counted as announced (onConnectionClosed()), and a second live link to
  // the same peer is the same announced peer.
  QList<VNumber> disconnected_user_ids;
  for( Connection* connection : connections )
  {
    // Sever this manager's own subscriptions first: abortConnection()'s
    // disconnected()/abortRequest() emission is not reliably synchronous
    // (see resolveIdentity()'s own rejection path), so without this a
    // reentrant onConnectionClosed() could fire and emit peerDisconnected()
    // a second time for the same connection.
    connection->disconnect( this );

    if( announcing_connections.contains( connection ) && !disconnected_user_ids.contains( connection->userId() ) )
      disconnected_user_ids.append( connection->userId() );
    if( link_descriptions.contains( connection ) )
      emit linkDown( connection->userId(), link_descriptions.value( connection ).linkId );

    releaseConnection( connection );
  }

  for( VNumber user_id : std::as_const( disconnected_user_ids ) )
    emit peerDisconnected( user_id );
  noteOnlinePeersToDialer();

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
    mp_legacyManager->disconnectAllPeers();
#endif
}

void NetworkManager::disconnectPeer( VNumber user_id )
{
  // Every link to the peer, not just the first found: a redundant one still
  // being retired would otherwise keep the peer reachable.
  bool was_announced = false;
  bool found = false;
  const QList<Connection*> connections = m_connections;
  for( Connection* connection : connections )
  {
    if( connection->userId() != user_id )
      continue;

    if( !found )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "disconnecting single peer" << user_id;
    found = true;

    was_announced = was_announced || announcesItsPeer( connection );
    const bool was_link = m_linkDescriptions.contains( connection );
    m_connections.removeOne( connection );
    forgetConnectionState( connection );
    if( was_link )
      emit linkDown( user_id, connection->linkId() );

    // Same ordering as disconnectAllPeers() -- see this method's own doc comment.
    connection->disconnect( this );
    releaseConnection( connection );
  }

  if( found )
  {
    if( was_announced )
      emit peerDisconnected( user_id );
    noteOnlinePeersToDialer();
    return;
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
    mp_legacyManager->disconnectPeer( user_id );
#endif
}

void NetworkManager::closePeerLinks( VNumber user_id, LinkByeReason reason, const QByteArray& only_key )
{
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( connection->userId() != user_id || !connection->isReadyForUse() || connection->isAborted() || m_closingConnections.contains( connection )
        || ( !only_key.isEmpty() && connection->peerStaticKey() != only_key ) )
      continue;

    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing link" << connection->linkId() << "to user id" << user_id
                          << "with a Bye --" << linkByeReasonName( reason );
    connection->sendBye( reason );
    m_closingConnections.insert( connection ); // nothing more leaves on it: what is sent next takes another road
    m_closingPeerLinks.insert( connection );   // but its peer is still there until it ends
  }
}

void NetworkManager::stopSearch()
{
  m_ownSubnetRunArmed = false;
  dropSearchRuns();
  endSearchReports();
}

void NetworkManager::dropSearchRuns()
{
  m_unicastAnnounce.dropRun( SmartUnicastAnnounce::Kind::OwnSubnet );
  m_unicastAnnounce.dropRun( SmartUnicastAnnounce::Kind::SubnetLine );
  cutOwnSubnetRunShort();
  armUnicastAnnounceTimer();
}

void NetworkManager::reportSearch( SearchRunProgress::Phase phase )
{
  const SmartUnicastAnnounce::Progress runs = m_unicastAnnounce.progress();
  SearchRunProgress run;
  run.ask = m_searchAsk;
  run.phase = phase;
  if( phase != SearchRunProgress::Phase::Waiting && phase != SearchRunProgress::Phase::NetworkGone && phase != SearchRunProgress::Phase::NothingToAsk )
  {
    run.total = runs.total;
    run.done = runs.done;
    run.sent = runs.sent;
  }
  if( phase == SearchRunProgress::Phase::Asking )
    run.msecsLeft = runs.msecsLeft + std::max( 0, m_searchAnnounceConfig.ownSubnetRunAnswerWaitMsecs );
  else if( phase == SearchRunProgress::Phase::Answers )
    run.msecsLeft = std::max( 0, m_searchAnswersTimer.remainingTime() );
  m_searchPhase = phase;
  if( run.isOver() )
    endSearchReports();
  else
    m_searchReportTimer.start(); // from now: one a second, a change of phase in between
  emit searchRunProgressed( run );
}

void NetworkManager::endSearchReports()
{
  m_searchPhase = SearchRunProgress::Phase::None;
  m_searchReportTimer.stop();
  m_searchAnswersTimer.stop();
}

void NetworkManager::followSearch()
{
  if( m_searchPhase == SearchRunProgress::Phase::None || m_ownSubnetRunArmed )
    return; // armed: what runs now is an older round's, this search's own Announce has not left
  if( m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::OwnSubnet ) || m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SubnetLine ) )
  {
    m_searchAnswersTimer.stop();
    if( m_searchPhase != SearchRunProgress::Phase::Asking )
      reportSearch( SearchRunProgress::Phase::Asking );
  }
  else if( m_searchPhase == SearchRunProgress::Phase::Asking )
  {
    m_searchAnswersTimer.start( std::max( 0, m_searchAnnounceConfig.ownSubnetRunAnswerWaitMsecs ) );
    reportSearch( SearchRunProgress::Phase::Answers );
  }
}

void NetworkManager::requestBroadcast( SearchDistance distance, quint32 ask )
{
  m_searchAsk = ask;
  if( m_isDark )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not searching -- dark since the Bye, until the resume";
    reportSearch( SearchRunProgress::Phase::NothingToAsk );
    return;
  }
  // A search: when its "new here" Announce leaves, our own subnet hears it too.
  if( !std::exchange( m_ownSubnetRunArmed, true ) )
    m_armedSearchDistance = distance;
  else
    m_armedSearchDistance = std::max( m_armedSearchDistance, distance );
  if( !m_announcer.isAnnouncing() )
    reportSearch( SearchRunProgress::Phase::NothingToAsk );
  else if( m_searchPhase == SearchRunProgress::Phase::Asking || m_searchPhase == SearchRunProgress::Phase::Answers )
    reportSearch( m_searchPhase ); // the run going is this search's too, until its own Announce leaves
  else
    reportSearch( SearchRunProgress::Phase::Waiting );
  m_announcer.requestAnnounce(); // the legacy datagram follows it when it leaves, deferred or not (onNewHereAnnounced())
}

void NetworkManager::setAnnounceConfig( const AnnounceConfig& announce_config )
{
  m_announcer.setConfig( announce_config );
  m_unicastAnnounce.setConfig( announce_config );
  m_searchAnnounceConfig = announce_config;
  m_subnetLinesMaxNetworks = announce_config.subnetLinesMaxNetworks;
  m_bonjour.setRetryDelays( announce_config.bonjourRetryFirstMsecs, announce_config.bonjourRetryMaxMsecs );
  m_bonjour.setDeniedRetryDelay( announce_config.bonjourDeniedRetryMsecs );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_legacyBeep.setConfig( announce_config.legacyBeepPeriodSecs, announce_config.renewalJitterMinPercent, announce_config.legacyBeepAnswerSourcesMax );
#endif
}

void NetworkManager::setAnnounceBindings( const QHash<QByteArray, QUuid>& bindings )
{
  m_announcer.setBindings( bindings );
}

void NetworkManager::setLocalAnnounce( const LocalAnnounce& local_announce )
{
  m_announcer.setLocalAnnounce( local_announce );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // The old HELLO carries our circles too, and judges by them.
  if( mp_legacyManager )
    mp_legacyManager->setLocalCircles( local_announce.circles );
#endif
}

void NetworkManager::restartPresence()
{
  // The network back, or our own addresses changed, while asleep in the
  // dark: the resume restarts it (returnPresence(), then this again).
  if( m_isDark )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not announcing -- dark since the Bye, until the resume";
    return;
  }
  // A new round from now: the hosts to contact get our Announce again even
  // before the restarted burst's first one leaves.
  m_unicastAnnounce.beginRound( SmartUnicastAnnounce::RoundStart::Automatic );
  m_roundAsked = false;
  m_announcer.restart();
  // The hosts to contact are looked up again: an address a name resolves
  // to may have moved with the network.
  if( isActive() )
    contactHosts();
}

void NetworkManager::onNewHereAnnounced()
{
  // A new round: every address may get one unicast Announce again,
  // whichever list names it. A search's runs go at once; a start's or a
  // restart's after the policy's delay.
  reportRoundUnicastsLost();
  m_unicastAnnounce.beginRound( m_ownSubnetRunArmed ? SmartUnicastAnnounce::RoundStart::Asked : SmartUnicastAnnounce::RoundStart::Automatic );
  m_roundAsked = m_ownSubnetRunArmed; // the old datagram rides a person's search only, never a start's round
  for( const NetworkAddress& target : std::as_const( m_announceTargets ) )
  {
    if( m_unicastAnnounce.claim( target.hostAddress() ) )
      announceRoundUnicast( target.hostAddress(), target.hostPort(), false ); // its old datagram: sendLegacyBeep()
  }
  startSavedAddressesRun();
  startSubnetLinesRun();
  if( m_roundAsked )
    dialHostsToContact(); // a start's and a change of network's are contactHosts()'s
  if( std::exchange( m_ownSubnetRunArmed, false ) )
  {
    startOwnSubnetRun();
    if( m_searchPhase == SearchRunProgress::Phase::Waiting && !m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::OwnSubnet )
        && !m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SubnetLine ) )
      reportSearch( SearchRunProgress::Phase::NothingToAsk );
    else
      followSearch();
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Old peers dial on every BEE-BEEP: it goes with the Announces that ask to be dialed, and its own period starts again.
  m_legacyBeep.restart();
  sendLegacyBeep( false );
#endif
}

void NetworkManager::onAnnounceAccepted( HeardAnnounce heard )
{
  // Cached per index, forgotten when the joined networks change: this runs
  // for every accepted Announce, and a lookup enumerates every interface.
  auto cached = m_interfaceClasses.constFind( heard.interfaceIndex );
  if( cached == m_interfaceClasses.cend() )
    cached = m_interfaceClasses.insert( heard.interfaceIndex, interfaceClass( QNetworkInterface::interfaceFromIndex( heard.interfaceIndex ) ) );
  heard.interfaceClass = *cached;
  // It opened under our password: whatever failed from that address before is over.
  if( m_otherPasswordHosts.noteOpened( NetworkAddress::normalizedHostAddress( heard.address.hostAddress() ) ) )
    publishOtherPasswordHosts();
  if( m_unicastAnnounce.noteHeardFrom( heard.address.hostAddress() ) )
  {
    if( m_ownSubnetRunGoing )
      ++m_ownSubnetRunAnswered;
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteUnicastAnnounceAnswered();
  }
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_legacyBeep.noteNativeAnnounceFrom( heard.address ); // its BEE-BEEP, if it sends one, is a new-generation node's
#endif
  emit announceHeard( heard );
}

PeerLink::Class NetworkManager::interfaceClass( const QNetworkInterface& network_interface )
{
  if( !network_interface.isValid() )
    return PeerLink::Class::Other;
  switch( network_interface.type() )
  {
  case QNetworkInterface::Ethernet: return PeerLink::Class::Ethernet;
  case QNetworkInterface::Wifi:     return PeerLink::Class::WiFi;
  case QNetworkInterface::Loopback: return PeerLink::Class::Loopback;
  default:                          return PeerLink::Class::Other;
  }
}

void NetworkManager::tellListenPort()
{
  emit listeningStarted( m_listenPort );
  m_announcer.setListenPort( m_listenPort );
  m_multicaster.setAnnouncePort( m_listenPort );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
    mp_legacyManager->setListenPort( m_listenPort );
#endif
}

void NetworkManager::reopenListeners()
{
  if( !isActive() )
    return; // never started, or stopped: start() opens them
  if( m_isDark )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not opening the listening sockets -- dark since the Bye, until the resume";
    return;
  }

  const quint16 previous_port = m_listenPort;
  m_server.close();
  if( !listenWithFallbacks( previous_port ) )
  {
    // No port at all: the same state as a start() that found none.
    m_listenPort = 0;
    return;
  }
  m_listenPort = m_server.serverPort();
  if( m_listenPort != previous_port )
    tellListenPort();

  if( m_broadcaster.isActive() )
  {
    m_broadcaster.stopBroadcasting();
    if( !m_broadcaster.startBroadcasting( m_listenPort, m_broadcastPort ) )
    {
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind discovery port" << m_broadcastPort << "again";
      setDiscoveryPortBusy( true );
    }
  }
  if( m_ipv6Announcer.isActiveV6() )
  {
    m_ipv6Announcer.stopMulticasting();
    if( !m_ipv6Announcer.startMulticastingIPv6( m_listenPort, m_broadcastPort ) )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to bind the IPv6 discovery port" << m_broadcastPort << "again";
  }
  if( m_bonjour.isActive() )
  {
    m_bonjour.stop();
    m_bonjour.start( m_listenPort );
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "listening sockets opened again -- TCP port" << m_listenPort
                        << "-- broadcasting:" << m_broadcaster.isActive() << "-- IPv6 multicast:" << m_ipv6Announcer.isActiveV6()
                        << "-- Bonjour:" << m_bonjour.isActive();
}

void NetworkManager::departPresence( const std::function<void()>& done )
{
  m_announcer.depart();
  if( done )
    done();
  if( !isActive() || m_isDark )
    return;

  m_isDark = true;
  m_server.close();
  applyLegacyGroupListening();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
    mp_legacyManager->departPresence();
#endif
  m_bonjour.stop();
  m_dialer.clearQueue();
  armDialTimer();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dark after the Bye -- the listener closed, Bonjour stopped, no dial until the resume";
}

void NetworkManager::returnPresence()
{
  if( !std::exchange( m_isDark, false ) || !isActive() )
    return;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "back from the dark -- the listener, Bonjour and dials again";
  reopenListeners();
  applyLegacyGroupListening();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
    mp_legacyManager->returnPresence();
#endif
  if( m_isDiscoveryEnabled && m_isBonjourEnabled && !m_listedHosts.announcesOnlyToListed() && !m_bonjour.isActive() )
    m_bonjour.start( m_listenPort );
}

bool NetworkManager::listensForLegacyGroup() const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // **Only under a network password**: the one case a BeeBEEP 5.9.2 cannot
  // read our Announce, so its start's datagram -- to 224.0.64.75 only,
  // its subnet broadcast only when its own multicast does not come back --
  // is the only way to hear it. Without one it dials us on our Announce.
  // Never on a phone (no 5.x there; Android hears multicast only under a
  // lock that costs battery), never dark, never under the administrator's
  // list (a group is no address of it).
  return NetworkDefaults::c_listensForLegacyGroupUnderAPassword && mp_legacyManager != Q_NULLPTR
         && !m_connectionConfig.networkPassword.isEmpty() && m_broadcaster.isActive() && m_isDiscoveryEnabled && !m_isDark
         && !m_listedHosts.announcesOnlyToListed();
#else
  return false;
#endif
}

void NetworkManager::applyLegacyGroupListening()
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  const QList<int> wanted = listensForLegacyGroup() ? m_joinedInterfaceNetworks.keys() : QList<int>();
  const QList<int> failed = m_broadcaster.listenToGroup( QHostAddress( QLatin1String( NetworkDefaults::c_multicastGroupAddress ) ), wanted );
  for( const int index : failed )
  {
    const QString network = m_joinedInterfaceNetworks.value( index );
    if( m_legacyGroupJoinFailuresLogged.contains( network ) )
      continue;
    m_legacyGroupJoinFailuresLogged.insert( network );
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot join the 5.x multicast group" << NetworkDefaults::c_multicastGroupAddress
                           << "on interface" << index << "-- multicast is off on this network; a BeeBEEP 5.9.2 started after us is heard"
                           << "only once a 5.x is a fact here (said once for this network)";
  }
#endif
}

QList<int> NetworkManager::legacyGroupInterfaces() const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return m_broadcaster.groupInterfaces();
#else
  return {};
#endif
}

bool NetworkManager::isListening() const
{
  return m_server.isListening();
}

void NetworkManager::onDiscoveryDatagramReceived( const QByteArray& datagram, const QHostAddress& sender_address, quint16 sender_port, quint16 arrival_port,
                                                  int interface_index, const QHostAddress& destination_address )
{
  // Before anything is unframed: the cheapest refusal there is.
  if( !m_listedHosts.allowsLinkWith( sender_address ) )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedDatagramDropped();
    return;
  }
  m_announcer.onDatagramReceived( datagram, sender_address, sender_port, arrival_port, interface_index, destination_address );
}

void NetworkManager::onDiscoveryDatagramReady( const QHash<int, QByteArray>& per_interface )
{
  if( m_listedHosts.announcesOnlyToListed() )
    return; // the listed hosts hear the "new here" Announces by unicast (onNewHereAnnounced()); a renewal never goes unicast
  // Each interface hears its own datagram. A Bye goes this way too, so it leaves exactly where Announces do.
  const std::function<QByteArray( int )> datagram_for = [ &per_interface ]( int interface_index ) { return per_interface.value( interface_index ); };
  const DiscoveryWriteCounts counts = m_broadcaster.writeDatagram( datagram_for );
  if( !m_localNetworkClock.isValid() )
    m_localNetworkClock.start();
  if( m_localNetworkReach.noteRound( counts, m_localNetworkClock.elapsed(), localNetworkReachParams( liveConnectionConfig() ) ) )
    publishLocalNetworkReach();
  if( m_ipv6Announcer.isActiveV6() )
    m_ipv6Announcer.writeDatagram( datagram_for );
  // A multicast search in progress: its group hears everything too.
  if( m_multicaster.isActive() || m_multicaster.isActiveV6() )
    m_multicaster.writeDatagram( datagram_for );
}

bool NetworkManager::writeDiscoveryUnicast( const QByteArray& datagram, const QHostAddress& address, quint16 port )
{
  // The last door, for the newcomer's answer above all: an Announce heard from anyone is answered here.
  if( !m_listedHosts.allowsAnnounceTo( address ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not announce to" << qPrintable( NetworkAddress( address, port ).toString() ) << "-- not on the administrator's list";
    return false;
  }
  UnicastWriteResult result = address.protocol() == QAbstractSocket::IPv4Protocol ? m_broadcaster.writeUnicast( datagram, address, port )
                                                                                   : m_ipv6Announcer.writeUnicast( datagram, address, port );
  // The IPv6 announcer runs only while IPv6 is preferred: otherwise the multicaster's socket of that family.
  if( result == UnicastWriteResult::NotTried && address.protocol() != QAbstractSocket::IPv4Protocol )
    result = m_multicaster.writeUnicast( datagram, address, port );
  if( result != UnicastWriteResult::Lost )
    return false;
  if( mp_networkStats )
    mp_networkStats->noteUnicastWriteLost();
  return true;
}

void NetworkManager::onDiscoveryUnicastReady( const QByteArray& datagram, const QHostAddress& address, quint16 port )
{
  // **Deliberately at debug level**: a full send buffer loses them in bursts, and the counter is the signal.
  if( writeDiscoveryUnicast( datagram, address, port ) )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "lost a unicast discovery datagram of" << datagram.size() << "bytes to"
                          << qPrintable( NetworkAddress( address, port ).toString() ) << "-- the socket wrote less than the whole";
}

void NetworkManager::reportRoundUnicastsLost()
{
  // A network with no way to it refuses every address of a run: one line an address would bury the rest of the log.
  if( const int lost = std::exchange( m_roundUnicastsLost, 0 ); lost > 0 )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "lost" << lost << "unicast Announce(s) of this round -- the socket wrote less than the whole";
}

bool NetworkManager::legacyRidesRoundUnicast() const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return m_roundAsked && mp_legacyManager && mp_legacyManager->isOldGenerationHere();
#else
  return false;
#endif
}

void NetworkManager::announceRoundUnicast( const QHostAddress& address, quint16 port, bool with_old_datagram, bool is_dialed_anyway )
{
  if( const QByteArray datagram = is_dialed_anyway ? m_announcer.lastAnnounceDatagram() : m_announcer.roundAnnounceDatagram(); !datagram.isEmpty() && writeDiscoveryUnicast( datagram, address, port ) )
    ++m_roundUnicastsLost;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Behind the same door as the native one: blocked, or off the list, it never gets here.
  if( with_old_datagram && m_listedHosts.allowsAnnounceTo( address ) )
    writeLegacyBeepUnicast( address, port );
#else
  Q_UNUSED( with_old_datagram )
#endif
}

bool NetworkManager::legacySweepsSubnetLines() const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return mp_legacyManager && mp_legacyManager->isOldGenerationHere();
#else
  return false;
#endif
}

int NetworkManager::unicastDatagramsPerTarget() const
{
  if( legacyRidesRoundUnicast() )
    return 2;
  return legacySweepsSubnetLines() && m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SubnetLine ) ? 2 : 1;
}

bool NetworkManager::isOldGenerationHereForTheBeep() const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  return mp_legacyManager && ( mp_legacyManager->isOldGenerationHere() || m_legacyBeep.hasHeardOldGeneration() );
#else
  return false;
#endif
}

void NetworkManager::sendLegacyBeep( bool repeated )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( !mp_legacyManager || !isActive() || m_isDark || !m_isDiscoveryEnabled )
    return;
  const bool old_generation_here = isOldGenerationHereForTheBeep();
  if( repeated && !old_generation_here )
    return;
  if( !m_listedHosts.announcesOnlyToListed() ) // the broadcast and the multicast reach whoever is there
  {
    m_broadcaster.writeLegacyAnnounce();
    if( m_multicaster.isActive() )
      m_multicaster.writeLegacyAnnounce();
  }
  if( old_generation_here )
  {
    for( const NetworkAddress& target : std::as_const( m_announceTargets ) )
      sendLegacyBeepTo( target );
    // Each subnet line's directed broadcast, as 5.x sent to its own lines; a gateway may drop it, the start's run then carries it.
    int lines = 0;
    const QList<HostToContact> hosts = hostsToContact();
    for( const HostToContact& host : hosts )
    {
      if( host.way != HostToContact::Way::Subnet || lines >= m_subnetLinesMaxNetworks )
        continue;
      ++lines;
      sendLegacyBeepTo( NetworkAddress( subnetLineBroadcast( host ), m_broadcastPort ) );
    }
  }
  if( repeated && mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteLegacyBeepRepeated();
#else
  Q_UNUSED( repeated )
#endif
}

QHostAddress NetworkManager::subnetLineBroadcast( const HostToContact& subnet_line )
{
  const quint32 host_bits = subnet_line.prefixLength >= 32 ? 0u : ( ~0u >> std::clamp( subnet_line.prefixLength, 0, 32 ) );
  return QHostAddress( QHostAddress( subnet_line.endpoint.host ).toIPv4Address() | host_bits );
}

void NetworkManager::sendLegacyBeepTo( const NetworkAddress& target )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( !isOldGenerationHereForTheBeep() || m_isDark || !isActive() )
    return;
  bool is_ipv4 = false;
  const QHostAddress address( target.hostAddress().toIPv4Address( &is_ipv4 ) );
  if( !is_ipv4 || !m_listedHosts.allowsAnnounceTo( address ) )
    return;
  writeLegacyBeepUnicast( address, target.hostPort() );
#else
  Q_UNUSED( target )
#endif
}

void NetworkManager::writeLegacyBeepUnicast( const QHostAddress& address, quint16 port )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_broadcaster.writeLegacyUnicast( address, port );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteLegacyBeepUnicastSent();
#else
  Q_UNUSED( address )
  Q_UNUSED( port )
#endif
}

void NetworkManager::startMulticastDiscovery( quint16 multicast_port, const QHostAddress& group_address )
{
  if( !isActive() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot start multicast discovery before start() has bound a TCP listener";
    return;
  }
  if( m_isDark )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not joining a multicast group -- dark since the Bye, until the resume";
    return;
  }
  if( m_listedHosts.announcesOnlyToListed() )
  {
    // A search here is the unicast one (requestBroadcast()): a group is no address of the list.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not join a multicast group -- it announces only to the administrator's list";
    m_announcer.requestAnnounce();
    return;
  }

  if( m_multicaster.isActive() )
  {
    // Already running -- a plain "search again": one immediate Announce, to every transport.
    m_announcer.requestAnnounce();
    return;
  }

  if( !m_multicaster.startMulticasting( m_listenPort, multicast_port, group_address ) )
    return;

  // The group has heard nothing yet: our last Announce, unchanged -- a peer
  // that already heard it by broadcast drops it as a repeat.
  if( const QHash<int, QByteArray>& last = m_announcer.lastAnnounceDatagrams(); !last.isEmpty() )
    m_multicaster.writeDatagram( [ &last ]( int interface_index ) { return last.value( interface_index ); } );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_multicaster.writeLegacyAnnounce();
#endif
}

void NetworkManager::stopMulticastDiscovery()
{
  m_multicaster.stopMulticasting();
}

bool NetworkManager::sendMessage( VNumber user_id, const Message& message, quint64 link_id, std::optional<SmartSendClass::Class> send_class_hint, const QByteArray& only_key )
{
  // The link Core chose, if it is still usable: Core decided on another
  // thread, so the link may have closed or started retiring meanwhile, and
  // then any other link to the peer does.
  if( link_id != 0 )
  {
    for( Connection* connection : std::as_const( m_connections ) )
    {
      if( connection->linkId() == link_id && connection->userId() == user_id && isUsable( connection ) )
        return connection->sendMessage( message, send_class_hint );
    }
  }

  Connection* retiring_fallback = Q_NULLPTR;
  for( Connection* connection : std::as_const( m_connections ) )
  {
    // A losing duplicate or a connection the peer said Bye on is still ready
    // for one more event loop turn, but the peer drops whatever it reads after
    // the Bye: the survivor, if any, is the only connection worth a frame.
    if( connection->userId() != user_id || !connection->isReadyForUse()
        || m_closingConnections.contains( connection ) || connection->hasReceivedBye()
        || ( !only_key.isEmpty() && connection->peerStaticKey() != only_key ) )
      continue;

    // A link being retired still delivers everything sent on it before the
    // LinkRetireAck, but only carries new traffic while nothing else can.
    if( m_retiringConnections.contains( connection ) )
    {
      if( retiring_fallback == Q_NULLPTR )
        retiring_fallback = connection;
      continue;
    }

    return connection->sendMessage( message, send_class_hint );
  }

  if( retiring_fallback != Q_NULLPTR )
    return retiring_fallback->sendMessage( message, send_class_hint );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager && only_key.isEmpty() )
    return mp_legacyManager->sendMessage( user_id, message );
#endif
  return false;
}

void NetworkManager::setDiscoveryPortBusy( bool busy )
{
  m_ticksSinceDiscoveryRebind = 0;
  if( busy == m_discoveryPortBusy )
    return;
  m_discoveryPortBusy = busy;
  emit discoveryPortBusyChanged( busy, m_broadcastPort );
}

void NetworkManager::retryBusyDiscoveryPort()
{
  if( !m_discoveryPortBusy || !isActive() || m_broadcaster.isActive() || ++m_ticksSinceDiscoveryRebind < c_discoveryRebindTicks )
    return;
  m_ticksSinceDiscoveryRebind = 0;
  if( !m_broadcaster.startBroadcasting( m_listenPort, m_broadcastPort ) )
    return; // still held: said once, at the start
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "bound discovery port" << m_broadcastPort << "at last -- discoverable via broadcast again";
  setDiscoveryPortBusy( false );
}

void NetworkManager::onTickEvent()
{
  if( mp_networkStats != Q_NULLPTR )
  {
    // Measured before any of this tick's own work, so the gap covers what
    // the network thread's event loop was doing between two ticks, not what
    // this function itself costs.
    if( m_sinceLastTick.isValid() )
      mp_networkStats->noteNetworkTickGap( m_sinceLastTick.elapsed() );
  }
  const qint64 tick_gap_msecs = m_sinceLastTick.isValid() ? m_sinceLastTick.elapsed() : 0;
  m_sinceLastTick.restart();

  // The fallback: m_dialTimer normally serves the queue on time.
  dispatchDueDials();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
#endif

  retryBusyDiscoveryPort();
  m_announcer.onTickEvent();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( m_legacyBeep.onTick() )
    sendLegacyBeep( true );
#endif

  if( m_otherPasswordClock.isValid() && m_otherPasswordHosts.expire( m_otherPasswordClock.elapsed(), otherPasswordParams( liveConnectionConfig() ) ) )
    publishOtherPasswordHosts();
  if( m_otherPasswordClock.isValid() && m_ownPasswordHosts.expire( m_otherPasswordClock.elapsed(), otherPasswordParams( liveConnectionConfig() ) ) )
    publishOwnPasswordHosts();

  // One schedule per tick, from this tick's count, handed to every native
  // socket before it ticks -- never kept from an earlier tick, so a count
  // that drops brings the interval down at once (KeepaliveSchedule).
  const KeepaliveSchedule schedule = currentKeepaliveSchedule();
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteKeepaliveSchedule( schedule.nativeConnections(),
                                            schedule.callerPingIdleMsecs( m_keepaliveConfig.pingIdleMsecs ),
                                            schedule.calleePingIdleMsecs( m_keepaliveConfig.pingIdleMsecs, m_keepaliveConfig.calleePingIdleMsecs ),
                                            schedule.idleDeadSilenceMsecs( m_keepaliveConfig.pingIdleMsecs, m_keepaliveConfig.deadSilenceMsecs ) );

  // Before the sockets tick: a late tick must restart their probes before
  // any of them reports a silence that was only ours.
  advanceSilenceJudge( tick_gap_msecs );

  qint64 adopted_links = 0;
  qint64 largest_adopted_msecs = 0;
  qint64 heard_pace_links = 0;
  for( Connection* connection : std::as_const( m_connections ) )
  {
    connection->setKeepaliveSchedule( schedule );
    connection->setHeardInBroadcast( m_heardInBroadcast.contains( connection->userId() ) );
    connection->onTickEvent();
    if( connection->adoptedIntervalMsecs() > connection->ownIntervalMsecs() )
    {
      ++adopted_links;
      largest_adopted_msecs = std::max( largest_adopted_msecs, connection->adoptedIntervalMsecs() );
    }
    if( connection->idleIntervalMsecs() > connection->effectiveIntervalMsecs() )
      ++heard_pace_links;
  }
  if( mp_networkStats != Q_NULLPTR )
  {
    mp_networkStats->noteKeepaliveAdoption( adopted_links, largest_adopted_msecs );
    mp_networkStats->noteKeepaliveHeardPaceLinks( heard_pace_links );
  }

  if( ++m_tickCount % c_rttProbeIntervalTicks == 0 )
    probeRttOnPeersWithSeveralLinks();

  const QList<Connection*> awaiting_ack = m_retireAckWaitTicks.keys();
  for( Connection* connection : awaiting_ack )
  {
    const auto it = m_retireAckWaitTicks.find( connection );
    if( it == m_retireAckWaitTicks.end() )
      continue; // closed by an earlier iteration's own Bye
    if( ++it.value() >= c_linkRetireAckTimeoutTicks )
      finishRetiringLink( connection, true );
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager )
    mp_legacyManager->onTickEvent();
#endif
}

Connection::Config NetworkManager::liveConnectionConfig() const
{
  // The store's snapshot when one is set (its mutex is what makes this
  // safe from this thread), the manager's own config otherwise.
  return mp_connectionConfigStore != nullptr ? mp_connectionConfigStore->snapshot() : m_connectionConfig;
}

SmartHelloRefusals::Params NetworkManager::helloRefusalParams( const Connection::Config& config ) noexcept
{
  SmartHelloRefusals::Params params;
  params.windowMsecs = config.helloRefusalWindowMsecs;
  params.warnCount = config.helloRefusalWarnCount;
  params.maxHosts = config.helloRefusalMaxHosts;
  return params;
}

void NetworkManager::onConnectionHelloNotOpened( Connection* connection )
{
  if( !m_connections.contains( connection ) )
    return;
  if( !m_helloRefusalClock.isValid() )
    m_helloRefusalClock.start();

  const Connection::Config config = liveConnectionConfig();
  const SmartHelloRefusals::Params params = helloRefusalParams( config );
  const qint64 now_msecs = m_helloRefusalClock.elapsed();
  const QHostAddress host = NetworkAddress::normalizedHostAddress( connection->peerAddress() );
  const SmartHelloRefusals::Verdict verdict = m_helloRefusals.noteRefused( host, now_msecs, params );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteHelloRefused();
  noteOtherPassword( host );

  if( verdict.isWarning )
  {
    // **One line per host per window**, the only place a family learns
    // "one PC still has the old password" -- and where a guesser shows.
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << verdict.count << "Hellos from" << qPrintable( host.toString() )
                            << "did not open under our network password in the last" << params.windowMsecs / 1000
                            << "s: a device there may still have an old password, or someone is guessing it"
                            << ( config.helloRefusalDelayMsecs > 0 ? "-- its refusals are held, one handshake at a time, until the window ends" : "" );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteHelloRefusalWarning();
  }

  if( config.helloRefusalDelayMsecs > 0 && m_helloRefusals.isInsisting( host, now_msecs, params ) )
  {
    connection->setHelloRefusalDelayMsecs( config.helloRefusalDelayMsecs );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteHelloRefusalHeld();
  }
}

SmartOtherPasswordHosts::Params NetworkManager::otherPasswordParams( const Connection::Config& config ) noexcept
{
  SmartOtherPasswordHosts::Params params;
  params.confirmMsecs = config.otherPasswordConfirmMsecs;
  params.windowMsecs = config.otherPasswordWindowMsecs;
  params.maxHosts = config.otherPasswordMaxHosts;
  return params;
}

void NetworkManager::onOtherPasswordDatagram( const QHostAddress& sender_address )
{
  noteOtherPassword( NetworkAddress::normalizedHostAddress( sender_address ) );
}

void NetworkManager::noteOtherPassword( const QHostAddress& host )
{
  // **On every network, said nowhere on screen**: the evidence the Users list's offers will weigh; until then the
  // console and the log only (Core::reportOtherPasswordHosts()).
  if( !m_otherPasswordClock.isValid() )
    m_otherPasswordClock.start();
  if( m_otherPasswordHosts.noteFailed( host, m_otherPasswordClock.elapsed(), otherPasswordParams( liveConnectionConfig() ) ) )
    publishOtherPasswordHosts();
}

void NetworkManager::onOwnPasswordDatagram( const QHostAddress& sender_address )
{
  if( !m_otherPasswordClock.isValid() )
    m_otherPasswordClock.start();
  if( m_ownPasswordHosts.noteFailed( NetworkAddress::normalizedHostAddress( sender_address ), m_otherPasswordClock.elapsed(), otherPasswordParams( liveConnectionConfig() ) ) )
    publishOwnPasswordHosts();
}

SmartLocalNetworkReach::Params NetworkManager::localNetworkReachParams( const Connection::Config& config ) noexcept
{
  SmartLocalNetworkReach::Params params;
  params.rounds = config.localNetworkRefusedRounds;
  params.msecs = config.localNetworkRefusedMsecs;
  return params;
}

void NetworkManager::publishLocalNetworkReach()
{
  // Once each way, with the system's own words: the line a real refusal is read from.
  if( m_localNetworkReach.isRefused() )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "every discovery broadcast is refused as unreachable:" << m_localNetworkReach.lastErrorText()
                           << "-- on macOS the Local Network permission refused";
  else
    qCInfo( lcNetwork ) << qPrintable( objectName() ) << "discovery broadcasts go again (the last refusal was:" << m_localNetworkReach.lastErrorText() << ")";
  publishLocalNetworkState();
}

void NetworkManager::publishLocalNetworkState()
{
  // Two roads, one state: Bonjour refused by policy -- the sign macOS gives -- or every broadcast refused as unreachable.
  const bool refused = m_bonjour.isLocalNetworkDenied() || m_localNetworkReach.isRefused();
  if( refused == m_isLocalNetworkRefusedPublished )
    return;
  m_isLocalNetworkRefusedPublished = refused;
  emit localNetworkUnreachableChanged( refused );
}

void NetworkManager::recheckLocalNetwork()
{
  m_bonjour.retryNow();
}

void NetworkManager::publishOtherPasswordHosts()
{
  QStringList hosts;
  for( const QHostAddress& host : m_otherPasswordHosts.confirmedNewestFirst() )
    hosts.append( host.toString() );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << hosts.size() << "computer(s) use another network password:" << hosts;
  emit otherPasswordHostsChanged( hosts );
}

void NetworkManager::publishOwnPasswordHosts()
{
  QStringList hosts;
  for( const QHostAddress& host : m_ownPasswordHosts.confirmedNewestFirst() )
    hosts.append( host.toString() );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << hosts.size() << "computer(s) use our saved network password, not applied:" << hosts;
  emit ownPasswordHostsChanged( hosts );
}

Connection* NetworkManager::createConnection()
{
  Connection::Config connection_config = liveConnectionConfig();
  // **The password and its seal are this start's, never the store's**: the
  // seal was derived in start() from m_connectionConfig's password, and the
  // store may change at run time (it carries the live keepalive numbers).
  // Taking both from one place, a socket can never meet a password without
  // its seal, or a seal of another password; a new password comes with a
  // new NetworkManager, built when the thread is rebuilt.
  connection_config.networkPassword = m_connectionConfig.networkPassword;
  connection_config.isNetworkPasswordUnreadable = m_connectionConfig.isNetworkPasswordUnreadable;
  connection_config.helloSeal = m_helloSeal;
  connection_config.runId = m_connectionConfig.runId; // this process's, which the live store does not carry
  Connection* connection = new Connection( m_securityManager, m_staticKey, m_localPrivateUuid, connection_config, m_listenPort, this );
  connection->setNetworkStats( mp_networkStats );
  m_connections.append( connection );
  setupConnection( connection );
  return connection;
}

void NetworkManager::setupConnection( Connection* connection )
{
  connect( connection, &Connection::identityAnnounced, this, &NetworkManager::onConnectionIdentityAnnounced );
  connect( connection, &Connection::newMessage, this, [ this, connection ]( VNumber user_id, const Message& message )
  {
    emit newMessage( user_id, message, connection->peerStaticKey() );
  } );
  connect( connection, &Connection::newUnsupportedMessageType, this, &NetworkManager::newUnsupportedMessageType );
  connect( connection, &Connection::linkRetireReceived, this, &NetworkManager::onLinkRetireReceived );
  connect( connection, &Connection::linkRetireAckReceived, this, &NetworkManager::onLinkRetireAckReceived );
  connect( connection, &ConnectionSocket::handshakeCompleted, this, &NetworkManager::onConnectionHandshakeCompleted );
  connect( connection, &ConnectionSocket::rttMeasured, this, &NetworkManager::onConnectionRttMeasured );
  connect( connection, &ConnectionSocket::peerNotResponding, this, &NetworkManager::onConnectionNotResponding );
  connect( connection, &ConnectionSocket::peerRespondingAgain, this, &NetworkManager::onConnectionRespondingAgain );
  connect( connection, &ConnectionSocket::probePingSent, this, &NetworkManager::onConnectionProbePingSent );
  connect( connection, &ConnectionSocket::probeAnswered, this, &NetworkManager::onConnectionProbeAnswered );
  connect( connection, &ConnectionSocket::helloNotOpened, this, [ this, connection ]() { onConnectionHelloNotOpened( connection ); } );
  connect( connection, &QAbstractSocket::disconnected, this, &NetworkManager::onConnectionClosed );
  connect( connection, &QAbstractSocket::errorOccurred, this, &NetworkManager::onConnectionError );
  connect( connection, &ConnectionSocket::abortRequest, this, &NetworkManager::onConnectionClosed );
}

void NetworkManager::removeConnection( Connection* connection )
{
  if( !m_connections.removeOne( connection ) )
    return;

  forgetConnectionState( connection );
  releaseConnection( connection );
}

void NetworkManager::releaseConnection( Connection* connection )
{
  // A socket closing after our Bye lingers until the peer's end, so the
  // Bye is read: bounded per host and in all, past which it closes at once.
  const Connection::Config config = liveConnectionConfig();
  const QHostAddress host = connection->networkAddress().hostAddress();
  const qsizetype lingering_toward_host = std::ranges::count_if( m_lingeringConnections, [ &host ]( const Connection* other )
  {
    return other->networkAddress().hostAddress() == host;
  } );
  const bool may_linger = lingering_toward_host < config.closeLingerMaxPerHost && m_lingeringConnections.size() < config.closeLingerMax;
  connection->abortConnection( may_linger );
  if( !connection->isLingering() )
  {
    connection->deleteLater();
    return;
  }

  // Nothing of it reaches this manager any more: it is already forgotten.
  connection->disconnect( this );
  m_lingeringConnections.insert( connection );
  connect( connection, &ConnectionSocket::lingerEnded, this, [ this, connection ]()
  {
    m_lingeringConnections.remove( connection );
    connection->deleteLater();
  } );
}

void NetworkManager::onIncomingSocketDescriptor( qintptr socket_descriptor )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacySniffer )
  {
    // **The sniffer's wait is behind the same door**: a descriptor waits there
    // up to its timeout before any cap of acceptNativeDescriptor() sees it, so
    // a host that connects and says nothing would hold as many as it opens.
    // The block list, the administrator's list and both handshake caps count
    // the waiting ones too; one more is closed at once.
    const QPair<QHostAddress, quint16> peer = LegacyInboundSniffer::peerAddressOf( socket_descriptor );
    const QHostAddress peer_host = NetworkAddress::normalizedHostAddress( peer.first );
    const qsizetype handshaking_from_host = handshakingFrom( peer_host );
    const qsizetype not_ready_inbound = inboundNotReady();
    const bool is_blocked = !peer.first.isNull() && isAddressBlocked( NetworkAddress( peer.first, peer.second ) );
    const bool is_not_listed = !peer.first.isNull() && !is_blocked && !m_listedHosts.allowsLinkWith( peer_host );
    if( is_not_listed && mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedLinkRefused(); // closed here, so acceptNativeDescriptor() never counts it again
    const char* refusal = peer.first.isNull() ? "its address could not be read"
                        : is_blocked ? "blocked"
                        : is_not_listed ? "not on the administrator's list"
                        : handshaking_from_host >= c_maxConnectionsInHandshakePerHost ? "too many from that host are still handshaking"
                        : not_ready_inbound >= liveConnectionConfig().inboundNotReadyMax ? "too many accepted connections are not ready for use yet"
                        : nullptr;
    if( refusal != nullptr )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing inbound connection from" << qPrintable( peer.first.toString() ) << "before it is classified --" << refusal;
      LegacyInboundSniffer::closeDescriptor( socket_descriptor );
      return;
    }
    mp_legacySniffer->classify( socket_descriptor, peer_host ); // continues in onInboundClassified()
    return;
  }
#endif

  acceptNativeDescriptor( socket_descriptor );
}

qsizetype NetworkManager::handshakingFrom( const QHostAddress& host, const Connection* except ) const
{
  // **One count for every door**: a 5.x handshake or a file-port request leaves the sniffer's count when it is
  // classified, and must not leave the cap with it.
  qsizetype count = std::ranges::count_if( m_connections, [ except, &host ]( const Connection* other )
  {
    return other != except && !other->isReadyForUse() && NetworkAddress::normalizedHostAddress( other->peerAddress() ) == host;
  } );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacySniffer )
    count += mp_legacySniffer->pendingFrom( host );
  if( mp_legacyManager )
    count += mp_legacyManager->notReadyFrom( host );
#endif
  return count;
}

qsizetype NetworkManager::inboundNotReady( const Connection* except ) const
{
  qsizetype count = std::ranges::count_if( m_connections, [ except ]( const Connection* other )
  {
    return other != except && other->isServerSocket() && !other->isReadyForUse();
  } );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacySniffer )
    count += mp_legacySniffer->pendingCount();
  if( mp_legacyManager )
    count += mp_legacyManager->notReadyInboundCount();
#endif
  return count;
}

QString NetworkManager::legacyFilePortRefusal( const QHostAddress& host, quint16 port ) const
{
  const NetworkAddress address( host, port );
  if( isAddressBlocked( address ) )
    return QStringLiteral( "blocked" );
  if( !m_listedHosts.allowsLinkWith( host ) )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedLinkRefused();
    return QStringLiteral( "not on the administrator's list" );
  }
  if( handshakingFrom( host ) >= c_maxConnectionsInHandshakePerHost )
    return QStringLiteral( "too many from that host are still handshaking" );
  if( inboundNotReady() >= liveConnectionConfig().inboundNotReadyMax )
    return QStringLiteral( "too many accepted connections are not ready for use yet" );
  return QString();
}

void NetworkManager::acceptNativeDescriptor( qintptr socket_descriptor )
{
  Connection* connection = createConnection();
  connection->initSocket( socket_descriptor );

  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteInboundAccepted();

  if( isAddressBlocked( connection->networkAddress() ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing inbound connection from blocked address"
                          << qPrintable( connection->networkAddress().toString() );
    removeConnection( connection );
    return;
  }
  if( !m_listedHosts.allowsLinkWith( connection->networkAddress().hostAddress() ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing inbound connection from" << qPrintable( connection->networkAddress().toString() )
                          << "-- not on the administrator's list";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedLinkRefused();
    removeConnection( connection );
    return;
  }

  const QHostAddress peer_host = NetworkAddress::normalizedHostAddress( connection->peerAddress() );
  const qsizetype handshaking_from_host = handshakingFrom( peer_host, connection );
  // **A host that keeps sending Hellos that do not open has one handshake
  // at a time**, and its refusals are held (onConnectionHelloNotOpened()):
  // its guesses go no faster than one per hold.
  const Connection::Config config = liveConnectionConfig();
  const bool is_slowed = config.helloRefusalDelayMsecs > 0 && m_helloRefusalClock.isValid()
                         && m_helloRefusals.isInsisting( peer_host, m_helloRefusalClock.elapsed(), helloRefusalParams( config ) );
  // **And every host together**: a connection waiting for its identity is
  // counted too, and on IPv6 a source address costs nothing.
  const qsizetype not_ready_inbound = inboundNotReady( connection );
  if( not_ready_inbound >= config.inboundNotReadyMax )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing inbound connection from" << qPrintable( connection->networkAddress().toString() )
                            << "--" << not_ready_inbound << "accepted connection(s) are not ready for use yet";
    removeConnection( connection );
    return;
  }
  if( handshaking_from_host >= ( is_slowed ? 1 : c_maxConnectionsInHandshakePerHost ) )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing inbound connection from" << qPrintable( connection->networkAddress().toString() )
                            << "--" << handshaking_from_host << "connection(s) from that host are still handshaking";
    removeConnection( connection );
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "accepted inbound connection from"
                        << qPrintable( connection->networkAddress().toString() );
}

void NetworkManager::blockAddress( const NetworkAddress& blocked_address )
{
  if( isAddressBlocked( blocked_address ) )
    return;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "blocking address" << qPrintable( blocked_address.toString() );
  m_blockedAddresses.append( blocked_address );
}

void NetworkManager::unblockAddress( const NetworkAddress& blocked_address )
{
  const qsizetype removed_count = m_blockedAddresses.removeIf( [ &blocked_address ]( const NetworkAddress& entry )
  {
    return entry.hostAddress().isEqual( blocked_address.hostAddress(), QHostAddress::TolerantConversion )
        && entry.isHostPortValid() == blocked_address.isHostPortValid()
        && ( !entry.isHostPortValid() || entry.hostPort() == blocked_address.hostPort() );
  } );

  if( removed_count > 0 )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "unblocked address" << qPrintable( blocked_address.toString() );
}

QList<NetworkAddress> NetworkManager::blockedAddresses() const
{
  return m_blockedAddresses;
}

bool NetworkManager::isAddressBlocked( const NetworkAddress& candidate_address ) const
{
  for( const NetworkAddress& blocked : m_blockedAddresses )
  {
    if( !blocked.hostAddress().isEqual( candidate_address.hostAddress(), QHostAddress::TolerantConversion ) )
      continue;

    if( !blocked.isHostPortValid() || blocked.hostPort() == candidate_address.hostPort() )
      return true;
  }
  return false;
}

bool NetworkManager::isAddressRefused( const NetworkAddress& network_address ) const
{
  return isAddressBlocked( network_address ) || !m_listedHosts.allowsLinkWith( network_address.hostAddress() );
}

bool NetworkManager::isAnnounceRefused( const QHostAddress& address ) const
{
  if( !m_listedHosts.allowsAnnounceTo( address ) )
    return true;
  return std::ranges::any_of( m_blockedAddresses, [ &address ]( const NetworkAddress& blocked )
  {
    return blocked.hostAddress().isEqual( address, QHostAddress::TolerantConversion );
  } );
}

void NetworkManager::onPeerAnnounced( const NetworkAddress& network_address, const QHostAddress& destination_address, const QUuid& peer_uuid )
{
  // Ours, never a broadcast or a group: a broadcast address is no address
  // of an interface. Enumerated only here, for an Announce worth a dial.
  const bool addressed_to_us = !destination_address.isNull() && !destination_address.isMulticast()
                               && SmartHostAddressChoice::isOwnAddress( destination_address, QNetworkInterface::allAddresses() );
  if( addressed_to_us )
    m_unicastAnnouncedAddresses.insert( network_address.toString() );
  else
    m_unicastAnnouncedAddresses.remove( network_address.toString() ); // the latest Announce says how the peer is found
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discovered peer at" << qPrintable( network_address.toString() );
  attemptConnectionTo( network_address, DialReason::Discovery, peer_uuid );
}

void NetworkManager::onPeerFound( const NetworkAddress& network_address )
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discovered peer at" << qPrintable( network_address.toString() );
  attemptConnectionTo( network_address, DialReason::Discovery );
}

void NetworkManager::connectToAddress( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid )
{
  // The person who asked is told why nothing happens; any other reason is refused where every dial is (isWorthDialing()).
  if( reason == DialReason::Manual && !m_listedHosts.allowsLinkWith( network_address.hostAddress() ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing to dial" << qPrintable( network_address.toString() ) << "by hand -- not on the administrator's list";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedLinkRefused();
    emit manualDialRefused( network_address );
    return;
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager && m_legacyAddresses.contains( network_address ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "asked to connect to legacy address" << qPrintable( network_address.toString() );
    attemptLegacyConnectionTo( network_address );
    return;
  }
#endif

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "asked to connect to" << qPrintable( network_address.toString() )
                        << "-- reason" << dialReasonName( reason );
  attemptConnectionTo( network_address, reason, peer_uuid );
}

void NetworkManager::connectToHost( const HostEndpoint& endpoint, DialReason reason )
{
  if( !endpoint.isValid() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "asked to connect to" << qPrintable( endpoint.host ) << "-- neither an address nor a host name";
    return;
  }

  const quint16 port = endpoint.port != 0 ? endpoint.port : m_defaultListenPort;
  if( endpoint.isLiteralAddress() )
  {
    connectToAddress( NetworkAddress( QHostAddress( endpoint.host ), port ), reason );
    announceTo( { QHostAddress( endpoint.host ) }, endpoint.host );
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "looking up" << qPrintable( endpoint.host ) << "to connect to it -- reason" << dialReasonName( reason );
  const QString host_name = endpoint.host;
  lookUpHost( host_name, [ this, host_name, port, reason ]( const QList<QHostAddress>& addresses )
  {
    const QHostAddress chosen = SmartHostAddressChoice::choose( addresses, m_preferIPv6, ownAddressesOn( port, m_listenPort ) );
    if( chosen.isNull() )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "found no address to dial for" << qPrintable( host_name ) << "among" << addresses.size()
                            << "-- unknown, unreachable, or this installation itself";
      emit hostNotFound( host_name, reason );
      return;
    }

    const NetworkAddress network_address( chosen, port );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "looked up" << qPrintable( host_name ) << "as" << qPrintable( network_address.toString() );
    m_hostNamesByAddress.insert( network_address.toString(), host_name );
    emit hostLookedUp( host_name, network_address, reason );
    connectToAddress( network_address, reason );
    announceTo( addresses, host_name );
  } );
}

void NetworkManager::startConnectionTestDial( const QUuid& test_id, const HostEndpoint& endpoint )
{
  if( !endpoint.isValid() )
  {
    emit connectionTestLookedUp( test_id, {}, NetworkAddress(), false );
    return;
  }

  const quint16 port = endpoint.port != 0 ? endpoint.port : m_defaultListenPort;
  const auto dial_chosen = [ this, test_id, port ]( const QList<QHostAddress>& addresses )
  {
    // The same choice connectToHost() makes: the preferred family first,
    // and never this installation itself on our own port.
    const QHostAddress chosen = SmartHostAddressChoice::choose( addresses, m_preferIPv6, ownAddressesOn( port, m_listenPort ) );
    const QList<QHostAddress> own_addresses = QNetworkInterface::allAddresses();
    const auto is_own = [ &own_addresses ]( const QHostAddress& address ) { return address.isLoopback() || own_addresses.contains( address ); };
    const bool is_this_device = chosen.isNull() ? ( !addresses.isEmpty() && std::ranges::all_of( addresses, is_own ) ) : is_own( chosen );
    const NetworkAddress network_address = chosen.isNull() ? NetworkAddress() : NetworkAddress( chosen, port );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection test" << qPrintable( test_id.toString( QUuid::WithoutBraces ) ) << "looked up"
                          << addresses.size() << "address(es), dials" << qPrintable( chosen.isNull() ? QStringLiteral( "nothing" ) : network_address.toString() );
    emit connectionTestLookedUp( test_id, addresses, network_address, is_this_device );
    if( !chosen.isNull() )
      dialForConnectionTest( test_id, network_address );
  };

  if( endpoint.isLiteralAddress() )
  {
    dial_chosen( { QHostAddress( endpoint.host ) } );
    return;
  }
  lookUpHost( endpoint.host, dial_chosen );
}

void NetworkManager::dialForConnectionTest( const QUuid& test_id, const NetworkAddress& network_address )
{
  if( isAddressBlocked( network_address ) || !m_listedHosts.allowsLinkWith( network_address.hostAddress() ) )
  {
    emit connectionTestDialRefused( test_id, isAddressBlocked( network_address ) );
    return;
  }

  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( connection->networkAddress() == network_address && connection->isReadyForUse() && !m_closingConnections.contains( connection ) )
    {
      emit connectionTestAlreadyConnected( test_id, connection->userId(), connection->linkId() );
      return;
    }
  }
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager && mp_legacyManager->hasConnectionTo( network_address ) )
  {
    emit connectionTestLegacyAnswered( test_id );
    return;
  }
#endif

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection test" << qPrintable( test_id.toString( QUuid::WithoutBraces ) ) << "dials" << qPrintable( network_address.toString() );
  Connection* connection = createConnection();
  connection->setForConnectionTest( true );
  ConnectionTestDial dial;
  dial.testId = test_id;
  dial.clock.start();
  m_connectionTestDials.insert( connection, dial );
  connect( connection, &QAbstractSocket::connected, this, [ this, connection ]()
  {
    const auto it = m_connectionTestDials.find( connection );
    if( it != m_connectionTestDials.end() && it->connectMsecs < 0 )
      it->connectMsecs = it->clock.elapsed();
  } );
  // May fail synchronously: forgetConnectionState() then reports the end
  // from inside this call, which is fine -- every receiver is queued.
  connection->connectToNetworkAddress( network_address );
}

void NetworkManager::endConnectionTestLink( const QUuid& test_id )
{
  for( auto it = m_connectionTestDials.begin(); it != m_connectionTestDials.end(); ++it )
  {
    if( it->testId != test_id )
      continue;
    Connection* connection = it.key();
    // Forgotten first: the close that follows is ours, not the peer's.
    m_connectionTestDials.erase( it );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection test" << qPrintable( test_id.toString( QUuid::WithoutBraces ) ) << "is over -- closing its link to"
                          << qPrintable( connection->networkAddress().toString() );
    if( connection->isConnected() )
      connection->sendBye( LinkByeReason::LinkClosed );
    else
      connection->abort();
    return;
  }
}

void NetworkManager::probeWayBack( const QUuid& test_id, const NetworkAddress& network_address, int timeout_msecs )
{
  if( !network_address.isHostAddressValid() || !network_address.isHostPortValid() || isAddressRefused( network_address ) )
  {
    emit wayBackProbed( test_id, ConnectionTestWayBack::NotTried, -1 );
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection test" << qPrintable( test_id.toString( QUuid::WithoutBraces ) ) << "tries the way back to"
                        << qPrintable( network_address.toString() );
  QTcpSocket* socket = new QTcpSocket( this );
  QTimer* timer = new QTimer( socket );
  timer->setSingleShot( true );
  auto clock = std::make_shared<QElapsedTimer>();
  clock->start();
  auto finished = std::make_shared<bool>( false );
  const auto finish = [ this, test_id, socket, clock, finished ]( ConnectionTestWayBack way_back )
  {
    if( *finished )
      return;
    *finished = true;
    const qint32 msecs = static_cast<qint32>( clock->elapsed() );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection test" << qPrintable( test_id.toString( QUuid::WithoutBraces ) ) << "way back:"
                          << connectionTestWayBackName( way_back ) << "in" << msecs << "ms";
    socket->abort();
    socket->deleteLater();
    emit wayBackProbed( test_id, way_back, msecs );
  };
  connect( socket, &QAbstractSocket::connected, this, [ finish ]() { finish( ConnectionTestWayBack::Connected ); } );
  connect( socket, &QAbstractSocket::errorOccurred, this, [ finish ]( QAbstractSocket::SocketError socket_error )
  {
    switch( socket_error )
    {
    case QAbstractSocket::ConnectionRefusedError:
    case QAbstractSocket::RemoteHostClosedError:
      finish( ConnectionTestWayBack::Refused );
      return;
    case QAbstractSocket::SocketTimeoutError:
      finish( ConnectionTestWayBack::NoAnswer );
      return;
    default:
      finish( ConnectionTestWayBack::Unreachable );
      return;
    }
  } );
  connect( timer, &QTimer::timeout, this, [ finish ]() { finish( ConnectionTestWayBack::NoAnswer ); } );
  timer->start( std::max( 1, timeout_msecs ) );
  socket->connectToHost( network_address.hostAddress(), network_address.hostPort() );
}

void NetworkManager::announceTo( const QList<QHostAddress>& addresses, const QString& host )
{
  if( !m_announcer.isAnnouncing() || m_announcer.lastAnnounceDatagram().isEmpty() )
    return;
  const QHostAddress chosen = SmartHostAddressChoice::choose( addresses, m_preferIPv6, ownAddressesOn( m_broadcastPort, m_broadcastPort ) );
  if( chosen.isNull() )
    return; // this machine: our own discovery port is ourselves
  if( isUnicastAnnounceSkipped( chosen ) )
    return; // blocked, off the administrator's list, or linked already
  if( !m_unicastAnnounce.claim( chosen ) )
    return; // already announced to in this round
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "also announces to" << qPrintable( host ) << "at" << qPrintable( NetworkAddress( chosen, m_broadcastPort ).toString() );
  announceRoundUnicast( chosen, m_broadcastPort, legacyRidesRoundUnicast() );
}

void NetworkManager::setHostsToContact( const QList<HostToContact>& hosts )
{
  m_hostsToContact = hosts;
  refreshContactedHosts();
}

void NetworkManager::setAddedHosts( const QList<HostToContact>& hosts )
{
  m_addedHosts = hosts;
  m_subnetLinesReported = false; // what the networks cover changed: said again
  refreshContactedHosts();
}

void NetworkManager::refreshContactedHosts()
{
  ListedHostsPolicy contacted( HostsPolicy(), hostsToContact() ); // only its matching: a host is listed whatever the switches
  contacted.keepLookupsOf( m_contactedHosts );
  m_contactedHosts = contacted;
}

QList<HostToContact> NetworkManager::hostsToContact() const
{
  QList<HostToContact> hosts = m_hostsToContact;
  for( const HostToContact& added : m_addedHosts )
  {
    if( added.way == HostToContact::Way::Subnet && !m_listedHosts.asksAddedNetworks() )
      continue;
    if( !std::ranges::any_of( m_hostsToContact, [ &added ]( const HostToContact& listed ) { return listed.isSameAs( added ); } ) )
      hosts.append( added );
  }
  return hosts;
}

void NetworkManager::setListedHostsPolicy( const ListedHostsPolicy& policy )
{
  m_listedHosts = policy;
  refreshContactedHosts();
  applyLegacyGroupListening();
}

void NetworkManager::lookUpHost( const QString& host_name, std::function<void( const QList<QHostAddress>& )> on_found )
{
  const quint64 round = m_hostLookupRound;
  QHostInfo::lookupHost( host_name, this, [ this, round, host_name, on_found = std::move( on_found ) ]( const QHostInfo& host_info )
  {
    if( round != m_hostLookupRound )
      return; // stopped since: the answer belongs to a network we have left
    if( host_info.error() != QHostInfo::NoError )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "could not look up" << qPrintable( host_info.hostName() ) << "--" << qPrintable( host_info.errorString() );
    const QList<QHostAddress> addresses = host_info.error() == QHostInfo::NoError ? host_info.addresses() : QList<QHostAddress>();
    // Before on_found(): a listed name's dial or Announce is judged by what it resolved to now.
    m_listedHosts.noteLookedUp( host_name, addresses );
    m_contactedHosts.noteLookedUp( host_name, addresses );
    on_found( addresses );
  } );
}

QList<QHostAddress> NetworkManager::ownAddressesOn( quint16 port, quint16 own_port ) const
{
  if( port != own_port )
    return {}; // another port: another installation, even on this machine
  return QNetworkInterface::allAddresses();
}

void NetworkManager::contactHosts()
{
  ++m_contactRound;
  m_announceTargets.clear();
  dialHostsToContact();
  const QList<HostToContact> hosts = hostsToContact();
  for( const HostToContact& host : hosts )
  {
    if( host.way != HostToContact::Way::Announce )
      continue; // dialed, or announced to by its run with every "new here" Announce (startSubnetLinesRun())

    if( !m_announcer.isAnnouncing() )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not announcing to" << qPrintable( host.endpoint.toString() ) << "-- this node announces nothing (discovery off)";
      continue;
    }

    const quint16 port = host.endpoint.port != 0 ? host.endpoint.port : m_broadcastPort;
    if( host.endpoint.isLiteralAddress() )
    {
      addAnnounceTarget( { QHostAddress( host.endpoint.host ) }, port, host.endpoint.host );
      continue;
    }

    const quint64 contact_round = m_contactRound;
    const QString host_name = host.endpoint.host;
    lookUpHost( host_name, [ this, contact_round, port, host_name ]( const QList<QHostAddress>& addresses )
    {
      if( contact_round == m_contactRound )
        addAnnounceTarget( addresses, port, host_name );
    } );
  }
}

void NetworkManager::dialHostsToContact()
{
  const QList<HostToContact> hosts = hostsToContact();
  for( const HostToContact& host : hosts )
  {
    if( host.way == HostToContact::Way::Dial )
      connectToHost( host.endpoint, DialReason::KnownAddress );
  }
}

void NetworkManager::searchOneNetwork( const HostToContact& network, quint32 ask )
{
  m_searchAsk = ask;
  if( m_isDark || !m_announcer.isAnnouncing() || m_announcer.lastAnnounceDatagram().isEmpty() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not searching" << qPrintable( network.toLine() ) << "-- this node announces nothing now";
    reportSearch( SearchRunProgress::Phase::NothingToAsk );
    return;
  }

  reportRoundUnicastsLost();
  m_unicastAnnounce.beginRound( SmartUnicastAnnounce::RoundStart::Asked );
  m_roundAsked = true;
  const QList<QHostAddress> targets = SmartUnicastAnnounce::subnetLineTargets( { { QHostAddress( network.endpoint.host ), network.prefixLength } }, m_subnetLinesMaxNetworks );
  if( !m_unicastAnnounce.startRun( SmartUnicastAnnounce::Kind::SubnetLine, targets ) )
  {
    for( const QHostAddress& target : targets )
      m_unicastAnnounce.addToRun( SmartUnicastAnnounce::Kind::SubnetLine, target );
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces by unicast to" << targets.size() << "address(es) of" << qPrintable( network.toLine() ) << "-- just added";
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  sendLegacyBeepTo( NetworkAddress( subnetLineBroadcast( network ), m_broadcastPort ) ); // as 5.x to its own lines
#endif
  armUnicastAnnounceTimer();
  if( !m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SubnetLine ) )
    reportSearch( SearchRunProgress::Phase::NothingToAsk );
  else if( m_searchPhase == SearchRunProgress::Phase::Asking || m_searchPhase == SearchRunProgress::Phase::None || m_searchPhase == SearchRunProgress::Phase::Answers )
  {
    m_searchAnswersTimer.stop();
    reportSearch( SearchRunProgress::Phase::Asking );
  }
  else
    reportSearch( m_searchPhase ); // a search waiting for its own Announce: this run is part of it
}

void NetworkManager::addAnnounceTarget( const QList<QHostAddress>& addresses, quint16 port, const QString& host )
{
  const QHostAddress chosen = SmartHostAddressChoice::choose( addresses, m_preferIPv6, ownAddressesOn( port, m_broadcastPort ) );
  if( chosen.isNull() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "has no address to announce to for" << qPrintable( host ) << "-- unknown, or this installation itself";
    return;
  }
  if( isAnnounceRefused( chosen ) )
  {
    // A block wins over a host to contact, whichever file wrote either.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "does not announce to" << qPrintable( host ) << "at" << qPrintable( chosen.toString() )
                          << "-- blocked, or not on the administrator's list";
    return;
  }

  const NetworkAddress target( chosen, port );
  if( m_announceTargets.contains( target ) )
    return;
  m_announceTargets.append( target );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces to" << qPrintable( host ) << "at" << qPrintable( target.toString() );
  // The burst began before the lookup ended: the Announce it sent last is
  // what the host would have heard.
  if( !m_announcer.lastAnnounceDatagram().isEmpty() && m_unicastAnnounce.claim( target.hostAddress() ) )
  {
    announceRoundUnicast( target.hostAddress(), target.hostPort(), false );
    sendLegacyBeepTo( target );
  }
}

void NetworkManager::announceToSavedAddresses( const QList<KnownAddress>& rows )
{
  m_savedAnnounceRows = rows;
  // Core waits for an answer only where an Announce can leave: the rest are
  // dialed now, as if nothing were announced at all.
  const QList<KnownAddress> not_announced = savedRowsNotAnnounced( rows );
  // The start burst's first Announce usually left already: this round gets them now.
  if( m_announcer.isAnnouncing() && !m_announcer.lastAnnounceDatagram().isEmpty() )
    startSavedAddressesRun();
  if( !not_announced.isEmpty() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "can announce to" << ( rows.size() - not_announced.size() ) << "of" << rows.size()
                          << "saved address(es) -- discovery off, no discovery socket of their family, our own, blocked or past the cap";
    emit savedAddressesNotAnnounced( not_announced );
  }
}

QList<KnownAddress> NetworkManager::savedRowsNotAnnounced( const QList<KnownAddress>& rows ) const
{
  // A name's family is known only once it is looked up: any discovery
  // socket is enough to wait for it (a lookup that ends with nothing to
  // announce to says so then, from startSavedAddressesRun()).
  const bool any_discovery_socket = m_isDiscoveryEnabled && ( m_broadcaster.isActive() || isIPv6DiscoverySocketOpen() );
  QSet<QString> announced_keys;
  if( any_discovery_socket )
  {
    const QList<KnownAddress> chosen = m_unicastAnnounce.savedRowsToAnnounce( rows );
    for( const KnownAddress& row : chosen )
    {
      if( !row.hostName.isEmpty() || canAnnounceUnicastTo( row.networkAddress.hostAddress() ) )
        announced_keys.insert( SmartUnicastAnnounce::savedRowKey( row ) );
    }
  }

  QList<KnownAddress> not_announced;
  for( const KnownAddress& row : rows )
  {
    if( !announced_keys.contains( SmartUnicastAnnounce::savedRowKey( row ) ) )
      not_announced.append( row );
  }
  return not_announced;
}

void NetworkManager::startSavedAddressesRun()
{
  if( m_savedAnnounceRows.isEmpty() || m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SavedAddresses ) )
    return;

  const QList<KnownAddress> chosen = m_unicastAnnounce.savedRowsToAnnounce( m_savedAnnounceRows );
  QList<QHostAddress> literal_targets;
  const quint64 contact_round = m_contactRound;
  for( const KnownAddress& row : chosen )
  {
    if( row.hostName.isEmpty() )
    {
      literal_targets.append( row.networkAddress.hostAddress() );
      continue;
    }

    const QString host_name = row.hostName;
    const QString key = SmartUnicastAnnounce::savedRowKey( row );
    lookUpHost( host_name, [ this, contact_round, host_name, key ]( const QList<QHostAddress>& addresses )
    {
      if( contact_round != m_contactRound )
        return; // looked up for an older round
      const QHostAddress chosen_address = SmartHostAddressChoice::choose( addresses, m_preferIPv6, ownAddressesOn( m_broadcastPort, m_broadcastPort ) );
      if( chosen_address.isNull() || !canAnnounceUnicastTo( chosen_address ) )
      {
        // Nothing will leave for this name: its dial need not wait (Core
        // ignores the rows it no longer waits for).
        QList<KnownAddress> not_announced;
        for( const KnownAddress& saved_row : std::as_const( m_savedAnnounceRows ) )
        {
          if( SmartUnicastAnnounce::savedRowKey( saved_row ) == key )
            not_announced.append( saved_row );
        }
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "has nothing to announce to for" << qPrintable( host_name );
        if( !not_announced.isEmpty() )
          emit savedAddressesNotAnnounced( not_announced );
        return;
      }
      m_unicastAnnounce.addToRun( SmartUnicastAnnounce::Kind::SavedAddresses, chosen_address );
      armUnicastAnnounceTimer();
    } );
  }

  m_unicastAnnounce.startRun( SmartUnicastAnnounce::Kind::SavedAddresses, literal_targets );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces by unicast to" << chosen.size() << "of" << m_savedAnnounceRows.size()
                        << "saved address(es)," << ( chosen.size() - literal_targets.size() ) << "looked up first";
  armUnicastAnnounceTimer();
}

void NetworkManager::startSubnetLinesRun()
{
  QList<QPair<QHostAddress, int>> subnets;
  QStringList lines;
  const QList<HostToContact> hosts = hostsToContact();
  for( const HostToContact& host : hosts )
  {
    if( host.way != HostToContact::Way::Subnet )
      continue;
    subnets.append( { QHostAddress( host.endpoint.host ), host.prefixLength } );
    lines.append( QStringLiteral( "%1/%2" ).arg( host.endpoint.host ).arg( host.prefixLength ) );
  }
  if( subnets.isEmpty() )
    return;

  QList<SmartUnicastAnnounce::SubnetLineCoverage> coverage;
  const QList<QHostAddress> targets = SmartUnicastAnnounce::subnetLineTargets( subnets, m_subnetLinesMaxNetworks, &coverage );
  // What the lines cover is said once per network thread: it changes only with the file or the cap.
  if( !std::exchange( m_subnetLinesReported, true ) )
  {
    for( qsizetype i = 0; i < lines.size(); ++i )
    {
      const SmartUnicastAnnounce::SubnetLineCoverage& covered = coverage.at( i );
      if( covered.leftOut > 0 )
        qCWarning( lcNetwork ) << qPrintable( objectName() ) << "announces to" << covered.networks << "/24(s) of the listed network" << qPrintable( lines.at( i ) )
                                << "and leaves out" << covered.leftOut << "-- at most" << m_subnetLinesMaxNetworks << "/24s for all subnet lines";
      else
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces to" << covered.networks << "/24(s) of the listed network" << qPrintable( lines.at( i ) );
    }
  }
  if( targets.isEmpty() )
    return;
  if( !m_unicastAnnounce.startRun( SmartUnicastAnnounce::Kind::SubnetLine, targets ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "is still announcing to the listed networks -- the new round adds nothing to that run";
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces by unicast to" << targets.size() << "address(es) of the listed networks";
  armUnicastAnnounceTimer();
}

void NetworkManager::startOwnSubnetRun()
{
  const SearchDistance distance = std::exchange( m_armedSearchDistance, SearchDistance::Near );
  const auto targets_at = [ this ]( SearchDistance at )
  {
    return SmartUnicastAnnounce::searchTargets( m_ownSubnets, m_searchAnnounceConfig, at, m_listedHosts.searchesBeyondOwnNetwork() );
  };
  const QList<QHostAddress> targets = targets_at( distance );
  const int blocks = SmartUnicastAnnounce::searchBlocks( m_searchAnnounceConfig, distance );
  if( targets.isEmpty() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces to no address of its own subnet -- distance" << static_cast<int>( distance )
                          << "covers" << blocks << "/24(s), or no IPv4 subnet of /30 or wider joined";
    return;
  }

  if( m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::OwnSubnet ) )
  {
    if( distance <= m_runningSearchDistance )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "is still announcing to its own subnet as far -- the search adds nothing to that run";
      return;
    }
    // Farther: only what lies beyond the running run's addresses.
    const QList<QHostAddress> running_targets = targets_at( m_runningSearchDistance );
    const QSet<QHostAddress> already( running_targets.cbegin(), running_targets.cend() );
    int added = 0;
    for( const QHostAddress& target : targets )
    {
      if( !already.contains( target ) )
      {
        m_unicastAnnounce.addToRun( SmartUnicastAnnounce::Kind::OwnSubnet, target );
        ++added;
      }
    }
    m_runningSearchDistance = distance;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "widens its own-subnet run by" << added << "address(es) -- distance" << static_cast<int>( distance );
    armUnicastAnnounceTimer();
    return;
  }

  cutOwnSubnetRunShort(); // a finished run still waiting for its answers says nothing: this search asks again
  m_unicastAnnounce.startRun( SmartUnicastAnnounce::Kind::OwnSubnet, targets );
  m_ownSubnetRunGoing = true;
  m_runningSearchDistance = distance;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "announces by unicast to" << targets.size() << "address(es) around its own, distance"
                       << static_cast<int>( distance ) << "--" << blocks << "/24(s)";
  armUnicastAnnounceTimer();
}

void NetworkManager::cutOwnSubnetRunShort()
{
  if( m_ownSubnetRunGoing )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "own-subnet run cut short after" << m_ownSubnetRunSent << "address(es) -- nothing said of it";
  m_ownSubnetRunEndTimer.stop();
  m_ownSubnetRunGoing = false;
  m_ownSubnetRunSent = 0;
  m_ownSubnetRunAnswered = 0;
}

void NetworkManager::dispatchUnicastAnnounces()
{
  if( !m_announcer.isAnnouncing() || m_announcer.lastAnnounceDatagram().isEmpty() )
  {
    m_unicastAnnounce.stop(); // nothing to say: announcing stopped meanwhile
    cutOwnSubnetRunShort();
    if( m_searchPhase != SearchRunProgress::Phase::None )
      reportSearch( SearchRunProgress::Phase::Cut );
    return;
  }

  const bool saved_addresses_running = m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SavedAddresses );
  m_unicastAnnounce.setDatagramsPerTarget( unicastDatagramsPerTarget() );
  const QList<SmartUnicastAnnounce::Due> due = m_unicastAnnounce.takeDue( [ this ]( const QHostAddress& address ) { return isUnicastAnnounceSkipped( address ); } );
  for( const SmartUnicastAnnounce::Due& target : due )
  {
    // A subnet line's run carries the old datagram at a start's round too: 5.x lines name the far /24s of a VPN.
    announceRoundUnicast( target.address, m_broadcastPort,
                          legacyRidesRoundUnicast() || ( target.kind == SmartUnicastAnnounce::Kind::SubnetLine && legacySweepsSubnetLines() ),
                          target.kind == SmartUnicastAnnounce::Kind::SavedAddresses && !m_roundAsked );
    if( target.kind == SmartUnicastAnnounce::Kind::OwnSubnet && m_ownSubnetRunGoing )
      ++m_ownSubnetRunSent;
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteUnicastAnnounceSent( target.kind );
  }
  armUnicastAnnounceTimer();
  // Its last address sent: the answers get their wait, then the run is said finished.
  if( m_ownSubnetRunGoing && !m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::OwnSubnet ) && !m_ownSubnetRunEndTimer.isActive() )
    m_ownSubnetRunEndTimer.start( std::max( 0, m_searchAnnounceConfig.ownSubnetRunAnswerWaitMsecs ) );
  followSearch();
  if( saved_addresses_running && !m_unicastAnnounce.isRunning( SmartUnicastAnnounce::Kind::SavedAddresses ) )
    emit savedAddressesAnnounced(); // the last one left: Core's wait for the answers starts now
}

void NetworkManager::armUnicastAnnounceTimer()
{
  m_unicastAnnounce.setDatagramsPerTarget( unicastDatagramsPerTarget() );
  const std::optional<qint64> next_due_msecs = m_unicastAnnounce.msecsUntilNextDue();
  if( !next_due_msecs.has_value() )
  {
    reportRoundUnicastsLost();
    m_unicastAnnounceTimer.stop();
    return;
  }
  m_unicastAnnounceTimer.start( static_cast<int>( std::min<qint64>( *next_due_msecs, std::numeric_limits<int>::max() ) ) );
}

bool NetworkManager::isIPv6DiscoverySocketOpen() const noexcept
{
  return m_ipv6Announcer.isActiveV6() || m_multicaster.isActiveV6();
}

bool NetworkManager::canAnnounceUnicastTo( const QHostAddress& address ) const
{
  if( !m_isDiscoveryEnabled )
    return false;
  const bool is_ipv4 = NetworkAddress::normalizedHostAddress( address ).protocol() == QAbstractSocket::IPv4Protocol;
  if( is_ipv4 ? !m_broadcaster.isActive() : !isIPv6DiscoverySocketOpen() )
    return false; // no socket of its family to send from
  if( SmartHostAddressChoice::isOwnAddress( address, ownAddressesOn( m_broadcastPort, m_broadcastPort ) ) )
    return false;
  return !isAnnounceRefused( address );
}

bool NetworkManager::isUnicastAnnounceSkipped( const QHostAddress& address ) const
{
  if( !canAnnounceUnicastTo( address ) )
    return true;
  return std::ranges::any_of( m_connections, [ this, &address ]( const Connection* connection )
  {
    return connection->isHandshakeCompleted() && !m_closingConnections.contains( const_cast<Connection*>( connection ) )
        && connection->networkAddress().hostAddress().isEqual( address, QHostAddress::TolerantConversion );
  } );
}

void NetworkManager::setJoinedNetworks( const QList<JoinedNetwork>& joined_networks )
{
  m_interfaceClasses.clear(); // an index may name another interface now
  QList<QNetworkAddressEntry> own_subnets;
  QStringList network_ids;
  QStringList local_addresses;
  for( const JoinedNetwork& network : joined_networks )
  {
    own_subnets.append( network.addressEntries );
    // IPv4, and IPv6 link-local only: what our datagrams leave from. A
    // global IPv6 address rotates by itself (privacy extensions) and nobody
    // is told to dial it by an Announce.
    for( const QNetworkAddressEntry& entry : network.addressEntries )
    {
      if( entry.ip().protocol() == QAbstractSocket::IPv4Protocol || entry.ip().isLinkLocal() )
        local_addresses.append( entry.ip().toString() );
    }
    // A network without an id yet (on Linux: the gateway's MAC not in the
    // ARP cache, filled in by a later refresh) is not another network.
    if( !network.networkId.isEmpty() )
      network_ids.append( network.networkId );
  }
  network_ids.sort();
  m_dialer.setOwnSubnets( own_subnets );
  // **Deliberately the IPv4 addresses, not the networks' ids nor IPv6**: they
  // are what a search's targets come from; an id is filled in late or
  // flickers, an IPv6 privacy address rotates by itself.
  const auto swept_subnets = []( const QList<QNetworkAddressEntry>& entries )
  {
    QSet<std::pair<quint32, int>> subnets;
    for( const QNetworkAddressEntry& entry : entries )
    {
      if( entry.ip().protocol() == QAbstractSocket::IPv4Protocol )
        subnets.insert( { entry.ip().toIPv4Address(), entry.prefixLength() } );
    }
    return subnets;
  };
  const bool subnets_changed = swept_subnets( m_ownSubnets ) != swept_subnets( own_subnets );
  m_ownSubnets = own_subnets;
  if( subnets_changed && m_searchPhase != SearchRunProgress::Phase::None )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "our own subnets changed during a search -- the addresses left were the old ones'";
    m_ownSubnetRunArmed = false;
    dropSearchRuns();
    m_searchAnswersTimer.stop();
    const int wait_msecs = std::max( 0, m_searchAnnounceConfig.searchNetworkWaitMsecs );
    if( !swept_subnets( own_subnets ).isEmpty() )
    {
      reportSearch( SearchRunProgress::Phase::NetworkChanged );
    }
    else if( wait_msecs > 0 )
    {
      // Another Wi-Fi is joined through a moment on none: the search waits for it.
      m_searchAnswersTimer.start( wait_msecs );
      reportSearch( SearchRunProgress::Phase::NetworkGone );
    }
    else
    {
      reportSearch( SearchRunProgress::Phase::NothingToAsk );
    }
  }
  m_announcer.setJoinedNetworks( joined_networks ); // one anonymous id per network: a new network, new ids
  m_joinedInterfaceNetworks.clear();
  for( const JoinedNetwork& network : joined_networks )
    m_joinedInterfaceNetworks.insert( network.interfaceIndex, network.networkId.isEmpty() ? network.name : network.networkId );
  applyLegacyGroupListening();

  // The side whose address changed (a DHCP renewal, a VPN reconnect) is found
  // again only if it announces. Same rule as the ids below: only a move between
  // two non-empty sets.
  local_addresses.sort();
  if( !local_addresses.isEmpty() )
  {
    if( !m_lastLocalAddresses.isEmpty() && m_lastLocalAddresses != local_addresses )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "our own addresses changed -- announcing again from the start burst";
      restartPresence();
    }
    m_lastLocalAddresses = local_addresses;
  }

  // **Deliberately only a move between two known sets is a change**: no
  // network at all (offline, or no id yet) neither sets nor clears the
  // baseline, so the classifier's first look, an id filled in late or
  // flickering out of the ARP cache, and coming back online on the same
  // network all keep what was learned -- while A, offline, then B is still
  // a change. Going offline empties the queue by itself (disconnectAllPeers()).
  if( network_ids.isEmpty() )
    return;
  if( !m_lastJoinedNetworkIds.isEmpty() && m_lastJoinedNetworkIds != network_ids )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the network changed (" << m_lastJoinedNetworkIds.join( QLatin1Char( ',' ) ) << "->"
                          << network_ids.join( QLatin1Char( ',' ) ) << ") -- forgetting the dial queue, every backoff and every prefix verdict";
    m_dialer.forgetNetwork();
    publishDialerState();
  }
  m_lastJoinedNetworkIds = network_ids;
  armDialTimer();
}

void NetworkManager::setKeepaliveConfig( const KeepaliveConfig& keepalive_config )
{
  m_keepaliveConfig = keepalive_config;
  m_silenceJudge.setConfig( keepalive_config );
}

KeepaliveSchedule NetworkManager::currentKeepaliveSchedule() const
{
  int native_connections = 0;
  for( const Connection* connection : std::as_const( m_connections ) )
    native_connections += connection->isHandshakeCompleted() ? 1 : 0;

  return KeepaliveSchedule( native_connections, m_keepaliveConfig.budgetPacketsPerSecond, m_keepaliveConfig.calleePingIdleMsecs,
                            m_keepaliveConfig.maxAdoptedIntervalMsecs, m_keepaliveConfig.heardPingIdleMsecs );
}

void NetworkManager::setNetworkLimitsConfig( const NetworkLimitsConfig& limits_config )
{
  m_networkLimitsConfig = limits_config;
  m_maxIdentifiedLinks = limits_config.maxIdentifiedLinks > 0 ? limits_config.maxIdentifiedLinks
                                                              : OpenFileLimit::automaticMaxIdentifiedLinks( OpenFileLimit::softLimit() );
}

int NetworkManager::maxIdentifiedLinks() const noexcept
{
  return m_maxIdentifiedLinks;
}

NetworkManager::LinkLimit NetworkManager::linkLimitRefusal( const Connection* connection, VNumber user_id, bool proves_pinned_key, bool always_admitted ) const
{
  int other_key_links = 0;
  int identified_links = 0;
  for( const Connection* other : std::as_const( m_connections ) )
  {
    if( other == connection || !other->isReadyForUse() || m_closingConnections.contains( const_cast<Connection*>( other ) ) )
      continue;
    ++identified_links;
    if( other->userId() == user_id && m_otherKeyLinks.contains( const_cast<Connection*>( other ) ) )
      ++other_key_links;
  }
  // **Deliberately even a Contact's**: a Contact's uuid is the one an
  // impostor would claim, so its links of another key stay within it.
  if( !proves_pinned_key && other_key_links >= m_networkLimitsConfig.maxOtherKeyLinksPerUser )
    return LinkLimit::OtherKeyCeiling;
  if( !always_admitted && identified_links >= m_maxIdentifiedLinks )
    return LinkLimit::Total;
  return LinkLimit::None;
}

void NetworkManager::setDialConfig( const DialConfig& dial_config )
{
  m_dialer.setConfig( dial_config );
  armDialTimer();
}

const DialConfig& NetworkManager::dialConfig() const noexcept
{
  return m_dialer.config();
}

int NetworkManager::dialsInFlight() const noexcept
{
  return m_dialer.inFlight();
}

int NetworkManager::dialQueueDepth() const noexcept
{
  return m_dialer.queueDepth();
}

void NetworkManager::attemptConnectionTo( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid )
{
  // The person asked for an address already being dialed for another
  // reason: that dial is theirs now, and how it ends is said to them
  // (manualDialUnanswered(), manualDialGaveUp()).
  if( reason == DialReason::Manual )
  {
    for( auto it = m_dialsInFlight.begin(); it != m_dialsInFlight.end(); ++it )
    {
      if( it.key()->networkAddress() == network_address && it->reason != DialReason::Manual )
      {
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dial to" << qPrintable( network_address.toString() ) << "in flight for"
                              << dialReasonName( it->reason ) << "-- asked for by hand now";
        it->reason = DialReason::Manual;
        it.key()->setDialedByHand( true );
      }
    }
  }
  // A proactive reason for an address a discovery dial is reaching: the
  // dial is that reason's now, so its failure is retried -- the
  // announcement that started it is no promise of another one.
  else if( SmartDialer::isProactive( reason ) )
  {
    for( auto it = m_dialsInFlight.begin(); it != m_dialsInFlight.end(); ++it )
    {
      if( it.key()->networkAddress() == network_address && it->reason == DialReason::Discovery )
      {
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dial to" << qPrintable( network_address.toString() ) << "in flight for Discovery -- carries"
                              << dialReasonName( reason ) << "now, retried if it fails";
        it->reason = reason;
        it.key()->setViaDiscovery( false );
        it.key()->setDialedForUnicastAnnounce( false );
      }
    }
  }

  if( !isWorthDialing( network_address, reason, peer_uuid ) )
  {
    // The one refusal that ends an attempt: the other two leave a
    // connection there (already connecting or connected), or a peer
    // still online through another link.
    if( isAddressRefused( network_address ) )
      emit dialEndedWithoutHandshake( network_address );
    return;
  }
  if( reason == DialReason::Discovery && !isNewcomerDialAllowed( network_address, peer_uuid ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() )
                          << "now -- the budget of dials to identities not yet known is spent; its next Announce asks again";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNewcomerDialRefused();
    return;
  }

  DialReason dialed_reason = reason;
  switch( m_dialer.request( network_address, reason, &dialed_reason, peer_uuid ) )
  {
  case SmartDialer::Decision::DialNow:
    startDial( SmartDialer::Dial{ network_address, dialed_reason, false, peer_uuid } );
    break;
  case SmartDialer::Decision::Queued:
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dial to" << qPrintable( network_address.toString() ) << "queued -- reason"
                          << dialReasonName( reason ) << "," << m_dialer.queueDepth() << "waiting," << m_dialer.inFlight() << "in flight";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDialDeferred();
    break;
  case SmartDialer::Decision::AlreadyQueued:
    break; // the same dial asked for again: it is counted once
  case SmartDialer::Decision::Dropped:
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dial to" << qPrintable( network_address.toString() ) << "dropped -- reason"
                          << dialReasonName( reason ) << ( m_dialer.isOnDemandOnly( network_address ) ? ", the address is on-demand only"
                                                                                                        : ", the queue is full or its on-demand floor has not passed" );
    emit dialEndedWithoutHandshake( network_address );
    break;
  }

  armDialTimer();
}

bool NetworkManager::isOnJoinedNetwork( const QHostAddress& address ) const
{
  const QHostAddress host = NetworkAddress::normalizedHostAddress( address );
  if( m_ownSubnets.isEmpty() || host.isLoopback() || ( host.protocol() == QAbstractSocket::IPv6Protocol && host.isLinkLocal() ) )
    return true;
  return std::ranges::any_of( m_ownSubnets, [ &host ]( const QNetworkAddressEntry& entry )
  {
    return entry.prefixLength() >= 0 && host.isInSubnet( entry.ip(), entry.prefixLength() );
  } );
}

bool NetworkManager::answersAnnounceFrom( const QHostAddress& host, quint16 source_port, quint16 arrival_port ) const
{
  if( m_contactedHosts.isListed( host ) )
    return true; // at its own port: a NAT may stand between
  return isOnJoinedNetwork( host ) && source_port == arrival_port;
}

bool NetworkManager::isOtherHostOnJoinedNetwork( const QHostAddress& address ) const
{
  const QHostAddress host = NetworkAddress::normalizedHostAddress( address );
  if( host.isNull() || host.isLoopback() )
    return false;
  bool on_subnet = false;
  for( const QNetworkAddressEntry& entry : m_ownSubnets )
  {
    if( NetworkAddress::normalizedHostAddress( entry.ip() ) == host )
      return false; // this machine, through another of its addresses
    if( entry.prefixLength() >= 0 && host.isInSubnet( entry.ip(), entry.prefixLength() ) )
      on_subnet = true;
  }
  return on_subnet;
}

bool NetworkManager::isNewcomerDialAllowed( const NetworkAddress& network_address, const QUuid& peer_uuid )
{
  if( !peer_uuid.isNull() && m_linkedPeerUuids.contains( peer_uuid ) )
    return true;
  if( m_unicastAnnouncedAddresses.contains( network_address.toString() ) )
    return true; // the answer to our own unicast: our search's pace bounds it
  if( !m_newcomerDialClock.isValid() )
    m_newcomerDialClock.start();
  const int discovery_in_flight = static_cast<int>( std::ranges::count_if( m_dialsInFlight, []( const DialInFlight& dial ) { return dial.reason == DialReason::Discovery; } ) );
  const DialConfig& config = m_dialer.config();
  return m_newcomerDials.take( m_newcomerDialClock.elapsed(), discovery_in_flight, config.newcomerDialBurst, config.newcomerDialsPerSecond, config.newcomerDialsInFlightMax );
}

bool NetworkManager::isWorthDialing( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid )
{
  if( m_isDark )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() ) << "-- dark since the Bye, until the resume";
    return false;
  }
  if( isAddressBlocked( network_address ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing to dial blocked address" << qPrintable( network_address.toString() );
    return false;
  }
  if( !m_listedHosts.allowsLinkWith( network_address.hostAddress() ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing to dial" << qPrintable( network_address.toString() ) << "-- not on the administrator's list, reason"
                          << dialReasonName( reason );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedLinkRefused();
    return false;
  }

  // A Redial is asked only when every link of that peer stopped answering:
  // the connection standing there is the silent one, and a new link is the cure.
  if( reason != DialReason::Redial && hasConnectionTo( network_address, peer_uuid ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() ) << "-- already connected there, reason"
                          << dialReasonName( reason );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDialRequestDroppedAlreadyConnected();
    return false;
  }

  // **A discovery dial stays on the link**: an announcement from beyond
  // our networks -- a forged source, a Bonjour record of anybody's -- is
  // not followed, unless it answered a unicast Announce of ours (a search
  // run, a listed host), which only this node receives.
  if( reason == DialReason::Discovery && !isOnJoinedNetwork( network_address.hostAddress() )
      && !m_unicastAnnouncedAddresses.contains( network_address.toString() ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() ) << "-- a discovery from outside our networks";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDiscoveryDialOffLinkDropped();
    return false;
  }

  if( reason == DialReason::Discovery && isRetiredLinkAddressOfOnlinePeer( network_address ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() ) << "again -- a link there was retired and its peer is still connected";
    return false;
  }

  return true;
}

SmartDialer::Recheck NetworkManager::recheckBeforeDial( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid )
{
  if( isWorthDialing( network_address, reason, peer_uuid ) )
    return SmartDialer::Recheck::Dial;
  if( isAddressRefused( network_address ) || !hasConnectionTo( network_address, peer_uuid ) )
    return SmartDialer::Recheck::Drop; // blocked or not listed, or a retired link's address

  const bool has_link = std::ranges::any_of( m_connections, [ this, &network_address, &peer_uuid ]( const Connection* connection )
  {
    return connection->networkAddress() == network_address && connection->isHandshakeCompleted()
        && ( peer_uuid.isNull() || connection->peerUuid() == peer_uuid )
        && !m_closingConnections.contains( const_cast<Connection*>( connection ) );
  } );
  return has_link ? SmartDialer::Recheck::Drop : SmartDialer::Recheck::Postpone;
}

void NetworkManager::startDial( const SmartDialer::Dial& dial )
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << ( dial.isRetry ? "retrying" : "connecting to" ) << qPrintable( dial.address.toString() )
                        << "-- reason" << dialReasonName( dial.reason );
  Connection* connection = createConnection();
  connection->setViaDiscovery( dial.reason == DialReason::Discovery );
  connection->setDialedForUnicastAnnounce( dial.reason == DialReason::Discovery && m_unicastAnnouncedAddresses.remove( dial.address.toString() ) );
  connection->setDialedForQueuedMessages( dial.reason == DialReason::QueuedMessages );
  connection->setDialedByHand( dial.reason == DialReason::Manual );
  if( dial.reason != DialReason::Discovery )
    connection->setDialedHostName( m_hostNamesByAddress.value( dial.address.toString() ) );
  m_dialsInFlight.insert( connection, DialInFlight{ dial.reason, m_dialer.networkGeneration() } );
  if( mp_networkStats != Q_NULLPTR )
  {
    mp_networkStats->noteDialStarted( dial.reason );
    if( dial.isRetry )
      mp_networkStats->noteDialRetryDialed();
    publishDialerState();
  }
  // May fail synchronously and settle the dial from inside this call:
  // request()/takeDue() have already returned, and settleDial() only arms
  // the timer, so nothing re-enters the dialer.
  connection->connectToNetworkAddress( dial.address );
}

void NetworkManager::dispatchDueDials()
{
  QList<NetworkAddress> blocked_since_queued;
  const QList<SmartDialer::Dial> due = m_dialer.takeDue( [ this, &blocked_since_queued ]( const SmartDialer::Dial& dial )
  {
    // The re-check before every retry: in a startup storm nearly every
    // busy retry dies here, the peer having connected by itself
    // meanwhile -- and costs no SYN. But only a real link settles it: a
    // connection there still connecting or handshaking (or the legacy
    // bridge's own dial) may fail yet.
    const SmartDialer::Recheck verdict = recheckBeforeDial( dial.address, dial.reason, dial.peerUuid );
    if( mp_networkStats != Q_NULLPTR )
    {
      if( verdict == SmartDialer::Recheck::Drop && dial.isRetry )
        mp_networkStats->noteDialRetryDroppedAtRecheck();
      else if( verdict == SmartDialer::Recheck::Postpone )
        mp_networkStats->noteDialRecheckPostponed();
    }
    if( verdict == SmartDialer::Recheck::Drop && isAddressRefused( dial.address ) )
      blocked_since_queued.append( dial.address );
    return verdict;
  } );
  for( const SmartDialer::Dial& dial : due )
    startDial( dial );

  armDialTimer();

  // After the dialer is done with its queue, never from inside takeDue().
  for( const NetworkAddress& network_address : std::as_const( blocked_since_queued ) )
    emit dialEndedWithoutHandshake( network_address );
}

void NetworkManager::publishDialerState()
{
  if( mp_networkStats == Q_NULLPTR )
    return;

  mp_networkStats->noteDialQueueDepth( m_dialer.queueDepth() );
  mp_networkStats->noteDialerState( m_dialer.inFlight(), m_dialer.queueDepth() );
  mp_networkStats->notePrefixState( m_dialer.prefixCount( PrefixReachabilityMemory::State::Good ),
                                    m_dialer.prefixCount( PrefixReachabilityMemory::State::Filtered ) );
}

void NetworkManager::armDialTimer()
{
  publishDialerState();

  const std::optional<qint64> next_due_msecs = m_dialer.msecsUntilNextDue();
  if( !next_due_msecs.has_value() )
  {
    m_dialTimer.stop();
    return;
  }

  // Never a synchronous dispatch from here: this runs inside a request, a
  // release or a teardown, and a dial started from inside those would
  // re-enter them. The event loop serves it, at the earliest right after.
  m_dialTimer.start( static_cast<int>( std::min<qint64>( *next_due_msecs, std::numeric_limits<int>::max() ) ) );
}

void NetworkManager::onConnectionError()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection || connection->reachedPeer() )
    return; // an established socket's error ends in disconnected() at once

  // A dial refused, or given up by the OS, has ended: a failed connect
  // emits no disconnected(), so without this the connection -- and its
  // dial's slot -- would wait for the connection timeout. The same path as
  // any other close: removeConnection() settles the dial. The system's
  // words first, for support: a refused Local Network permission ends a
  // dial at once, and only this line says how.
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a dial ended before the link was ready:" << connection->errorString()
                       << "(" << static_cast<int>( connection->error() ) << ")";
  handleConnectionGone( connection );
}

void NetworkManager::noteOnlinePeersToDialer()
{
  QSet<VNumber> online_peers;
  for( const Connection* connection : std::as_const( m_connections ) )
  {
    if( connection->isReadyForUse() && !m_closingConnections.contains( const_cast<Connection*>( connection ) ) )
      online_peers.insert( connection->userId() );
  }
  m_dialer.noteOnlinePeers( static_cast<int>( online_peers.size() ) );
}

void NetworkManager::settleDial( Connection* connection, std::optional<DialOutcome> outcome )
{
  const auto it = m_dialsInFlight.constFind( connection );
  if( it == m_dialsInFlight.constEnd() )
    return;
  const DialReason reason = it->reason;
  const quint64 network_generation = it->networkGeneration;
  m_dialsInFlight.erase( it );

  const NetworkAddress network_address = connection->networkAddress();
  const SmartDialer::EndVerdict verdict = m_dialer.noteDialEnded( network_address, reason, outcome, network_generation );
  if( mp_networkStats != Q_NULLPTR )
  {
    mp_networkStats->noteDialFinished( outcome );
    if( verdict == SmartDialer::EndVerdict::RetryScheduled )
      mp_networkStats->noteDialRetryScheduled();
  }
  armDialTimer();

  if( outcome.has_value() && *outcome != DialOutcome::Handshaked && verdict != SmartDialer::EndVerdict::RetryScheduled )
  {
    m_announcer.noteDialFailed( network_address );
    emit dialFailedOnTheWire( network_address, QString::fromLatin1( dialOutcomeName( *outcome ) ) );
    emit dialEndedWithoutHandshake( network_address );
  }

  // Every attempt, the retries included: the person who asked is waiting.
  if( reason == DialReason::Manual && outcome.has_value() && *outcome != DialOutcome::Handshaked )
    emit manualDialUnanswered( network_address );

  if( verdict == SmartDialer::EndVerdict::GaveUp )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "dials to" << qPrintable( network_address.toString() ) << "-- reason"
                            << dialReasonName( reason ) << "-- kept failing until the backoff reached its cap; the address is on-demand only now";
    if( reason == DialReason::Manual )
      emit manualDialGaveUp( network_address );
  }

  if( m_dialsSettledOwed && m_dialsInFlight.isEmpty() )
  {
    m_dialsSettledOwed = false;
    emit dialsSettled();
  }
}

bool NetworkManager::hasConnectionTo( const NetworkAddress& network_address, const QUuid& peer_uuid ) const
{
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( !connection->isConnected() && !connection->isConnecting() )
      continue;
    if( connection->networkAddress() != network_address )
      continue;
    // Two peers behind one address (a VM NAT'd on its host, both naming the same listen port): the other one's link is
    // no link to this one. A connection still handshaking counts, since whose it is is not known yet.
    if( !peer_uuid.isNull() && connection->isHandshakeCompleted() && connection->peerUuid() != peer_uuid )
      continue;
    return true;
  }

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( mp_legacyManager && mp_legacyManager->hasConnectionTo( network_address ) )
    return true;
#endif
  return false;
}

void NetworkManager::onConnectionHandshakeCompleted()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection )
    return;

  settleDial( connection, DialOutcome::Handshaked );

  if( mp_networkStats == Q_NULLPTR )
    return;

  m_countedEstablishedConnections.insert( connection );
  mp_networkStats->noteHandshakeCompleted();
}

void NetworkManager::forgetAllConnectionStats()
{
  // Ended by us, not by the peer or the network: no outcome.
  const QList<Connection*> dials_in_flight = m_dialsInFlight.keys();
  for( Connection* connection : dials_in_flight )
    settleDial( connection, std::nullopt );

  if( mp_networkStats != Q_NULLPTR )
  {
    for( int closed = 0; closed < m_countedEstablishedConnections.size(); ++closed )
      mp_networkStats->noteEstablishedConnectionClosed();
  }
  m_countedEstablishedConnections.clear();
}

void NetworkManager::onConnectionIdentityAnnounced( const QUuid& peer_uuid, const QByteArray& peer_static_key )
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection )
    return;
  m_announcer.noteLinked( peer_uuid ); // reached: its renewals need no answer
  m_linkedPeerUuids.insert( peer_uuid ); // known now: its discovery dials no longer spend the newcomer budget

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A peer that completed a native handshake is a new-generation user: an
  // old group's member record describes it by its uuid.
  if( mp_legacyManager )
    mp_legacyManager->noteNativePeer( peer_uuid );
#endif

  emit identityResolutionRequested( peer_uuid, peer_static_key, connection, connection->peerRunId(),
                                    NetworkAddress::normalizedHostAddress( connection->networkAddress().hostAddress() ) );
}

void NetworkManager::onConnectionClosed()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( connection )
    handleConnectionGone( connection );
}

void NetworkManager::handleConnectionGone( Connection* connection )
{
  // A connection resolveIdentity() already decided is a losing duplicate
  // (still lingering in m_connections/m_closingConnections until its own
  // async close completes -- see m_closingConnections' own doc comment)
  // gets isReadyForUse()==true too: resolveIdentity() calls
  // setReadyForUse() on every connection unconditionally, before it even
  // knows whether this one will turn out to be the survivor. Its peer was
  // never actually announced via peerConnected() through *this* specific
  // connection (resolveIdentity() returned early for it, or -- if it was
  // an already-announced connection displaced by a better duplicate --
  // peerConnected() intentionally wasn't re-emitted for the replacement
  // either), so treating its own belated close as a real peerDisconnected()
  // would tell a caller the peer went offline right after -- or even
  // instead of -- correctly learning it came online via the surviving
  // connection.
  const bool was_a_losing_duplicate = m_closingConnections.contains( connection ) && !m_closingPeerLinks.contains( connection );
  const bool was_ready = announcesItsPeer( connection );
  const VNumber user_id = connection->userId();
  const NetworkAddress network_address = connection->networkAddress();
  const QString peer_address = network_address.toString();
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // The failure shape of a native dial to an old 5.x client (retryAsLegacyOnce()).
  // A connection test's dial does its own old HELLO (forgetConnectionState()).
  const bool unanswered_outbound_handshake = !connection->isServerSocket() && !connection->viaDiscovery() && connection->reachedPeer()
                                             && !connection->isHandshakeCompleted() && !connection->hasReceivedBye()
                                             && !connection->isForConnectionTest();
#endif
  const bool was_link = m_linkDescriptions.contains( connection );
  const quint64 link_id = connection->linkId();
  // A link we were retiring or had lost as a duplicate ended by our own
  // decision, whatever its socket recorded: somebody is still there.
  const bool ended_by_us = was_a_losing_duplicate || m_retiringConnections.contains( connection );
  const NetworkAddress link_listen_address = m_linkDescriptions.value( connection ).remoteAddress;
  const bool voids_claims = was_link && !ended_by_us && connectionEndFindsNobody( connection->dialEndFacts() );
  if( connection->hasReceivedBye() && connection->byeReason() == LinkByeReason::OutOfSight )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteLinkClosedByPeerOutOfSight();
    if( was_link )
      emit linkRefusedByPeerOutOfSight( user_id );
  }
  if( connection->hasReceivedBye() && connection->byeReason() == LinkByeReason::IdentityInUse )
  {
    // **The kind from what its Hello carried**: our key under another run
    // id is a copy of this installation; anything else, another key.
    const bool is_copy = connection->peerStaticKey() == m_staticKey.publicKey() && !connection->peerRunId().isEmpty()
                         && connection->peerRunId() != m_connectionConfig.runId;
    emit identityInUseSeen( QByteArray(), connection->networkAddress().hostAddress().toString(), is_copy ? IdentityInUseKind::OtherRun : IdentityInUseKind::OtherKey );
  }

  removeConnection( connection );

  if( was_link )
    emit linkDown( user_id, link_id );
  if( voids_claims && link_listen_address.isHostAddressValid() )
    emit addressClaimVoided( link_listen_address );

  if( was_ready && hasAnnouncedConnectionTo( user_id ) )
  {
    // A retired link, or a redundant one the peer closed first: the peer is
    // still announced through the link that remains.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a link to peer" << qPrintable( peer_address ) << "(user id" << user_id << ") closed; another link still serves it";
  }
  else if( was_ready )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( peer_address ) << "(user id" << user_id << ") disconnected";
    emit peerDisconnected( user_id );
    noteOnlinePeersToDialer();
  }
  else if( was_a_losing_duplicate )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a losing duplicate connection to" << qPrintable( peer_address ) << "(user id" << user_id << ") finished closing";
  }
  else
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection to" << qPrintable( peer_address ) << "closed before it became ready";
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
    if( unanswered_outbound_handshake )
      retryAsLegacyOnce( network_address );
#endif
  }
}

void NetworkManager::resolveIdentity( Connection* connection, VNumber user_id, bool proves_pinned_key, bool always_admitted )
{
  if( !m_connections.contains( connection ) )
    return; // gone by the time the answer came back; nothing left to do

  if( user_id == ID_INVALID )
  {
    // Removed directly rather than relying on disconnected() to fire from
    // abortConnection(): this rejection was never a real peer to report via
    // peerDisconnected(), and cleanup shouldn't depend on a signal that
    // abort() may or may not emit.
    removeConnection( connection );
    return;
  }

  if( const LinkLimit limit = linkLimitRefusal( connection, user_id, proves_pinned_key, always_admitted ); limit != LinkLimit::None )
  {
    const bool over_ceiling = limit == LinkLimit::OtherKeyCeiling;
    const char* refusal = over_ceiling ? "its user holds as many links of keys other than the pinned one as it takes"
                                       : "this node holds as many identified links as it takes";
    if( mp_networkStats != Q_NULLPTR )
    {
      if( over_ceiling )
        mp_networkStats->noteLinkRefusedOverOtherKeyCeiling();
      else
        mp_networkStats->noteLinkRefusedOverTotal();
    }
    // A flood would log a line each: the first and every hundredth are warned about.
    if( m_linkLimitRefusals++ % 100 == 0 )
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refusing the link from" << qPrintable( connection->networkAddress().toString() ) << "of user id" << user_id
                             << "--" << refusal << "(refusal" << m_linkLimitRefusals << "since start)";
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing the link from" << qPrintable( connection->networkAddress().toString() ) << "--" << refusal;
    connection->sendBye( LinkByeReason::LinkLimitReached ); // the reason travels with the refusal, as IdentityInUse's
    m_closingConnections.insert( connection );
    return;
  }

  connection->setReadyForUse( user_id );
  if( !proves_pinned_key )
    m_otherKeyLinks.insert( connection );
  PeerLink description = describeLink( connection );
  description.upOrder = ++m_linksUpCount;
  m_linkDescriptions.insert( connection, description );

  QList<Connection*> duplicates;
  for( Connection* other : std::as_const( m_connections ) )
  {
    // A connection in m_closingConnections was already retired and is only
    // still in m_connections until its own async close completes: it takes
    // no part in another round.
    if( other != connection && other->isReadyForUse() && other->userId() == user_id && !m_closingConnections.contains( other ) )
      duplicates.append( other );
  }

  // Captured before duplicates gets connection itself appended below: a
  // non-empty duplicates list here means some other, already-ready
  // connection for this exact user_id existed *before* this resolution
  // round -- which, by induction, can only be true if peerConnected() was
  // already emitted for user_id once, via whichever connection won that
  // earlier round (not necessarily the one still alive right now; see
  // below).
  // A link closePeerLinks() is still closing kept the peer announced too:
  // its end will not tell it offline while this one serves it.
  const bool peer_already_announced = !duplicates.isEmpty() || std::ranges::any_of( m_closingPeerLinks, [ user_id ]( const Connection* other )
  {
    return other->userId() == user_id && other->isReadyForUse();
  } );

  // Two or more live links to the same peer: a multi-homed peer reachable
  // at more than one of its own addresses, a near-simultaneous mutual dial,
  // or both. Links on different paths stay; redundant ones are retired by
  // whichever side proposes (proposeRetiringRedundantLinks()).
  if( !duplicates.isEmpty() )
  {
    duplicates.append( connection );
    proposeRetiringRedundantLinks( duplicates );
  }

  answerPendingLinkRetires( user_id );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Reached natively at an address saved as legacy: the old peer upgraded
  // in place, so the address is not dialed with the old protocol again.
  if( mp_legacyManager && connection->networkAddress().isHostAddressValid() && connection->networkAddress().isHostPortValid() )
  {
    m_legacyAddresses.removeAll( connection->networkAddress() );
    m_otherProtocolTriedAddresses.removeAll( connection->networkAddress() );
    mp_legacyManager->forgetAddress( connection->networkAddress() );
  }
#endif

  const PeerLink link = m_linkDescriptions.value( connection );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "link" << link.linkId << "to user id" << user_id << "ready over" << qPrintable( PeerLink::className( link.linkClass ) )
                        << qPrintable( link.interfaceName ) << "from" << qPrintable( link.localAddress.toString() ) << "to" << qPrintable( link.remoteAddress.toString() );
  emit linkUp( user_id, link );
  if( connection->isServerSocket() && link.linkClass != PeerLink::Class::Loopback && isOtherHostOnJoinedNetwork( link.remoteAddress.hostAddress() ) )
    emit inboundLinkUp( link.remoteAddress.hostAddress(), link.localAddress );

  if( peer_already_announced )
  {
    // This connection joins (or displaced) an already-announced link to the
    // same peer (see peer_already_announced's own comment above) -- Core
    // already knows this peer is online, from the earlier round's own
    // peerConnected(), and was never told it went offline in between, so
    // emitting a second peerConnected() here with no intervening
    // peerDisconnected() would violate that signal's own "once" contract.
    // sendMessage() only ever looks for *a* usable connection with this
    // user_id, never a specific Connection*, so nothing else needs to change.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( connection->networkAddress().toString() )
                          << "(user id" << user_id << ") already announced through another link; not re-announcing";
    emit peerLinkJoined( user_id, connection->networkAddress(), connection->viaDiscovery(), connection->dialedForUnicastAnnounce(),
                         connection->dialedHostName(), connection->dialedByHand() );
    noteConnectionTestLinked( connection, user_id, link.linkId );
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( connection->networkAddress().toString() )
                        << "ready for use as user id" << user_id;
  emit peerConnected( user_id, connection->networkAddress(), !connection->isServerSocket(), connection->viaDiscovery(),
                      connection->dialedForQueuedMessages(), connection->dialedHostName(), connection->dialedByHand(),
                      connection->dialedForUnicastAnnounce() );
  noteOnlinePeersToDialer();
  noteConnectionTestLinked( connection, user_id, link.linkId );
}

void NetworkManager::noteConnectionTestLinked( Connection* connection, VNumber user_id, quint64 link_id )
{
  // After peerConnected() or peerLinkJoined(): Core knows the peer is
  // online before the test sends it anything.
  const auto it = m_connectionTestDials.find( connection );
  if( it == m_connectionTestDials.end() || it->isLinked )
    return;
  it->isLinked = true;
  emit connectionTestDialed( it->testId, user_id, link_id, it->connectMsecs >= 0 ? it->connectMsecs : it->clock.elapsed() );
}

void NetworkManager::proposeRetiringRedundantLinks( const QList<Connection*>& links )
{
  // Only the side with the smaller private uuid proposes, so the two ends
  // never retire two different links at once; the other side waits for its
  // LinkRetire (onLinkRetireReceived()).
  if( !( m_localPrivateUuid < links.first()->peerUuid() ) )
    return;

  QList<PeerLink> candidates;
  QHash<quint64, Connection*> candidate_by_id;
  for( Connection* link : links )
  {
    if( m_retiringConnections.contains( link ) )
      continue;
    candidates.append( m_linkDescriptions.value( link ) );
    candidate_by_id.insert( link->linkId(), link );
  }
  if( candidates.size() < 2 )
    return;

  for( quint64 retired_link_id : RedundantLinkSelector::linksToRetire( candidates, c_maxLinksPerPeer, m_preferIPv6 ) )
  {
    Connection* link = candidate_by_id.value( retired_link_id );
    if( link == Q_NULLPTR )
      continue;

    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "proposing to retire link" << link->linkId() << "to peer" << qPrintable( link->networkAddress().toString() )
                          << "(user id" << link->userId() << ") -- redundant on path" << qPrintable( m_linkDescriptions.value( link ).pathKey() ) << "or beyond" << c_maxLinksPerPeer << "links";
    rememberRetiredLinkAddress( link );
    m_retiringConnections.insert( link );
    m_retireAckWaitTicks.insert( link, 0 );
    link->sendMessage( Message( Message::Type::LinkRetire, LinkRetireProtocol::packLinkId( link->linkId() ) ) );
  }
}

void NetworkManager::onLinkRetireReceived( quint64 link_id )
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection || !m_connections.contains( connection ) || m_closingConnections.contains( connection ) )
    return;

  if( link_id != connection->linkId() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "ignoring LinkRetire for link" << link_id << "from" << qPrintable( connection->networkAddress().toString() )
                            << "-- this link is" << connection->linkId();
    return;
  }

  rememberRetiredLinkAddress( connection );
  m_retiringConnections.insert( connection );
  if( usableLinkOfSameKey( connection ) != Q_NULLPTR )
  {
    sendLinkRetireAck( connection );
    return;
  }

  // Still resolving the link that stays: until it is ready here this one
  // keeps carrying traffic, and the ack waits for resolveIdentity().
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer" << qPrintable( connection->networkAddress().toString() ) << "proposed retiring link" << link_id
                        << "-- acknowledging once another link to it is ready";
  m_pendingRetireAcks.insert( connection );
}

void NetworkManager::answerPendingLinkRetires( VNumber user_id )
{
  const QList<Connection*> pending = m_pendingRetireAcks.values();
  for( Connection* connection : pending )
  {
    if( connection->userId() == user_id && usableLinkOfSameKey( connection ) != Q_NULLPTR )
      sendLinkRetireAck( connection );
  }
}

void NetworkManager::sendLinkRetireAck( Connection* connection )
{
  m_pendingRetireAcks.remove( connection );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "acknowledging the retirement of link" << connection->linkId() << "to peer" << qPrintable( connection->networkAddress().toString() );
  connection->sendMessage( Message( Message::Type::LinkRetireAck, LinkRetireProtocol::packLinkId( connection->linkId() ) ) );
}

void NetworkManager::onLinkRetireAckReceived( quint64 link_id )
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection || !m_retireAckWaitTicks.contains( connection ) || link_id != connection->linkId() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "ignoring a LinkRetireAck for link" << link_id << "that is not waiting for one";
    return;
  }

  finishRetiringLink( connection, false );
}

void NetworkManager::finishRetiringLink( Connection* connection, bool ack_timed_out )
{
  m_retireAckWaitTicks.remove( connection );
  m_retiringConnections.remove( connection );

  if( usableLinkOfSameKey( connection ) == Q_NULLPTR )
  {
    // The link meant to stay went away meanwhile: this one is all that is
    // left of that installation, so it is kept.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "keeping link" << connection->linkId() << "to peer" << qPrintable( connection->networkAddress().toString() )
                          << "-- no other link to it is left";
    return;
  }

  if( ack_timed_out )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no LinkRetireAck for link" << connection->linkId() << "to peer" << qPrintable( connection->networkAddress().toString() )
                          << "after" << c_linkRetireAckTimeoutTicks << "ticks -- closing it anyway";
  else
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "link" << connection->linkId() << "to peer" << qPrintable( connection->networkAddress().toString() ) << "drained -- closing it";

  connection->sendBye( LinkByeReason::DuplicateLink );
  m_closingConnections.insert( connection );
}

void NetworkManager::refuseIdentityInUse( Connection* connection, const QByteArray& token, IdentityInUseKind kind )
{
  if( !m_connections.contains( connection ) )
    return;
  const QString where = connection->networkAddress().hostAddress().toString();
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "closing the link from" << qPrintable( where ) << "--"
                         << ( kind == IdentityInUseKind::OtherRun ? "a copy of this installation, another run" : "it presents this installation's identity under another key" );
  // **The reason travels with the refusal**: the other side hears it even
  // when it would close first.
  connection->sendBye( LinkByeReason::IdentityInUse );
  m_closingConnections.insert( connection );
  emit identityInUseSeen( token, where, kind );
}

Connection* NetworkManager::usableConnectionTo( VNumber user_id, const Connection* excluded ) const
{
  for( Connection* connection : m_connections )
  {
    if( connection != excluded && connection->userId() == user_id && isUsable( connection ) )
      return connection;
  }
  return Q_NULLPTR;
}

Connection* NetworkManager::usableLinkOfSameKey( const Connection* connection ) const
{
  for( Connection* other : m_connections )
  {
    if( other != connection && other->userId() == connection->userId() && other->peerStaticKey() == connection->peerStaticKey() && isUsable( other ) )
      return other;
  }
  return Q_NULLPTR;
}

void NetworkManager::probeLinksAtWake( int probe_msecs )
{
  // **The peer's own Pong is the answer** (rttMeasured(), matched to our
  // Ping by its token), never a comparison of read times: a near peer
  // answers within the Ping's own millisecond, finer than the clocks.
  // Settled once: when the last asked link answered, or at probe_msecs.
  auto asked = std::make_shared<QList<QPointer<Connection>>>();
  auto answered = std::make_shared<QSet<Connection*>>();
  auto watches = std::make_shared<QList<QMetaObject::Connection>>();
  auto settle = std::make_shared<std::function<void()>>();
  *settle = [ this, asked, answered, watches, settle_once = std::make_shared<bool>( false ) ]()
  {
    if( std::exchange( *settle_once, true ) )
      return;
    for( const QMetaObject::Connection& watch : std::as_const( *watches ) )
      disconnect( watch );
    int closed = 0;
    for( const QPointer<Connection>& connection : std::as_const( *asked ) )
    {
      if( connection.isNull() || !m_connections.contains( connection.data() ) || !isUsable( connection.data() ) )
        continue; // gone meanwhile, by itself
      if( answered->contains( connection.data() ) )
        continue; // its Pong came: alive
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "link" << connection->linkId() << "to user id" << connection->userId()
                           << "did not answer the wake's Ping -- closed as dead";
      ++closed;
      connection->disconnect( this ); // its own abort must not come back here as a second close
      handleConnectionGone( connection.data() );
    }
    emit backgroundWakeProbesSettled( static_cast<int>( asked->size() ), closed );
  };
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( !m_linkDescriptions.contains( connection ) || !isUsable( connection ) )
      continue;
    watches->append( connect( connection, &ConnectionSocket::rttMeasured, this, [ connection, asked, answered, settle ]()
    {
      answered->insert( connection );
      if( answered->size() == asked->size() )
        ( *settle )(); // every link answered: the CPU need not wait for the rest of probe_msecs
    } ) );
    asked->append( connection );
  }
  for( const QPointer<Connection>& connection : std::as_const( *asked ) )
    connection->probeRtt();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "background wake: a Ping on" << asked->size() << "link(s), silent after" << probe_msecs << "ms closed";
  if( asked->isEmpty() )
  {
    ( *settle )();
    return;
  }

  QTimer::singleShot( probe_msecs, this, [ settle ]() { ( *settle )(); } );
}

void NetworkManager::reportWhenDialsSettle()
{
  if( m_dialsInFlight.isEmpty() )
  {
    emit dialsSettled();
    return;
  }
  m_dialsSettledOwed = true;
}

bool NetworkManager::isUsable( const Connection* connection ) const
{
  Connection* key = const_cast<Connection*>( connection ); // QSet<Connection*> only looks up non-const pointers
  return connection->isReadyForUse() && !m_closingConnections.contains( key ) && !m_retiringConnections.contains( key )
         && !connection->hasReceivedBye();
}

void NetworkManager::probeRttOnPeersWithSeveralLinks()
{
  QHash<VNumber, QList<Connection*>> usable_links;
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( isUsable( connection ) && m_linkDescriptions.contains( connection ) )
      usable_links[ connection->userId() ].append( connection );
  }

  for( const QList<Connection*>& links : std::as_const( usable_links ) )
  {
    if( links.size() < 2 )
      continue;
    for( Connection* link : links )
      link->probeRtt();
  }
}

void NetworkManager::onConnectionRttMeasured( int rtt_msecs )
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( connection && m_linkDescriptions.contains( connection ) )
    emit linkRttMeasured( connection->userId(), connection->linkId(), rtt_msecs );
}

void NetworkManager::onConnectionNotResponding()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection || !m_linkDescriptions.contains( connection ) )
    return;

  const QString interface_name = interfaceOf( connection );
  const quint64 key = judgeKeyOf( connection );
  if( m_silenceJudge.hasOpenJudgment( key ) )
  {
    const SmartSilenceJudge::Step step = m_silenceJudge.silenceConfirmed( key, linkFactsOn( interface_name ) );
    if( step.verdict == SmartSilenceJudge::Verdict::Pending )
    {
      m_heldNotResponding.insert( connection );
      pingWitnesses( step.pingLinks );
      return;
    }
    m_heldNotResponding.insert( connection ); // applySilenceVerdict() lets go of it, or keeps it for "me"
    applySilenceVerdict( connection, step.verdict, false );
    return;
  }

  // No question of its own (an idle keepalive's Ping went unanswered, a
  // witness itself fell silent): held while its interface is in "me" or
  // being judged, since that verdict is its verdict too.
  if( !interface_name.isEmpty() && ( m_silenceJudge.isMe( interface_name ) || m_silenceJudge.hasOpenJudgmentOn( interface_name ) ) )
  {
    m_heldNotResponding.insert( connection );
    return;
  }

  reportNotResponding( connection );
}

void NetworkManager::onConnectionRespondingAgain()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection || !m_linkDescriptions.contains( connection ) )
    return;

  const bool was_held = m_heldNotResponding.remove( connection );
  forgetJudgment( connection );
  if( was_held )
    return; // Core was never told it had stopped

  emit linkRespondingAgain( connection->userId(), connection->linkId() );
}

void NetworkManager::onConnectionProbeAnswered()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( connection && m_linkDescriptions.contains( connection ) )
    forgetJudgment( connection );
}

void NetworkManager::forgetJudgment( Connection* connection )
{
  // Its confirmation, if any, goes too: X answered, or is gone.
  if( m_silenceJudge.forget( judgeKeyOf( connection ) ) )
    releaseHeldReports( interfaceOf( connection ), true );
}

void NetworkManager::reportNotResponding( Connection* connection )
{
  emit linkNotResponding( connection->userId(), connection->linkId() );

  // The second Ping of a report: never a blip -- one more question,
  // never gated by the Ping retry, and hintConfirmMsecs of its silence
  // before anybody else is told.
  if( m_silenceJudge.reportGiven( judgeKeyOf( connection ) ) )
    connection->probeRtt();
}

void NetworkManager::emitConfirmedSuspects( const QList<quint64>& keys )
{
  for( quint64 key : keys )
  {
    Connection* connection = connectionForJudgeKey( key );
    if( connection == Q_NULLPTR || !isUsable( connection ) || connection->keepaliveProbeState() != KeepaliveClock::ProbeState::NotResponding )
      continue;

    // "The interface is up": the operating system's word, read now.
    const QNetworkInterface network_interface = QNetworkInterface::interfaceFromName( interfaceOf( connection ) );
    if( !network_interface.isValid() || !network_interface.flags().testFlags( QNetworkInterface::IsUp | QNetworkInterface::IsRunning ) )
      continue;

    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->notePeerCheckConfirmed();
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "user id" << connection->userId() << "still silent after a second Ping, and our side works: its group may be told";
    emit peerSuspected( connection->userId() );
  }
}

void NetworkManager::checkPeer( VNumber user_id )
{
  QList<Connection*> links;
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( connection->userId() == user_id && m_linkDescriptions.contains( connection ) && isUsable( connection ) )
      links.append( connection );
  }

  const auto ignore = [ this, user_id ]( PeerCheckProtocol::IgnoreReason reason )
  {
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->notePeerCheckIgnored( reason );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not checking user id" << user_id << "on a hint --" << qPrintable( PeerCheckProtocol::ignoreReasonName( reason ) );
  };

  if( links.isEmpty() )
  {
    ignore( PeerCheckProtocol::IgnoreReason::NotDirect );
    return;
  }

  // It answered us just now: nothing to check.
  if( std::ranges::any_of( links, [ this ]( const Connection* link ) { return link->activityIdleMsecs() < m_keepaliveConfig.hintRecentReadMsecs; } ) )
  {
    ignore( PeerCheckProtocol::IgnoreReason::RecentRead );
    return;
  }

  // A question already open is already our own probe, and "me" judges
  // nobody: either way this hint adds nothing.
  const bool is_busy = std::ranges::any_of( links, [ this ]( Connection* link )
  {
    return link->keepaliveProbeState() != KeepaliveClock::ProbeState::Idle || m_heldNotResponding.contains( link )
           || m_silenceJudge.hasOpenJudgment( judgeKeyOf( link ) ) || m_silenceJudge.isMe( interfaceOf( link ) );
  } );
  if( is_busy )
  {
    ignore( PeerCheckProtocol::IgnoreReason::BusyOrMe );
    return;
  }

  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->notePeerCheckActedOn();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "checking user id" << user_id << "on a hint, over" << links.size() << "link(s)";
  for( Connection* link : links )
    link->probeNow();
}

void NetworkManager::setHeardInBroadcast( VNumber user_id, bool is_heard )
{
  if( is_heard )
    m_heardInBroadcast.insert( user_id );
  else
    m_heardInBroadcast.remove( user_id );

  // At once, not at the next tick: a probe on silence follows this word,
  // and must find its link already off the heard pace.
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( connection->userId() == user_id )
      connection->setHeardInBroadcast( is_heard );
  }
}

void NetworkManager::probeOnSilence( VNumber user_id )
{
  // Collected first: probeOnSilence() emits probePingSent(), whose judge
  // may ping witnesses -- never while iterating m_connections.
  QList<Connection*> links;
  for( Connection* connection : std::as_const( m_connections ) )
  {
    if( connection->userId() == user_id && m_linkDescriptions.contains( connection ) && isUsable( connection ) )
      links.append( connection );
  }
  if( links.isEmpty() )
    return;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "user id" << user_id << "went silent in broadcast -- probing its" << links.size() << "link(s)";
  for( Connection* link : std::as_const( links ) )
  {
    if( link->probeOnSilence() && mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteProbeOnSilence();
  }
}

void NetworkManager::onConnectionProbePingSent()
{
  Connection* connection = qobject_cast<Connection*>( sender() );
  if( !connection || !m_linkDescriptions.contains( connection ) )
    return;

  // No interface owns the local address: no witness can be said to share
  // the path, so the silence is judged on the link alone.
  const QString interface_name = interfaceOf( connection );
  if( interface_name.isEmpty() )
    return;

  const SmartSilenceJudge::Step step = m_silenceJudge.probeStarted( judgeKeyOf( connection ), connection->userId(), interface_name,
                                                                   m_dialer.prefixOf( m_linkDescriptions.value( connection ).remoteAddress.hostAddress() ),
                                                                   connection->isProbeWithoutOwnWrite() ? -1 : connection->msecsSinceUnansweredWrite(), linkFactsOn( interface_name ),
                                                                   connection->isProbeWithoutOwnWrite() ? SmartSilenceJudge::ProbeOrigin::Request : SmartSilenceJudge::ProbeOrigin::OwnWrite );
  switch( step.verdict )
  {
  case SmartSilenceJudge::Verdict::Pending:
    pingWitnesses( step.pingLinks );
    break;
  case SmartSilenceJudge::Verdict::Peer:
    // Decided before the socket's own "not responding", which then takes
    // the path of a link with no question open.
    if( mp_networkStats != Q_NULLPTR )
    {
      if( step.isByEvidence )
        mp_networkStats->noteSilenceVerdictByEvidence();
      else
        mp_networkStats->noteSilenceVerdictPeer();
    }
    break;
  case SmartSilenceJudge::Verdict::Me:
    break; // the interface already is: the report will be held
  }
}

quint64 NetworkManager::judgeKeyOf( const Connection* connection ) noexcept
{
  return static_cast<quint64>( reinterpret_cast<quintptr>( connection ) );
}

Connection* NetworkManager::connectionForJudgeKey( quint64 key ) const
{
  for( Connection* connection : m_connections )
  {
    if( judgeKeyOf( connection ) == key )
      return connection;
  }
  return Q_NULLPTR;
}

QString NetworkManager::interfaceOf( Connection* connection ) const
{
  return m_linkDescriptions.value( connection ).interfaceName;
}

QList<SmartSilenceJudge::LinkFacts> NetworkManager::linkFactsOn( const QString& interface_name ) const
{
  QList<SmartSilenceJudge::LinkFacts> facts;
  for( auto it = m_linkDescriptions.cbegin(); it != m_linkDescriptions.cend(); ++it )
  {
    Connection* connection = it.key();
    if( it.value().interfaceName != interface_name || !isUsable( connection ) )
      continue;

    SmartSilenceJudge::LinkFacts link;
    link.linkId = judgeKeyOf( connection );
    link.peerId = connection->userId();
    link.prefix = m_dialer.prefixOf( it.value().remoteAddress.hostAddress() );
    link.msecsSinceLastRead = connection->activityIdleMsecs();
    // Only a link already silent itself is no witness: one with a question
    // in flight (Armed, or an idle Ping out) answers it like any other,
    // and its answer is as good as a witness Ping's.
    link.isSilent = connection->keepaliveProbeState() == KeepaliveClock::ProbeState::NotResponding || m_heldNotResponding.contains( connection );
    facts.append( link );
  }
  return facts;
}

void NetworkManager::pingWitnesses( const QList<quint64>& keys )
{
  int sent = 0;
  for( quint64 key : keys )
  {
    Connection* witness = connectionForJudgeKey( key );
    if( witness == Q_NULLPTR || !isUsable( witness ) )
      continue;
    witness->probeRtt();
    ++sent;
  }
  if( sent > 0 && mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteWitnessPingsSent( sent );
}

void NetworkManager::advanceSilenceJudge( qint64 tick_gap_msecs )
{
  // **A late tick forgives** (question 9): we were the ones not looking,
  // and every clock ran on meanwhile -- the Pong may be sitting unread.
  // Every open question is dropped and every running probe starts over;
  // a report already given stays given (KeepaliveClock::restartProbe()).
  if( tick_gap_msecs > m_keepaliveConfig.witnessLateTickMsecs )
  {
    const int forgiven = m_silenceJudge.forgiveLateTick();
    if( forgiven > 0 && mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteJudgmentsForgivenByLateTick( forgiven );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "network tick" << tick_gap_msecs << "ms late -- restarting every probe," << forgiven << "judgment(s) forgiven";
    for( Connection* connection : std::as_const( m_connections ) )
    {
      const KeepaliveClock::ProbeState state = connection->keepaliveProbeState();
      if( state == KeepaliveClock::ProbeState::Armed || state == KeepaliveClock::ProbeState::Probing )
        connection->restartProbe();
    }
    const QList<Connection*> held = m_heldNotResponding.values();
    for( Connection* connection : held )
    {
      if( m_silenceJudge.isMe( interfaceOf( connection ) ) )
        continue;
      m_heldNotResponding.remove( connection );
      connection->restartProbe();
    }
  }

  const SmartSilenceJudge::TickOutcome outcome = m_silenceJudge.onTick( [ this ]( const QString& interface_name ) { return linkFactsOn( interface_name ); } );
  pingWitnesses( outcome.pingLinks );

  for( const QString& interface_name : outcome.interfacesCleared )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection problems on" << qPrintable( interface_name ) << "are over: a byte was read there";
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteConnectionProblemsCleared();
    emit connectionProblemsChanged( interface_name, false );
    releaseHeldReports( interface_name, false );
  }

  for( const SmartSilenceJudge::Settled& settled : outcome.settled )
  {
    Connection* connection = connectionForJudgeKey( settled.linkId );
    if( connection != Q_NULLPTR )
      applySilenceVerdict( connection, settled.verdict, false );
  }

  emitConfirmedSuspects( outcome.confirmed );

  // "Me" never blocks the operating system's own word: an interface that
  // is gone, or down, takes its state with it.
  const QStringList me_interfaces = m_silenceJudge.meInterfaces();
  for( const QString& interface_name : me_interfaces )
  {
    const QNetworkInterface network_interface = QNetworkInterface::interfaceFromName( interface_name );
    const bool is_up = network_interface.isValid() && network_interface.flags().testFlags( QNetworkInterface::IsUp | QNetworkInterface::IsRunning );
    if( is_up || !m_silenceJudge.forgetInterface( interface_name ) )
      continue;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection problems on" << qPrintable( interface_name ) << "dropped: the interface is down";
    emit connectionProblemsChanged( interface_name, false );
    releaseHeldReports( interface_name, false );
  }

  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteConnectionProblemsInterfaces( m_silenceJudge.meInterfaces().size() );
}

void NetworkManager::applySilenceVerdict( Connection* connection, SmartSilenceJudge::Verdict verdict, bool is_by_evidence )
{
  const QString interface_name = interfaceOf( connection );
  switch( verdict )
  {
  case SmartSilenceJudge::Verdict::Pending:
    return;
  case SmartSilenceJudge::Verdict::Peer:
    if( mp_networkStats != Q_NULLPTR )
    {
      if( is_by_evidence )
        mp_networkStats->noteSilenceVerdictByEvidence();
      else
        mp_networkStats->noteSilenceVerdictPeer();
    }
    // X's own verdict is X's: reported now, whatever else is still open on
    // the interface. The rest wait for their own answer.
    if( m_heldNotResponding.remove( connection ) && connection->keepaliveProbeState() == KeepaliveClock::ProbeState::NotResponding )
      reportNotResponding( connection );
    releaseHeldReports( interface_name, true );
    return;
  case SmartSilenceJudge::Verdict::Me:
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteSilenceVerdictMe();
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "nobody answers on" << qPrintable( interface_name )
                            << "-- connection problems on our side; nobody is reported as not responding while it lasts";
    emit connectionProblemsChanged( interface_name, true );
    return;
  }
}

void NetworkManager::releaseHeldReports( const QString& interface_name, bool report )
{
  if( m_silenceJudge.isMe( interface_name ) || m_silenceJudge.hasOpenJudgmentOn( interface_name ) )
    return;

  const QList<Connection*> held = m_heldNotResponding.values();
  for( Connection* connection : held )
  {
    if( interfaceOf( connection ) != interface_name )
      continue;
    m_heldNotResponding.remove( connection );
    if( !report )
    {
      connection->restartProbe(); // "the next probe starts over": nobody was told, so nothing is left hanging
      continue;
    }
    if( connection->keepaliveProbeState() == KeepaliveClock::ProbeState::NotResponding )
      reportNotResponding( connection );
  }
}

void NetworkManager::resetSilenceJudge()
{
  const QStringList were_me = m_silenceJudge.reset();
  m_heldNotResponding.clear();
  for( const QString& interface_name : were_me )
    emit connectionProblemsChanged( interface_name, false );
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteConnectionProblemsInterfaces( 0 );
}

void NetworkManager::closeLink( VNumber user_id, quint64 link_id )
{
  const auto it = std::ranges::find_if( m_connections, [ user_id, link_id ]( const Connection* connection )
  {
    return connection->userId() == user_id && connection->linkId() == link_id && connection->isReadyForUse();
  } );
  if( it == m_connections.end() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "asked to close link" << link_id << "to user id" << user_id << "-- no such link";
    return;
  }

  Connection* connection = *it;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing link" << link_id << "to user id" << user_id << "without a Bye, as if its path died";
  connection->disconnect( this ); // the abort below must not reenter handleConnectionGone()
  handleConnectionGone( connection );
}

void NetworkManager::rememberRetiredLinkAddress( const Connection* connection )
{
  const NetworkAddress address = m_linkDescriptions.value( const_cast<Connection*>( connection ) ).remoteAddress; // QHash<Connection*, ...> only looks up non-const pointers
  if( !address.isHostAddressValid() || !address.isHostPortValid() )
    return;

  // Retired as a duplicate on its own path: the link that stays has the same
  // address, and once that one goes the address must be dialable again.
  for( auto it = m_linkDescriptions.cbegin(); it != m_linkDescriptions.cend(); ++it )
  {
    if( it.key() != connection && it.key()->userId() == connection->userId() && it.value().remoteAddress == address && isUsable( it.key() ) )
      return;
  }

  m_retiredLinkAddresses.removeIf( [ &address ]( const std::pair<NetworkAddress, VNumber>& entry ) { return entry.first == address; } );
  m_retiredLinkAddresses.append( { address, connection->userId() } );
}

bool NetworkManager::isRetiredLinkAddressOfOnlinePeer( const NetworkAddress& network_address )
{
  const auto entry = std::ranges::find( m_retiredLinkAddresses, network_address, &std::pair<NetworkAddress, VNumber>::first );
  if( entry == m_retiredLinkAddresses.end() )
    return false;

  if( hasAnnouncedConnectionTo( entry->second ) )
    return true;

  m_retiredLinkAddresses.erase( entry );
  return false;
}

PeerLink NetworkManager::describeLink( const Connection* connection )
{
  PeerLink link;
  link.linkId = connection->linkId();
  link.localAddress = NetworkAddress::normalizedHostAddress( connection->localAddress() );
  link.remoteAddress = NetworkAddress( connection->peerAddress(), connection->networkAddress().hostPort() );
  link.staticKey = connection->peerStaticKey();

  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    const QList<QNetworkAddressEntry> entries = network_interface.addressEntries();
    const bool owns_local_address = std::ranges::any_of( entries, [ &link ]( const QNetworkAddressEntry& entry )
    {
      return NetworkAddress::normalizedHostAddress( entry.ip() ).isEqual( link.localAddress, QHostAddress::TolerantConversion );
    } );
    if( !owns_local_address )
      continue;

    link.interfaceName = network_interface.name();
    // Loopback is decided from the address below, as before.
    const PeerLink::Class link_class = interfaceClass( network_interface );
    if( link_class != PeerLink::Class::Loopback )
      link.linkClass = link_class;
    break;
  }

  if( link.localAddress.isLoopback() )
    link.linkClass = PeerLink::Class::Loopback;
  return link;
}

bool NetworkManager::hasAnnouncedConnectionTo( VNumber user_id ) const
{
  return std::ranges::any_of( m_connections, [ this, user_id ]( Connection* connection )
  {
    return connection->userId() == user_id && announcesItsPeer( connection );
  } );
}

bool NetworkManager::announcesItsPeer( const Connection* connection ) const
{
  Connection* key = const_cast<Connection*>( connection );
  return connection->isReadyForUse() && ( !m_closingConnections.contains( key ) || m_closingPeerLinks.contains( key ) );
}

void NetworkManager::forgetConnectionState( Connection* connection )
{
  // A dial still in flight here never reached a handshake: it is a
  // filtered address, a refusal or a vanished peer, settled once and
  // only here -- and how it ended is classifyDialEnd()'s to say, from
  // what the socket recorded.
  const bool was_dial_in_flight = m_dialsInFlight.contains( connection );
  const DialEndFacts facts = connection->dialEndFacts();
  settleDial( connection, classifyDialEnd( facts ) );
  if( was_dial_in_flight && connectionEndFindsNobody( facts ) )
    emit addressClaimVoided( connection->networkAddress() );

  if( m_countedEstablishedConnections.remove( connection ) && mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteEstablishedConnectionClosed();

  if( const auto test = m_connectionTestDials.constFind( connection ); test != m_connectionTestDials.constEnd() )
  {
    const ConnectionTestDial dial = *test;
    m_connectionTestDials.erase( test );
    if( dial.isLinked )
      emit connectionTestLinkEnded( dial.testId, connection->hasReceivedBye(), connection->byeReason() );
    else
      endConnectionTestDial( dial, connection->networkAddress(), connection->dialEndFacts() );
  }

  m_closingConnections.remove( connection );
  m_closingPeerLinks.remove( connection );
  m_retiringConnections.remove( connection );
  m_retireAckWaitTicks.remove( connection );
  m_pendingRetireAcks.remove( connection );
  m_heldNotResponding.remove( connection );
  forgetJudgment( connection ); // before the description goes: it names the interface
  m_linkDescriptions.remove( connection );
  m_otherKeyLinks.remove( connection );
}

void NetworkManager::endConnectionTestDial( const ConnectionTestDial& dial, const NetworkAddress& network_address, const DialEndFacts& facts )
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // A listener that took the connection and sent no Hello may be a 5.x:
  // the test tries the old HELLO once, whatever the bridge tried there
  // before (retryAsLegacyOnce()'s memory is for the dialer's dials).
  // A Hello we refused (another password) came from a BeeBEEP 6: no old HELLO for it.
  if( mp_legacyManager && facts.reachedPeer && !facts.handshakeCompleted && !facts.receivedBye && !facts.sentByeReason.has_value()
      && !isAddressRefused( network_address ) )
  {
    // Under a network password the old HELLO would carry its hash to
    // whoever listens there, as any dial's would: the test ends saying so.
    if( withholdsLegacyDialTo( network_address, "a connection test's listener that said nothing" ) )
    {
      emit connectionTestLegacyWithheld( dial.testId, facts, dial.connectMsecs, !m_listedHosts.announcesOnlyToListed() ); // onNewHereAnnounced()'s rule for the old datagram
      return;
    }
    m_legacyConnectionTests.insert( network_address.toString(), LegacyConnectionTest{ dial.testId, facts, dial.connectMsecs } );
    emit connectionTestLegacyRetrying( dial.testId, facts, dial.connectMsecs );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection test" << qPrintable( dial.testId.toString( QUuid::WithoutBraces ) ) << "got no Hello from"
                          << qPrintable( network_address.toString() ) << "-- trying the old protocol there";
    // Out of the teardown that called us: the native connection is still
    // being removed, and the bridge's own hasConnectionTo() must not meet it.
    QMetaObject::invokeMethod( this, [ this, network_address ]()
    {
      if( mp_legacyManager )
        mp_legacyManager->connectTo( network_address );
    }, Qt::QueuedConnection );
    return;
  }
#else
  Q_UNUSED( network_address )
#endif
  emit connectionTestDialEnded( dial.testId, facts, dial.connectMsecs );
}

void NetworkManager::setConnectionConfigStore( ConnectionSocketConfigStore* store )
{
  mp_connectionConfigStore = store;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
void NetworkManager::setLegacyDownloadFolder( const QString& download_folder_path )
{
  if( mp_legacyManager )
    mp_legacyManager->setFileTransferDownloadFolder( download_folder_path );
}

void NetworkManager::enableLegacyBridge( const LegacyConnectionSocketConfig& config, const QUuid& default_group_uuid,
                                         const QString& database_path, const QByteArray& database_password, const QString& file_transfer_download_folder_path,
                                         const std::optional<KnownAddressRetention>& address_retention, const QDateTime& address_retention_now )
{
  if( mp_legacyManager )
    return;

  mp_legacyManager = new LegacyManager( config, default_group_uuid, this );
  mp_legacyManager->setDirectoryDatabase( database_path, database_password );
  if( address_retention.has_value() )
    mp_legacyManager->setAddressRetention( *address_retention, address_retention_now );
  mp_legacyManager->setFileTransferDownloadFolder( file_transfer_download_folder_path );
  mp_legacySniffer = new LegacyInboundSniffer( this );
  mp_legacyManager->setFileTransferAdmission( [ this ]( const QHostAddress& host, quint16 port ) { return legacyFilePortRefusal( host, port ); } );

  connect( mp_legacySniffer, &LegacyInboundSniffer::classified, this, &NetworkManager::onInboundClassified );
  connect( mp_legacyManager, &LegacyManager::identityResolutionRequested, this, &NetworkManager::legacyIdentityResolutionRequested );
  connect( mp_legacyManager, &LegacyManager::newMessage, this, [ this ]( VNumber user_id, const Message& message )
  {
    emit newMessage( user_id, message, QByteArray() );
  } );
  // **Deliberately false for a bridge connection**: the legacy bridge is out
  // of the dial discipline, so a 5.x peer's queue rides the tick even when a
  // queued message dialed it.
  connect( mp_legacyManager, &LegacyManager::peerConnected, this, [ this ]( VNumber user_id, const NetworkAddress& network_address, bool was_outbound_dial )
  {
    emit peerConnected( user_id, network_address, was_outbound_dial, false, false, QString(), false, false );
  } );
  connect( mp_legacyManager, &LegacyManager::peerDisconnected, this, &NetworkManager::legacyPeerDisconnected );
  connect( mp_legacyManager, &LegacyManager::peerDisconnected, this, &NetworkManager::peerDisconnected );
  connect( mp_legacyManager, &LegacyManager::peerAddressConfirmed, this, &NetworkManager::onLegacyPeerAddressConfirmed );
  connect( mp_legacyManager, &LegacyManager::outboundHandshakeRefused, this, &NetworkManager::onLegacyOutboundHandshakeRefused );
  connect( mp_legacyManager, &LegacyManager::outboundRefusedForPassword, this, &NetworkManager::onLegacyOutboundRefusedForPassword );
  connect( mp_legacyManager, &LegacyManager::inboundRefusedForPassword, this, &NetworkManager::onLegacyInboundRefusedForPassword );
  connect( mp_legacyManager, &LegacyManager::linkEndedOutOfSight, this, [ this ]( bool by_peer )
  {
    if( mp_networkStats == Q_NULLPTR )
      return;
    if( by_peer )
      mp_networkStats->noteLegacyHandshakeEndedOutOfSight();
    else
      mp_networkStats->noteLegacyPeerRefusedOutOfSight();
  } );
  connect( mp_legacyManager, &LegacyManager::savedOldGenerationPeersLoaded, this, &NetworkManager::legacyKnownPeersLoaded );
  connect( mp_legacyManager, &LegacyManager::sharedAccountsKnown, this, &NetworkManager::legacySharedAccountsKnown );
  connect( mp_legacyManager, &LegacyManager::savedUsersLeftToNobody, this, &NetworkManager::legacyUsersLeftToNobody );
  connect( mp_legacyManager, &LegacyManager::upgradedInstallationMet, this, &NetworkManager::legacyUpgradedInstallationMet );
  connect( mp_legacyManager, &LegacyManager::savedAddressesLoaded, this, &NetworkManager::legacyKnownAddressesLoaded );
  connect( mp_legacyManager, &LegacyManager::fileTransferStateChanged, this, &NetworkManager::legacyFileTransferStateChanged );
  connect( mp_legacyManager, &LegacyManager::fileTransferProgress, this, &NetworkManager::legacyFileTransferProgress );
  connect( mp_legacyManager, &LegacyManager::fileTransferCompleted, this, &NetworkManager::legacyFileTransferCompleted );
  connect( mp_legacyManager, &LegacyManager::fileReceivedInMemory, this, &NetworkManager::legacyFileReceivedInMemory );
  connect( mp_legacyManager, &LegacyManager::fileUploadBytesRequested, this, &NetworkManager::legacyFileUploadBytesRequested );

  m_broadcaster.setLegacyAnnounceEnabled( true );
  m_multicaster.setLegacyAnnounceEnabled( true );
  // A 5.x datagram heard on our networks makes the old datagram go again every period (sendLegacyBeep()); a Bonjour record does not.
  const auto note_old_datagram = [ this ]( const NetworkAddress& network_address )
  {
    if( isOnJoinedNetwork( network_address.hostAddress() ) )
      m_legacyBeep.noteOldDatagramFrom( network_address );
  };
  connect( &m_broadcaster, &NetworkBroadcaster::legacyPeerFound, this, note_old_datagram );
  connect( &m_multicaster, &NetworkMulticaster::legacyPeerFound, this, note_old_datagram );
  connect( &m_broadcaster, &NetworkBroadcaster::legacyPeerFound, this, &NetworkManager::onLegacyPeerFound );
  connect( &m_multicaster, &NetworkMulticaster::legacyPeerFound, this, &NetworkManager::onLegacyPeerFound );
  connect( &m_bonjour, &BonjourDiscoverer::legacyPeerFound, this, &NetworkManager::onLegacyPeerFound );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy bridge to BeeBEEP 5.x peers enabled";
}

void NetworkManager::resolveLegacyIdentity( LegacyConnection* connection, VNumber user_id )
{
  if( mp_legacyManager )
    mp_legacyManager->resolveIdentity( connection, user_id );
}

void NetworkManager::registerLegacyFileOffer( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const ChatMessageAttachment& attachment )
{
  LegacyFileTransferServer* engine = mp_legacyManager ? mp_legacyManager->fileTransferServer() : Q_NULLPTR;
  if( !engine )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot register the legacy file offer of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- the engine is not running";
    return;
  }
  engine->registerOffer( message_id, peer_uuid, local_path, attachment );
}

void NetworkManager::registerLegacyVoiceOffer( const QUuid& message_id, const QUuid& peer_uuid, const ChatMessageAttachment& attachment, qint64 wav_size,
                                               const QByteArray& wav_sha256 )
{
  LegacyFileTransferServer* engine = mp_legacyManager ? mp_legacyManager->fileTransferServer() : Q_NULLPTR;
  if( !engine )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "cannot register the legacy voice offer of message" << qPrintable( message_id.toString( QUuid::WithoutBraces ) ) << "-- the engine is not running";
    return;
  }
  engine->registerVoiceOffer( message_id, peer_uuid, attachment, wav_size, wav_sha256 );
}

void NetworkManager::settleLegacyFileReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, bool kept )
{
  if( LegacyFileTransferServer* engine = mp_legacyManager ? mp_legacyManager->fileTransferServer() : Q_NULLPTR )
    engine->settleReceivedInMemory( message_id, peer_uuid, kept );
}

void NetworkManager::grantLegacyFileUploadBytes( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes )
{
  if( LegacyFileTransferServer* engine = mp_legacyManager ? mp_legacyManager->fileTransferServer() : Q_NULLPTR )
    engine->grantUploadBytes( message_id, peer_uuid, bytes );
}

void NetworkManager::noteNativeAccount( const QUuid& peer_uuid, const QString& account_name, const QString& domain_name )
{
  if( mp_legacyManager )
    mp_legacyManager->noteNativeAccount( peer_uuid, account_name, domain_name );
}

void NetworkManager::noteLegacyUserName( const QUuid& user_uuid, const QString& name )
{
  if( mp_legacyManager )
    mp_legacyManager->noteUserName( user_uuid, name );
}

void NetworkManager::noteNativePeer( const QUuid& peer_uuid )
{
  if( mp_legacyManager )
  {
    mp_legacyManager->noteNativePeer( peer_uuid );
    mp_legacyManager->partInstallation( peer_uuid ); // the one place a 5.x installation's row becomes a native peer's
  }
}

void NetworkManager::closeLegacyLinksOf( const QUuid& peer_uuid )
{
  if( !mp_legacyManager )
    return;

  for( const VNumber user_id : mp_legacyManager->closeEverythingWith( peer_uuid ) )
  {
    const bool still_native = std::any_of( m_connections.cbegin(), m_connections.cend(), [ this, user_id ]( Connection* connection )
    {
      return connection->userId() == user_id && connection->isReadyForUse() && !m_closingConnections.contains( connection );
    } );
    emit legacyPeerDisconnected( user_id );
    if( !still_native )
      emit peerDisconnected( user_id );
  }
}

int NetworkManager::legacyInboundPendingCount() const
{
  return mp_legacySniffer != Q_NULLPTR ? mp_legacySniffer->pendingCount() : 0;
}

void NetworkManager::onInboundClassified( qintptr socket_descriptor, bool is_legacy )
{
  if( !is_legacy || !mp_legacyManager )
  {
    acceptNativeDescriptor( socket_descriptor );
    return;
  }

  LegacyConnection* connection = mp_legacyManager->adoptInbound( socket_descriptor );
  if( isAddressRefused( connection->networkAddress() ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "refusing inbound legacy connection from" << qPrintable( connection->networkAddress().toString() )
                          << "-- blocked, or not on the administrator's list";
    if( !isAddressBlocked( connection->networkAddress() ) && mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteNotListedLinkRefused();
    mp_legacyManager->removeConnection( connection );
  }
}

void NetworkManager::onLegacyPeerFound( const NetworkAddress& network_address )
{
  // **Heard, answered, never dialed, on every network**: a 5.x datagram or Bonjour record proves nothing, and its
  // source may be forged -- one would turn every BeeBEEP there into a dialer at that address, each handing over its
  // HELLO. Our BEE-BEEP goes back instead, at the source's discovery port: a real 5.x dials in, one dial later, and
  // its HELLO is read before ours goes. Only on our networks, as a native discovery, and once per source per period,
  // never to a native announcer (SmartLegacyBeep::mayAnswer()): two new-generation nodes that never link would
  // otherwise answer each other's answer for ever.
  if( !isOnJoinedNetwork( network_address.hostAddress() ) )
  {
    logLegacyDialSkippedOnce( network_address, "a 5.x discovery from outside our networks" );
    if( mp_networkStats != Q_NULLPTR )
      mp_networkStats->noteDiscoveryDialOffLinkDropped();
    return;
  }
  if( isAddressRefused( network_address ) || hasConnectionTo( network_address ) )
    return; // blocked or not listed, or linked already: nothing to ask of it
  logLegacyDialSkippedOnce( network_address, "a 5.x only heard -- beeped back, the 5.x dials in" );
  if( !m_legacyAnswerClock.isValid() )
    m_legacyAnswerClock.start();
  if( m_legacyBeep.mayAnswer( network_address, m_legacyAnswerClock.elapsed() ) )
    sendLegacyBeepTo( NetworkAddress( network_address.hostAddress(), m_broadcastPort ) );
}

bool NetworkManager::withholdsLegacyDialTo( const NetworkAddress& network_address, const char* road )
{
  if( m_connectionConfig.networkPassword.isEmpty() || m_legacyAddresses.contains( network_address ) )
    return false;
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteLegacyDialWithheld();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() ) << "with the old protocol --" << road
                        << "and a network password is set: its HELLO would carry the password's hash; a 5.x there dials in";
  return true;
}

void NetworkManager::connectToLegacyAddress( const NetworkAddress& network_address, const CircleList& last_declared )
{
  if( !mp_legacyManager )
    return;

  if( !m_legacyAddresses.contains( network_address ) )
    m_legacyAddresses.append( network_address );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "asked to connect to saved legacy address" << qPrintable( network_address.toString() );
  attemptLegacyConnectionTo( network_address, last_declared );
}

void NetworkManager::attemptLegacyConnectionTo( const NetworkAddress& network_address, const CircleList& last_declared )
{
  if( !mp_legacyManager || m_isDark )
    return;
  if( isAddressRefused( network_address ) )
  {
    logLegacyDialSkippedOnce( network_address, "it is blocked, or not on the administrator's list" );
    return;
  }
  if( hasConnectionTo( network_address ) )
  {
    logLegacyDialSkippedOnce( network_address, "a connection there exists already" );
    return;
  }
  if( m_legacyPasswordRefusedAddresses.contains( network_address.toString() ) )
  {
    // Each old dial hands our password's token to a host that has just shown another one: it dials in, or nothing.
    logLegacyDialSkippedOnce( network_address, "it answered under another network password; it may dial in" );
    return;
  }
  // **Under a network password, never our HELLO first**: it carries the password's hash to whoever answers at that
  // address now. A saved 5.x gets our BEE-BEEP instead, at its discovery port: it dials in, its token is checked, and
  // only then is ours sent. A 5.x only heard is never dialed (onLegacyPeerFound()).
  if( !m_connectionConfig.networkPassword.isEmpty() )
  {
    logLegacyDialSkippedOnce( network_address, "a network password is set: our HELLO would carry its hash -- beeped instead, the 5.x dials in" );
    sendLegacyBeepTo( NetworkAddress( network_address.hostAddress(), m_broadcastPort ) );
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dialing legacy address" << qPrintable( network_address.toString() );
  mp_legacyManager->connectTo( network_address, last_declared );
}

void NetworkManager::onLegacyPeerAddressConfirmed( VNumber user_id, const NetworkAddress& network_address, bool sends_receipts )
{
  const QString address_key = network_address.toString();
  m_legacyPasswordRefusedAddresses.remove( address_key );
  const QString logged_prefix = address_key + QLatin1Char( '|' );
  m_legacyDialSkipsLogged.removeIf( [ &logged_prefix ]( const QString& logged ) { return logged.startsWith( logged_prefix ); } );
  m_legacyBeep.forgetAnsweredHost( network_address.hostAddress(), QNetworkInterface::allAddresses() ); // a real 5.x: its next datagram, a restart, is answered at once

  if( const auto test = m_legacyConnectionTests.constFind( network_address.toString() ); test != m_legacyConnectionTests.constEnd() )
  {
    emit connectionTestLegacyAnswered( test->testId );
    m_legacyConnectionTests.erase( test );
  }

  if( network_address.isHostAddressValid() && network_address.isHostPortValid() && !m_legacyAddresses.contains( network_address ) )
    m_legacyAddresses.append( network_address );
  m_otherProtocolTriedAddresses.removeAll( network_address );

  emit legacyPeerConnected( user_id, network_address, sends_receipts );
}

void NetworkManager::onLegacyOutboundHandshakeRefused( const NetworkAddress& network_address )
{
  // Most likely an old peer that installed the new client at the same
  // address: forget the legacy hint (LegacyManager already dropped the
  // saved row) and try natively, once. A native success is then saved by
  // Core as an ordinary known address.
  m_legacyAddresses.removeAll( network_address );
  if( const auto test = m_legacyConnectionTests.constFind( network_address.toString() ); test != m_legacyConnectionTests.constEnd() )
  {
    // A connection test's old HELLO: no native retry, the test reports.
    emit connectionTestDialEnded( test->testId, test->facts, test->connectMsecs );
    m_legacyConnectionTests.erase( test );
    return;
  }
  if( m_otherProtocolTriedAddresses.contains( network_address ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy address" << qPrintable( network_address.toString() )
                          << "did not complete an old handshake, and the native protocol was already tried there; giving up";
    return;
  }

  m_otherProtocolTriedAddresses.append( network_address );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "legacy address" << qPrintable( network_address.toString() )
                        << "did not complete an old handshake; trying it natively";
  attemptConnectionTo( network_address, DialReason::KnownAddress ); // a saved address, like the ones loadSavedKnownAddresses() dials
}

void NetworkManager::onLegacyOutboundRefusedForPassword( const NetworkAddress& network_address )
{
  if( const auto test = m_legacyConnectionTests.constFind( network_address.toString() ); test != m_legacyConnectionTests.constEnd() )
  {
    // A connection test's old HELLO: the test reports, nothing is remembered.
    emit connectionTestDialEnded( test->testId, test->facts, test->connectMsecs );
    m_legacyConnectionTests.erase( test );
    return;
  }

  m_legacyPasswordRefusedAddresses.insert( network_address.toString() );
  m_legacyBeep.forgetAnsweredHost( network_address.hostAddress(), QNetworkInterface::allAddresses() ); // its HELLO proved a 5.x: a restart is answered at once
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "legacy address" << qPrintable( network_address.toString() )
                          << "answered as a 5.x under another network password: kept as a 5.x, never dialed again this run -- it may dial in";
}

void NetworkManager::onLegacyInboundRefusedForPassword( const NetworkAddress& network_address )
{
  if( mp_networkStats != Q_NULLPTR )
    mp_networkStats->noteLegacyInboundRefusedForPassword();
  m_legacyBeep.forgetAnsweredHost( network_address.hostAddress(), QNetworkInterface::allAddresses() ); // its HELLO proved a 5.x: a restart is answered at once
  const QString host = NetworkAddress::normalizedHostAddress( network_address.hostAddress() ).toString();
  if( m_legacyInboundRefusedLogged.contains( host ) )
    return;
  if( m_legacyInboundRefusedLogged.size() >= c_legacyDialSkipsLoggedMax )
    m_legacyInboundRefusedLogged.clear();
  m_legacyInboundRefusedLogged.insert( host );
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "refuses the 5.x at" << qPrintable( host )
                         << "-- it uses another network password; said once a run, each refusal counted (legacyInboundRefusedForPassword)";
}

void NetworkManager::logLegacyDialSkippedOnce( const NetworkAddress& network_address, const char* cause )
{
  const QString logged = network_address.toString() + QLatin1Char( '|' ) + QLatin1String( cause );
  if( m_legacyDialSkipsLogged.contains( logged ) )
    return;
  if( m_legacyDialSkipsLogged.size() >= c_legacyDialSkipsLoggedMax )
    m_legacyDialSkipsLogged.clear();
  m_legacyDialSkipsLogged.insert( logged );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( network_address.toString() ) << "with the old protocol --" << cause;
}

void NetworkManager::retryAsLegacyOnce( const NetworkAddress& network_address )
{
  if( !mp_legacyManager || isAddressRefused( network_address ) )
    return;

  if( m_legacyAddresses.contains( network_address ) || m_otherProtocolTriedAddresses.contains( network_address ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "native dial to" << qPrintable( network_address.toString() )
                          << "got no handshake, and the old protocol was already tried there; giving up";
    return;
  }

  if( withholdsLegacyDialTo( network_address, "a silent native dial" ) )
    return;

  m_otherProtocolTriedAddresses.append( network_address );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "native dial to" << qPrintable( network_address.toString() )
                        << "reached a listener but got no handshake; trying it with the old protocol";
  attemptLegacyConnectionTo( network_address );
}
#endif
