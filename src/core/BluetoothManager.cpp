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

#include "BluetoothManager.h"
#include "BluetoothCentralBackendInterface.h"
#include "BluetoothLinkInterface.h"
#include "BluetoothDefaults.h"
#include "BluetoothLinkObserverInterface.h"
#include "BluetoothPeripheralBackendInterface.h"
#include "CompactEnvelopeKind.h"
#include "CompactLinkPresencePayload.h"
#include "Log.h"
#include "MeshStats.h"
#include "NetworkPasswordKeys.h"
#include "SecretBytes.h"

#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

namespace
{

/** How long a dialed link waits for its device to speak on the link it holds to this side: in the watched runs it spoke 0.8 s after it came up, 0.4 s before ours was ready. */
constexpr int c_theirFirstChunkMsecs = 1000;

// The mesh's three sizes are one: the largest frame is one write at the largest MTU, the hop byte and the largest envelope a relay carries.
static_assert( BluetoothMeshFraming::c_maxFrameSize == BluetoothDefaults::c_maxWrittenValueLength );
static_assert( BluetoothMeshFraming::c_maxFrameSize == CompactMeshRouter::c_maxCarriedEnvelopeSize + 1 );

/** The log's word for who started a search; every value listed, so a new one is a build warning. */
const char* askedByWord( SearchAskedBy asked_by ) noexcept
{
  switch( asked_by )
  {
  case SearchAskedBy::Person:
    return "the person";
  case SearchAskedBy::Console:
    return "the console";
  case SearchAskedBy::Automatic:
    return "BeeBEEP itself";
  case SearchAskedBy::NumSearchAskedBy:
    break;
  }
  return "nobody known";
}

} // anonymous namespace

/**
 * Forwards BluetoothPeripheralBackendInterface's link events to BluetoothManager,
 * tagging every one as peripheral-role (is_central = false) -- see
 * BluetoothManager.h's own "Dependency-injected backends" comment for why
 * this is a tiny adapter rather than BluetoothManager implementing
 * BluetoothLinkObserverInterface directly (it needs to tell the two roles apart,
 * which a single shared override could not).
 */
class BluetoothManager::PeripheralObserver : public BluetoothLinkObserverInterface
{
public:
  explicit PeripheralObserver( BluetoothManager& manager )
    : m_manager( manager )
  {
  }

  void onLinkEstablished( BluetoothLinkInterface& link ) override { m_manager.handleLinkEstablished( link, false ); }
  void onChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk ) override { m_manager.handleChunkReceived( link, chunk ); }
  void onLinkClosed( BluetoothLinkInterface& link ) override { m_manager.handleLinkClosed( link ); }
  void onSearchProblem( BluetoothSearchProblem problem ) override { m_manager.handleSearchProblem( problem ); }
  void onMeshChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk ) override { m_manager.handleMeshChunkReceived( link, chunk ); }
  void onMeshSubscribed( BluetoothLinkInterface& link ) override { m_manager.handleMeshSubscribed( link ); }
  void onMessageSubscribed( BluetoothLinkInterface& link ) override { m_manager.handleMessageSubscribed( link ); }
  void onLinkTakesFrames( BluetoothLinkInterface& link ) override { m_manager.handleLinkTakesFrames( link ); }
  void onLinkMtuChanged( BluetoothLinkInterface& link ) override { m_manager.handleLinkMtuChanged( link ); }
  void onWriteLost( BluetoothLinkInterface& link, const QBluetoothUuid& characteristic ) override { m_manager.handleWriteLost( link, characteristic ); }

private:
  BluetoothManager& m_manager;
};

/** Same as PeripheralObserver, tagging every link as central-role (is_central = true); only a central hears, dials and reads. */
class BluetoothManager::CentralObserver : public BluetoothLinkObserverInterface
{
public:
  explicit CentralObserver( BluetoothManager& manager )
    : m_manager( manager )
  {
  }

  void onLinkEstablished( BluetoothLinkInterface& link ) override { m_manager.handleLinkEstablished( link, true ); }
  void onChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk ) override { m_manager.handleChunkReceived( link, chunk ); }
  void onLinkClosed( BluetoothLinkInterface& link ) override { m_manager.handleLinkClosed( link ); }
  void onSearchProblem( BluetoothSearchProblem problem ) override { m_manager.handleSearchProblem( problem ); }
  void onPresenceRead( BluetoothLinkInterface& link, const QByteArray& value ) override { m_manager.handlePresenceRead( link, value ); }
  void onBeaconHeard( const QString& device_key, const QByteArray& beacon_id, int rssi ) override { m_manager.handleBeaconHeard( device_key, beacon_id, rssi ); }
  bool dialsOnSight( const QString& device_key, const QByteArray& beacon_id ) override { return m_manager.answersDialOnSight( device_key, beacon_id ); }
  void onDialFailed( const QString& device_key ) override { m_manager.handleDialFailed( device_key ); }
  void onDialFoundNoService( const QString& device_key ) override { m_manager.handleDialFoundNoService( device_key ); }
  bool isCarriedByItsOwnLink( const QString& device_key ) const override { return m_manager.holdsItsOwnLink( device_key ); }
  void onMeshChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk ) override { m_manager.handleMeshChunkReceived( link, chunk ); }
  void onMeshSubscribed( BluetoothLinkInterface& link ) override { m_manager.handleMeshSubscribed( link ); }
  void onLinkMtuChanged( BluetoothLinkInterface& link ) override { m_manager.handleLinkMtuChanged( link ); }
  void onWriteLost( BluetoothLinkInterface& link, const QBluetoothUuid& characteristic ) override { m_manager.handleWriteLost( link, characteristic ); }

private:
  BluetoothManager& m_manager;
};

BluetoothManager::BluetoothManager( SecurityManager& security_manager,
                                     const LinkStaticKeyInterface& static_key,
                                     const QUuid& local_private_uuid,
                                     BluetoothPeripheralBackendInterface& peripheral_backend,
                                     BluetoothCentralBackendInterface& central_backend,
                                     const BluetoothConnectionSocketConfig& connection_config,
                                     QObject* parent )
  : QObject( parent )
  , m_securityManager( security_manager )
  , m_staticKey( static_key )
  , m_localPrivateUuid( local_private_uuid )
  , m_peripheralBackend( peripheral_backend )
  , m_centralBackend( central_backend )
  , m_connectionConfig( connection_config )
  , mp_peripheralObserver( new PeripheralObserver( *this ) )
  , mp_centralObserver( new CentralObserver( *this ) )
  , mp_relayTimer( new QTimer( this ) )
  , mp_scanTimer( new QTimer( this ) )
  , mp_readTimer( new QTimer( this ) )
  , mp_passwordKeysRetryTimer( new QTimer( this ) )
{
  setObjectName( "BluetoothManager" );
  m_clock.start();
  mp_scanTimer->setSingleShot( true );
  mp_readTimer->setSingleShot( true );
  mp_relayTimer->setSingleShot( true );
  mp_passwordKeysRetryTimer->setSingleShot( true );
  connect( mp_passwordKeysRetryTimer, &QTimer::timeout, this, [ this ]() { changeAir( [ this ]() { resumeAlwaysOn(); } ); } );
  connect( mp_relayTimer, &QTimer::timeout, this, &BluetoothManager::onRelayTimer );
  connect( mp_scanTimer, &QTimer::timeout, this, [ this ]() { changeAir( [ this ]() { onScanTimer(); } ); } );
  connect( mp_readTimer, &QTimer::timeout, this, &BluetoothManager::onReadTimer );
  setMeshConfig( MeshConfig() );
}

BluetoothManager::~BluetoothManager()
{
  // The backends outlive this object: a link that ends a turn later must find nobody to tell.
  m_peripheralBackend.setObserver( Q_NULLPTR );
  m_centralBackend.setObserver( Q_NULLPTR );
  qDeleteAll( m_connections );
  delete mp_peripheralObserver;
  delete mp_centralObserver;
}

bool BluetoothManager::deriveHelloSeal()
{
  // Before the first link can exist, once per manager (its thread is
  // rebuilt when the password changes): the Hello's key of the network
  // password, on this thread, never on the UI's.
  if( m_connectionConfig.isNetworkPasswordUnreadable )
  {
    // Wanted but unreadable: no seal can exist, and the open air an absent
    // password would mean admits anyone. The window's banner names the cause.
    logRefusalOnce( m_connectionConfig.isNetworkPasswordMissing
                      ? QStringLiteral( "a network password is wanted and none is stored -- not on the air for Bluetooth peers" )
                      : QStringLiteral( "a network password is wanted and the keyring did not give it -- not on the air for Bluetooth peers" ) );
    setSearchProblem( m_connectionConfig.isNetworkPasswordMissing ? BluetoothSearchProblem::PasswordMissing : BluetoothSearchProblem::PasswordUnreadable );
    return false;
  }
  if( m_connectionConfig.networkPassword.isEmpty() || m_connectionConfig.helloSeal.isValid() )
    return true;

  // The kept master when there is one; else this thread's own Argon2id, the
  // network thread keeping its result for every later start.
  bool keys_ok = false;
  if( !m_connectionConfig.networkMasterKey.isEmpty() )
  {
    m_connectionConfig.helloSeal = HelloSeal( NetworkPasswordKeys::fromMasterKey( m_connectionConfig.networkMasterKey, &keys_ok ) );
    // **A kept key the keys refuse is derived again**, as the network thread does: the password is here.
    if( !keys_ok )
      logRefusalOnce( QStringLiteral( "the kept key of the network password cannot be used -- deriving it again from the password" ) );
  }
  Argon2id::Failure failure = Argon2id::Failure::Other;
  if( !keys_ok )
  {
    QByteArray master = m_masterKeyDeriver( m_connectionConfig.networkPassword, &failure );
    m_connectionConfig.helloSeal = HelloSeal( NetworkPasswordKeys::fromMasterKey( master, &keys_ok ) );
    SecretBytes::wipe( master );
  }
  if( keys_ok )
    return true;

  // Never fall back to clear: a link would admit anyone. The want of memory
  // passes: the next search derives again (the seal stays invalid).
  const bool out_of_memory = failure == Argon2id::Failure::OutOfMemory;
  logRefusalOnce( out_of_memory ? QStringLiteral( "could not derive the keys of the network password (not enough free memory) -- not on the air for Bluetooth peers" )
                                : QStringLiteral( "could not derive the keys of the network password (the encryption library failed) -- not on the air for Bluetooth peers" ) );
  setSearchProblem( out_of_memory ? BluetoothSearchProblem::PasswordKeysMemory : BluetoothSearchProblem::PasswordKeys );
  return false;
}

void BluetoothManager::observeBackends()
{
  m_peripheralBackend.setObserver( mp_peripheralObserver );
  m_centralBackend.setObserver( mp_centralObserver );
}

void BluetoothManager::changeAir( std::function<void()> change )
{
  m_airChanges.append( std::move( change ) );
  if( m_isChangingAir )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a change of the air is held until the one under way has ended --" << m_airChanges.size() << "held";
    return; // run by the one running, below
  }
  m_isChangingAir = true;
  m_airChanges.takeFirst()();
  while( !m_airChanges.isEmpty() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "running a change of the air held before --" << m_airChanges.size() << "held";
    m_airChanges.takeFirst()();
  }
  m_isChangingAir = false;
}

bool BluetoothManager::startSearching( SearchAskedBy asked_by )
{
  auto is_started = std::make_shared<bool>( false ); // a held change runs after this has returned
  changeAir( [ this, asked_by, is_started ]() { *is_started = startSearchingNow( asked_by ); } );
  return *is_started;
}

bool BluetoothManager::startSearchingNow( SearchAskedBy asked_by )
{
  setSearchProblem( BluetoothSearchProblem::None );
  if( !m_isAdapterPowered )
  {
    handleSearchProblem( offTheAirProblem() );
    return false;
  }
  if( !deriveHelloSeal() )
    return false;

  observeBackends();
  m_refusedClaims.clear();
  m_readFirst.clear(); // a refusal counts for the search it came in
  m_failedOnSight.clear(); // a person who searches again is not made to wait for the last search's failures
  m_leftToTheirDial.clear();
  m_centralBackend.setDialsOnSight( true );
  servePresence( true ); // before the first central can come and read it

  const bool advertising_started = m_peripheralBackend.startAdvertising();
  const bool scanning_started = m_centralBackend.startScanning();
  // A backend's cause may have come already, during its start.
  m_isSearching = advertising_started && scanning_started && m_searchProblem == BluetoothSearchProblem::None;

  if( !m_isSearching )
  {
    logRefusalOnce( QStringLiteral( "failed to start searching for Bluetooth peers" ) );
    handleSearchProblem( BluetoothSearchProblem::Refused );
    dropSearchPresence();
  }
  else
  {
    m_refusalsLogged.clear();
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "searching over Bluetooth, asked by" << askedByWord( asked_by ) << "-- advertising and scanning, dialing on sight";
    if( m_isAlwaysOn )
    {
      // A search listens without rest: the always-on window becomes its.
      m_isScanListening = true;
      mp_scanTimer->start( SmartBluetoothDutyCycle::choose( dutyCycleFacts(), m_meshConfig ).onMsecs );
    }
    // A contact's link kept from before says whose it is already: nothing new will come on it to start from.
    const QList<LinkClaim> claims = m_linkClaims.values();
    for( const LinkClaim& claim : claims )
      meetOnClaimedLink( claim.owner, claim.ownerStaticKey );
  }

  return m_isSearching;
}

void BluetoothManager::stopSearching()
{
  changeAir( [ this ]() { stopSearchingNow(); } );
}

void BluetoothManager::stopSearchingNow()
{
  if( m_isSearching )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the Bluetooth search is over --" << ( m_isAlwaysOn ? "on the air between searches" : "off the air" );
    m_searchEndedMsecs = nowMsecs();
  }
  m_isSearching = false;
  dropSearchPresence();
  m_refusedClaims.clear();
  m_readFirst.clear();
  m_failedOnSight.clear();
  m_leftToTheirDial.clear();
  // **A search's connections idle out once it ends**, as a traffic link
  // does: quiet for bluetoothIdleLinkSecs from now, the connection goes and
  // a link in the mesh stays for it. Kept as long as the link before, a
  // search's connection carried what the mesh should have.
  const qint64 now_msecs = nowMsecs();
  for( BluetoothConnection* connection : std::as_const( m_connections ) )
  {
    if( !m_trafficLinks.contains( connection ) )
      m_trafficLinks.insert( connection, now_msecs );
  }
  for( BluetoothLinkInterface* link : m_searchReadLinks.keys() )
  {
    if( !m_onSightLinks.contains( link ) )
      releaseCentralLink( link ); // read for a search that ended: nobody waits for it now
  }
  m_centralBackend.setDialsOnSight( false );
  if( m_isAlwaysOn )
    return; // on the air still: the scan follows its cycle from the next window

  abandonDials( true ); // the search's queued reads: nobody waits for them now
  m_peripheralBackend.stopAdvertising();
  m_centralBackend.stopScanning();
}

void BluetoothManager::setMeshConfig( const MeshConfig& config )
{
  m_meshConfig = config;
  m_centralBackend.setMeshConfig( config );
  m_peripheralBackend.setMeshConfig( config );
  m_meshRouter.setConfig( config );
  m_readQueue.setConfig( config );
  // The read queue's rules for the dials for the mesh, within their own number of links.
  MeshConfig mesh_dials = config;
  mesh_dials.bluetoothMaxLinks = config.bluetoothMeshLinks;
  m_meshDialQueue.setConfig( mesh_dials );
  m_beaconMap.setLimits( qint64( std::max( 1, config.bluetoothBeaconRotateSecs ) ) * 1000, std::max( 1, config.bluetoothBeaconMapEntries ),
                         std::max( 1, config.bluetoothReadTimeoutMsecs ) );
  reconsiderScan();
}

void BluetoothManager::setMeshStats( MeshStats* p_mesh_stats ) noexcept
{
  mp_meshStats = p_mesh_stats;
}

void BluetoothManager::setMasterKeyDeriverForTesting( NetworkPasswordKeys::MasterKeyDeriver deriver )
{
  m_masterKeyDeriver = std::move( deriver );
}

void BluetoothManager::setPasswordKeysRetryMsecs( int msecs ) noexcept
{
  m_passwordKeysRetryMsecs = msecs;
}

