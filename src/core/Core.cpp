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

/**
 * @file Core.cpp
 * @brief Core construction and the shared tick-driven heartbeat (onTickEvent()).
 *
 * Everything else is split by topic into
 * CoreUser.cpp/CoreGroup.cpp/CoreConnection.cpp/CoreChat.cpp -- kept
 * here because onTickEvent() itself touches every domain (outbox drain,
 * read-cursor-check promotion, the inactive-user sweep) and doesn't
 * belong to any single one of them.
 */

#include "Core.h"
#include "AnnounceConfigStore.h"
#include "PluginConfigStore.h"
#include "PluginHost.h"
#include "GroupsConfigStore.h"
#include "ConnectionTestConfigStore.h"
#include "MessageChangeConfigStore.h"
#include "StrangerChatConfigStore.h"
#include "MeshConfigStore.h"
#include "LocalNetworksConfigStore.h"
#include "ConsoleConfigStore.h"
#include "DatabaseConfigStore.h"
#include "DefaultChatConfigStore.h"
#include "DiagnosticsConfigStore.h"
#include "DialConfigStore.h"
#include "NetworkLimitsConfigStore.h"
#include "GossipConfigStore.h"
#include "KeepaliveConfigStore.h"
#include "Log.h"
#include "NetworkDefaults.h"
#include "IdentityCardsPayload.h"
#include "RelayEnvelopeKeys.h"
#include "RelayEnvelopePayload.h"
#include "SmartKeyChangeHold.h"
#include "FrameCompression.h"
#include "WakeConfigStore.h"
#include "UpdateConfigStore.h"

#include <QRandomGenerator>
#include <QSettings>

#include <openssl/crypto.h>

namespace
{

/**
 * How often onTickEvent() runs removeInactiveUsers() automatically:
 * roughly once per hour at TickManager's default 1000ms cadence. A 30-day
 * threshold does not need checking every single tick; this is just
 * frequent enough that a change (a peer going quiet, this installation
 * losing track of a non-administered group) is picked up without a long
 * blind spot.
 */
constexpr int c_inactiveUserCheckIntervalTicks = 3600;

/**
 * How often onTickEvent() refreshes m_localNetworks, roughly every 10 s
 * at TickManager's default 1 s cadence: soon enough to follow a Windows
 * category edited in the system settings or a gateway MAC that just entered
 * the ARP cache, rare enough that reading the routing tables costs nothing.
 */
constexpr int c_networkRefreshIntervalTicks = 10;

/** How often onTickEvent() asks whether the device saves power, roughly every 5 s: a mode the user switches by hand, and a cheap read. */
constexpr int c_powerSaveCheckIntervalTicks = 5;

/** How long a draft's row waits after its last change (Core::setChatDraft()): a pause in typing, not every keystroke, reaches the disk. */
constexpr int c_chatDraftSaveDelayMsecs = 1000;

} // anonymous namespace

Core::Core( VNumberManager& vnumber_manager, QObject* parent )
  : QObject( parent )
  , m_vnumberManager( vnumber_manager )
  , m_peerCheck( KeepaliveConfig(), [ this ]() { return m_monotonicClock.elapsed(); },
                 []( quint32 bound ) { return QRandomGenerator::global()->bounded( bound ); } )
  , m_defaultChatCap( m_defaultChatConfig, [ this ]() { return m_monotonicClock.elapsed(); } )
  , m_defaultChatPace( m_defaultChatConfig, [ this ]() { return m_monotonicClock.elapsed(); } )
  , m_strangerChatPace( m_strangerChatConfig, [ this ]() { return m_monotonicClock.elapsed(); } )
  , m_newIdentityPace( m_networkLimitsConfig, [ this ]() { return m_monotonicClock.elapsed(); } )
{
  setObjectName( "Core" );
  wireConnectionTestRunner();
  // **Deliberately a connection to Core's own signal, and the first one**: whoever emits savedDataLoaded() --
  // ServiceHost, or a test's bare emit -- sets the flag, and since direct connections run in the order they were
  // made, it is set before any other listener runs: the publisher's rebuild, connected later, already reads it true.
  connect( this, &Core::savedDataLoaded, this, [ this ]() { m_savedDataLoaded = true; }, Qt::DirectConnection );
  // The groups we manage judged once, silently: a warning is for a change seen, never for the state found at start.
  connect( this, &Core::savedDataLoaded, this, [ this ]()
  {
    m_groupPairsApart.clear();
    warnGroupPairsApart( ID_INVALID ); // each group not judged yet: noted, nothing said
  }, Qt::DirectConnection );
  // A member gone or come, a group we now manage: judged again.
  connect( this, &Core::groupUpdated, this, [ this ]( VNumber group_id ) { warnGroupPairsApartIn( group_id ); }, Qt::DirectConnection );

  mp_pluginHost = std::make_unique<PluginHost>( *this ); // owned by the unique_ptr alone, never a QObject child too
  mp_pluginHost->setMonotonicClock( [ this ]() { return m_monotonicClock.elapsed(); } );
  // "In a call" follows the call plugin's sessions.
  connect( mp_pluginHost.get(), &PluginHost::sessionStarted, this, [ this ]() { onPluginSessionsChanged(); } );
  connect( mp_pluginHost.get(), &PluginHost::sessionEnded, this, [ this ]() { onPluginSessionsChanged(); } );
  connect( mp_pluginHost.get(), &PluginHost::sessionSuspended, this, [ this ]() { onPluginSessionsChanged(); } );

  // Started here and never restarted, so every gossip deadline taken from
  // it stays comparable -- see m_monotonicClock's own comment.
  m_monotonicClock.start();

  connect( &m_networkMonitor, &NetworkMonitor::onlineStateChanged, this, &Core::onNetworkOnlineStateChanged );
  // A network appearing or disappearing is exactly when the joined networks
  // change; the tick in onTickEvent() covers the changes that don't touch
  // reachability.
  connect( &m_networkMonitor, &NetworkMonitor::onlineStateChanged, &m_localNetworks, &LocalNetworks::refresh );
  // The firewall decides per profile, and another network is another
  // profile: read it again on every change of network; the first read
  // waits for our listener (FirewallWatcher's own comment says why).
  m_firewallWatcher.setDiscoveryPort( NetworkDefaults::c_broadcastPort );
  connect( &m_updateChecker, &UpdateChecker::fileAccepted, this, &Core::onUpdateFileAccepted );
  connect( &m_catalogueReader, &CatalogueReader::acceptedRead, this, &Core::onCatalogueAccepted );
  connect( &m_updateChecker, &UpdateChecker::lastCheckDateChanged, this, &Core::onUpdateCheckDateChanged );
  connect( &m_updateChecker, &UpdateChecker::trustChanged, this, &Core::onUpdateTrustChanged );
  // A clamped clock stands on a floor, so its date repeats from start to
  // start: no date then, or that machine would never check again.
  m_updateChecker.setTodayFunction( [ this ]() { return m_clockGuard.isClamped() ? QDate() : m_clockGuard.now().date(); } );
  connect( this, &Core::localListenPortChanged, &m_firewallWatcher, [ this ]() { m_firewallWatcher.onListening( m_localListenPort ); } );
  // Another network, or the system's category of one, is another profile: a verdict a peer set aside holds again until one comes in on it.
  connect( &m_localNetworks, &LocalNetworks::joinedNetworksChanged, &m_firewallWatcher, &FirewallWatcher::forgetDisproof );
  connect( &m_localNetworks, &LocalNetworks::joinedNetworksChanged, &m_firewallWatcher, [ this ]()
  {
    m_firewallWatcher.setLanProfiles( FirewallWatcher::lanProfilesOf( m_localNetworks.joinedNetworks() ) );
    m_firewallWatcher.recheck();
  } );
  connect( &m_localNetworks, &LocalNetworks::joinedNetworksChanged, this, [ this ]()
  {
    keepLeaseInterfaces( m_localNetworks.joinedNetworks() );
    QSet<QString> network_keys;
    for( const JoinedNetwork& joined : m_localNetworks.joinedNetworks() )
      network_keys.insert( networkKeyOf( joined ) );
    m_outOfSightRedials.forgetNetworksNotIn( network_keys ); // dialed only on the network each was learned on
    m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );
    emit joinedNetworksChanged( m_localNetworks.joinedNetworks() );
    refreshLocalLanEndpoints();
  } );
  m_outOfSightRedials.setMax( m_announceConfig.outOfSightRedialsMax );
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );

  // Wired once here, self-contained, exactly like m_networkMonitor's own
  // connection above -- see m_fileTransferIOWorker's own doc comment for
  // why this collaborator is owned directly rather than externally like
  // NetworkManager. AutoConnection: direct/synchronous for as long as
  // nothing calls fileTransferIOWorker().moveToThread() (every bare-Core
  // unit test), queued automatically once ServiceHost does exactly that
  // in the real app.
  // A caller-given request id is in flight until its answer: see requestChatHistory().
  connect( this, &Core::chatHistoryLoaded, this, [ this ]( const QUuid& request_id ) { m_historyRequestsInFlight.remove( request_id ); } );
  // Whatever may change who the mesh's inbox opens for -- a user, a key, a block -- is taken at the next envelope.
  connect( this, &Core::userUpdated, this, [ this ]() { m_compactInboxContactsDirty = true; m_bluetoothAnswerableKeysDirty = true; } );
  connect( this, &Core::userRemoved, this, [ this ]() { m_compactInboxContactsDirty = true; m_bluetoothAnswerableKeysDirty = true; } );
  connect( this, &Core::userBlockedChanged, this, [ this ]() { m_compactInboxContactsDirty = true; m_bluetoothAnswerableKeysDirty = true; } );
  // A shared group admits its members to the inbox: a membership changed may change who is in it.
  connect( this, &Core::groupUpdated, this, [ this ]() { m_compactInboxContactsDirty = true; } );
  connect( this, &Core::groupJoined, this, [ this ]() { m_compactInboxContactsDirty = true; } );
  connect( this, &Core::chatSearchFinished, this, [ this ]( const QUuid& request_id )
  {
    if( request_id == m_chatSearchInFlight )
      m_chatSearchInFlight = QUuid();
  } );

  connect( this, &Core::openSendFileRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::openSendFile );
  connect( this, &Core::openSendBytesRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::openSendBytes );
  connect( this, &Core::closeSendFileRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::closeSendFile );
  connect( this, &Core::readChunkRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::readChunk );
  connect( this, &Core::openReceiveFileRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::openReceiveFile );
  connect( this, &Core::openReceiveBufferRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::openReceiveBuffer );
  connect( this, &Core::takeReceiveBufferRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::takeReceiveBuffer );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::receiveBufferTaken, this, &Core::onReceiveBufferTaken );
  connect( this, &Core::openReceiveFileForResumeRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::openReceiveFileForResume );
  connect( this, &Core::closeReceiveFileRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::closeReceiveFile );
  connect( this, &Core::discardReceiveFileRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::discardReceiveFile );
  connect( this, &Core::writeChunkRequested, &m_fileTransferIOWorker, &FileTransferIOWorker::writeChunk );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::sendFileOpenFailed, this, &Core::onSendFileOpenFailed );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::sendSourceChanged, this, &Core::onSendSourceChanged );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::sendBytesReleased, this, &Core::onSendBytesReleased );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::chunkReadCompleted, this, &Core::onChunkReadCompleted );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::receiveFileOpenFailed, this, &Core::onReceiveFileOpenFailed );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::receiveFileOpenedForResume, this, &Core::onReceiveFileOpenedForResume );
  connect( &m_fileTransferIOWorker, &FileTransferIOWorker::chunkWriteCompleted, this, &Core::onChunkWriteCompleted );

  m_peerCheckTimer.setSingleShot( true );
  connect( &m_peerCheckTimer, &QTimer::timeout, this, &Core::onPeerCheckTimer );

  m_chatDraftSaveTimer.setSingleShot( true );
  m_chatDraftSaveTimer.setInterval( c_chatDraftSaveDelayMsecs );
  connect( &m_chatDraftSaveTimer, &QTimer::timeout, this, &Core::flushChatDrafts );
}