bool BluetoothManager::setAlwaysOn( bool always_on )
{
  auto is_done = std::make_shared<bool>( false ); // a held change runs after this has returned
  changeAir( [ this, always_on, is_done ]() { *is_done = setAlwaysOnNow( always_on ); } );
  return *is_done;
}

bool BluetoothManager::setAlwaysOnNow( bool always_on )
{
  if( always_on == m_isAlwaysOn )
    return true;

  if( !always_on )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "off the air between searches";
    mp_passwordKeysRetryTimer->stop(); // no more tries for the seal
    m_isAlwaysOn = false;
    m_isAlwaysOnWaiting = false;
    m_isScanListening = false;
    mp_scanTimer->stop();
    abandonDials();
    cancelContactDials();
    if( !m_isSearching )
    {
      m_peripheralBackend.stopAdvertising();
      m_centralBackend.stopScanning();
    }
    return true;
  }

  if( !m_isAdapterPowered )
  {
    // Wanted, not started: setAdapterPowered( true ) puts it on the air.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "on the air between searches once the adapter is on";
    m_isAlwaysOn = true;
    m_isAlwaysOnWaiting = true;
    return true;
  }

  if( !deriveHelloSeal() )
  {
    // **The want of memory passes**: still wanted, and tried again by itself
    // after the network's own wait, as the network's start is; the library's
    // own failure comes back the same, and is only said.
    if( m_searchProblem == BluetoothSearchProblem::PasswordKeysMemory )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "on the air between searches once the network password's keys can be made -- trying again in"
                           << m_passwordKeysRetryMsecs << "ms";
      m_isAlwaysOn = true;
      m_isAlwaysOnWaiting = true;
      mp_passwordKeysRetryTimer->start( m_passwordKeysRetryMsecs );
    }
    return false;
  }

  observeBackends();
  m_centralBackend.setDialsOnSight( m_isSearching );
  if( !m_peripheralBackend.startAdvertising() )
  {
    logRefusalOnce( QStringLiteral( "failed to go on the air for Bluetooth peers" ) );
    handleSearchProblem( BluetoothSearchProblem::Refused );
    return false;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "on the air between searches";
  m_refusalsLogged.clear();
  m_isAlwaysOn = true;
  m_isAlwaysOnWaiting = false;
  startScanWindow();
  return true;
}

bool BluetoothManager::isAlwaysOn() const noexcept
{
  return m_isAlwaysOn;
}

void BluetoothManager::setAdapterPowered( bool powered )
{
  changeAir( [ this, powered ]() { setAdapterPoweredNow( powered ); } );
}

void BluetoothManager::setAdapterPoweredNow( bool powered )
{
  if( powered == m_isAdapterPowered )
  {
    if( powered )
      resumeAlwaysOn();
    return;
  }
  m_isAdapterPowered = powered;

  if( !powered )
  {
    if( m_isAdapterAbsent )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no Bluetooth adapter -- off the air until there is one";
    else
      qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the Bluetooth adapter is off -- off the air until it is on again";
    m_isScanListening = false;
    mp_scanTimer->stop();
    cancelContactDials();
    handleSearchProblem( offTheAirProblem() ); // every link dropped, nothing written on it
    m_peripheralBackend.stopAdvertising();
    m_centralBackend.stopScanning();
    m_centralBackend.resetScanner();
    m_isAlwaysOnWaiting = m_isAlwaysOn;
    return;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the Bluetooth adapter is on again" << ( m_isAlwaysOn ? "-- back on the air" : "" );
  if( m_searchProblem == BluetoothSearchProblem::PoweredOff )
    setSearchProblem( BluetoothSearchProblem::None );
  resumeAlwaysOn();
}

void BluetoothManager::resumeAlwaysOn()
{
  if( !m_isAlwaysOnWaiting || mp_passwordKeysRetryTimer->isActive() )
    return; // short of memory for the seal: its own wait decides, never an adapter read

  m_isAlwaysOn = false; // setAlwaysOn() starts what a start starts
  if( setAlwaysOnNow( true ) )
  {
    // The start went through: the refusal, or the want of memory, it had met is over.
    if( m_searchProblem == BluetoothSearchProblem::Refused || m_searchProblem == BluetoothSearchProblem::PasswordKeysMemory )
      setSearchProblem( BluetoothSearchProblem::None );
    return;
  }
  if( m_searchProblem == BluetoothSearchProblem::PasswordKeys )
  {
    // The library's own failure comes back the same: said, never tried again.
    m_isAlwaysOn = false;
    m_isAlwaysOnWaiting = false;
    return;
  }
  // Still wanted: the adapter watch reads on while the problem stands, and its next powered read tries again
  // (short of memory for the seal, setAlwaysOn() armed its own wait instead).
  m_isAlwaysOn = true;
  m_isAlwaysOnWaiting = true;
}

void BluetoothManager::setAdapterAbsent( bool absent )
{
  changeAir( [ this, absent ]() { setAdapterAbsentNow( absent ); } );
}

void BluetoothManager::setAdapterAbsentNow( bool absent )
{
  m_isAdapterAbsent = absent;
  if( !absent && m_searchProblem == BluetoothSearchProblem::NoAdapter )
    setSearchProblem( BluetoothSearchProblem::None );
}

BluetoothSearchProblem BluetoothManager::offTheAirProblem() const noexcept
{
  return m_isAdapterAbsent ? BluetoothSearchProblem::NoAdapter : BluetoothSearchProblem::PoweredOff;
}

void BluetoothManager::logRefusalOnce( const QString& refusal )
{
  if( m_refusalsLogged.contains( refusal ) )
    return;
  m_refusalsLogged.insert( refusal );
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << qPrintable( refusal );
}

bool BluetoothManager::isAdapterPowered() const noexcept
{
  return m_isAdapterPowered;
}

void BluetoothManager::cancelContactDials()
{
  const QStringList contact_dials = m_contactDials.keys();
  for( const QString& device_key : contact_dials )
  {
    m_centralBackend.cancelDial( device_key );
    endContactDial( device_key );
  }
}

bool BluetoothManager::isScanListening() const noexcept
{
  return m_isScanListening;
}

const BluetoothBeaconMap& BluetoothManager::beaconMap() const noexcept
{
  return m_beaconMap;
}

void BluetoothManager::startScanWindow()
{
  const SmartBluetoothDutyCycle::Cycle cycle = SmartBluetoothDutyCycle::choose( dutyCycleFacts(), m_meshConfig );
  // Called again while listening, a backend that scans by passes makes its next one.
  if( m_centralBackend.startScanning() )
    m_refusalsLogged.clear();
  else
    logRefusalOnce( QStringLiteral( "the always-on scan did not start" ) );
  m_isScanListening = true;
  mp_scanTimer->start( cycle.onMsecs );
}

void BluetoothManager::onScanTimer()
{
  if( !m_isAlwaysOn || !m_isAdapterPowered )
    return;

  const SmartBluetoothDutyCycle::Cycle cycle = SmartBluetoothDutyCycle::choose( dutyCycleFacts(), m_meshConfig );
  if( m_isScanListening && !cycle.isContinuous() )
  {
    m_centralBackend.stopScanning();
    m_isScanListening = false;
    mp_scanTimer->start( cycle.offMsecs );
    return;
  }
  startScanWindow();
}

void BluetoothManager::reconsiderScan()
{
  changeAir( [ this ]()
  {
    if( m_isAlwaysOn && m_isAdapterPowered && !m_isScanListening && SmartBluetoothDutyCycle::choose( dutyCycleFacts(), m_meshConfig ).isContinuous() )
      startScanWindow();
  } );
}

SmartBluetoothDutyCycle::Facts BluetoothManager::dutyCycleFacts() const
{
  SmartBluetoothDutyCycle::Facts facts;
  facts.isSearching = m_isSearching;
  facts.linksUp = linksUp();
  facts.msecsSinceTraffic = m_lastTrafficMsecs < 0 ? -1 : nowMsecs() - m_lastTrafficMsecs;
  facts.isPowerSaving = m_isPowerSaving;
  return facts;
}

void BluetoothManager::noteTraffic()
{
  m_lastTrafficMsecs = nowMsecs();
  reconsiderScan();
}

void BluetoothManager::setPowerSaving( bool is_power_saving )
{
  m_isPowerSaving = is_power_saving;
  m_meshRouter.setRelaying( !is_power_saving );
  countRouter();
  armRelayTimer();
  reconsiderScan();
}

void BluetoothManager::setOwnPresence( const QByteArray& beacon_id, const QByteArray& presence )
{
  // The value first: the advertisement the new beacon id restarts already
  // stands for it.
  m_ownPresence = presence;
  servePresence( m_isSearching );
  m_peripheralBackend.setBeaconId( beacon_id );
  m_ownBeaconId = beacon_id;
  // A rotation: the links this side keeps for the mesh carry the new one too.
  for( auto it = m_meshLinkIds.cbegin(); it != m_meshLinkIds.cend(); ++it )
  {
    if( isCentralEnd( it.key() ) )
      writeLinkPresence( *it.key() );
  }
}

void BluetoothManager::setSearchPresence( const QByteArray& presence )
{
  m_searchPresence = presence;
  servePresence( m_isSearching );
}

void BluetoothManager::servePresence( bool is_searching )
{
  const QByteArray presence = m_ownPresence.isEmpty() && is_searching ? m_searchPresence : m_ownPresence;
  if( presence == m_servedPresence )
    return;
  m_servedPresence = presence;
  m_peripheralBackend.setPresence( presence );
}

void BluetoothManager::dropSearchPresence()
{
  m_searchPresence.clear();
  servePresence( false );
}

void BluetoothManager::handleBeaconHeard( const QString& device_key, const QByteArray& beacon_id, int rssi )
{
  // Once per beacon id a device puts on the air, search or not: an
  // advertisement comes several times a second.
  const auto logged = m_beaconsLogged.constFind( device_key );
  if( logged == m_beaconsLogged.cend() || logged.value() != beacon_id )
  {
    if( m_beaconsLogged.size() >= std::max( 1, m_meshConfig.bluetoothBeaconMapEntries ) )
      m_beaconsLogged.clear();
    m_beaconsLogged.insert( device_key, beacon_id );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "heard" << qPrintable( device_key ) << "at" << rssi << "dBm with beacon id"
                         << ( beacon_id.isEmpty() ? "none" : beacon_id.toHex().constData() ) << "--" << beacon_id.size() << "bytes";
  }

  if( !m_isAlwaysOn && !m_isSearching )
    return;

  const qint64 now_msecs = nowMsecs();
  const BluetoothBeaconMap::Entry entry = m_beaconMap.heard( beacon_id, device_key, rssi, now_msecs );
  if( entry.state == BluetoothBeaconMap::State::Recognised )
    reportNearby( entry.owner, entry.key, rssi );
  if( m_isSearching )
  {
    // A search meets whom it finds: a stranger on a link held already (kept for the mesh from a read made outside any search)
    // is met on that link, which a search's dial on sight skips. A contact's link is its dial's and its claim's, and one
    // read a moment ago waits for Core's verdict: IK or XX is not known yet.
    if( entry.state != BluetoothBeaconMap::State::Recognised && !m_searchReadLinks.key( entry.key, nullptr )
        && startConnectionOnHeldLink( device_key, false, QUuid() ) )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the search met a stranger at" << qPrintable( device_key ) << "on the link held to it";
      return;
    }
    // Read before it is dialed (answersDialOnSight()): the read is this search's dial.
    if( !beacon_id.isEmpty() && !m_readFirst.contains( device_key ) && m_beaconMap.wantsRead( entry.key, now_msecs ) && !isClaimed( entry.key ) )
    {
      m_readQueue.offer( entry.key, device_key, rssi, now_msecs );
      dialQueued();
    }
    return;
  }
  // Read already: a neighbour for the mesh, whoever's it is.
  if( entry.state == BluetoothBeaconMap::State::Recognised || entry.state == BluetoothBeaconMap::State::Stranger )
  {
    offerMeshDial( entry, now_msecs );
    return;
  }
  // Its presence came on a link it holds to this side already: no dial
  // to read it -- a stack may refuse one while that link stands.
  if( !m_beaconMap.wantsRead( entry.key, now_msecs ) || isClaimed( entry.key ) )
    return;
  m_readQueue.offer( entry.key, device_key, rssi, now_msecs );
  dialQueued();
}

bool BluetoothManager::answersDialOnSight( const QString& device_key, const QByteArray& beacon_id ) const
{
  if( !m_isSearching )
    return true; // the backend's own rule: it dials on sight only for a search
  // **Heard many times a second, and dialed at each**: a device that fails at once would be dialed without rest, the
  // radio kept from everybody else.
  if( nowMsecs() < m_failedOnSight.value( device_key ).notBeforeMsecs || m_leftToTheirDial.contains( device_key ) )
    return false;
  // It talks to us on its own link: a second one would share that connection and could only end it.
  if( m_centralBackend.waitingDialTakesTheirLink() && carryingLinkFrom( device_key, nullptr ) )
    return false;
  const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( BluetoothBeaconMap::keyOf( beacon_id, device_key ) );
  const bool is_recognised = entry && entry->state == BluetoothBeaconMap::State::Recognised;
  if( m_readFirst.contains( device_key ) )
    return is_recognised;
  if( beacon_id.isEmpty() || !entry )
    return true; // nothing to read: met as before
  switch( entry->state )
  {
    case BluetoothBeaconMap::State::Recognised:
    case BluetoothBeaconMap::State::Stranger:
      return true; // read already: IK or XX, handleLinkEstablished() picks
    case BluetoothBeaconMap::State::Reading:
      // Its read in flight, or its link waiting for Core's verdict; a read with neither left nothing to wait for.
      return !m_readQueue.contains( entry->key ) && m_searchReadLinks.key( entry->key, nullptr ) == nullptr;
    case BluetoothBeaconMap::State::Unread:
      // Its read waits in the queue; not queued (too weak to read, or a read failed lately), it is met as before.
      return !m_readQueue.contains( entry->key );
  }
  return true;
}

void BluetoothManager::startOnSearchReadLink( const QByteArray& key, const QByteArray& owner_static_key )
{
  BluetoothLinkInterface* link = m_searchReadLinks.key( key, nullptr );
  if( !link )
    return;
  m_searchReadLinks.remove( link );
  if( !isSearchDial( link ) || !m_bareLinks.contains( link ) )
    return;
  if( ridesTheirTalk( *link ) )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the search read" << qPrintable( link->deviceKey() ) << "--"
                       << ( owner_static_key.isEmpty() ? "a stranger: XX" : "a contact: IK" ) << "on the link that read it";
  static_cast<void>( startConnectionOnHeldLink( link->deviceKey(), true, QUuid(), owner_static_key ) );
}

void BluetoothManager::holdOrCloseReadLink( const QByteArray& key, const QByteArray& owner_static_key )
{
  BluetoothLinkInterface* link = m_verdictReadLinks.key( key, nullptr );
  if( !link )
    return;
  const auto bare = m_bareLinks.constFind( link );
  if( bare == m_bareLinks.cend() )
  {
    m_verdictReadLinks.remove( link );
    return;
  }
  const int hold_msecs = m_meshConfig.bluetoothReadVerdictHoldMsecs;
  if( owner_static_key.isEmpty() || hold_msecs <= 0 )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link that read" << qPrintable( link->deviceKey() ) << "closes at the verdict --"
                         << ( owner_static_key.isEmpty() ? "a stranger's presence" : "no hold for a dial" );
    releaseCentralLink( link );
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link that read" << qPrintable( link->deviceKey() ) << "is held" << hold_msecs
                       << "ms for a dial to its contact";
  const quint64 serial = bare->serial;
  QTimer::singleShot( hold_msecs, this, [ this, link, serial ]()
  {
    const auto held = m_bareLinks.constFind( link );
    if( held == m_bareLinks.cend() || held->serial != serial || !m_verdictReadLinks.contains( link ) )
      return; // carried a connection, or gone
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no dial came for the contact" << qPrintable( link->deviceKey() ) << "-- the link that read it ends";
    releaseCentralLink( link );
  } );
}

void BluetoothManager::offerMeshDial( const BluetoothBeaconMap::Entry& entry, qint64 now_msecs )
{
  if( m_meshConfig.bluetoothMeshLinks <= 0 || !wantsMeshNeighbour( meshNeighbour( entry.key, entry.deviceKey, entry.owner ) ) )
    return;
  m_meshDialQueue.offer( entry.key, entry.deviceKey, entry.rssi, now_msecs );
  dialQueued();
}