void Core::post( VNumber recipient_id, const Message& message, SmartOutbox::Kind kind, std::optional<SmartSendClass::Class> send_class_hint )
{
  if( isRefusedByPeer( recipient_id, message ) )
    return; // the user was told once, at the notice

  // Held for a key change the person has not confirmed: what would be false
  // once late never waits, and a newer state replaces the one still waiting.
  if( isHeldForKeyChange( recipient_id, message ) )
  {
    if( SmartKeyChangeHold::drops( message.type() ) )
      return;
    (void)m_outbox.removeIf( recipient_id, [ &message ]( const Message& queued ) { return SmartKeyChangeHold::supersedes( message, queued ); } );
  }

  const User recipient = m_userManager.findUser( recipient_id );
  SmartOutbox::Reach reach = SmartOutbox::Reach::None;
  if( recipient.status() == User::Online )
    reach = SmartOutbox::Reach::Direct;
  else if( kind == SmartOutbox::Kind::Fresh && !isUserBlocked( recipient.privateUuid() ) && outboxRelayHopFor( recipient_id ) != ID_INVALID )
    reach = SmartOutbox::Reach::ThroughRelay;

  switch( m_outbox.post( recipient_id, message, kind, reach, send_class_hint ) )
  {
  case SmartOutbox::Verdict::SendNow:
    drainOutboxFor( recipient_id );
    break;
  case SmartOutbox::Verdict::SendNowAndDial:
    drainOutboxFor( recipient_id );
    requestDialForQueuedMessages( recipient_id );
    break;
  case SmartOutbox::Verdict::QueuedAndDial:
    requestDialForQueuedMessages( recipient_id );
    break;
  case SmartOutbox::Verdict::Queued:
    break;
  }
}

void Core::requestDialForQueuedMessages( VNumber user_id )
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.status() == User::Online || isUserBlocked( user.privateUuid() ) )
    return;

  // **Both ways at once**: neither knows whether the other will answer,
  // and whichever link comes up first carries what waits.
  dialNearbyForQueuedMessages( user );
  dialLastAddressForQueuedMessages( user );
}

void Core::dialLastAddressForQueuedMessages( const User& user )
{
  if( !m_connectionProblemInterfaces.isEmpty() )
    return; // "me": a dial would fail for the same reason the links went quiet

  const NetworkAddress address = m_relayRoutingTable.lastAddress( user.privateUuid() );
  if( !isShareableAddress( address ) )
    return;
  if( isKnownOutOfSight( user.privateUuid() ) )
  {
    m_networkStats.noteDialWithheldOutOfSight();
    return;
  }
  emit directConnectRequested( address, DialReason::QueuedMessages );
}

void Core::postToAll( const VNumberSet& recipient_ids, const Message& message )
{
  for( VNumber recipient_id : recipient_ids )
    post( recipient_id, message, SmartOutbox::Kind::FanOut );
}

bool Core::drainOutboxFor( VNumber user_id )
{
  if( isUserBlocked( m_userManager.findUser( user_id ).privateUuid() ) )
  {
    // Never reachable again by definition (resolveIncomingPeerIdentity()
    // refuses this peer's identity outright), so unlike an ordinary
    // unreachable recipient there is no later tick worth waiting for --
    // drop what's queued now instead of retrying forever.
    qCDebug( lcCore ) << qPrintable( objectName() ) << "discarding" << m_outbox.takeEntriesFor( user_id ).size()
                       << "queued message(s) for blocked user id" << user_id;
    return false;
  }

  // Direct delivery when user_id is itself reachable. Otherwise, fall
  // back to relaying through a next hop -- an online admin of a
  // CustomGroup user_id belongs to if one exists, else the best usable
  // candidate this device learned about via gossip
  // (usableRelayHopFor()); if none is usable right now, leave
  // everything queued for a later tick, same as always.
  const bool user_online = m_userManager.findUser( user_id ).status() == User::Online;
  VNumber next_hop_id = ID_INVALID;

  if( user_online && isReachedOnlyThroughAnotherKey( user_id ) )
    return false; // every link proves another key: all of it waits, in order, for the pin's holder or the person's yes

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  if( user_online && isLegacyPeer( user_id ) && holdsForLegacyVoiceOffers( user_id ) )
    return false; // a voice note's WAV is still being measured: all of it waits, in order, behind its offer
#endif

  if( !user_online )
  {
    next_hop_id = outboxRelayHopFor( user_id );
    if( next_hop_id == ID_INVALID )
      return false; // no relay hop this installation is willing to talk to at all, right now
  }

  // What the person wrote waits for a key change they have not confirmed;
  // the rest leaves. Back at the front, in order, for confirmE2EKeyChange().
  QList<OutboxEntry> entries = m_outbox.takeEntriesFor( user_id );
  QList<OutboxEntry> held_entries;
  if( m_userManager.findUser( user_id ).isE2eKeyChangeUnconfirmed() )
  {
    for( auto it = entries.begin(); it != entries.end(); )
    {
      if( isHeldForKeyChange( user_id, it->message ) )
      {
        if( !SmartKeyChangeHold::drops( it->message.type() ) ) // queued before the change: false once late too
          held_entries.append( *it );
        it = entries.erase( it );
      }
      else
      {
        ++it;
      }
    }
    if( !held_entries.isEmpty() )
      m_outbox.requeueFront( user_id, held_entries ); // silently: every tick asks again, the hold's start was logged once
    if( entries.isEmpty() )
      return false; // nothing delivered: costs this tick nothing
  }

  // **Sealed or not relayed**: through a relay what
  // leaves is sealed to the recipient's key, or it is our own identity card
  // alone, which carries the key a seal would need and so cannot be sealed.
  // Anything else for a recipient with no key here waits, in order, as for
  // one offline, and our card goes to it instead: its answer is its own card,
  // and what waits then leaves sealed. The key is derived once per drain.
  QByteArray seal_key;
  if( !user_online && mp_e2eIdentity )
  {
    const QByteArray recipient_e2e_key = m_userManager.findUser( user_id ).e2ePublicKey();
    if( !recipient_e2e_key.isEmpty() )
      seal_key = RelayEnvelopeKeys::sealKeyTo( *mp_e2eIdentity, recipient_e2e_key );
  }
  const QUuid local_uuid = m_userManager.localUser().privateUuid();
  QList<OutboxEntry> waiting_for_key;
  bool delivered = false;

  for( const OutboxEntry& entry : std::as_const( entries ) )
  {
    Message message = entry.message; // a copy, re-stamped below

    // **The envelope says when a message is transmitted, not when it was
    // queued**: a message may wait here for hours for a peer that is
    // away, and the receiver files it by that wait -- the envelope's
    // timestamp less the payload's, both from this one clock, right even
    // when the clock itself is wrong (SmartChatMessagePlacement). Every
    // transmission stamps again, a retry and a message requeued after a
    // relay's refusal included.
    message.setTransmissionTime( m_clockGuard.nowUtc() );

    if( user_online )
    {
      sendToReachablePeer( user_id, message, entry.sendClassHint );
    }
    else
    {
      // Our own card alone goes in clear, even to a recipient whose key is
      // here: it may not hold ours, and a seal it cannot open would wait there.
      const bool own_card = message.type() == Message::Type::IdentityCards
                            && IdentityCardsPayload::carriesOnlyOwnCardOf( message.data(), local_uuid, false );
      if( !own_card && seal_key.isEmpty() )
      {
        waiting_for_key.append( entry );
        continue;
      }

      // originUuid()/finalRecipientUuid() are QUuids, never VNumbers --
      // see RelayEnvelopePayload's own class comment for why a VNumber
      // would be meaningless once this envelope leaves this installation.
      RelayEnvelopePayload envelope;
      const QUuid envelope_id = QUuid::createUuid();
      envelope.setEnvelopeId( envelope_id );
      envelope.setOriginUuid( local_uuid );
      envelope.setFinalRecipientUuid( m_userManager.findUser( user_id ).privateUuid() );
      envelope.setHopCount( RelayEnvelopePayload::c_initialHopCount );
      envelope.setOriginProfileVersion( m_userManager.localUser().profile().lastModified() ); // a far recipient's cue to ask for our identity

      if( own_card )
      {
        envelope.setWrappedMessageBytes( message.toByteArray() );
        m_networkStats.noteRelayEnvelopeSentPlainOwnCard();
      }
      else
      {
        // **Deliberately compressed before sealing** (FrameCompression, only
        // when it pays): sealed bytes cannot shrink later. Compression leaks
        // through length only when attacker-chosen text shares a compressed
        // unit with a secret; here a unit is one Message of one sender, and
        // the link compresses each frame before its own seal already -- what
        // a relay or the air learns is what it learned before.
        //
        // **The key is this direction's and the header is authenticated**
        // (RelayEnvelopeKeys, associatedData()): no relay can turn it round
        // nor give it another id, origin or recipient. Authenticated with the
        // header, the counter refuses a hop's replay for ever; a seal that
        // fails after it wastes one number, harmlessly.
        envelope.setReplayCounter( nextRelayReplayCounter( envelope.finalRecipientUuid() ) );
        const QByteArray encrypted_bytes = m_securityManager.encryptBufferWithKey( FrameCompression::pack( message.toByteArray() ), seal_key, envelope.associatedData() );
        if( encrypted_bytes.isEmpty() )
        {
          qCWarning( lcCore ) << qPrintable( objectName() ) << "could not seal a relayed message to user id" << user_id << "-- it waits";
          waiting_for_key.append( entry );
          continue;
        }
        envelope.setWrappedMessageBytes( encrypted_bytes );
        envelope.setE2eEncrypted( true );
      }

      sendToReachablePeer( next_hop_id, Message( Message::Type::Relay, envelope.toByteArray() ) );
      m_relayEnvelopeTracker.recordOriginated( envelope_id, user_id, m_userManager.findUser( user_id ).privateUuid(), next_hop_id, message );
    }
    delivered = true;

    // Sender-side bookkeeping is about the original message reaching a
    // transport socket at all, whether that hop is direct or the first
    // leg of a relay -- see ChatMessage::ReceiptState::Sent's own doc
    // comment.
    markChatMessageSentIfTracked( user_id, message, next_hop_id );
    markReactionDispatchedIfTracked( user_id, message );
    markChangeDispatchedIfTracked( user_id, message );
    markVoteDispatchedIfTracked( user_id, message );
  }
  if( !seal_key.isEmpty() )
    OPENSSL_cleanse( seal_key.data(), static_cast<std::size_t>( seal_key.size() ) );

  if( !waiting_for_key.isEmpty() )
  {
    m_outbox.requeueFront( user_id, waiting_for_key ); // back in front, in order: the next drain after a key takes them
    sendOwnCardThroughRelay( user_id ); // the request for its key, at most once per relayIdentityRequestMsecs
  }

  return delivered;
}

VNumber Core::outboxRelayHopFor( VNumber user_id ) const
{
  // "Me": our own interface is what failed, and a relay is reached over
  // that same interface -- waiting beats a detour that cannot work
  // either. Queued, as always, for a later tick.
  if( !m_connectionProblemInterfaces.isEmpty() )
    return ID_INVALID;
  return usableRelayHopFor( user_id );
}

Core::~Core() = default;

const PluginConfig& Core::pluginConfig() const noexcept
{
  return mp_pluginHost->config();
}

void Core::setPluginConfig( const PluginConfig& plugin_config )
{
  mp_pluginHost->setConfig( plugin_config );
}

PluginHost& Core::pluginHost() noexcept
{
  return *mp_pluginHost;
}

const PluginHost& Core::pluginHost() const noexcept
{
  return *mp_pluginHost;
}

void Core::loadSavedPluginOutbox( const QList<PluginOutboxEntry>& entries )
{
  mp_pluginHost->loadSavedOutbox( entries );
}

void Core::postPluginMessage( VNumber recipient_id, const Message& message, SmartOutbox::Kind kind, SendPriority priority )
{
  if( isPluginPeerRefused( recipient_id ) )
    return;
  post( recipient_id, message, kind, SmartSendClass::hintFor( priority ) );
}

bool Core::isPluginPeerRefused( VNumber user_id ) const
{
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  // Plugins exist from 6.0.0 on: a 5.x peer is never invited and never
  // sent a plugin message -- the policy already says LegacyPeer, and
  // this is the one door every plugin message leaves or enters by.
  if( isLegacyPeer( user_id ) )
  {
    qCDebug( lcPlugins ) << qPrintable( objectName() ) << "no plugin traffic with legacy peer user id" << user_id;
    return true;
  }
#else
  Q_UNUSED( user_id )
#endif
  return false;
}

void Core::loadSavedPluginSessions( const QList<PluginSession>& records )
{
  mp_pluginHost->loadSavedSessions( records );
}