SmartBluetoothMeshLinks::Neighbour BluetoothManager::meshNeighbour( const QByteArray& key, const QString& device_key, const QUuid& owner ) const
{
  SmartBluetoothMeshLinks::Neighbour neighbour;
  neighbour.key = key;
  neighbour.isLinked = isLinkedTo( device_key, owner );
  neighbour.isRefused = !m_beaconMap.wantsMeshLink( key, nowMsecs() );
  return neighbour;
}

bool BluetoothManager::isLinkedTo( const QString& device_key, const QUuid& owner ) const
{
  if( m_readsByDevice.contains( device_key ) || m_contactDials.contains( device_key ) || m_meshDialsByDevice.contains( device_key ) )
    return true;
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    if( it->isCentral && it.key()->deviceKey() == device_key )
      return true;
  }
  // A link the neighbour dialed names no address: its presence on it, or a contact's connection, tells.
  if( !owner.isNull() && std::ranges::any_of( m_linkClaims, [ &owner ]( const LinkClaim& claim ) { return claim.owner == owner; } ) )
    return true;
  for( auto it = m_linkToConnection.cbegin(); it != m_linkToConnection.cend(); ++it )
  {
    if( it.key()->deviceKey() == device_key || ( !owner.isNull() && it.value()->isReadyForUse() && it.value()->peerUuid() == owner ) )
      return true;
  }
  return false;
}

SmartBluetoothMeshLinks::Facts BluetoothManager::meshLinkFacts() const
{
  SmartBluetoothMeshLinks::Facts facts;
  facts.bareLinks = static_cast<int>( m_bareLinks.size() );
  facts.bareLinksInMesh = static_cast<int>( std::ranges::count_if( m_bareLinks.keys(), [ this ]( BluetoothLinkInterface* link ) { return m_meshLinkIds.contains( link ); } ) );
  facts.meshDialsInFlight = m_meshDialQueue.inFlight();
  facts.otherLinks = static_cast<int>( m_connections.size() + m_contactDials.size() ) + m_readQueue.inFlight();
  return facts;
}

bool BluetoothManager::staysInMesh( BluetoothLinkInterface* link ) const
{
  return link && m_meshLinkIds.contains( link ) && SmartBluetoothMeshLinks::admits( meshLinkFacts(), m_meshConfig );
}

int BluetoothManager::linksUp() const noexcept
{
  return static_cast<int>( m_connections.size() + m_bareLinks.size() + m_readLinks.size() );
}

bool BluetoothManager::wantsMeshNeighbour( const SmartBluetoothMeshLinks::Neighbour& neighbour ) const
{
  if( m_forcedMeshOrder != 0 && ( neighbour.isLinked || neighbour.isRefused ) )
    return false;
  if( m_forcedMeshOrder < 0 )
    return true;
  if( m_forcedMeshOrder > 0 )
    return false;
  return SmartBluetoothMeshLinks::wantsNeighbour( neighbour, m_ownBeaconId );
}

void BluetoothManager::forceMeshOrder( int order )
{
  m_forcedMeshOrder = std::clamp( order, -1, 1 );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the mesh's order"
                       << ( m_forcedMeshOrder < 0 ? "forced: below every neighbour" : m_forcedMeshOrder > 0 ? "forced: above every neighbour" : "by the beacon ids" );
}

bool BluetoothManager::keepsReadForMesh( const QByteArray& key, const QString& device_key ) const
{
  return m_meshConfig.bluetoothMeshLinks > 0 && wantsMeshNeighbour( meshNeighbour( key, device_key, QUuid() ) )
         && SmartBluetoothMeshLinks::keepsRead( meshLinkFacts(), m_meshConfig );
}

void BluetoothManager::dialQueued()
{
  // A search's reads go too (answersDialOnSight()); its links are no mesh's.
  if( !isOnTheAir() )
  {
    restReadTimer();
    return;
  }

  const qint64 now_msecs = nowMsecs();
  // **No dial while an accepted link has not said whose it is yet**: it
  // names no device -- its address is the central's connection address, not
  // the one it advertises -- and it may be the very device a dial would
  // reach, which a stack (BlueZ) refuses while that link is up. Bounded by
  // the link's deadline; its claim normally comes at once.
  // A search's reads are not held: a searcher's accepted link never says a
  // beacon id, and its dials on sight were never held either.
  const qint64 held_until_msecs = m_isSearching ? 0 : unclaimedLinkDeadlineMsecs();
  if( held_until_msecs > now_msecs )
  {
    if( !m_dialsHeld )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dials held -- an accepted link has not said its beacon id yet";
    m_dialsHeld = true;
    mp_readTimer->start( static_cast<int>( std::clamp<qint64>( held_until_msecs - now_msecs, 1, m_meshConfig.bluetoothReadTimeoutMsecs ) ) );
    return;
  }
  if( m_dialsHeld )
  {
    m_dialsHeld = false;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dials released";
  }
  // The reads in flight are counted by their queue.
  const int links_up = static_cast<int>( m_connections.size() + m_bareLinks.size() + m_contactDials.size() ) + m_meshDialQueue.inFlight();
  while( const std::optional<SmartBluetoothReadQueue::Candidate> candidate = m_readQueue.next( links_up, now_msecs ) )
  {
    // **Noted before it is made, as every dial here**: on Windows the event loop turns inside dial(), and an order to
    // leave the air arriving there must find the dial to give it up.
    m_beaconMap.startReading( candidate->key );
    m_readsByDevice.insert( candidate->deviceKey, candidate->key );
    if( !m_centralBackend.dial( candidate->deviceKey ) )
    {
      // Not heard lately by the backend, or dialed already: tried again later.
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not reading" << qPrintable( candidate->deviceKey ) << "-- the central refused the dial";
      endRead( candidate->deviceKey, true );
    }
    else if( !m_readsByDevice.contains( candidate->deviceKey ) )
      dropDialGivenUp( candidate->deviceKey );
    else
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dialing" << qPrintable( candidate->deviceKey ) << "at" << candidate->rssi
                           << "dBm to read its presence";
    if( !isOnTheAir() )
    {
      restReadTimer();
      return; // left meanwhile: nobody else is dialed
    }
  }

  // The reads first: they decide who is near.
  qint64 due_msecs = m_readQueue.nextDueMsecs( links_up, now_msecs );
  if( m_meshConfig.bluetoothMeshLinks > 0 && !m_isSearching )
  {
    while( const std::optional<SmartBluetoothReadQueue::Candidate> candidate = m_meshDialQueue.next( SmartBluetoothMeshLinks::dialLinksUp( meshLinkFacts(), m_meshConfig ), now_msecs ) )
    {
      // Queued a while ago: linked meanwhile, or no longer wanted.
      const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( candidate->key );
      if( !entry || !wantsMeshNeighbour( meshNeighbour( entry->key, entry->deviceKey, entry->owner ) ) )
      {
        m_meshDialQueue.finished( candidate->key );
        continue;
      }
      m_meshDialsByDevice.insert( candidate->deviceKey, candidate->key );
      if( !m_centralBackend.dial( candidate->deviceKey ) )
      {
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( candidate->deviceKey ) << "for the mesh -- the central refused the dial";
        endMeshDial( candidate->deviceKey, true );
      }
      else if( !m_meshDialsByDevice.contains( candidate->deviceKey ) )
        dropDialGivenUp( candidate->deviceKey );
      else
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dialing" << qPrintable( candidate->deviceKey ) << "at" << candidate->rssi << "dBm for the mesh";
      if( !isOnTheAir() )
      {
        restReadTimer();
        return;
      }
    }
    const qint64 mesh_due_msecs = m_meshDialQueue.nextDueMsecs( SmartBluetoothMeshLinks::dialLinksUp( meshLinkFacts(), m_meshConfig ), now_msecs );
    if( mesh_due_msecs >= 0 && ( due_msecs < 0 || mesh_due_msecs < due_msecs ) )
      due_msecs = mesh_due_msecs;
  }

  if( due_msecs < 0 )
    mp_readTimer->stop();
  else
    mp_readTimer->start( static_cast<int>( std::clamp<qint64>( due_msecs - now_msecs, 0, m_meshConfig.bluetoothReadTimeoutMsecs ) ) );
}

void BluetoothManager::restReadTimer()
{
  if( m_onSightLinks.isEmpty() )
    mp_readTimer->stop();
  else if( !mp_readTimer->isActive() )
    mp_readTimer->start( std::max( 1, m_meshConfig.bluetoothSearchReadMsecs ) );
}

bool BluetoothManager::isSearchDial( BluetoothLinkInterface* link ) const
{
  return m_isSearching || m_onSightLinks.contains( link );
}

bool BluetoothManager::isOnTheAir() const noexcept
{
  return m_isAdapterPowered && ( m_isAlwaysOn || m_isSearching );
}

void BluetoothManager::dropDialGivenUp( const QString& device_key )
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial to" << qPrintable( device_key ) << "was given up while it was being made";
  m_centralBackend.cancelDial( device_key );
}

qint64 BluetoothManager::unclaimedLinkDeadlineMsecs() const
{
  qint64 deadline_msecs = 0;
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    if( !it->holdsDials || m_linkClaims.contains( it.key() ) )
      continue;
    // **Our own connection holds nothing**: an accepted link from a device this side holds a link it dialed to is that
    // dial reported back to our own peripheral (BlueZ and Android both do it), and it never says a beacon id. Known
    // now, not at its deadline (onBareDeadline()), where it held every dial of ours for the whole read timeout.
    if( dialedLinkTo( it.key()->deviceKey(), it.key() ) )
      continue;
    deadline_msecs = std::max( deadline_msecs, it->acceptedMsecs + m_meshConfig.bluetoothReadTimeoutMsecs );
  }
  return deadline_msecs;
}

void BluetoothManager::onReadTimer()
{
  const QList<SmartBluetoothReadQueue::Candidate> late = m_readQueue.timedOut( nowMsecs() );
  QList<BluetoothLinkInterface*> unanswered;
  for( const SmartBluetoothReadQueue::Candidate& candidate : late )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the presence read of" << qPrintable( candidate.deviceKey ) << "timed out";
    BluetoothLinkInterface* link = m_readLinks.key( candidate.deviceKey, nullptr );
    if( link )
    {
      m_readLinks.remove( link );
      unanswered.append( link );
    }
    else
    {
      giveUpDial( candidate.deviceKey );
    }
    endRead( candidate.deviceKey, true );
  }
  // Once the queue is settled: letting a link go may dial the next.
  for( BluetoothLinkInterface* link : std::as_const( unanswered ) )
  {
    if( isSearchDial( link ) )
      meetWithNoPresence( *link );
    else
      releaseCentralLink( link );
  }
  const QList<SmartBluetoothReadQueue::Candidate> late_mesh = m_meshDialQueue.timedOut( nowMsecs() );
  for( const SmartBluetoothReadQueue::Candidate& candidate : late_mesh )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial for the mesh to" << qPrintable( candidate.deviceKey ) << "timed out";
    giveUpDial( candidate.deviceKey );
    endMeshDial( candidate.deviceKey, true );
  }
  dialQueued();
}

void BluetoothManager::endMeshDial( const QString& device_key, bool failed )
{
  const QByteArray key = m_meshDialsByDevice.take( device_key );
  if( key.isEmpty() )
    return;
  m_meshDialQueue.finished( key );
  if( failed )
    m_beaconMap.meshLinkFailed( key, nowMsecs() );
}

QByteArray BluetoothManager::endRead( const QString& device_key, bool failed )
{
  const QByteArray key = m_readsByDevice.take( device_key );
  if( key.isEmpty() )
    return key;
  m_readQueue.finished( key );
  if( failed )
    m_beaconMap.readFailed( key, nowMsecs() );
  return key;
}

void BluetoothManager::abandonDials( bool keep_on_sight )
{
  mp_readTimer->stop();
  QList<BluetoothLinkInterface*> reading;
  const QStringList device_keys = m_readsByDevice.keys();
  for( const QString& device_key : device_keys )
  {
    BluetoothLinkInterface* link = m_readLinks.key( device_key, nullptr );
    if( keep_on_sight && link && m_onSightLinks.contains( link ) )
      continue;
    if( link )
    {
      m_readLinks.remove( link );
      m_onSightLinks.remove( link );
      reading.append( link );
    }
    else
    {
      giveUpDial( device_key );
    }
    endRead( device_key, true );
  }
  const QStringList mesh_device_keys = m_meshDialsByDevice.keys();
  for( const QString& device_key : mesh_device_keys )
  {
    giveUpDial( device_key );
    endMeshDial( device_key, false );
  }
  // Off the air, a talk goes on until it is quiet: its device's other links are let go of as at any time.
  for( BluetoothLinkInterface* link : std::as_const( reading ) )
    releaseCentralLink( link );
  restReadTimer();
}

void BluetoothManager::giveUpDial( const QString& device_key )
{
  if( m_centralBackend.closingEndsSharedConnection() && carryingLinkFrom( device_key, nullptr ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial to" << qPrintable( device_key )
                         << "is left waiting -- that device talks on its own link, and giving the dial up would end it";
    m_dialsLeftWaiting.insert( device_key );
    return;
  }
  m_centralBackend.cancelDial( device_key );
}

void BluetoothManager::endDialsLeftWaiting()
{
  const QSet<QString> left_waiting = m_dialsLeftWaiting;
  for( const QString& device_key : left_waiting )
  {
    if( carryingLinkFrom( device_key, nullptr ) )
      continue;
    m_dialsLeftWaiting.remove( device_key );
    m_centralBackend.cancelDial( device_key ); // a no-op for one that ended by itself
  }
}

void BluetoothManager::handleDialFoundNoService( const QString& device_key )
{
  if( holdsItsOwnLink( device_key ) )
    m_dialsLeftWaiting.insert( device_key ); // the backend holds it until that link goes
  if( m_isSearching )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( device_key )
                         << "answered with no BeeBEEP service, perhaps over classic Bluetooth -- the dial is left to it for the rest of this search";
    m_leftToTheirDial.insert( device_key );
  }
  // Between searches the next read waits longer than after a dial unanswered, and is made again all the same: a device
  // that never dials us, or another computer at that address, is met by it.
  const QByteArray key = m_readsByDevice.value( device_key );
  if( !key.isEmpty() )
    m_beaconMap.readFoundNoService( key );
  handleDialFailed( device_key );
}

void BluetoothManager::handlePresenceRead( BluetoothLinkInterface& link, const QByteArray& value )
{
  const QString device_key = m_readLinks.take( &link );
  if( device_key.isEmpty() )
    return; // not a read of the always-on air: given up already

  const QByteArray key = endRead( device_key, value.isEmpty() );
  // **A search's read keeps its link for the connection**: Core's verdict
  // starts it there (startOnSearchReadLink()), never a second dial -- on
  // the air a disconnect and a new connect cost seconds. Bounded by the
  // bare deadline.
  if( isSearchDial( &link ) && !value.isEmpty() && !key.isEmpty() )
  {
    m_linkKeys.insert( &link, key );
    m_searchReadLinks.insert( &link, key );
    keepBare( link, true, true );
  }
  else if( isSearchDial( &link ) && value.isEmpty() )
  {
    meetWithNoPresence( link );
  }
  // Kept for the mesh, it asks for the mesh pair: the acceptor's sign that
  // it stays. Otherwise the reader hangs up first: the other side's link,
  // never subscribed, waits for nothing.
  else if( !value.isEmpty() && !key.isEmpty() && keepsReadForMesh( key, device_key ) && link.subscribeMesh() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link that read" << qPrintable( device_key ) << "is kept for the mesh";
    m_linkKeys.insert( &link, key );
    keepBare( link, true, true );
  }
  // **Held for Core's verdict, and a contact's for its dial**: a contact
  // with something waiting is met by IK on this link. Closed now, the dial
  // that follows the verdict found the closing link still up and was
  // refused until the next tick, seconds later. Bounded by the bare
  // deadline before the verdict, by bluetoothReadVerdictHoldMsecs after.
  else if( !value.isEmpty() && !key.isEmpty() )
  {
    m_linkKeys.insert( &link, key );
    m_verdictReadLinks.insert( &link, key );
    keepBare( link, true, true );
  }
  else
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the presence read of" << qPrintable( device_key ) << ( value.isEmpty() ? "is empty" : "names no beacon id" ) << "-- the link ends";
    releaseCentralLink( &link );
  }
  publishLinks();
  dialQueued();
  if( key.isEmpty() || value.isEmpty() )
    return;

  const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( key );
  emit presenceRead( key, value, entry ? entry->rssi : 0 );
}

void BluetoothManager::handleDialFailed( const QString& device_key )
{
  if( !carryingLinkFrom( device_key, nullptr ) )
    m_dialsLeftWaiting.remove( device_key );
  if( m_contactDials.contains( device_key ) )
  {
    endContactDial( device_key );
    return;
  }
  if( m_meshDialsByDevice.contains( device_key ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial for the mesh to" << qPrintable( device_key ) << "failed";
    endMeshDial( device_key, true );
    dialQueued();
    return;
  }
  if( endRead( device_key, true ).isEmpty() )
  {
    if( m_isSearching )
    {
      FailedOnSight& failed = m_failedOnSight[ device_key ];
      const qint64 pause_msecs = m_beaconMap.retryPauseMsecs( ++failed.failures );
      failed.notBeforeMsecs = nowMsecs() + pause_msecs;
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial on sight to" << qPrintable( device_key ) << "failed -- not dialed again for" << pause_msecs << "ms";
    }
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial to read" << qPrintable( device_key ) << "failed";
  dialQueued();
}

void BluetoothManager::setBeaconOwner( const QByteArray& key, const QUuid& owner, const QByteArray& owner_static_key )
{
  bool is_claimed = false;
  QList<BluetoothLinkInterface*> strangers; // the search meets them now, whether their beacon was heard or not
  for( auto it = m_linkClaims.begin(); it != m_linkClaims.end(); ++it )
  {
    if( it->key != key )
      continue;
    it->owner = owner;
    it->ownerStaticKey = owner_static_key;
    it->isStranger = owner.isNull();
    is_claimed = true;
    if( owner.isNull() && m_isSearching )
      strangers.append( it.key() );
  }
  if( is_claimed && !owner.isNull() )
  {
    const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( key );
    reportNearby( owner, key, entry ? entry->rssi : 0 );
  }

  if( owner.isNull() )
  {
    m_beaconMap.setStranger( key );
    startOnSearchReadLink( key, QByteArray() );
    holdOrCloseReadLink( key, QByteArray() );
    for( BluetoothLinkInterface* link : std::as_const( strangers ) )
      static_cast<void>( meetOnAcceptedLink( *link ) );
    return;
  }
  m_beaconMap.setOwner( key, owner, owner_static_key );
  const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( key );
  if( entry && entry->state == BluetoothBeaconMap::State::Recognised )
    reportNearby( owner, key, entry->rssi );
  startOnSearchReadLink( key, owner_static_key );
  holdOrCloseReadLink( key, owner_static_key );
  if( is_claimed )
    meetOnClaimedLink( owner, owner_static_key ); // its own link is there: no dial, and no wait for what it said already
}

void BluetoothManager::forgetBeaconOwner( const QUuid& owner )
{
  m_beaconMap.forgetOwner( owner );
  m_linkPersons.removeIf( [ &owner ]( const QHash<BluetoothLinkInterface*, LinkPerson>::iterator it ) { return it->uuid == owner; } );
  m_nearbyReportedMsecs.remove( owner );
}

bool BluetoothManager::isNearbyReportDue( const QUuid& owner )
{
  const qint64 now_msecs = nowMsecs();
  const qint64 every_msecs = qint64( std::max( 1, m_meshConfig.bluetoothNearbyLeaseSecs ) ) * 1000 / 3;
  const auto reported = m_nearbyReportedMsecs.constFind( owner );
  if( reported != m_nearbyReportedMsecs.cend() && now_msecs - reported.value() < every_msecs )
    return false;
  m_nearbyReportedMsecs.insert( owner, now_msecs );
  return true;
}

void BluetoothManager::reportNearby( const QUuid& owner, const QByteArray& key, int rssi )
{
  if( isNearbyReportDue( owner ) )
    emit nearbyHeard( owner, key, rssi );
}

bool BluetoothManager::dialContact( const QUuid& owner, const QByteArray& static_key )
{
  // A link the contact holds to this side already carries it: a stack may
  // refuse a dial of ours to a device connected to us.
  if( startOnPersonsLink( owner, static_key ) || startOnClaimedLink( owner, static_key ) )
    return true;

  // **Every refusal says why**: a silent false once hid a dial lost for a whole retry interval.
  const auto refuse = [ this, &owner ]( const char* reason )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( owner.toString( QUuid::WithoutBraces ) ) << "for traffic --" << reason;
    return false;
  };
  const QString device_key = m_beaconMap.deviceKeyOf( owner );
  if( device_key.isEmpty() )
    return refuse( "no device of theirs heard" );
  if( m_contactDials.contains( device_key ) )
    return refuse( "a dial for traffic to them is out already" );
  if( m_readsByDevice.contains( device_key ) )
    return refuse( "a read of their presence is in flight" );
  if( m_meshDialsByDevice.contains( device_key ) )
    return refuse( "a dial for the mesh to them is in flight" );

  // One link per neighbour: a mesh link this side dialed to them carries the connection too.
  if( startConnectionOnHeldLink( device_key, true, owner, static_key ) )
    return true;

  if( m_connections.size() + m_bareLinks.size() + m_readsByDevice.size() + m_contactDials.size() + m_meshDialsByDevice.size() >= m_meshConfig.bluetoothMaxLinks )
    return refuse( "no Bluetooth link left" );
  const int timeout_msecs = std::max( 1, m_meshConfig.bluetoothReadTimeoutMsecs );
  m_contactDials.insert( device_key, { owner, nowMsecs() + timeout_msecs, static_key } ); // before it is made: see dialQueued()
  if( !m_centralBackend.dial( device_key ) )
  {
    m_contactDials.remove( device_key );
    return refuse( "the central refused the dial: not heard now, or a link to that device still open" );
  }
  const auto dialed = m_contactDials.find( device_key );
  if( dialed == m_contactDials.end() )
  {
    dropDialGivenUp( device_key );
    return true; // its end is reported already
  }
  dialed->deadlineMsecs = nowMsecs() + timeout_msecs; // the wait for the adapter is not the contact's

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dialing" << qPrintable( owner.toString( QUuid::WithoutBraces ) ) << "at"
                       << qPrintable( device_key ) << "for traffic";
  QTimer::singleShot( timeout_msecs, this, [ this, device_key ]()
  {
    // A later dial to the same device has a later deadline of its own.
    const auto dial = m_contactDials.constFind( device_key );
    if( dial == m_contactDials.cend() || nowMsecs() < dial->deadlineMsecs )
      return;
    giveUpDial( device_key );
    endContactDial( device_key );
  } );
  return true;
}

void BluetoothManager::endContactDial( const QString& device_key )
{
  const ContactDial dial = m_contactDials.take( device_key );
  if( dial.owner.isNull() )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial for traffic to" << qPrintable( dial.owner.toString( QUuid::WithoutBraces ) ) << "failed";
  emit contactDialFailed( dial.owner );
}

void BluetoothManager::closeUnansweredStarts()
{
  const qint64 now_msecs = nowMsecs();
  const qint64 timeout_msecs = std::max( 1, m_meshConfig.bluetoothReadTimeoutMsecs );
  const QList<BluetoothConnection*> connections = m_unansweredStarts.keys();
  for( BluetoothConnection* connection : connections )
  {
    if( connection->chunksReceived() > 0 )
    {
      m_unansweredStarts.remove( connection );
      continue;
    }
    if( now_msecs - m_unansweredStarts.value( connection ) < timeout_msecs )
      continue;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a start on a kept link got no answer in" << timeout_msecs << "ms -- closing the link";
    removeConnection( connection, LinkState::Open );
  }
}

void BluetoothManager::closeIdleTrafficLinks()
{
  const qint64 now_msecs = nowMsecs();
  const qint64 idle_msecs = qint64( std::max( 1, m_meshConfig.bluetoothIdleLinkSecs ) ) * 1000;
  const QList<BluetoothConnection*> connections = m_trafficLinks.keys();
  for( BluetoothConnection* connection : connections )
  {
    if( now_msecs - m_trafficLinks.value( connection ) < idle_msecs )
      continue;
    // In the mesh, only the connection goes: the link stays for the mesh, on both sides.
    const bool is_in_mesh = staysInMesh( m_linkToConnection.key( connection, nullptr ) );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing the Bluetooth" << ( is_in_mesh ? "connection" : "link" ) << "to user id" << connection->userId()
                         << "-- no traffic for" << ( now_msecs - m_trafficLinks.value( connection ) ) / 1000 << "s";
    connection->sendBye( is_in_mesh ? LinkByeReason::ConnectionIdle : LinkByeReason::LinkClosed );
    removeConnection( connection, LinkState::KeepInMesh );
  }
}

qint64 BluetoothManager::nowMsecs() const
{
  return m_clock.elapsed();
}

bool BluetoothManager::isSearching() const noexcept
{
  return m_isSearching;
}

BluetoothSearchProblem BluetoothManager::lastSearchProblem() const noexcept
{
  return m_searchProblem;
}

void BluetoothManager::handleSearchProblem( BluetoothSearchProblem problem )
{
  if( telling( problem ) == 0 )
    return;
  m_isSearching = false;
  dropSearchPresence();
  m_centralBackend.setDialsOnSight( false ); // no search, no dial on sight: not even one being made
  if( telling( problem ) > telling( m_searchProblem ) )
    setSearchProblem( problem );
  // An adapter switched off or gone holds no link worth a write, not even
  // a Bye's: each goes now, before anything reaches what the platform let go.
  if( problem == BluetoothSearchProblem::PoweredOff || problem == BluetoothSearchProblem::NoAdapter )
    endAllLinks( false );
}

int BluetoothManager::telling( BluetoothSearchProblem problem ) noexcept
{
  switch( problem )
  {
  case BluetoothSearchProblem::PasswordKeys:
  case BluetoothSearchProblem::PasswordKeysMemory:
  case BluetoothSearchProblem::PasswordUnreadable:
  case BluetoothSearchProblem::PasswordMissing:
    return 6; // the network password's: no seal, whatever else is wrong
  case BluetoothSearchProblem::PoweredOff:
    return 5;
  case BluetoothSearchProblem::Permission:
    return 4;
  case BluetoothSearchProblem::LocationOff:
    return 3;
  case BluetoothSearchProblem::NoAdapter:
    return 2;
  case BluetoothSearchProblem::Refused:
    return 1;
  case BluetoothSearchProblem::None:
  case BluetoothSearchProblem::TurnedOff: // Core's own three words: where they are said, no manager exists
  case BluetoothSearchProblem::TurnedOffByAdministrator:
  case BluetoothSearchProblem::TurnedOffByPerson:
  case BluetoothSearchProblem::NumBluetoothSearchProblems:
    break;
  }
  return 0;
}

void BluetoothManager::setSearchProblem( BluetoothSearchProblem problem )
{
  if( m_searchProblem == problem )
    return;
  m_searchProblem = problem;
  emit searchProblem( problem );
}

int BluetoothManager::connectionCount() const noexcept
{
  return m_connections.size();
}

int BluetoothManager::chunksOnUnknownLinks() const noexcept
{
  return m_chunksOnUnknownLinks;
}

BluetoothConnection* BluetoothManager::readyConnection( VNumber user_id, quint64 link_id, const QByteArray& only_key ) const
{
  // The link Core chose, if it is still there: two links to one user id
  // prove different keys (resolveIdentity()), and Core's primary is the
  // one proving the pin. Otherwise any ready link to the peer.
  BluetoothConnection* chosen = nullptr;
  if( link_id != 0 )
  {
    for( auto it = m_linkIds.cbegin(); it != m_linkIds.cend() && !chosen; ++it )
    {
      if( it.value() == link_id && it.key()->userId() == user_id && it.key()->isReadyForUse() )
        chosen = it.key();
    }
  }

  for( auto it = m_connections.cbegin(); it != m_connections.cend() && !chosen; ++it )
  {
    if( ( *it )->userId() == user_id && ( *it )->isReadyForUse() && ( only_key.isEmpty() || ( *it )->peerStaticKey() == only_key ) )
      chosen = *it;
  }
  return chosen;
}

bool BluetoothManager::sendMessage( VNumber user_id, const Message& message, quint64 link_id, const QByteArray& only_key )
{
  BluetoothConnection* chosen = readyConnection( user_id, link_id, only_key );
  if( !chosen || !chosen->sendMessage( message ) )
    return false;
  if( m_trafficLinks.contains( chosen ) )
    m_trafficLinks.insert( chosen, nowMsecs() );
  noteTraffic();
  return true;
}

bool BluetoothManager::sendMeshFrame( VNumber user_id, const QByteArray& frame, quint64 link_id )
{
  BluetoothConnection* connection = readyConnection( user_id, link_id );
  BluetoothLinkInterface* link = connection ? m_linkToConnection.key( connection, nullptr ) : nullptr;
  if( !link )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a mesh frame of" << frame.size() << "bytes to user id" << user_id << "refused: no ready Bluetooth link";
    if( mp_meshStats )
      mp_meshStats->countFrameRefused();
    return false;
  }
  return writeMeshFrame( *link, frame );
}

bool BluetoothManager::sendMeshEnvelope( const QByteArray& envelope, int hop_limit )
{
  const CompactMeshRouter::Transmission transmission = m_meshRouter.send( envelope, hop_limit, nowMsecs() );
  countRouter();
  if( transmission.frame.isEmpty() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "an envelope of" << envelope.size() << "bytes refused: it cannot travel on the mesh";
    if( mp_meshStats )
      mp_meshStats->countFrameRefused();
    return false;
  }
  transmit( transmission );
  return true;
}

const CompactMeshRouter& BluetoothManager::meshRouter() const noexcept
{
  return m_meshRouter;
}

bool BluetoothManager::writeMeshFrame( BluetoothLinkInterface& link, const QByteArray& frame )
{
  const int write_size = BluetoothDefaults::chunkSizeForMtu( link.mtu() );
  const QList<QByteArray> writes = BluetoothMeshFraming::chunks( frame, write_size );
  // A write refused part way leaves the peer a frame unfinished, dropped
  // at the next frame's first write.
  bool is_written = !writes.isEmpty();
  for( auto it = writes.cbegin(); it != writes.cend() && is_written; ++it )
    is_written = link.writeMeshChunk( *it );
  if( !is_written )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a mesh frame of" << frame.size() << "bytes refused: no mesh pair on the link, or a frame that cannot travel";
    if( mp_meshStats )
      mp_meshStats->countFrameRefused();
    return false;
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a mesh frame of" << frame.size() << "bytes in" << writes.size() << "writes of at most" << write_size << "bytes";
  if( mp_meshStats )
    mp_meshStats->countFrameSent( frame.size(), writes.size() );
  return true;
}

void BluetoothManager::transmit( const CompactMeshRouter::Transmission& transmission )
{
  for( const int link_id : transmission.links )
  {
    BluetoothLinkInterface* link = m_meshLinks.value( link_id, nullptr );
    if( link )
      static_cast<void>( writeMeshFrame( *link, transmission.frame ) );
  }
}

void BluetoothManager::onRelayTimer()
{
  const QList<CompactMeshRouter::Transmission> due = m_meshRouter.takeDue( nowMsecs() );
  countRouter();
  for( const CompactMeshRouter::Transmission& transmission : due )
    transmit( transmission );
  armRelayTimer();
}

void BluetoothManager::armRelayTimer()
{
  const qint64 due_msecs = m_meshRouter.nextDueMsecs();
  if( due_msecs < 0 )
  {
    mp_relayTimer->stop();
    return;
  }
  mp_relayTimer->start( static_cast<int>( std::clamp<qint64>( due_msecs - nowMsecs(), 0, std::numeric_limits<int>::max() ) ) );
}

void BluetoothManager::dropMeshLink( BluetoothLinkInterface* link )
{
  m_meshSubscribed.remove( link );
  const int link_id = m_meshLinkIds.take( link );
  if( link_id == 0 )
    return;
  m_meshLinks.remove( link_id );
  m_meshRouter.linkDown( link_id );
}

void BluetoothManager::countRouter()
{
  const CompactMeshRouter::Stats& stats = m_meshRouter.stats();
  if( mp_meshStats )
    mp_meshStats->countRouter( m_routerCounted, stats );
  m_routerCounted = stats;
}

void BluetoothManager::publishLinks()
{
  if( !mp_meshStats )
    return;
  MeshStats::Links links;
  links.mesh = static_cast<int>( m_meshLinks.size() );
  links.meshOnly = static_cast<int>( std::ranges::count_if( m_meshLinkIds.keys(), [ this ]( BluetoothLinkInterface* link ) { return !m_linkToConnection.contains( link ); } ) );
  links.message = static_cast<int>( m_connections.size() );
  links.read = static_cast<int>( m_readLinks.size() );
  mp_meshStats->setLinks( links );
}