ChatMessage Core::sendPluginInvitation( VNumber to_user_id, const PluginInvitation& invitation )
{
  if( !invitation.isValid() )
    return ChatMessage();
  return sendPluginChatMessage( to_user_id, [ &invitation ]( ChatMessage& message ) { message.setPluginInvitation( invitation ); } );
}

ChatMessage Core::sendPluginInvitationAnswer( VNumber to_user_id, const PluginInvitationAnswer& answer )
{
  if( !answer.isValid() )
    return ChatMessage();
  return sendPluginChatMessage( to_user_id, [ &answer ]( ChatMessage& message ) { message.setPluginInvitationAnswer( answer ); } );
}

ChatMessage Core::sendPluginMissedAttempt( VNumber to_user_id, const PluginMissedAttempt& attempt )
{
  if( !attempt.isValid() || attempt.writtenHere )
    return ChatMessage();
  const QUuid invitee_uuid = m_userManager.findUser( to_user_id ).privateUuid();
  // **The one plugin block a 5.x peer is sent**: the legacy bridge turns it into a line of text ("... tried to call you").
  return sendPluginChatMessage( to_user_id, [ &attempt, &invitee_uuid ]( ChatMessage& message )
  {
    message.setMessageUuid( PluginMissedAttempt::messageUuidFor( attempt.sessionId, invitee_uuid ) ); // one row per attempt and invitee, wherever it lands
    message.setPluginMissedAttempt( attempt );
  }, true );
}

void Core::addPluginMissedAttempt( VNumber from_user_id, const PluginMissedAttempt& attempt, const QUuid& message_uuid, bool read_already )
{
  if( !attempt.isValid() || message_uuid.isNull() || from_user_id == ID_LOCAL_USER || !m_userManager.findUser( from_user_id ).isValid() )
    return;
  PluginMissedAttempt written = attempt;
  written.writtenHere = true;
  ChatMessage message;
  message.setMessageUuid( message_uuid );
  message.setGroupId( from_user_id );
  message.setSenderId( from_user_id );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( from_user_id, m_clockGuard.now() ) );
  message.setPluginMissedAttempt( written );
  if( read_already )
  {
    // Never unread and never notified: another row says it, or one like it was notified a moment ago.
    message.addRecipient( ID_LOCAL_USER );
    message.updateRecipientState( ID_LOCAL_USER, ReceiptState::Read, message.timestamp() );
  }
  m_writtenHereMessageUuids.insert( message_uuid );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "writing a missed attempt" << qPrintable( message.messageUuid().toString( QUuid::WithoutBraces ) ) << "from user id" << from_user_id << "-- never sent";
  // The received message's own path: persisted, then shown, counted and notified -- onChatMessageSaved() acknowledges nothing for it.
  m_inbox.trackPending( message );
  emit chatMessageSaveRequested( message, true );
}

ChatMessage Core::sendPluginChatMessage( VNumber to_user_id, const std::function<void( ChatMessage& )>& set_block, bool to_legacy_peer_too )
{
  if( !to_legacy_peer_too && isPluginPeerRefused( to_user_id ) )
    return ChatMessage();
  QUuid private_uuid;
  VNumberSet recipients;
  if( !resolveChatParticipants( to_user_id, &private_uuid, &recipients ) )
    return ChatMessage();

  // A ChatMessage in the private chat, on the pipeline every message rides
  // (like the group invitation): the persisted outbox while the invitee is
  // offline, a relay, the notification, the history. No text: the UI renders
  // the card.
  ChatMessage message;
  message.setMessageUuid( QUuid::createUuid() );
  message.setGroupId( to_user_id );
  message.setSenderId( ID_LOCAL_USER );
  message.setTimestamp( m_chatMessagePlacement.placeWritten( to_user_id, m_clockGuard.now() ) );
  message.addRecipients( recipients );
  set_block( message );

  const ChatMessagePayload payload = outgoingChatMessagePayload( message );
  return finishOutgoingChatMessage( message, payload, recipients );
}

void Core::addPluginSystemLine( VNumber chat_id, const QString& text )
{
  addSystemLine( chat_id, text );
}

bool Core::hasRelayRouteTo( VNumber user_id ) const
{
  return m_relayRoutingTable.hasCandidates( m_userManager.findUser( user_id ).privateUuid() );
}

VNumber Core::relayedUserAt( const QHostAddress& host ) const
{
  const QHostAddress wanted = NetworkAddress::normalizedHostAddress( host );
  if( wanted.isNull() )
    return ID_INVALID;
  // By the rows, each asked of the table: someone with no row is nobody to show,
  // and looking each routed uuid up would be a scan of the rows per route.
  for( const User& user : m_userManager.remoteUsers() )
  {
    if( !m_relayRoutingTable.hasCandidates( user.privateUuid() ) )
      continue;
    const bool at_host = NetworkAddress::normalizedHostAddress( m_relayRoutingTable.lastAddress( user.privateUuid() ).hostAddress() ) == wanted
                      || NetworkAddress::normalizedHostAddress( user.networkAddress().hostAddress() ) == wanted;
    if( at_host && relayHopFor( user.id() ) != ID_INVALID )
      return user.id();
  }
  return ID_INVALID;
}

VNumber Core::relayHopFor( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.status() == User::Online )
    return ID_INVALID;
  return outboxRelayHopFor( user_id );
}

VNumber Core::reportedRelayHopFor( VNumber user_id ) const
{
  const User user = m_userManager.findUser( user_id );
  if( !user.isValid() || user.status() == User::Online )
    return ID_INVALID;
  // **Out of our sight, or with no word yet, a hop changes nothing**: their
  // route is kept, a fact, but nobody is reported through it unless in sight
  // -- not online, not in the room -- as usableRelayHopFor() writes to nobody.
  if( !isInSightAcrossAHop( user_id ) )
    return ID_INVALID;

  const auto is_contacts_only_hop = [ this ]( VNumber hop_id ) { return isContactsOnlyRelayHop( hop_id ); };
  for( VNumber hop_id : m_relayRoutingTable.candidatesFor( user.privateUuid(), is_contacts_only_hop ) )
  {
    if( isRelayingHop( m_userManager.findUser( hop_id ) ) )
      return hop_id;
  }
  return ID_INVALID;
}

void Core::refreshReportedRelayHops()
{
  // The users a hop may be reported toward now, and those that had one:
  // a user whose routes all went is in the second list only.
  VNumberSet user_ids;
  for( const User& user : m_userManager.remoteUsers() ) // by the rows: a route with no row has nobody to report it for
  {
    if( m_relayRoutingTable.hasCandidates( user.privateUuid() ) )
      user_ids.add( user.id() );
  }
  for( auto it = m_reportedRelayHops.cbegin(); it != m_reportedRelayHops.cend(); ++it )
    user_ids.add( it.key() );

  QList<VNumber> changed_user_ids;
  bool room_changed = false;
  for( VNumber user_id : user_ids )
  {
    const VNumber hop_id = reportedRelayHopFor( user_id );
    if( m_reportedRelayHops.value( user_id, ID_INVALID ) == hop_id )
      continue;
    if( hop_id == ID_INVALID )
      m_reportedRelayHops.remove( user_id );
    else
      m_reportedRelayHops.insert( user_id, hop_id );
    // The room reaches whoever a relay reaches: in it with the first hop, out with the last.
    if( applyDefaultGroupMembership( m_userManager.findUser( user_id ) ) )
      room_changed = true;
    changed_user_ids.append( user_id );
  }

  if( room_changed )
    refreshDefaultChatCap(); // once for every member this tick changed
  for( VNumber user_id : changed_user_ids )
    emit userRelayHopChanged( user_id );
}

void Core::onTickEvent()
{
  // First thing this tick does, so the gap measures what Core's own event
  // loop was busy with between two ticks rather than what this function
  // itself costs.
  if( m_sinceLastTick.isValid() )
    m_networkStats.noteCoreTickGap( m_sinceLastTick.elapsed() );
  m_sinceLastTick.restart();
  applyDuePreferences();
  applyDuePresence();
  publishBluetoothAnswerableKeys();
  // The mesh judges public packets' freshness by a clock it can believe only: none while ours may be wrong.
  emit bluetoothWallClockSynced( m_clockGuard.isClamped() || m_clockGuard.looksWrong() ? qint64( -1 ) : m_clockGuard.nowUtc().toMSecsSinceEpoch() );

  // Qt's own deferred sync writes most settings and tells nobody: the
  // file's writability is looked at every so many ticks instead.
  if( ++m_ticksSinceSettingsCheck >= c_settingsFileCheckTicks )
    checkSettingsFileWritable();

  // Before anything this tick posts: its relayed sends belong to this
  // tick's budget (SmartOutbox::startTick()).
  m_outbox.startTick();

  expireGroupInvitations(); // a no-op while nothing we sent is pending
  askStalledDownloadsAgain(); // a no-op while every download moves
  expireGroupAcceptances(); // and while nothing we accepted waits for its group

  // Placed first, so a Receive-side transfer promoted this tick has its
  // own freshly-enqueued FileTransferRequest already sitting in the
  // outbox by the time usersWithPendingMessages() below takes its
  // snapshot -- placed any later and it would only go out next tick
  // instead. See promoteQueuedFileTransferIfSlotFree()'s own doc comment
  // for why at most one is promoted per call.
  promoteQueuedFileTransferIfSlotFree();

  // The lease's claims past their T: on the tick, no timer per peer, and
  // never a status change.
  expireLeases();
  expireIdentityInUse(); // a no-op while nobody else presents this identity
  rotateOwnBluetoothPresenceWhenDue( m_monotonicClock.elapsed() );
  const qint64 mesh_now_msecs = m_monotonicClock.elapsed();
  floodOwnMeshPresenceWhenDue( mesh_now_msecs );
  for( VNumber user_id : m_lanFromBluetooth.takeDueForRetry( mesh_now_msecs ) )
    dialLanFromBluetooth( user_id, false );
  if( mp_compactInbox )
    mp_compactInbox->expire( mesh_now_msecs );
  sendDueMeshAcks( mesh_now_msecs );
  expirePendingSight(); // a no-op while no peer is held
  // Before the outbox's snapshot below, like the two above: asked this tick.
  askIdentityRequestsPastTheirWait();
  askAnnouncedChanges();

  // **Before the retry below**: a copy of the room past its deadline is
  // "not delivered" and leaves the outbox, so it is never sent again --
  // the deadline (30 s) and the ack retry (30 ticks) are about the same
  // length, and the room's copy fails instead of being re-sent.
  failLateDefaultChatCopies();

  // Same within-tick ordering reason as promoteQueuedFileTransferIfSlotFree()
  // just above: a message reactivated here is already in the outbox by the
  // time usersWithPendingMessages() below takes its snapshot, so it goes out
  // this tick instead of one tick later.
  retryUnacknowledgedChatMessages();
  retryUnacknowledgedChanges();
  retryUnacknowledgedVotes();

  mp_pluginHost->onTick(); // Bounded retries and deadlines, Durable resends, the path check

  // Same within-tick ordering reason as the two calls above: a sender
  // flushed this tick has its batched ChatMessageRead already sitting in
  // the outbox by the time usersWithPendingMessages() below takes its
  // snapshot.
  flushPendingReadAcks();

  // The cap is re-counted on every tick so its peak window follows the LAN
  // even while nobody writes to the room.
  refreshDefaultChatCap();
  // The same for who is reached only through a relay: the routes change
  // with the gossip, a hop's own status and its preferences alike.
  refreshReportedRelayHops();

  // No outbox interaction at all (a cleared/expired typing entry is a
  // purely local, in-memory fact), so unlike the three calls above,
  // its position relative to the outbox snapshot below doesn't
  // matter -- placed here purely for locality with this tick's other
  // housekeeping sweeps.
  expireStaleTypingIndicators();

  // Neither touches the outbox snapshot's correctness: expiry is local
  // bookkeeping, and a refresh queued now simply goes out in the drain below.
  m_relayEnvelopeTracker.onTick();
  m_relayEnvelopeDeduplicator.onTick();
  m_openedRelayEnvelopes.onTick();
  // Held envelopes whose origin's key never came: dropped, as they would have been at once before -- with the warning
  // a failed open used to give, since a held one was never tried.
  const int expired_envelopes = m_relayEnvelopeHold.expire( m_monotonicClock.elapsed(), m_outboxConfig.relayHeldEnvelopeMsecs );
  for( int i = 0; i < expired_envelopes; ++i )
    m_networkStats.noteRelayEnvelopeExpired();
  if( expired_envelopes > 0 )
    qCWarning( lcCore ) << qPrintable( objectName() ) << "dropped" << expired_envelopes << "held Relay envelope(s) unopened -- no key of their origin was pinned in time";
  for( VNumber user_id : m_peerLinks.onTick( preferIPv6() ) )
  {
    qCDebug( lcCore ) << qPrintable( objectName() ) << "primary link to user id" << user_id << "is now" << m_peerLinks.primaryLinkId( user_id )
                       << "-- clearly faster than the previous one for" << PeerLinkTable::c_rttHysteresisTicks << "ticks";
    updateAnnouncedNetworkAddress( user_id );
  }
  m_relayRateLimiter.onTick();
  m_relayNeighbourRateLimiter.onTick();
  m_connectionTestRunner.onTick();
  refreshGossipDigestsToPeers();

  // After the digests of this tick have been queued, so a disagreement
  // recorded earlier is looked at with the freshest view of our own peer
  // list -- and before the outbox snapshot below, so a PeerListRequest it
  // decides on leaves in this same tick.
  ++m_gossipTickSerial;
  const qint64 gossip_now_msecs = m_monotonicClock.elapsed();
  checkPendingPeerListDigests( gossip_now_msecs );

  // After the digests' requests, so this tick's are known -- and, like
  // them, before the outbox snapshot below.
  askAboutHeardUnreached( gossip_now_msecs );

  // The order, the cap and what counts against it are one decision, and
  // it lives in SmartOutbox; this supplies the delivery and nothing else.
  m_outbox.drainForTick( [ this ]( VNumber user_id ) { return drainOutboxFor( user_id ); } );

  // Strictly after the ordinary outbox drain above -- the "chat/control
  // messages first" half of the priority-interleaving rule; this call is
  // the other half. See streamActiveSendTransfers()'s own doc comment.
  streamActiveSendTransfers();

  // Promotes every peer connected during the *previous* tick into a
  // real queued read-cursor check now, so it drains on the *next* call
  // to this function -- deliberately after the drain loop above, not
  // before, or it would go out in this same tick instead. (There is no
  // UserAvatarRequest promotion here: avatar fetching is
  // on-demand-only via requestUserProfileDetails(), see
  // Core::onPeerConnected()'s own comment.)
  //
  // One database round trip per (peer, shared chat) pair -- the peer's own
  // private chat and every CustomGroup both belong to. **Never the room of
  // whoever is online now**: it asks for no read receipt, so there is no
  // read cursor of its own to reconcile.
  for( VNumber user_id : m_pendingReadCursorChecks )
  {
    emit readCursorCheckRequested( user_id, user_id ); // the peer's own private chat: chat_id == peer_id

    for( const Group& group : m_groupManager.customGroups() )
    {
      if( group.hasUser( user_id ) )
        emit readCursorCheckRequested( user_id, group.id() );
    }
  }
  m_pendingReadCursorChecks.clear();

  // Every tick, not throttled: the whole point is to notice the moment
  // somebody (NTP, the user) moves the clock. Only a real change of
  // verdict is announced, never the check itself.
  if( m_clockGuard.checkForJump() )
  {
    emitClockStateIfChanged();
    askForGroupsStampedPastTheCeiling();
  }
  askAgainForGroupsStampedPastTheCeiling();

  askForMissingMemberCards();

  // Throttled to roughly once per hour (c_inactiveUserCheckIntervalTicks)
  // rather than every tick -- see removeInactiveUsers()'s own doc comment.
  if( ++m_ticksSinceLastInactiveUserCheck >= c_inactiveUserCheckIntervalTicks )
  {
    m_ticksSinceLastInactiveUserCheck = 0;
    noteActiveDay(); // first: a day that just began counts for the sweep right below
    noteClockSeen(); // and the clock we are running on is written down, for the next start's own floor
    removeInactiveUsers();
    sweepUnmetCardRows();
    applyGroupRules(); // each group's own rules: only they take a member out for inactivity
  }

  // Same cadence, same reasoning -- see sweepExpiredFileTransferOffers()'s
  // own doc comment.
  if( ++m_ticksSinceLastFileTransferOfferSweep >= c_inactiveUserCheckIntervalTicks )
  {
    m_ticksSinceLastFileTransferOfferSweep = 0;
    sweepExpiredFileTransferOffers();
    mp_pluginHost->onHousekeepingTick(); // the Ended plugin sessions past their keep days
  }

  if( ++m_ticksSinceLastNetworkRefresh >= c_networkRefreshIntervalTicks )
  {
    m_ticksSinceLastNetworkRefresh = 0;
    m_localNetworks.refresh();
  }

  if( ++m_ticksSinceLastPowerSaveCheck >= c_powerSaveCheckIntervalTicks )
  {
    m_ticksSinceLastPowerSaveCheck = 0;
    checkPowerSaving();
  }

  applySearchDue( m_searchProgress.tick( m_searchProgress.isSearching() ? reachableUserIds() : QSet<VNumber>() ) );

  refreshWaitingMessages(); // last: whatever this tick delivered, failed or dropped
}