void BluetoothManager::handleMeshChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk )
{
  if( mp_meshStats )
    mp_meshStats->countWriteReceived();
  // **The central's first mesh write on an accepted link is its
  // subscription**: our central subscribes before it writes on the mesh
  // pair, and a peripheral stack may never say a central subscribed -- Qt's
  // BlueZ D-Bus peripheral (bluetoothd 5.56 and later) leaves the CCCD to
  // BlueZ and emits no descriptorWritten(). Where the stack does say it,
  // the first of the two counts. Before the frame: the link has its router
  // id when its presence is handled.
  if( !isCentralEnd( &link ) && !m_meshSubscribed.contains( &link ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the first mesh write on an accepted link counts as its subscription";
    handleMeshSubscribed( link );
  }
  const QByteArray frame = m_meshFramings[ &link ].feed( chunk );
  if( frame.isEmpty() )
    return;
  if( mp_meshStats )
    mp_meshStats->countFrameReceived( frame.size() );

  // A presence on the link is for this side alone: never routed. A central
  // has no use for one (the peripheral it dialed was read already).
  if( ( static_cast<quint8>( frame.at( 0 ) ) & CompactMeshRouter::c_linkLocalBits ) != 0 && frame.size() >= 3
      && static_cast<quint8>( frame.at( 2 ) ) == static_cast<quint8>( CompactEnvelopeKind::LinkPresence ) )
  {
    if( !isCentralEnd( &link ) )
      handleLinkPresence( link, frame.mid( 1 ) );
    return;
  }

  // The square's Have is answered on a link in the mesh alone: the answer is that link's, once in its life.
  const bool is_link_local = ( static_cast<quint8>( frame.at( 0 ) ) & CompactMeshRouter::c_linkLocalBits ) != 0;
  if( is_link_local && frame.size() >= 3 && static_cast<quint8>( frame.at( 2 ) ) == static_cast<quint8>( CompactEnvelopeKind::LinkSquareHave )
      && !m_meshLinkIds.contains( &link ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a square's Have on a link not in the mesh -- not answered";
    return;
  }

  // A frame from a link not in the mesh (yet) is routed all the same: it
  // is relayed to every mesh link.
  const CompactMeshRouter::Arrival arrival = m_meshRouter.receive( m_meshLinkIds.value( &link, 0 ), frame, nowMsecs(), QRandomGenerator::global()->generate() );
  countRouter();
  armRelayTimer(); // the square's history a Have asked for comes out paced, through the relay timer, on that link alone
  if( !arrival.fresh )
    return;
  // What keeps an accepted mesh link: a frame new to the router, never a repeat.
  if( !arrival.linkLocal )
  {
    if( const auto bare = m_bareLinks.find( &link ); bare != m_bareLinks.end() )
      bare->lastFreshMsecs = nowMsecs();
  }

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a mesh envelope of" << arrival.envelope.size() << "bytes with" << arrival.hopsLeft << "hops left";
  emit meshEnvelopeReceived( arrival.envelope, arrival.hopsLeft );
}

void BluetoothManager::handleWriteLost( BluetoothLinkInterface& link, const QBluetoothUuid& characteristic )
{
  if( mp_meshStats )
    mp_meshStats->countWriteLost();
  ++m_writesLost[ &link ];
  if( characteristic == BluetoothDefaults::c_meshWriteCharacteristicUuid )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a mesh write lost on a link -- kept: its mesh framing starts again at the next frame";
    return;
  }
  BluetoothConnection* connection = m_linkToConnection.value( &link, nullptr );
  if( !connection )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a write lost on a link with no Message connection -- kept: its mesh framing starts again at the next frame";
    return;
  }
  qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a write lost on the link to user id" << connection->userId()
                         << "-- its Message stream cannot get back into step: closing the link";
  removeConnection( connection, LinkState::Open );
}

void BluetoothManager::handleLinkTakesFrames( BluetoothLinkInterface& link )
{
  if( BluetoothConnection* connection = m_linkToConnection.value( &link, nullptr ) )
    connection->pumpSendQueue();
}

void BluetoothManager::handleLinkMtuChanged( BluetoothLinkInterface& link )
{
  // The mesh writes read the MTU at each frame; only a Message connection holds its size.
  BluetoothConnection* connection = m_linkToConnection.value( &link, nullptr );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link's MTU is now" << link.mtu() << "-- Message chunks:" << ( connection ? messageChunkSize( link ) : 0 )
                       << "mesh writes:" << BluetoothDefaults::chunkSizeForMtu( link.mtu() );
  if( connection )
    connection->raiseMaxChunkSize( messageChunkSize( link ) );
}

void BluetoothManager::handleMeshSubscribed( BluetoothLinkInterface& link )
{
  if( m_meshSubscribed.contains( &link ) )
    return; // said by the stack and by the first write: once
  const BluetoothConnection* connection = m_linkToConnection.value( &link, nullptr );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the mesh pair is subscribed on the link to user id" << ( connection ? connection->userId() : ID_INVALID );
  if( mp_meshStats )
    mp_meshStats->countSubscription();
  m_meshSubscribed.insert( &link );
  noteListening( link );
  joinMesh( &link );
  resumePendingStart( link ); // the mesh pair's subscription follows the Message pair's
}

void BluetoothManager::handleMessageSubscribed( BluetoothLinkInterface& link )
{
  if( isCentralEnd( &link ) )
    return;
  // **A second subscription is another link**: a central subscribes to the
  // Message pair once, as its link comes up. Qt's Apple peripheral never says
  // that a central went, and gives the next one the link of the last. It may
  // be another device: all that was known of the first goes, as at a close,
  // and who is there is what the new one says.
  if( m_messageSubscribed.contains( &link ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "an accepted link's central subscribed again: the one before went untold -- taken as a new link";
    handleLinkClosed( link );
    link.centralReplaced();
    handleLinkEstablished( link, false );
  }
  m_messageSubscribed.insert( &link );
  noteListening( link );
  resumePendingStart( link );
}

void BluetoothManager::noteListening( BluetoothLinkInterface& link )
{
  const auto bare = m_bareLinks.find( &link );
  if( bare != m_bareLinks.end() && !bare->isCentral && !bare->hadConnection && bare->listensSinceMsecs < 0 )
    bare->listensSinceMsecs = nowMsecs();
}

bool BluetoothManager::centralListensOnMessagePair( BluetoothLinkInterface* link ) const
{
  return isCentralEnd( link ) || m_messageSubscribed.contains( link ) || m_meshSubscribed.contains( link );
}

void BluetoothManager::resumePendingStart( BluetoothLinkInterface& link )
{
  const auto pending = m_pendingStarts.constFind( &link );
  if( pending == m_pendingStarts.cend() || !centralListensOnMessagePair( &link ) )
    return;
  const PendingStart start = *pending;
  if( start.contact.isNull() && m_bareLinks.contains( &link ) )
  {
    static_cast<void>( meetOnAcceptedLink( link ) );
    return;
  }
  m_pendingStarts.erase( pending );
  if( !m_bareLinks.contains( &link ) )
    return; // the central started meanwhile, or the link went
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central of" << qPrintable( link.deviceKey() ) << "listens on the Message pair now -- starting";
  m_bareLinks.remove( &link );
  startOnBareLink( link, false, start.contact, start.staticKey );
}

void BluetoothManager::joinMesh( BluetoothLinkInterface* link )
{
  if( !link || !m_meshSubscribed.contains( link ) || m_meshLinkIds.contains( link ) )
    return;
  BluetoothConnection* connection = m_linkToConnection.value( link, nullptr );
  if( connection && !m_linkIds.contains( connection ) )
    return; // a connection joins once announced
  if( !connection && !m_bareLinks.contains( link ) )
    return; // a read about to hang up
  if( !connection && !SmartBluetoothMeshLinks::admits( meshLinkFacts(), m_meshConfig ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a link with no connection refused for the mesh --" << m_meshConfig.bluetoothMeshLinks << "such links in it already";
    const QByteArray key = m_linkKeys.value( link );
    if( !key.isEmpty() )
      m_beaconMap.meshLinkFailed( key, nowMsecs() );
    if( m_bareLinks.value( link ).isCentral )
      releaseCentralLink( link );
    else
      closeBare( link );
    return;
  }

  const QByteArray joined_key = m_linkKeys.value( link );
  if( !joined_key.isEmpty() )
    m_beaconMap.linked( joined_key );
  const int link_id = ++m_lastMeshLinkId;
  m_meshLinkIds.insert( link, link_id );
  m_meshLinks.insert( link_id, link );
  const QList<QByteArray> stored = m_meshRouter.linkUp( link_id, nowMsecs() );
  // **The square's Have first**, before the Sealed push: the neighbour answers it within what that push leaves.
  const QByteArray have = m_meshRouter.squareHave( link_id, nowMsecs() );
  countRouter();
  publishLinks();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link to user id" << ( connection ? connection->userId() : ID_INVALID ) << "joins the mesh;" << stored.size()
                       << "stored frames pushed on it, after the square's Have";
  if( !have.isEmpty() ) // none while the person asks for no earlier BEEPs
    static_cast<void>( writeMeshFrame( *link, have ) );
  for( const QByteArray& frame : stored )
    static_cast<void>( writeMeshFrame( *link, frame ) );
  // The acceptor cannot tell whose link this is: this side says it.
  if( isCentralEnd( link ) )
    writeLinkPresence( *link );
}

bool BluetoothManager::isCentralEnd( BluetoothLinkInterface* link ) const
{
  const auto bare = m_bareLinks.constFind( link );
  if( bare != m_bareLinks.cend() )
    return bare->isCentral;
  BluetoothConnection* connection = m_linkToConnection.value( link, nullptr );
  return connection && m_connectionIsCentral.value( connection, false );
}

void BluetoothManager::writeLinkPresence( BluetoothLinkInterface& link )
{
  if( CompactLinkPresencePayload::beaconIdOf( m_ownPresence ).isEmpty() )
    return; // nothing to recognise this side by
  const QByteArray envelope = CompactLinkPresencePayload( m_ownPresence ).toByteArray();
  if( envelope.isEmpty() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a presence of" << m_ownPresence.size() << "bytes does not fit one mesh frame -- not written on the link";
    return;
  }
  if( writeMeshFrame( link, CompactMeshRouter::linkLocalFrame( envelope ) ) && mp_meshStats )
    mp_meshStats->countLinkPresenceSent();
}

void BluetoothManager::handleLinkPresence( BluetoothLinkInterface& link, const QByteArray& envelope )
{
  bool ok = false;
  const CompactLinkPresencePayload payload = CompactLinkPresencePayload::fromByteArray( envelope, &ok );
  const QByteArray key = ok ? CompactLinkPresencePayload::beaconIdOf( payload.presence() ) : QByteArray();
  if( key.isEmpty() )
    return;
  if( mp_meshStats )
    mp_meshStats->countLinkPresenceReceived();

  // **Deliberately at most one failed claim per beacon id per rotation**:
  // a presence written again and again by whoever recorded it starts no
  // handshake after the first one that failed.
  const qint64 now_msecs = nowMsecs();
  m_failedClaims.removeIf( [ now_msecs ]( const QHash<QByteArray, qint64>::iterator it ) { return it.value() <= now_msecs; } );
  if( m_failedClaims.contains( key ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a presence on an accepted link not believed -- its beacon id failed a claim in this rotation";
    if( mp_meshStats )
      mp_meshStats->countClaimHeldBack();
    return;
  }

  LinkClaim& claim = m_linkClaims[ &link ];
  claim.key = key;
  claim.isStranger = false; // the new one's verdict is still to come
  m_readQueue.remove( key );
  m_beaconMap.linked( key );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "an accepted link says its beacon id" << key.toHex().constData();
  // Claimed: a dial held for it goes now.
  QTimer::singleShot( 0, this, &BluetoothManager::dialQueued );
  const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( key );
  if( entry && entry->state == BluetoothBeaconMap::State::Recognised )
  {
    claim.owner = entry->owner;
    claim.ownerStaticKey = entry->ownerStaticKey;
    reportNearby( entry->owner, key, entry->rssi );
    meetOnClaimedLink( entry->owner, entry->ownerStaticKey );
    return;
  }
  emit presenceRead( key, payload.presence(), entry ? entry->rssi : 0 );
}

BluetoothLinkInterface* BluetoothManager::claimedLinkOf( const QUuid& owner ) const
{
  if( owner.isNull() )
    return nullptr;
  for( auto it = m_linkClaims.cbegin(); it != m_linkClaims.cend(); ++it )
  {
    const auto bare = m_bareLinks.constFind( it.key() );
    if( it->owner == owner && bare != m_bareLinks.cend() && !bare->isCentral && !m_failedClaims.contains( it->key ) )
      return it.key();
  }
  return nullptr;
}

bool BluetoothManager::isClaimed( const QByteArray& key ) const
{
  return std::ranges::any_of( m_linkClaims, [ &key ]( const LinkClaim& claim ) { return claim.key == key; } );
}

bool BluetoothManager::startOnClaimedLink( const QUuid& owner, const QByteArray& static_key )
{
  BluetoothLinkInterface* link = claimedLinkOf( owner );
  if( !link )
    return false;
  // A claim is a presence the central wrote on the mesh pair: its mesh
  // subscription, and so the Message pair's, is proven already
  // (centralListensOnMessagePair()), and this start never waits.
  m_bareLinks.remove( link );
  m_pendingStarts.remove( link ); // a search's, waiting to know whose link it is
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starting a Message connection to" << qPrintable( owner.toString( QUuid::WithoutBraces ) )
                       << "on the link its presence claims";
  // This side starts, so it behaves as a dialer: it says who it is, and
  // the other side holds back until it has recognised this one.
  BluetoothConnection* connection = createConnection( *link, false, true, static_key );
  connection->setIdentityWithheld( false );
  connection->setYieldsOnCrossing( true );
  m_claimConnections.insert( connection, link );
  m_contactDialConnections.insert( connection, owner );
  m_unansweredStarts.insert( connection, nowMsecs() );
  if( mp_meshStats )
    mp_meshStats->countClaimStarted();
  publishLinks();
  connection->startHandshake();
  return true;
}

void BluetoothManager::meetOnClaimedLink( const QUuid& owner, const QByteArray& static_key )
{
  if( !m_isSearching || owner.isNull() || static_key.isEmpty() )
    return;
  const bool is_met = std::ranges::any_of( m_connections, [ this, &owner ]( const BluetoothConnection* connection )
  {
    return connection->peerUuid() == owner || m_contactDialConnections.value( const_cast<BluetoothConnection*>( connection ) ) == owner;
  } );
  if( !is_met )
    static_cast<void>( startOnClaimedLink( owner, static_key ) );
}

bool BluetoothManager::hasRefusedThisSearch( BluetoothLinkInterface* link ) const
{
  return m_isSearching && ( m_readFirst.contains( link->deviceKey() ) || m_refusedClaims.contains( m_linkClaims.value( link ).key ) );
}

bool BluetoothManager::meetOnAcceptedLink( BluetoothLinkInterface& link )
{
  const auto bare = m_bareLinks.constFind( &link );
  if( bare == m_bareLinks.cend() )
    return false;
  const auto pending = m_pendingStarts.constFind( &link );
  if( pending != m_pendingStarts.cend() && !pending->contact.isNull() )
    return true; // a contact's dial waits there already: it knows whom it meets

  const LinkClaim claim = m_linkClaims.value( &link );
  if( !claim.owner.isNull() && !claim.ownerStaticKey.isEmpty() )
  {
    m_pendingStarts.remove( &link );
    meetOnClaimedLink( claim.owner, claim.ownerStaticKey );
    return true;
  }

  // **Never a notification before the central subscribed**: see startConnectionOnHeldLink().
  if( !centralListensOnMessagePair( &link ) )
  {
    if( !m_pendingStarts.contains( &link ) )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central of" << qPrintable( link.deviceKey() )
                           << "has not subscribed to the Message pair yet -- the start waits for it";
      m_pendingStarts.insert( &link, PendingStart() );
    }
    return true;
  }

  const qint64 left_msecs = bare->listensSinceMsecs < 0 ? 0 : bare->listensSinceMsecs + std::max( 1, m_meshConfig.bluetoothSearchReadMsecs ) - nowMsecs();
  if( !claim.isStranger && left_msecs > 0 )
  {
    PendingStart& start = m_pendingStarts[ &link ];
    if( start.isTimed )
      return true;
    start.isTimed = true;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central of" << qPrintable( link.deviceKey() ) << "is given" << left_msecs << "ms to say who it is";
    BluetoothLinkInterface* p_link = &link;
    const quint64 serial = bare->serial;
    QTimer::singleShot( static_cast<int>( left_msecs ), Qt::PreciseTimer, this, [ this, p_link, serial ]()
    {
      const auto waiting = m_pendingStarts.find( p_link );
      const auto still_bare = m_bareLinks.constFind( p_link );
      if( waiting == m_pendingStarts.end() || still_bare == m_bareLinks.cend() || still_bare->serial != serial )
        return;
      waiting->isTimed = false;
      resumePendingStart( *p_link );
    } );
    return true;
  }

  m_pendingStarts.remove( &link );
  if( hasRefusedThisSearch( &link ) )
  {
    if( !m_isAlwaysOn )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the stranger" << qPrintable( link.deviceKey() ) << "refused this search already -- its link leaves the place to others";
      closeBare( &link );
    }
    return false;
  }
  m_bareLinks.remove( &link );
  startOnBareLink( link, false, QUuid(), QByteArray() );
  return true;
}

bool BluetoothManager::startOnPersonsLink( const QUuid& owner, const QByteArray& static_key )
{
  for( auto it = m_linkPersons.cbegin(); it != m_linkPersons.cend(); ++it )
  {
    BluetoothLinkInterface* link = it.key();
    const auto bare = m_bareLinks.constFind( link );
    // In the mesh: its central listens on the Message pair too (centralListensOnMessagePair()).
    if( it->uuid != owner || it->staticKey != static_key || bare == m_bareLinks.cend() || !m_meshLinkIds.contains( link ) )
      continue;
    const bool is_central = bare->isCentral;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link kept for the mesh is" << qPrintable( owner.toString( QUuid::WithoutBraces ) ) << "'s, as its last connection proved";
    m_bareLinks.remove( link );
    m_pendingStarts.remove( link );
    m_verdictReadLinks.remove( link );
    startOnBareLink( *link, is_central, owner, static_key );
    return true;
  }
  return false;
}

void BluetoothManager::reportLinkPerson( BluetoothLinkInterface* link )
{
  const LinkPerson person = m_linkPersons.value( link );
  if( person.uuid.isNull() || !m_bareLinks.contains( link ) || !m_meshLinkIds.contains( link ) )
    return;
  if( isNearbyReportDue( person.uuid ) )
    emit linkPersonNearby( person.uuid, person.staticKey );
}

bool BluetoothManager::startConnectionOnHeldLink( const QString& device_key, bool dialed_only, const QUuid& contact, const QByteArray& static_key )
{
  if( device_key.isEmpty() )
    return false;
  for( auto it = m_bareLinks.begin(); it != m_bareLinks.end(); ++it )
  {
    if( it.key()->deviceKey() != device_key || ( dialed_only && !it->isCentral ) )
      continue;
    BluetoothLinkInterface* link = it.key();
    const bool is_central = it->isCentral;
    if( !is_central && contact.isNull() )
      return meetOnAcceptedLink( *link );

    // **Never a notification before the central subscribed**: its stack
    // drops it, and the handshake's first chunk lost, the other end sees a
    // gap at the next one and closes the link. An accepted link's central
    // may still be discovering the service: the start waits for its
    // subscription, the central's own start or the link's bare deadline.
    if( !is_central && !centralListensOnMessagePair( link ) )
    {
      if( !m_pendingStarts.contains( link ) )
        qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central of" << qPrintable( device_key )
                             << "has not subscribed to the Message pair yet -- the start waits for it";
      m_pendingStarts.insert( link, PendingStart{ contact, static_key } );
      return true;
    }

    m_bareLinks.erase( it );
    m_verdictReadLinks.remove( link );
    startOnBareLink( *link, is_central, contact, static_key );
    return true;
  }
  return false;
}

void BluetoothManager::startOnBareLink( BluetoothLinkInterface& link, bool is_central, const QUuid& contact, const QByteArray& static_key )
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "starting a Message connection on the mesh link" << ( is_central ? "to" : "from" ) << qPrintable( link.deviceKey() );
  // A contact's dial is traffic, idled out when quiet; any other start here is a search's, kept while it runs.
  BluetoothConnection* connection = createConnection( link, is_central, !contact.isNull(), static_key );
  if( !contact.isNull() )
  {
    m_contactDialConnections.insert( connection, contact );
    m_unansweredStarts.insert( connection, nowMsecs() );
  }
  if( !is_central )
  {
    // This side starts, so it behaves as a dialer: it says who it is, and gives way to the other end starting too.
    connection->setIdentityWithheld( false );
    connection->setYieldsOnCrossing( true );
  }
  publishLinks();
  connection->startHandshake();
}

void BluetoothManager::failClaim( BluetoothLinkInterface* link )
{
  const LinkClaim claim = m_linkClaims.take( link );
  if( claim.key.isEmpty() )
    return;
  m_failedClaims.insert( claim.key, nowMsecs() + qint64( std::max( 1, m_meshConfig.bluetoothBeaconRotateSecs ) ) * 1000 );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the claim of beacon id" << claim.key.toHex().constData() << "failed -- not believed until the next rotation";
  if( mp_meshStats )
    mp_meshStats->countClaimFailed();
}

void BluetoothManager::setAnswerableKeys( const QHash<QByteArray, quint64>& stamp_records )
{
  m_helloStamps.setAnswerable( stamp_records );
}

void BluetoothManager::setAnswersStrangers( bool answers_strangers )
{
  m_answersStrangers = answers_strangers;
}

void BluetoothManager::setHelloStampCounter( const AnnounceCounter& counter )
{
  m_helloStampCounter = counter;
}

void BluetoothManager::setRelaysVenues( bool relays_venues )
{
  m_meshRouter.setRelaysVenues( relays_venues );
}

void BluetoothManager::setTrustedWallClock( qint64 trusted_epoch_msecs )
{
  m_meshRouter.setWallClockOffset( trusted_epoch_msecs < 0 ? std::nullopt : std::optional<qint64>( trusted_epoch_msecs - nowMsecs() ) );
}

void BluetoothManager::onTickEvent()
{
  for( BluetoothConnection* connection : std::as_const( m_connections ) )
    connection->onTickEvent();

  // Heard a rotation ago: whatever is heard now is read again.
  const qint64 now_msecs = nowMsecs();
  static_cast<void>( m_beaconMap.expire( now_msecs ) );
  closeExpiredMeshLinks();
  closeUnansweredStarts();
  closeIdleTrafficLinks();
  const qint64 lease_msecs = qint64( std::max( 1, m_meshConfig.bluetoothNearbyLeaseSecs ) ) * 1000;
  m_nearbyReportedMsecs.removeIf( [ now_msecs, lease_msecs ]( const QHash<QUuid, qint64>::iterator it ) { return now_msecs - it.value() > lease_msecs; } );
  renewNearbyFromLinks();
}

void BluetoothManager::renewNearbyFromLinks()
{
  // **A live link bound to a contact is the best proof of proximity**: its
  // advertisements may stop while it lives (a peripheral connected to is
  // off the air), and its presence is said once on the link, not again
  // before the rotation. reportNearby() keeps its own pace.
  for( auto it = m_linkClaims.cbegin(); it != m_linkClaims.cend(); ++it )
  {
    if( it->owner.isNull() || m_failedClaims.contains( it->key ) )
      continue;
    const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( it->key );
    reportNearby( it->owner, it->key, entry ? entry->rssi : 0 );
  }
  for( auto it = m_linkKeys.cbegin(); it != m_linkKeys.cend(); ++it )
  {
    if( !isCentralEnd( it.key() ) )
      continue;
    const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( it.value() );
    if( entry && entry->state == BluetoothBeaconMap::State::Recognised && !entry->owner.isNull() )
      reportNearby( entry->owner, entry->key, entry->rssi );
  }
  const QList<BluetoothLinkInterface*> known_links = m_linkPersons.keys();
  for( BluetoothLinkInterface* link : known_links )
    reportLinkPerson( link );
}

void BluetoothManager::handleLinkEstablished( BluetoothLinkInterface& link, bool is_central )
{
  m_reportedLinks.insert( &link, nowMsecs() );
  const QString device_key = is_central ? link.deviceKey() : QString();
  if( is_central )
  {
    m_failedOnSight.remove( device_key );
    const QByteArray key = m_beaconMap.keyAt( device_key );
    if( !key.isEmpty() )
      m_linkKeys.insert( &link, key );
  }

  // **A dial answered while its device talks to us on its own link is that link** (BlueZ): a dial still waiting is
  // reported established when the other side's comes in, and fails alone later. A connection started here could win
  // over the good one and die. A read in flight goes on: it rides once it is over (releaseCentralLink()).
  if( is_central && m_centralBackend.waitingDialTakesTheirLink() && !m_readsByDevice.contains( device_key ) )
  {
    if( BluetoothLinkInterface* carrier = carryingLinkFrom( device_key, &link ) )
    {
      rideDialUnder( link, *carrier );
      return;
    }
    if( !m_meshDialsByDevice.contains( device_key ) && acceptedLinkFrom( device_key ) )
    {
      // Its link is up and has said nothing yet: a moment for it to speak, then this one starts as any.
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( device_key ) << "holds a link to this side already -- it is given"
                           << c_theirFirstChunkMsecs << "ms to speak first";
      m_waitingForTheirs.insert( &link );
      BluetoothLinkInterface* p_link = &link;
      QTimer::singleShot( c_theirFirstChunkMsecs, this, [ this, p_link ]()
      {
        if( m_waitingForTheirs.remove( p_link ) )
          startDialedLink( *p_link );
      } );
      return;
    }
  }

  // A link dialed to read a presence carries no connection: read, then hung up or kept for the mesh.
  if( !device_key.isEmpty() && m_readsByDevice.contains( device_key ) && !m_readLinks.key( device_key, nullptr ) )
  {
    m_readLinks.insert( &link, device_key );
    if( !link.readPresence() )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( device_key ) << "has no presence to read";
      m_readLinks.remove( &link );
      m_linkKeys.remove( &link );
      releaseCentralLink( &link );
      endRead( device_key, true );
      dialQueued();
    }
    publishLinks();
    return;
  }

  // A dial for the mesh carries no connection either: it asks for the mesh pair at once.
  if( !device_key.isEmpty() && m_meshDialsByDevice.contains( device_key ) )
  {
    const QByteArray key = m_meshDialsByDevice.value( device_key );
    endMeshDial( device_key, false );
    m_linkKeys.insert( &link, key );
    if( link.subscribeMesh() )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "link established for the mesh to" << qPrintable( device_key ) << "MTU:" << link.mtu();
      keepBare( link, true, true );
    }
    else
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( device_key ) << "has no mesh pair";
      m_beaconMap.setNoMesh( key );
      m_linkKeys.remove( &link );
      releaseCentralLink( &link );
    }
    publishLinks();
    dialQueued();
    return;
  }

  // **Deliberately no connection on an accepted link until its first
  // Message chunk**: the dialer speaks first, and a link dialed to read a
  // presence or kept for the mesh never speaks on the Message pair.
  if( !is_central )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "link accepted, MTU:" << link.mtu();
    keepBare( link, false, true );
    publishLinks();
    return;
  }

  startDialedLink( link );
}

bool BluetoothManager::holdsItsOwnLink( const QString& device_key ) const
{
  return carryingLinkFrom( device_key, nullptr ) || acceptedLinkFrom( device_key );
}

BluetoothLinkInterface* BluetoothManager::acceptedLinkFrom( const QString& device_key ) const
{
  if( device_key.isEmpty() )
    return nullptr;
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    if( !it->isCentral && it.key()->deviceKey() == device_key )
      return it.key();
  }
  return nullptr;
}

void BluetoothManager::rideDialUnder( BluetoothLinkInterface& link, BluetoothLinkInterface& carrier )
{
  const QString device_key = link.deviceKey();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial to" << qPrintable( device_key )
                       << "came up under the link that device talks on -- unused, until that link goes";
  // Its own end is the carrier's: a contact's text goes on that link, a mesh neighbour is linked already.
  endMeshDial( device_key, false );
  const ContactDial contact_dial = m_contactDials.take( device_key );
  m_dialsLeftWaiting.remove( device_key );
  rideLink( link, carrier );
  if( !contact_dial.owner.isNull() )
    static_cast<void>( startOnPersonsLink( contact_dial.owner, contact_dial.staticKey ) );
}

void BluetoothManager::startDialedLink( BluetoothLinkInterface& link )
{
  const QString device_key = link.deviceKey();
  // A contact's dialed for traffic, or a search's. **A search's dial to a contact it recognised by the presence is
  // IK too**, sealed to the pinned key: the contact answers it whether it searches or not, and a stranger's XX is
  // left for strangers.
  const ContactDial contact_dial = m_contactDials.take( device_key );
  const bool is_contact_dial = !contact_dial.owner.isNull();
  if( !is_contact_dial && !m_isSearching && m_searchEndedMsecs >= 0 && !isJustAfterSearch() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link to" << qPrintable( device_key ) << "came long after the search that dialed it -- closing it";
    releaseCentralLink( &link );
    publishLinks();
    return;
  }
  if( !is_contact_dial && readsOnSightLink( link, device_key ) )
  {
    publishLinks();
    return;
  }
  QByteArray peer_static_key = contact_dial.staticKey;
  if( !is_contact_dial && !device_key.isEmpty() )
  {
    const std::optional<BluetoothBeaconMap::Entry> seen = m_beaconMap.entry( m_beaconMap.keyAt( device_key ) );
    if( seen && seen->state == BluetoothBeaconMap::State::Recognised )
      peer_static_key = seen->ownerStaticKey;
  }
  BluetoothConnection* connection = createConnection( link, true, is_contact_dial, peer_static_key );
  if( is_contact_dial )
    m_contactDialConnections.insert( connection, contact_dial.owner );
  publishLinks();
  // The peripheral role answers the handshake lazily from inside its own
  // processHello() (see BluetoothConnectionSocket's class comment) --
  // only the side that dialed out needs to send the first HELLO.
  connection->startHandshake();
}

bool BluetoothManager::readsOnSightLink( BluetoothLinkInterface& link, const QString& device_key )
{
  const qint64 now_msecs = nowMsecs();
  const QByteArray key = m_beaconMap.keyAt( device_key );
  // Just after the search, the pause of a failed read does not count: the always-on air asks for the same device, and
  // its dial is refused for as long as this one is in flight.
  const std::optional<BluetoothBeaconMap::Entry> entry = m_beaconMap.entry( key );
  const bool is_wanted = m_isSearching ? m_beaconMap.wantsRead( key, now_msecs )
                                       : isJustAfterSearch() && entry && entry->state == BluetoothBeaconMap::State::Unread;
  if( !is_wanted || !link.readPresence() )
    return false; // read already, a read failed lately, or a build with no presence to read: met by what is known
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the search reads the presence of" << qPrintable( device_key ) << "on the link it dialed";
  m_beaconMap.startReading( key );
  m_readQueue.began( key, device_key, now_msecs, now_msecs + std::max( 1, m_meshConfig.bluetoothSearchReadMsecs ) );
  m_readsByDevice.insert( device_key, key );
  m_readLinks.insert( &link, device_key );
  m_onSightLinks.insert( &link );
  dialQueued(); // its deadline into the timer
  return true;
}

bool BluetoothManager::isJustAfterSearch() const
{
  return m_searchEndedMsecs >= 0 && nowMsecs() - m_searchEndedMsecs <= std::max( 1, m_meshConfig.bluetoothReadTimeoutMsecs );
}

bool BluetoothManager::ridesTheirTalk( BluetoothLinkInterface& link )
{
  if( !m_centralBackend.waitingDialTakesTheirLink() || !carryingLinkFrom( link.deviceKey(), &link ) )
    return false;
  releaseCentralLink( &link );
  return true;
}

void BluetoothManager::meetWithNoPresence( BluetoothLinkInterface& link )
{
  if( ridesTheirTalk( link ) )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the search read nothing from" << qPrintable( link.deviceKey() ) << "-- XX on the same link";
  startOnBareLink( link, true, QUuid(), QByteArray() );
}