void Core::sendToReachablePeer( VNumber recipient_id, const Message& message, std::optional<SmartSendClass::Class> send_class_hint )
{
  if( isRefusedByPeer( recipient_id, message ) )
    return;

  // **Our declaration excepted**: bound to the key that link proves, it
  // tells its holder only what any linked peer learns, and without it a
  // peer whose new key waits for the person would close the link for want
  // of it -- leaving nothing to confirm on.
  if( message.type() != Message::Type::SightDeclaration && isReachedOnlyThroughAnotherKey( recipient_id ) )
  {
    m_networkStats.noteSendWithheldFromAnotherKey();
    qCDebug( lcCore ) << qPrintable( objectName() ) << "withholding" << static_cast<int>( message.type() ) << "from user id" << recipient_id
                       << "-- its only links prove another key than the pinned one";
    return;
  }

  // A newer state than the copy still queued for it: that one is owed no more.
  m_outbox.sentOutside( recipient_id, message );

  // The peer's primary link picks the transport: Bluetooth ranks last, so it
  // carries a message only while no network link reaches the peer (WiFi/LAN
  // first). With no link recorded (a test feeding only peer-level events)
  // the reachability sets decide the same way -- never both signals for the
  // same message.
  if( primaryLinkIsBluetooth( recipient_id ) )
    emit sendBluetoothMessageRequested( recipient_id, message, m_peerLinks.primaryLinkId( recipient_id ) );
  else
    emit sendMessageRequested( recipient_id, message, m_peerLinks.primaryLinkId( recipient_id ), send_class_hint );
}

bool Core::isReachedOnlyThroughAnotherKey( VNumber user_id ) const
{
  const quint64 primary_link_id = m_peerLinks.primaryLinkId( user_id );
  if( primary_link_id == 0 )
    return false;
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  return std::ranges::any_of( links, [ primary_link_id ]( const PeerLink& link ) { return link.linkId == primary_link_id && link.isDisputed; } );
}

bool Core::primaryLinkIsBluetooth( VNumber user_id ) const
{
  const QList<PeerLink> links = m_peerLinks.links( user_id );
  if( links.isEmpty() )
    return m_bluetoothReachableUsers.contains( user_id ) && !m_networkReachableUsers.contains( user_id );

  const quint64 primary_link_id = m_peerLinks.primaryLinkId( user_id );
  return std::ranges::any_of( links, [ primary_link_id ]( const PeerLink& link ) { return link.linkId == primary_link_id && link.isBluetooth(); } );
}

bool Core::panicModeEnabled() const
{
  return mp_settings ? Log::isPanicModeEnabled( *mp_settings ) : false;
}

void Core::setPanicModeEnabled( bool enabled )
{
  if( !mp_settings )
    return;

  Log::setPanicModeEnabled( *mp_settings, enabled );
}

void Core::setGossipConfig( const GossipConfig& gossip_config )
{
  m_gossipConfig = gossip_config;
  m_relayNeighbourRateLimiter.setLimits( m_gossipConfig.relayNeighbourEnvelopesPerTick, m_gossipConfig.relayNeighbourEnvelopeBurst,
                                         m_gossipConfig.relayNeighbourBytesPerTick, m_gossipConfig.relayNeighbourByteBurst );
  m_relayRateLimiter.setLimits( m_gossipConfig.relayOriginEnvelopesPerTick, m_gossipConfig.relayOriginEnvelopeBurst, m_gossipConfig.relayOriginBytesPerTick,
                                m_gossipConfig.relayOriginByteBurst );
  m_relayEnvelopeTracker.setMaxEntries( m_gossipConfig.relayTrackedEnvelopesMax );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "gossip parameters set: digest every" << m_gossipConfig.digestIntervalTicks
                     << "ticks," << m_gossipConfig.maxDigestsPerTick << "per tick, quiet after" << m_gossipConfig.quietMsecs
                     << "ms, at most" << m_gossipConfig.maxMismatchWaitMsecs << "ms of waiting";
}

void Core::setKeepaliveConfig( const KeepaliveConfig& keepalive_config, const OutboxConfig& outbox_config )
{
  m_keepaliveConfig = keepalive_config;
  m_outboxConfig = outbox_config;
  m_outbox.setConfig( outbox_config );
  m_peerCheck.setConfig( keepalive_config );
  m_preferencesPace.setLimits( keepalive_config.preferencesPaceCount, keepalive_config.preferencesPaceWindowMsecs );
  m_presencePace.setLimits( keepalive_config.presencePaceCount, keepalive_config.presencePaceWindowMsecs );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "keepalive parameters set: ping after" << m_keepaliveConfig.pingIdleMsecs
                     << "ms of silence, retried every" << m_keepaliveConfig.pingRetryMsecs << "ms, dead at"
                     << m_keepaliveConfig.deadSilenceMsecs << "ms, probe" << m_keepaliveConfig.probeSilenceMsecs
                     << "ms, callee after" << m_keepaliveConfig.calleePingIdleMsecs << "ms, effort"
                     << qPrintable( EffortLevels::toString( m_keepaliveConfig.effortLevel ) ) << "--" << m_keepaliveConfig.budgetPacketsPerSecond
                     << "packets/s for" << m_keepaliveConfig.connectionBudget << "connections; outbox drains"
                     << m_outboxConfig.maxUsersDrainedPerTick << "recipients per tick, at most"
                     << m_outboxConfig.maxRelayedFreshSendsPerTick << "relayed at once";

  // Whoever builds the sockets is on another thread, so the numbers go
  // through the store's mutex -- and reach the connections made after
  // this call, never the ones already up (see
  // ConnectionSocketConfigStore's own class comment).
  emit keepaliveConfigChanged( m_keepaliveConfig );
}

bool Core::setEffortLevel( EffortLevel level, bool persist )
{
  if( level >= EffortLevel::NumEffortLevels )
    return false;

  KeepaliveConfig keepalive_config = m_keepaliveConfig;
  KeepaliveConfigStore::setEffortLevel( keepalive_config, level );
  setKeepaliveConfig( keepalive_config, m_outboxConfig );

  if( persist && mp_settings )
    mp_settings->setValue( QStringLiteral( "Network/EffortLevel" ), EffortLevels::toString( level ) );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "effort level" << qPrintable( EffortLevels::toString( level ) ) << "-- keepalive budget"
                     << keepalive_config.budgetPacketsPerSecond << "packets/s, connection budget" << keepalive_config.connectionBudget
                     << ( persist ? "(saved)" : "(this run only)" );
  return true;
}

void Core::setDialConfig( const DialConfig& dial_config )
{
  m_dialConfig = dial_config;

  qCDebug( lcCore ) << qPrintable( objectName() ) << "dial parameters set: burst" << m_dialConfig.burst << "refilled"
                     << m_dialConfig.refillPerSecond << "per second, at most" << m_dialConfig.maxInFlight << "in flight, backoff"
                     << m_dialConfig.backoffFirstMsecs << "to" << m_dialConfig.backoffCapMsecs << "ms";

  emit dialConfigChanged( m_dialConfig );
}

void Core::setNetworkLimitsConfig( const NetworkLimitsConfig& limits_config )
{
  m_networkLimitsConfig = limits_config;
  m_newIdentityPace.setConfig( m_networkLimitsConfig );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "link limits: other keys' links per user" << m_networkLimitsConfig.maxOtherKeyLinksPerUser
                     << ", new identities per host" << m_networkLimitsConfig.newIdentitiesPerHostBurst << "then one every"
                     << m_networkLimitsConfig.newIdentityRefillSecs << "s, identified links" << m_networkLimitsConfig.maxIdentifiedLinks << "(0: from the open-file limit)";
  emit networkLimitsConfigChanged( m_networkLimitsConfig );
}

void Core::setAnnounceConfig( const AnnounceConfig& announce_config )
{
  m_announceConfig = announce_config;
  m_outOfSightRedials.setMax( announce_config.outOfSightRedialsMax );
  m_networkStats.setOutOfSightRedialsKept( m_outOfSightRedials.size() );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "announce parameters set: period at least" << m_announceConfig.periodMinMsecs
                     << "ms, domain budget" << m_announceConfig.domainBudgetPerSecond << "per second, validity factor" << m_announceConfig.validityFactor;

  emit announceConfigChanged( m_announceConfig );
}

void Core::setGroupsConfig( const GroupsConfig& groups_config )
{
  m_groupsConfig = groups_config;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "group invitations expire after" << m_groupsConfig.invitationExpirySecs << "s";
}

void Core::setStrangerChatConfig( const StrangerChatConfig& stranger_chat_config )
{
  m_strangerChatConfig = stranger_chat_config;
  m_strangerChatPace.setConfig( m_strangerChatConfig );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "a non-contact's private chat: paced at" << m_strangerChatConfig.pacePerMinute << "a minute, a burst of"
                     << m_strangerChatConfig.paceBurst << "-- for what is acknowledged and for what is best-effort each";
}

bool Core::isOverStrangerPace( VNumber sender_id, VNumber chat_id, SmartStrangerChatPace::Kind kind )
{
  // A private chat only -- its id is the peer's own -- and never a contact:
  // a group keeps its own rules and the room its own pace.
  if( chat_id != sender_id || effectiveRelationship( sender_id ) == User::Contact )
    return false;
  if( m_strangerChatPace.trySpend( sender_id, kind ) )
    return false;

  if( kind == SmartStrangerChatPace::Kind::Acked )
    m_networkStats.noteStrangerChatAckedDropped();
  else
    m_networkStats.noteStrangerChatBestEffortDropped();
  qCDebug( lcCore ) << qPrintable( objectName() ) << "dropping" << ( kind == SmartStrangerChatPace::Kind::Acked ? "an acknowledged" : "a best-effort" )
                     << "item of the private chat of user id" << sender_id << "-- not a Contact, over its pace";
  return true;
}

void Core::setDefaultChatConfig( const DefaultChatConfig& default_chat_config )
{
  m_defaultChatConfig = default_chat_config;
  m_defaultChatCap.setConfig( m_defaultChatConfig );

  m_defaultChatPace.setConfig( m_defaultChatConfig );

  qCDebug( lcCore ) << qPrintable( objectName() ) << "room of whoever is online now: sending off at" << m_defaultChatConfig.maxOnlineUsers
                     << "people online, on again at" << m_defaultChatConfig.resumeOnlineUsers << "-- peak window"
                     << m_defaultChatConfig.peakWindowMsecs << "ms, a copy not delivered after" << m_defaultChatConfig.copyDeadlineMsecs
                     << "ms, pace" << m_defaultChatConfig.paceBurst << "every" << m_defaultChatConfig.paceIntervalMsecs << "ms (BeeBEEP 5:"
                     << m_defaultChatConfig.legacyPaceBurst << "every" << m_defaultChatConfig.legacyPaceIntervalMsecs << "ms)";
  emit defaultChatConfigChanged( m_defaultChatConfig );
}

void Core::setDatabaseConfig( const DatabaseConfig& database_config )
{
  m_databaseConfig = database_config;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "an undelivered copy waits" << m_databaseConfig.queuedCopyMaxActiveDays << "active day(s) (0: for ever); writes"
                     << ( m_databaseConfig.databaseBatchWrites != 0 ? "batched, at most" : "one commit each, batches of" ) << m_databaseConfig.databaseBatchMaxWrites
                     << ( m_databaseConfig.databaseSynchronousNormal != 0 ? "-- synchronous NORMAL (a measurement's switch)" : "" )
                     << "; a task logged from" << m_databaseConfig.databaseSlowTaskLogMsecs << "ms (0: every task)";
  emit databaseConfigChanged( m_databaseConfig );
}

void Core::setConsoleConfig( const ConsoleConfig& console_config )
{
  m_consoleConfig = console_config;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "console farewell budget" << m_consoleConfig.farewellBudgetMsecs << "ms";
}

void Core::setMeshConfig( const MeshConfig& mesh_config )
{
  m_meshConfig = mesh_config;
  if( mp_compactInbox )
    mp_compactInbox->setReassemblyLimits( m_meshConfig.compactReassemblyMsecs, m_meshConfig.compactReassemblyGroups );
  m_compactAckQueue.setLimits( m_meshConfig.meshAckDelayMsecs, m_meshConfig.meshAckMaxIds );
  m_compactOutbox.setLimits( qint64( m_meshConfig.meshOutboxSecs ) * 1000, m_meshConfig.meshOutboxAttempts );
  m_meshBeep.setLimits( m_meshConfig.meshBeepBurst, qint64( m_meshConfig.meshBeepRefillSecs ) * 1000 );
  m_lanFromBluetooth.setRetryMsecs( qint64( m_meshConfig.lanFromBluetoothRetrySecs ) * 1000 );
  qCDebug( lcCore ) << qPrintable( objectName() ) << "mesh: hop limit" << m_meshConfig.meshHopLimit << "( presence" << m_meshConfig.meshPresenceHopLimit
                     << "), seen set" << m_meshConfig.meshSeenEntries << "for" << m_meshConfig.meshSeenSecs << "s, store" << m_meshConfig.meshStoreBytes
                     << "bytes for" << m_meshConfig.meshStoreSecs << "s";
  emit meshConfigChanged( m_meshConfig );
}

void Core::setWakeConfig( const WakeConfig& wake_config )
{
  m_wakeConfig = wake_config;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "background wake every" << m_wakeConfig.backgroundWakeIntervalMsecs << "ms (0: none), probe"
                     << m_wakeConfig.backgroundWakeProbeMsecs << "ms, CPU held at most" << m_wakeConfig.backgroundWakeHoldMsecs << "ms";
  emit wakeConfigChanged( m_wakeConfig );
}

void Core::setDiagnosticsConfig( const DiagnosticsConfig& diagnostics_config )
{
  m_diagnosticsConfig = diagnostics_config;
  qCDebug( lcCore ) << qPrintable( objectName() ) << "main thread probed every" << m_diagnosticsConfig.guiStallProbeMsecs << "ms, a stall past"
                     << m_diagnosticsConfig.guiStallWarnMsecs << "ms";
  emit diagnosticsConfigChanged( m_diagnosticsConfig );
}