BluetoothConnection* BluetoothManager::createConnection( BluetoothLinkInterface& link, bool is_central, bool is_for_traffic, const QByteArray& peer_static_key )
{
  // The link's own MTU, once known, sizes its writes; an exchange that ends later raises them (handleLinkMtuChanged()).
  BluetoothConnectionSocketConfig link_config = m_connectionConfig;
  link_config.maxChunkSize = messageChunkSize( link );
  link_config.stalledFrameMsecs = std::max( 0, m_meshConfig.bluetoothStalledFrameSecs ) * 1000;
  // **The handshake's gate**: a contact's dial is IK, sealed to its pinned key; an XX shows our static key to
  // whoever started it, so it is answered only while this side searches, or when the person let everyone find them.
  link_config.peerStaticKey = peer_static_key;
  link_config.answersStrangers = [ this ]() { return isSearching() || m_answersStrangers; };
  link_config.answersKey = [ this ]( const QByteArray& static_key, quint64 stamp )
  {
    if( !m_helloStamps.admit( static_key, stamp ) )
      return false;
    emit helloStampAdmitted( static_key, stamp );
    return true;
  };
  link_config.nextHelloStamp = [ this ]() { return m_helloStampCounter.next(); };
  auto* connection = new BluetoothConnection( m_securityManager, m_staticKey, link, m_localPrivateUuid, link_config, this );

  m_linkToConnection.insert( &link, connection );
  m_connectionIsCentral.insert( connection, is_central );
  m_connections.append( connection );
  if( !is_central )
  {
    // The device spoke first: a dial of ours to it that waited for this rides its link.
    const QList<BluetoothLinkInterface*> waiting = m_waitingForTheirs.values();
    for( BluetoothLinkInterface* dialed : waiting )
    {
      if( dialed->deviceKey() != link.deviceKey() )
        continue;
      m_waitingForTheirs.remove( dialed );
      rideDialUnder( *dialed, link );
    }
  }
  m_onSightLinks.remove( &link );
  // One that starts after the search that dialed it idles out as those the search left do.
  if( is_for_traffic || ( is_central && !m_isSearching ) )
    m_trafficLinks.insert( connection, nowMsecs() );
  if( is_for_traffic && !is_central )
    connection->setIdentityWithheld( true );

  connect( connection, &BluetoothConnection::identityAnnounced, this, [ this, connection ]( const QUuid& peer_uuid, const QByteArray& peer_static_key )
  {
    // A connection started on a claimed link proves the claim or nothing:
    // the pinned key decides, as for a link this side does not reveal itself on.
    // **And a contact dial**: it went to a beacon id a presence named, and a
    // presence recorded near the contact can be replayed near us -- a radio
    // answering under the contact's uuid with another key is refused, so
    // what waits for the contact never leaves on its link.
    // **A stranger's own XX is the one Core may welcome** (the choice Everyone): a claim and a contact dial never are.
    const bool is_ours = m_contactDialConnections.contains( connection );
    if( connection->isIdentityWithheld() || is_ours )
    {
      const BluetoothLinkStart started_by = is_ours ? BluetoothLinkStart::Us : connection->hasAnsweredXx() ? BluetoothLinkStart::Stranger : BluetoothLinkStart::Peer;
      emit recognitionRequested( peer_uuid, peer_static_key, connection, connection->peerRunId(), started_by );
    }
    else
      emit identityResolutionRequested( peer_uuid, peer_static_key, connection, connection->peerRunId() );
  } );
  connect( connection, &BluetoothConnection::newMessage, this, [ this, connection ]( VNumber user_id, const Message& message )
  {
    if( m_trafficLinks.contains( connection ) )
      m_trafficLinks.insert( connection, nowMsecs() );
    noteTraffic();
    emit newMessage( user_id, message, connection->peerStaticKey() );
  } );
  connect( connection, &BluetoothConnection::newUnsupportedMessageType, this, &BluetoothManager::newUnsupportedMessageType );
  // **Deliberately the link too after a lost chunk**, even one in the mesh:
  // the bytes still coming on it are the middle of a frame, and a bare link
  // would take them as a new connection's start. The mesh dials it again.
  connect( connection, &BluetoothConnectionSocket::abortRequest, this, [ this, connection ]()
  {
    removeConnection( connection, connection->hasLostFraming() ? LinkState::Open : LinkState::KeepInMesh );
  } );

  // A link, never a peer: Core applies the two-link rule (a user is only
  // "not responding" while every link to it has stopped answering).
  connect( connection, &BluetoothConnectionSocket::peerNotResponding, this, [ this, connection ]()
  {
    const quint64 link_id = m_linkIds.value( connection, 0 );
    if( link_id != 0 )
      emit linkNotResponding( connection->userId(), link_id );
  } );
  connect( connection, &BluetoothConnectionSocket::peerRespondingAgain, this, [ this, connection ]()
  {
    const quint64 link_id = m_linkIds.value( connection, 0 );
    if( link_id != 0 )
      emit linkRespondingAgain( connection->userId(), link_id );
  } );
  // A Bye closes the socket without abortRequest(): the connection is
  // useless from then on, so it goes the same way. The link goes too
  // unless it is in the mesh: a peer letting go of the link closes it.
  // A Bye of a dedup is the peer's tie-break: the link rides the other one.
  connect( connection, &BluetoothConnectionSocket::byeReceived, this, [ this, connection ]( LinkByeReason reason )
  {
    // What a side says as it closes on a hole in our chunks (BluetoothConnectionSocket::handleSequenceGap()).
    if( reason == LinkByeReason::AuthenticationFailed )
    {
      if( BluetoothLinkInterface* link = m_linkToConnection.key( connection, nullptr ) )
        link->notePeerMissedChunks();
    }
    // Not answered: a contact not searching, or a stranger. This search never dials it on sight again.
    if( reason == LinkByeReason::NotAnswered && m_isSearching )
    {
      if( const BluetoothLinkInterface* link = m_linkToConnection.key( connection, nullptr ); link && !link->deviceKey().isEmpty() )
        m_readFirst.insert( link->deviceKey() );
      // An accepted link may have no device key at all (Apple): who it is then is what it said.
      if( const QByteArray claimed = m_linkClaims.value( m_linkToConnection.key( connection, nullptr ) ).key; !claimed.isEmpty() )
        m_refusedClaims.insert( claimed );
    }
    // A stranger's refusal, with always-on off: its link holds the one place a contact may be waiting for.
    const bool leaves_the_place = reason == LinkByeReason::NotAnswered && m_isSearching && !m_isAlwaysOn && !m_connectionIsCentral.value( connection, true );
    const LinkState end = leaves_the_place ? LinkState::Open : LinkState::KeepInMesh;
    removeConnection( connection, reason == LinkByeReason::DuplicateLink ? LinkState::RidesSurvivor : end );
  } );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connection on a link, central role:" << is_central << "for traffic:" << is_for_traffic << "MTU:" << link.mtu()
                       << "Message chunks:" << link_config.maxChunkSize << "mesh writes:" << BluetoothDefaults::chunkSizeForMtu( link.mtu() );
  return connection;
}

int BluetoothManager::messageChunkSize( const BluetoothLinkInterface& link ) const
{
  return std::min( std::max( m_connectionConfig.maxChunkSize, BluetoothDefaults::chunkSizeForMtu( link.mtu() ) ), BluetoothDefaults::c_maxWrittenValueLength );
}

void BluetoothManager::keepBare( BluetoothLinkInterface& link, bool is_central, bool awaits_subscription )
{
  BareLink bare;
  bare.isCentral = is_central;
  bare.isForTraffic = !is_central && !m_isSearching;
  bare.serial = ++m_lastBareSerial;
  bare.hadConnection = !awaits_subscription; // kept by removeConnection()
  bare.holdsDials = !is_central && awaits_subscription; // a new accepted link: it holds the dials until claimed
  // **Its lifetime counts from when it came up**: each text's connection
  // would otherwise start it over, and hold the one incoming place for good.
  const qint64 now_msecs = nowMsecs();
  bare.acceptedMsecs = m_reportedLinks.value( &link, now_msecs );
  bare.lastFreshMsecs = now_msecs;
  m_bareLinks.insert( &link, bare );
  if( !awaits_subscription || m_meshLinkIds.contains( &link ) )
    return;

  BluetoothLinkInterface* p_link = &link;
  const quint64 serial = bare.serial;
  QTimer::singleShot( std::max( 1, m_meshConfig.bluetoothReadTimeoutMsecs ), this, [ this, p_link, serial ]() { onBareDeadline( p_link, serial ); } );
}

void BluetoothManager::onBareDeadline( BluetoothLinkInterface* link, quint64 serial )
{
  const auto bare = m_bareLinks.constFind( link );
  if( bare == m_bareLinks.cend() || bare->serial != serial || m_meshLinkIds.contains( link ) )
    return;
  if( m_pendingStarts.remove( link ) )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central of" << qPrintable( link->deviceKey() )
                         << "never subscribed to the Message pair -- the start is left to it";

  // Silent, and from a device this side dialed: the stack's view of that dial.
  if( !bare->isCentral )
  {
    if( BluetoothLinkInterface* carrier = dialedLinkTo( link->deviceKey(), link ) )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "an accepted link from" << qPrintable( link->deviceKey() )
                           << "said nothing, and this side holds a link it dialed there -- its own connection: kept until that link goes";
      rideLink( *link, *carrier );
      return;
    }
  }

  if( m_verdictReadLinks.contains( link ) )
  {
    // A read held for a verdict that never came: closed as a read is, never marked as a refused mesh link.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "no verdict came for the presence read on" << qPrintable( link->deviceKey() ) << "-- the link ends";
    releaseCentralLink( link );
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a link with no connection did not join the mesh in time -- closing it";
  // This side asked: the neighbour never confirmed, and is not asked again in its rotation.
  const QByteArray key = m_linkKeys.value( link );
  const bool is_central = bare->isCentral;
  if( is_central && !key.isEmpty() )
    m_beaconMap.setNoMesh( key );
  if( is_central )
    releaseCentralLink( link );
  else
    closeBare( link );
}

void BluetoothManager::closeBare( BluetoothLinkInterface* link )
{
  m_bareLinks.remove( link );
  m_pendingStarts.remove( link );
  m_messageSubscribed.remove( link );
  m_searchReadLinks.remove( link );
  m_onSightLinks.remove( link );
  m_verdictReadLinks.remove( link );
  m_meshFramings.remove( link );
  dropMeshLink( link );
  m_linkKeys.remove( link );
  m_linkClaims.remove( link );
  m_linkPersons.remove( link );
  link->close();
  publishLinks();
  reconsiderScan();
  dialQueued();
}

void BluetoothManager::closeExpiredMeshLinks()
{
  // An accepted mesh link: past its lifetime, or quiet of anything new past the idle bound, it goes and the device
  // advertises again -- the one peripheral link is never held by whoever connected first.
  const qint64 now_msecs = nowMsecs();
  const qint64 lifetime_msecs = qint64( std::max( 1, m_meshConfig.bluetoothAcceptedMeshLinkSecs ) ) * 1000;
  const qint64 idle_msecs = qint64( std::max( 1, m_meshConfig.bluetoothAcceptedMeshIdleSecs ) ) * 1000;
  QList<BluetoothLinkInterface*> aged;
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    if( it->isCentral || !m_meshLinkIds.contains( it.key() ) )
      continue;
    if( now_msecs - it->acceptedMsecs >= lifetime_msecs || now_msecs - it->lastFreshMsecs >= idle_msecs )
      aged.append( it.key() );
  }
  for( BluetoothLinkInterface* link : aged )
  {
    const BareLink bare = m_bareLinks.value( link );
    const bool lived = now_msecs - bare.acceptedMsecs >= lifetime_msecs;
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing the accepted mesh link from" << qPrintable( link->deviceKey() ) << "--"
                         << ( lived ? "its lifetime is over" : "nothing new on it" ) << ( now_msecs - ( lived ? bare.acceptedMsecs : bare.lastFreshMsecs ) ) / 1000 << "s";
    closeBare( link );
  }

  QList<BluetoothLinkInterface*> expired;
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    const QByteArray key = m_linkKeys.value( it.key() );
    if( it->isCentral && !key.isEmpty() && !m_beaconMap.entry( key ) )
      expired.append( it.key() );
  }
  for( BluetoothLinkInterface* link : expired )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing the mesh link to" << qPrintable( link->deviceKey() ) << "-- its beacon id is a rotation old";
    releaseCentralLink( link );
  }
}

void BluetoothManager::handleChunkReceived( BluetoothLinkInterface& link, const QByteArray& chunk )
{
  BluetoothConnection* connection = m_linkToConnection.value( &link, nullptr );
  if( connection )
  {
    connection->feedIncomingChunk( chunk );
    return;
  }

  // **Deliberately loud for a link never reported**: every backend reports a link before its first chunk (a
  // central's in the turn it writes its subscription), so a chunk there means a link reported late -- the
  // handshake's first chunks lost, the next one read as a gap. Said and counted, never dropped in silence. A link
  // reported and kept unused (a duplicate, a rider, a read) drops a late chunk as before.
  if( !m_reportedLinks.contains( &link ) )
  {
    ++m_chunksOnUnknownLinks;
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "a Message chunk came on a link to" << qPrintable( link.deviceKey() )
                           << "never reported established -- dropped";
    return;
  }
  // **Both search, and the other starts while this side still reads**: its start is the answer, the read is given
  // up. Dropped, its first chunks would leave a gap before the next ones, and the link would close.
  if( isSearchDial( &link ) && m_readLinks.contains( &link ) )
  {
    const QString device_key = m_readLinks.take( &link );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( device_key ) << "starts on the link this search is reading -- the read is given up";
    static_cast<void>( endRead( device_key, true ) );
    keepBare( link, true, true );
    dialQueued();
  }
  const auto bare = m_bareLinks.constFind( &link );
  if( bare == m_bareLinks.cend() )
    return;

  // **The last writes of a connection that ended here are no start**: both
  // ends fall silent at the same time, and the other's Bye, or its Ping,
  // comes after this side's is gone. Read as a new connection's first it
  // would be a gap, and the link would close under the mesh and under whoever
  // writes next. A start's first chunk is always number 0.
  if( bare->hadConnection && BluetoothConnectionSocket::isLateChunk( chunk ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a late chunk of the connection that ended on the link to" << qPrintable( link.deviceKey() ) << "-- dropped";
    return;
  }

  // A link this side dialed and keeps for the mesh: the peripheral starts
  // a connection on it, and this side answers as an acceptor would --
  // holding back who it is until it has recognised the peer.
  if( bare->isCentral )
  {
    // **A search's own link is no traffic link**: kept while the search runs, however quiet.
    const bool is_for_traffic = !m_isSearching || m_meshLinkIds.contains( &link );
    m_searchReadLinks.remove( &link );
    m_bareLinks.erase( bare );
    connection = createConnection( link, true, is_for_traffic );
    connection->setIdentityWithheld( true );
    publishLinks();
    connection->feedIncomingChunk( chunk );
    return;
  }

  // A link that was in the mesh before it spoke is no search's. The central
  // starts: a start of ours waiting for its subscription is not needed.
  // **Unless this search was about to meet it**, giving it a moment to say who it is: the central spoke first, perhaps
  // searching too, and a connection for traffic would refuse the very stranger both sides look for.
  const PendingStart waiting = m_pendingStarts.take( &link );
  const bool is_met_by_search = m_isSearching && waiting.isTimed && waiting.contact.isNull();
  const bool is_for_traffic = !is_met_by_search && ( bare->isForTraffic || m_meshLinkIds.contains( &link ) );
  m_bareLinks.erase( bare );
  connection = createConnection( link, false, is_for_traffic );
  publishLinks();
  connection->feedIncomingChunk( chunk );
}

void BluetoothManager::handleLinkClosed( BluetoothLinkInterface& link )
{
  m_reportedLinks.remove( &link );
  m_pendingStarts.remove( &link );
  m_messageSubscribed.remove( &link );
  m_searchReadLinks.remove( &link );
  m_onSightLinks.remove( &link );
  m_verdictReadLinks.remove( &link );
  closeRidersOf( &link );
  // A turn later: the tables this link leaves say then who still carries what.
  QTimer::singleShot( 0, this, &BluetoothManager::endDialsLeftWaiting );
  if( m_riders.remove( &link ) || m_waitingForTheirs.remove( &link ) )
    return; // unused: nothing else knew of it
  m_writesLost.remove( &link );
  m_meshFramings.remove( &link );
  dropMeshLink( &link );
  m_linkClaims.remove( &link );
  m_linkPersons.remove( &link );
  const QByteArray link_key = m_linkKeys.take( &link );
  const QString read_device_key = m_readLinks.take( &link );
  if( !read_device_key.isEmpty() )
  {
    // Gone before its value came.
    endRead( read_device_key, true );
    dialQueued();
    publishLinks();
    return;
  }

  if( m_bareLinks.remove( &link ) )
  {
    // A mesh link this side dialed is not dialed again before the pause:
    // an acceptor at its cap closes it at once.
    if( !link_key.isEmpty() )
      m_beaconMap.meshLinkFailed( link_key, nowMsecs() );
    publishLinks();
    reconsiderScan();
    dialQueued();
    return;
  }

  BluetoothConnection* connection = m_linkToConnection.value( &link, nullptr );
  if( connection )
    removeConnection( connection, LinkState::AlreadyClosed );
  publishLinks();
}

void BluetoothManager::removeConnection( BluetoothConnection* connection, LinkState link_state )
{
  if( !m_connections.contains( connection ) )
    return; // already removed -- e.g. sendBye() was called on a dedup loser twice

  // Whether it was a live link to the peer comes from the announcement, not
  // from isReadyForUse(): a Bye, sent or received, has already reset the
  // handshake by the time the connection is removed.
  const VNumber user_id = connection->userId();
  const quint64 link_id = m_linkIds.take( connection );
  const bool is_central = m_connectionIsCentral.take( connection );
  // A claim never proved fails, unless the link itself went: then the claim goes with it.
  const QUuid dialed_contact = m_contactDialConnections.take( connection );
  BluetoothLinkInterface* claimed_link = m_claimConnections.take( connection );
  if( claimed_link && link_state != LinkState::AlreadyClosed )
    failClaim( claimed_link );

  m_connections.removeOne( connection );
  m_trafficLinks.remove( connection );
  m_unansweredStarts.remove( connection );
  BluetoothLinkInterface* link = m_linkToConnection.key( connection, nullptr );
  if( mp_meshStats )
    mp_meshStats->countMessageChunks( connection->chunksWritten(), connection->chunksReceived() );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the connection to user id" << user_id << "ends:" << connection->chunksWritten() << "chunks written,"
                       << connection->chunksReceived() << "received," << m_writesLost.value( link, 0 ) << "writes lost";
  BluetoothLinkInterface* carrier = link && link_state == LinkState::RidesSurvivor ? survivorLinkOf( connection ) : nullptr;
  m_linkToConnection.remove( link );
  if( link_state == LinkState::RidesSurvivor && !carrier )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the duplicate link to user id" << user_id << "has no other link of the peer's to ride -- closing it";
  const bool keeps_link = link_state == LinkState::KeepInMesh && staysInMesh( link );
  // A start of ours refused: not tried again on this link at every hearing.
  if( !keeps_link || ( link_id == 0 && !dialed_contact.isNull() ) )
    m_linkPersons.remove( link );
  if( keeps_link )
  {
    // In the mesh it stays, bare: its router id, its subscription, its framing.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link to user id" << user_id << "stays in the mesh with no connection";
    keepBare( *link, is_central, false );
  }
  else
  {
    m_meshFramings.remove( link );
    dropMeshLink( link );
    m_linkKeys.remove( link );
  }
  if( carrier )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the duplicate link to user id" << user_id << "stays open, unused, until the link that survived goes";
    rideLink( *link, *carrier );
  }
  publishLinks();

  connection->deleteLater();

  // Unmapped first, so the backend's later onLinkClosed() finds nothing to remove.
  if( link && !keeps_link && !carrier && link_state != LinkState::AlreadyClosed )
  {
    if( is_central )
      releaseCentralLink( link );
    else
      link->close();
  }

  if( link_id != 0 )
    emit linkDown( user_id, link_id );

  // A dual-role duplicate removed while its survivor stays is not the peer
  // going away: only the last ready link to it is.
  const bool another_link_remains = std::ranges::any_of( m_connections, [ user_id ]( const BluetoothConnection* other )
  {
    return other->isReadyForUse() && other->userId() == user_id;
  } );
  // One link fewer: the scan may listen more, a read may dial.
  reconsiderScan();
  dialQueued();

  if( link_id != 0 && !another_link_remains )
    emit peerDisconnected( user_id );

  // **A dial refused in its handshake failed as one never answered did**: what waits for the contact is given its
  // other way. Never for the loser of two links, whose survivor carries it.
  if( link_id == 0 && !dialed_contact.isNull() && link_state != LinkState::RidesSurvivor )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial for traffic to" << qPrintable( dialed_contact.toString( QUuid::WithoutBraces ) ) << "was refused";
    emit contactDialFailed( dialed_contact );
  }

  // Last, after they are gone offline: their link still stands, and either end may start on it.
  if( keeps_link && !another_link_remains )
    reportLinkPerson( link );
}

BluetoothLinkInterface* BluetoothManager::survivorLinkOf( BluetoothConnection* connection ) const
{
  const BluetoothLinkInterface* own_link = m_linkToConnection.key( connection, nullptr );
  const QString device_key = own_link ? own_link->deviceKey() : QString();
  for( auto it = m_linkToConnection.cbegin(); it != m_linkToConnection.cend(); ++it )
  {
    const BluetoothConnection* other = it.value();
    if( other == connection )
      continue;
    if( ( !connection->peerUuid().isNull() && other->peerUuid() == connection->peerUuid() ) || ( !device_key.isEmpty() && it.key()->deviceKey() == device_key ) )
      return it.key();
  }
  return nullptr;
}

BluetoothLinkInterface* BluetoothManager::dialedLinkTo( const QString& device_key, const BluetoothLinkInterface* except ) const
{
  if( device_key.isEmpty() )
    return nullptr;
  for( auto it = m_linkToConnection.cbegin(); it != m_linkToConnection.cend(); ++it )
  {
    if( it.key() != except && m_connectionIsCentral.value( it.value(), false ) && it.key()->deviceKey() == device_key )
      return it.key();
  }
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    if( it.key() != except && it->isCentral && it.key()->deviceKey() == device_key )
      return it.key();
  }
  BluetoothLinkInterface* read_link = m_readLinks.key( device_key, nullptr );
  return read_link != except ? read_link : nullptr;
}

BluetoothLinkInterface* BluetoothManager::carryingLinkFrom( const QString& device_key, const BluetoothLinkInterface* except ) const
{
  if( device_key.isEmpty() )
    return nullptr;
  for( auto it = m_linkToConnection.cbegin(); it != m_linkToConnection.cend(); ++it )
  {
    if( it.key() != except && !m_connectionIsCentral.value( it.value(), true ) && it.key()->deviceKey() == device_key )
      return it.key();
  }
  for( auto it = m_bareLinks.cbegin(); it != m_bareLinks.cend(); ++it )
  {
    if( it.key() != except && !it->isCentral && m_meshLinkIds.contains( it.key() ) && it.key()->deviceKey() == device_key )
      return it.key();
  }
  return nullptr;
}

void BluetoothManager::releaseCentralLink( BluetoothLinkInterface* link )
{
  m_verdictReadLinks.remove( link );
  m_readLinks.remove( link );
  BluetoothLinkInterface* carrier = m_meshConfig.bluetoothRidesSharedLinks > 0 && m_centralBackend.closingEndsSharedConnection()
                                     ? carryingLinkFrom( link->deviceKey(), link ) : nullptr;
  if( carrier )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link to" << qPrintable( link->deviceKey() )
                         << "rides the link that device holds to this side, never closed under it";
    rideLink( *link, *carrier );
    return;
  }
  if( m_bareLinks.contains( link ) )
  {
    closeBare( link );
    return;
  }
  m_linkKeys.remove( link );
  m_linkPersons.remove( link );
  link->close();
}

void BluetoothManager::rideLink( BluetoothLinkInterface& link, BluetoothLinkInterface& carrier )
{
  // Out of every table: no deadline, no expiry, no connection, no mesh.
  m_bareLinks.remove( &link );
  m_onSightLinks.remove( &link );
  m_searchReadLinks.remove( &link );
  m_meshFramings.remove( &link );
  dropMeshLink( &link );
  m_linkKeys.remove( &link );
  m_linkClaims.remove( &link );
  m_linkPersons.remove( &link );
  m_riders.insert( &link, &carrier );
  publishLinks();
  dialQueued(); // an accepted link held them
}

void BluetoothManager::closeRidersOf( BluetoothLinkInterface* carrier )
{
  const QList<BluetoothLinkInterface*> riders = m_riders.keys( carrier );
  for( BluetoothLinkInterface* rider : riders )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing a link kept open only for the one that went";
    m_riders.remove( rider );
    rider->close();
  }
}

void BluetoothManager::announceLink( BluetoothConnection* connection )
{
  quint64 link_id = 0;
  while( link_id == 0 )
    link_id = QRandomGenerator::global()->generate64();
  m_linkIds.insert( connection, link_id );

  PeerLink link;
  link.linkId = link_id;
  link.linkClass = PeerLink::Class::Bluetooth;
  link.interfaceName = QStringLiteral( "bluetooth" );
  link.staticKey = connection->peerStaticKey();
  emit linkUp( connection->userId(), link );

  // This side's dial asks for the mesh pair once the link is ready, so the
  // acceptor's subscription always finds the connection made.
  BluetoothLinkInterface* gatt_link = m_linkToConnection.key( connection, nullptr );
  if( gatt_link && m_connectionIsCentral.value( connection, false ) && !m_meshSubscribed.contains( gatt_link ) )
    static_cast<void>( gatt_link->subscribeMesh() );
  joinMesh( gatt_link );
}

void BluetoothManager::closeLink( VNumber user_id, quint64 link_id )
{
  for( auto it = m_linkIds.cbegin(); it != m_linkIds.cend(); ++it )
  {
    if( it.value() != link_id || it.key()->userId() != user_id )
      continue;

    BluetoothConnection* connection = it.key();
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing Bluetooth link" << link_id << "to user id" << user_id;
    connection->sendBye( LinkByeReason::LinkClosed );
    removeConnection( connection );
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "asked to close Bluetooth link" << link_id << "to user id" << user_id << "-- no such link";
}

void BluetoothManager::closePeerLinks( VNumber user_id, LinkByeReason reason, const QByteArray& only_key )
{
  const QList<BluetoothConnection*> connections = m_connections;
  for( BluetoothConnection* connection : connections )
  {
    if( connection->userId() != user_id || !m_linkIds.contains( connection ) || ( !only_key.isEmpty() && connection->peerStaticKey() != only_key ) )
      continue;

    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "closing Bluetooth link" << m_linkIds.value( connection ) << "to user id" << user_id
                          << "with a Bye --" << linkByeReasonName( reason );
    connection->sendBye( reason );
    removeConnection( connection );
  }
}

void BluetoothManager::closeAllLinks()
{
  endAllLinks( true );
}

void BluetoothManager::endAllLinks( bool says_bye )
{
  // An adapter off is named again at every scan window: once nothing is left, nothing is said.
  if( m_connections.isEmpty() && m_bareLinks.isEmpty() && m_readLinks.isEmpty() && m_readsByDevice.isEmpty() && m_meshDialsByDevice.isEmpty()
      && m_dialsLeftWaiting.isEmpty() && m_waitingForTheirs.isEmpty() )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << ( says_bye ? "closing every link --" : "dropping every link, with nothing written on it --" )
                       << m_connections.size() << "connection(s)," << m_bareLinks.size() << "kept for the mesh alone," << m_readLinks.size() << "read(s)";
  abandonDials();
  // The dials left waiting go too: the links they wait under are about to.
  const QSet<QString> left_waiting = std::exchange( m_dialsLeftWaiting, {} );
  for( const QString& device_key : left_waiting )
    m_centralBackend.cancelDial( device_key );
  const QList<BluetoothConnection*> connections = m_connections;
  for( BluetoothConnection* connection : connections )
  {
    if( says_bye && m_linkIds.contains( connection ) )
      connection->sendBye( LinkByeReason::LinkClosed );
    removeConnection( connection );
  }
  const QList<BluetoothLinkInterface*> bare_links = m_bareLinks.keys();
  for( BluetoothLinkInterface* link : bare_links )
    closeBare( link );
  const QList<BluetoothLinkInterface*> unused = m_riders.keys() + m_waitingForTheirs.values();
  m_riders.clear();
  m_waitingForTheirs.clear();
  for( BluetoothLinkInterface* link : unused )
    link->close();
}

void BluetoothManager::resolveIdentity( BluetoothConnection* connection, VNumber user_id )
{
  if( !m_connections.contains( connection ) )
    return; // gone by the time the answer came back

  // **The presence was only a hint**: the handshake proves the claimed contact, or the claim fails.
  if( BluetoothLinkInterface* claimed_link = m_claimConnections.value( connection, nullptr ) )
  {
    if( user_id == ID_INVALID || connection->peerUuid() != m_linkClaims.value( claimed_link ).owner )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the link's presence claimed a contact the handshake did not prove";
      m_claimConnections.remove( connection );
      failClaim( claimed_link );
      user_id = ID_INVALID;
    }
    else
    {
      m_claimConnections.remove( connection );
    }
  }

  if( user_id == ID_INVALID )
  {
    if( connection->isIdentityWithheld() )
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a Bluetooth peer this device does not reveal itself to dialed it -- closing the connection";
    // A link in the mesh stays for the mesh: the dialer is told with a Bye.
    if( staysInMesh( m_linkToConnection.key( connection, nullptr ) ) )
      connection->sendBye( LinkByeReason::LinkClosed );
    removeConnection( connection, LinkState::KeepInMesh );
    return;
  }

  // Recognised: the dialer gets the Identity held back for it.
  connection->discloseIdentity();
  connection->setReadyForUse( user_id );
  if( BluetoothLinkInterface* link = m_linkToConnection.key( connection, nullptr ) )
    m_linkPersons.insert( link, LinkPerson{ connection->peerUuid(), connection->peerStaticKey() } );

  // **A link proving another key is never a duplicate**: two links of one
  // user id that proved different static keys are two installations (a
  // reinstall, or an impostor presenting the uuid), never the dual-role
  // pair below. Neither evicts the other -- the uuid tie-break would
  // otherwise let an impostor's link replace the real peer's -- and Core
  // ranks the one proving another key than the pin below the other
  // (PeerLink::isDisputed), as for network links.
  BluetoothConnection* duplicate = nullptr;
  bool user_already_connected = false;
  for( BluetoothConnection* other : std::as_const( m_connections ) )
  {
    if( other == connection || !other->isReadyForUse() || other->userId() != user_id )
      continue;

    user_already_connected = true;
    if( other->peerStaticKey() == connection->peerStaticKey() )
    {
      duplicate = other;
      break;
    }
  }

  if( duplicate )
  {
    // Exactly two candidates ever exist for one peer pair -- one where
    // this installation is central, one where it is peripheral. See class
    // comment for the tie-break rule.
    const bool local_is_expected_central = m_localPrivateUuid < connection->peerUuid();
    const bool connection_is_central = m_connectionIsCentral.value( connection, false );

    BluetoothConnection* survivor = ( connection_is_central == local_is_expected_central ) ? connection : duplicate;
    BluetoothConnection* loser = ( survivor == connection ) ? duplicate : connection;

    // The survivor is announced before the loser goes, so Core's link table
    // never empties in between. sendBye() itself never emits abortRequest()
    // (only handleFrame()'s own error paths do) -- remove the loser
    // explicitly rather than waiting for a signal that will not come.
    if( survivor == connection )
      announceLink( connection );
    connection->deliverHeldMessages(); // after a link of this peer is announced: an answer to them has its road
    loser->sendBye( LinkByeReason::DuplicateLink );
    removeConnection( loser, LinkState::RidesSurvivor );

    // The peer was already reported via whichever of the two connections
    // resolved first (the no-duplicate branch below, on that earlier
    // call) -- a dedup resolution only ever changes which C++ object
    // represents that same, already-announced peer, regardless of
    // whether connection or duplicate turned out to be the survivor. It
    // must never re-emit peerConnected() a second time for the same userId.
    return;
  }

  announceLink( connection );
  if( !user_already_connected )
    emit peerConnected( user_id );
  // **Last, after linkUp and peerConnected**: Core answers a held
  // PreferencesExchange through the link it knows; before linkUp it had
  // none, and the answer went to no link at all.
  connection->deliverHeldMessages();
}