bool Core::setNamedParameter( const QString& name, const QString& value, QString* error )
{
  // A number the administrator's rc set is no number anyone else changes, of any family.
  if( isParameterLocked( name ) )
  {
    if( error != nullptr )
      *error = QStringLiteral( "parameter \"%1\" is set by the administrator (beebeep.rc)" ).arg( name );
    return false;
  }

  GossipConfig gossip_config = m_gossipConfig;
  QString gossip_error;
  if( GossipConfigStore::applyNamedParameter( gossip_config, name, value, &gossip_error ) )
  {
    setGossipConfig( gossip_config );
    return true;
  }

  // The second family of numbers: one forward per family, and the name
  // tables stay each in their own store.
  KeepaliveConfig keepalive_config = m_keepaliveConfig;
  OutboxConfig outbox_config = m_outboxConfig;
  QString keepalive_error;
  if( KeepaliveConfigStore::applyNamedParameter( keepalive_config, outbox_config, name, value, &keepalive_error ) )
  {
    setKeepaliveConfig( keepalive_config, outbox_config );
    return true;
  }

  // The third family, the dial discipline.
  DialConfig dial_config = m_dialConfig;
  QString dial_error;
  if( DialConfigStore::applyNamedParameter( dial_config, name, value, &dial_error ) )
  {
    setDialConfig( dial_config );
    return true;
  }

  // The links and new identities taken.
  NetworkLimitsConfig limits_config = m_networkLimitsConfig;
  QString limits_error;
  if( NetworkLimitsConfigStore::applyNamedParameter( limits_config, name, value, &limits_error ) )
  {
    setNetworkLimitsConfig( limits_config );
    return true;
  }

  // The lease.
  AnnounceConfig announce_config = m_announceConfig;
  QString announce_error;
  if( AnnounceConfigStore::applyNamedParameter( announce_config, name, value, &announce_error ) )
  {
    setAnnounceConfig( announce_config );
    return true;
  }

  // The fourth family, the room of whoever is online now.
  DefaultChatConfig default_chat_config = m_defaultChatConfig;
  QString default_chat_error;
  if( DefaultChatConfigStore::applyNamedParameter( default_chat_config, name, value, &default_chat_error ) )
  {
    setDefaultChatConfig( default_chat_config );
    refreshDefaultChatCap(); // a lowered cap is judged now, not a tick later
    return true;
  }

  // The pace of a non-contact's private chat.
  StrangerChatConfig stranger_chat_config = m_strangerChatConfig;
  QString stranger_chat_error;
  if( StrangerChatConfigStore::applyNamedParameter( stranger_chat_config, name, value, &stranger_chat_error ) )
  {
    setStrangerChatConfig( stranger_chat_config );
    return true;
  }

  // Group membership by invitation.
  GroupsConfig groups_config = m_groupsConfig;
  QString groups_error;
  if( GroupsConfigStore::applyNamedParameter( groups_config, name, value, &groups_error ) )
  {
    setGroupsConfig( groups_config );
    return true;
  }

  // The sender's changes to a message already sent.
  MessageChangeConfig message_change_config = m_messageChangeConfig;
  QString message_change_error;
  if( MessageChangeConfigStore::applyNamedParameter( message_change_config, name, value, &message_change_error ) )
  {
    setMessageChangeConfig( message_change_config );
    return true;
  }

  // The connection test's waits and the dials back it gives.
  ConnectionTestConfig connection_test_config = connectionTestConfig();
  QString connection_test_error;
  if( ConnectionTestConfigStore::applyNamedParameter( connection_test_config, name, value, &connection_test_error ) )
  {
    setConnectionTestConfig( connection_test_config );
    return true;
  }

  // The message database.
  DatabaseConfig database_config = m_databaseConfig;
  QString database_error;
  if( DatabaseConfigStore::applyNamedParameter( database_config, name, value, &database_error ) )
  {
    setDatabaseConfig( database_config );
    return true;
  }

  // The joined networks' reading.
  LocalNetworksConfig classifier_config = m_localNetworks.config();
  QString classifier_error;
  if( LocalNetworksConfigStore::applyNamedParameter( classifier_config, name, value, &classifier_error ) )
  {
    m_localNetworks.setConfig( classifier_config );
    return true;
  }

  // The plugin host, configured by the [Plugins] section.
  PluginConfig plugin_config = pluginConfig();
  QString plugin_error;
  if( PluginConfigStore::applyNamedParameter( plugin_config, name, value, &plugin_error ) )
  {
    setPluginConfig( plugin_config );
    return true;
  }

  // The console, configured by the [Console] section.
  ConsoleConfig console_config = m_consoleConfig;
  QString console_error;
  if( ConsoleConfigStore::applyNamedParameter( console_config, name, value, &console_error ) )
  {
    setConsoleConfig( console_config );
    return true;
  }

  // The compact links, the reassembler and the Bluetooth mesh.
  MeshConfig mesh_config = m_meshConfig;
  QString mesh_error;
  if( MeshConfigStore::applyNamedParameter( mesh_config, name, value, &mesh_error ) )
  {
    setMeshConfig( mesh_config );
    return true;
  }

  // A phone's periodic wake in the background.
  WakeConfig wake_config = m_wakeConfig;
  QString wake_error;
  if( WakeConfigStore::applyNamedParameter( wake_config, name, value, &wake_error ) )
  {
    setWakeConfig( wake_config );
    return true;
  }

  // The check for a newer BeeBEEP.
  UpdateConfig update_config = m_updateConfig;
  QString update_error;
  if( UpdateConfigStore::applyNamedParameter( update_config, name, value, &update_error ) )
  {
    setUpdateConfig( update_config );
    return true;
  }

  // BeeBEEP's own health checks, configured by the [Diagnostics] section.
  DiagnosticsConfig diagnostics_config = m_diagnosticsConfig;
  QString diagnostics_error;
  if( DiagnosticsConfigStore::applyNamedParameter( diagnostics_config, name, value, &diagnostics_error ) )
  {
    setDiagnosticsConfig( diagnostics_config );
    return true;
  }

  // All refused. Whichever of them recognized the *name* has the useful
  // message ("needs a whole number"); "unknown parameter" is what a store
  // says about a name that is simply not its own.
  if( error != nullptr )
  {
    const QLatin1String unknown( "unknown parameter" );
    if( !gossip_error.startsWith( unknown ) )
      *error = gossip_error;
    else if( !keepalive_error.startsWith( unknown ) )
      *error = keepalive_error;
    else if( !dial_error.startsWith( unknown ) )
      *error = dial_error;
    else if( !announce_error.startsWith( unknown ) )
      *error = announce_error;
    else if( !default_chat_error.startsWith( unknown ) )
      *error = default_chat_error;
    else if( !groups_error.startsWith( unknown ) )
      *error = groups_error;
    else if( !database_error.startsWith( unknown ) )
      *error = database_error;
    else if( !classifier_error.startsWith( unknown ) )
      *error = classifier_error;
    else if( !plugin_error.startsWith( unknown ) )
      *error = plugin_error;
    else if( !console_error.startsWith( unknown ) )
      *error = console_error;
    else if( !mesh_error.startsWith( unknown ) )
      *error = mesh_error;
    else if( !wake_error.startsWith( unknown ) )
      *error = wake_error;
    else if( !update_error.startsWith( unknown ) )
      *error = update_error;
    else
      *error = diagnostics_error;
  }

  return false;
}

void Core::refreshGossipDigestsToPeers()
{
  const qint64 now_msecs = m_monotonicClock.elapsed();
  const bool quiet = isReachablePeerSetQuiet();
  if( quiet )
    m_reachablePeerSetLastQuietAtMsecs = now_msecs;

  // Every digest describes our own set, so none may leave while that set
  // is still moving -- see this method's own doc comment. The bound keeps
  // a node whose links flap for ever from going silent: after
  // maxMismatchWaitMsecs with no quiet moment at all it sends what it
  // has, stale or not. Counted from process start while there has never
  // been one, which is what the initial 0 means.
  const bool may_send = quiet || now_msecs - m_reachablePeerSetLastQuietAtMsecs >= m_gossipConfig.maxMismatchWaitMsecs;

  int refreshed = 0;
  for( VNumber peer_id : std::as_const( m_networkReachableUsers ) )
  {
    int& ticks = m_ticksSinceGossipDigest[ peer_id ];
    ++ticks;

    if( !may_send || refreshed >= m_gossipConfig.maxDigestsPerTick )
      continue; // our set is still moving, or this tick's budget is spent -- picked up on a later tick
    if( !isInGossipCircle( peer_id ) )
      continue; // a stranger hears no digest: it would ask for a list it may not have

    // A peer that has never had a digest is behind by definition
    // (m_peerListDigestSetVersions has nothing for it), which is where a
    // new connection's own first digest comes from.
    const bool periodic_due = ticks >= m_gossipConfig.digestIntervalTicks;
    const bool holds_a_stale_picture = m_peerListDigestSetVersions.value( peer_id ) != m_reachablePeerSetVersion;
    if( !periodic_due && !holds_a_stale_picture )
      continue;

    sendPeerListDigestTo( peer_id );
    ticks = 0;
    ++refreshed;
  }
}

qint64 Core::msecsSinceReachablePeerSetChanged() const noexcept
{
  return m_monotonicClock.elapsed() - m_reachablePeerSetChangedAtMsecs;
}

bool Core::isReachablePeerSetQuiet() const noexcept
{
  return msecsSinceReachablePeerSetChanged() >= m_gossipConfig.quietMsecs;
}

bool Core::areGossipViewsQuiet() const noexcept
{
  return isReachablePeerSetQuiet()
         && m_monotonicClock.elapsed() - m_gossipEventReceivedAtMsecs >= m_gossipConfig.quietMsecs;
}
