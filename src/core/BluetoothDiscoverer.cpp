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

#include "BluetoothDiscoverer.h"
#include "BluetoothBeaconId.h"
#include "BluetoothDefaults.h"
#include "BluetoothGattService.h"
#include "BluetoothGattWriteQueue.h"
#include "BluetoothGattWriter.h"
#include "BluetoothLinkInterface.h"
#include "BluetoothLinkObserverInterface.h"
#include "Log.h"
#include "MeshStats.h"

#include <QBluetoothUuid>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyDescriptor>
#include <QTimer>

#include <algorithm>
#include <limits>
#include <utility>

namespace
{

// A dial needs the device as the scan saw it. Strangers walking by must
// not grow what is kept: past this many, the least recently heard go --
// a device not heard for that long is no longer worth a dial.
constexpr int c_heardDevicesKept = 1000;

/** A controller let go of while not unconnected: how long its disconnect is waited for before it is deleted all the same. */
constexpr int c_retireTimeoutMs = 5000;

} // anonymous namespace

/**
 * @class BluetoothDiscoverer::Link
 * @brief One discovered peer's BluetoothLinkInterface: writing a chunk means writing it into the peer's local write characteristic.
 *
 * The mesh pair and the presence are there when the peer's service has
 * them (a build before them has not): invalid characteristics refuse.
 * **Deliberately refusing once closed, or on a controller no longer
 * connected**: the link object outlives both until disconnected() comes,
 * which after a lost adapter may be never, and a write then reaches a
 * peripheral the platform has already let go.
 */
class BluetoothDiscoverer::Link : public BluetoothLinkInterface
{
public:
  Link( const QString& device_key, QLowEnergyController& controller, QLowEnergyService& service, BluetoothGattWriteQueue& write_queue,
        const QLowEnergyCharacteristic& write_characteristic,
        const QLowEnergyCharacteristic& mesh_write_characteristic, const QLowEnergyDescriptor& mesh_notify_configuration,
        const QLowEnergyCharacteristic& presence_characteristic )
    : m_deviceKey( device_key )
    , m_logName( QStringLiteral( "BluetoothDiscoverer link to %1" ).arg( device_key ) )
    , m_controller( controller )
    , m_service( service )
    , m_writeQueue( write_queue )
    , m_writeCharacteristic( write_characteristic )
    , m_meshWriteCharacteristic( mesh_write_characteristic )
    , m_meshNotifyConfiguration( mesh_notify_configuration )
    , m_presenceCharacteristic( presence_characteristic )
  {
  }

  bool writeChunk( const QByteArray& chunk ) override
  {
    if( !isUsable() || !m_writeCharacteristic.isValid() )
      return false;

    return BluetoothGattWriter::writeCharacteristic( m_writeQueue, m_writeCharacteristic.uuid(), chunk, m_logName );
  }

  /** Disconnects from the peripheral after the close delay; the controller's disconnected() then reports and tears the link down. The timer dies with the controller if the peer drops first. */
  void close() override
  {
    m_isClosing = true;
    QLowEnergyController* controller = &m_controller;
    QTimer::singleShot( BluetoothDefaults::c_linkCloseDelayMs, controller, [ controller ]() { controller->disconnectFromDevice(); } );
  }

  /**
   * Qt's MTU when it gives one -- the last its mtuChanged() reported, else asked -- and else the platform's own, once
   * asked (BluetoothDiscoverer::setMtuSource()).
   *
   * **Deliberately the reported value first**: on macOS and iOS the controller's mtu() runs a synchronous block on
   * Qt's Bluetooth queue and may emit mtuChanged() from inside it; a handler asking mtu() again there blocks on the
   * queue it already holds, which the system ends by killing the process.
   */
  [[nodiscard]] int mtu() const override
  {
    if( m_reportedMtu > 0 )
      return m_reportedMtu;
    const int controller_mtu = m_controller.mtu();
    if( controller_mtu > 0 )
      return controller_mtu;
    return m_platformMtu;
  }

  /** The MTU the controller's mtuChanged() carried: what mtu() answers from now on, never asking the controller again. */
  void setReportedMtu( int att_mtu ) noexcept { m_reportedMtu = att_mtu; }

  /** The MTU the platform names for this link when Qt does not. */
  void setPlatformMtu( int att_mtu ) noexcept { m_platformMtu = att_mtu; }

  bool writeMeshChunk( const QByteArray& chunk ) override
  {
    if( !isUsable() || !m_meshWriteCharacteristic.isValid() )
      return false;

    return BluetoothGattWriter::writeCharacteristic( m_writeQueue, m_meshWriteCharacteristic.uuid(), chunk, m_logName );
  }

  /** Writes the mesh notify characteristic's Client Characteristic Configuration; the service's descriptorWritten() confirms it. */
  bool subscribeMesh() override
  {
    if( !isUsable() || !m_meshWriteCharacteristic.isValid() || !m_meshNotifyConfiguration.isValid() )
      return false;

    BluetoothGattWriter::writeDescriptor( m_service, m_meshNotifyConfiguration, QByteArray::fromHex( "0100" ), m_logName );
    return true;
  }

  bool readPresence() override
  {
    if( !isUsable() || !m_presenceCharacteristic.isValid() )
      return false;

    m_service.readCharacteristic( m_presenceCharacteristic );
    return true;
  }

  [[nodiscard]] QString deviceKey() const override { return m_deviceKey; }

private:
  /** Whether anything may still be written or asked on the link: not closed by this side, its controller still connected. */
  [[nodiscard]] bool isUsable() const
  {
    const QLowEnergyController::ControllerState state = m_controller.state();
    return !m_isClosing && state != QLowEnergyController::UnconnectedState && state != QLowEnergyController::ClosingState;
  }

  QString m_deviceKey;
  QString m_logName; /**< Who writes, for BluetoothGattWriter's log: made once, not at every chunk. */
  QLowEnergyController& m_controller;
  QLowEnergyService& m_service;
  BluetoothGattWriteQueue& m_writeQueue;
  QLowEnergyCharacteristic m_writeCharacteristic;
  QLowEnergyCharacteristic m_meshWriteCharacteristic;
  QLowEnergyDescriptor m_meshNotifyConfiguration;
  QLowEnergyCharacteristic m_presenceCharacteristic;
  int m_reportedMtu = -1;
  int m_platformMtu = -1;
  bool m_isClosing = false;
};

/** One discovered-and-dialed peer, from first connection attempt through an established link. */
struct BluetoothDiscoverer::PeerConnection
{
  QBluetoothDeviceInfo device; // as the scan saw it: what a later sighting is compared with
  QLowEnergyController* controller = nullptr;
  bool isReportedFailed = false; // failed for the observer, held for its device's own link: discoveryFinished
  QLowEnergyService* service = nullptr; // owned by controller
  BluetoothGattWriteQueue* writeQueue = nullptr; // owned by service, through its BluetoothGattService
  BluetoothDiscoverer::Link* link = nullptr; // only once the GATT service is fully discovered and notifications are enabled
};

BluetoothDiscoverer::BluetoothDiscoverer( QObject* parent )
  : QObject( parent )
  , mp_scanWatchdogTimer( new QTimer( this ) )
{
  setObjectName( "BluetoothDiscoverer" );
  m_clock.start();
  mp_scanWatchdogTimer->setSingleShot( true );
  connect( mp_scanWatchdogTimer, &QTimer::timeout, this, &BluetoothDiscoverer::onScanWatchdogTimeout );
  m_scanWatchdog.setSilenceLimitMsecs( qint64( m_meshConfig.bluetoothScanSilenceSecs ) * 1000 );
}

BluetoothDiscoverer::~BluetoothDiscoverer()
{
  for( PeerConnection* peer : std::as_const( m_connections ) )
    teardown( peer );
  m_connections.clear();
}

void BluetoothDiscoverer::setMtuSource( std::unique_ptr<BluetoothMtuSourceInterface> mtu_source )
{
  mp_mtuSource = std::move( mtu_source );
}

void BluetoothDiscoverer::setObserver( BluetoothLinkObserverInterface* observer )
{
  m_observer = observer;
}

bool BluetoothDiscoverer::startScanning()
{
  // **Deliberately made at the first scan, not in the constructor**: this
  // object is built on one thread and moved to the one it works on, and on
  // Android the agent's private part is a QObject of its own, outside the
  // parent chain, which the move leaves behind -- what start() creates
  // under it is then left without a parent. Made here, on the working
  // thread, the whole agent lives where it is used.
  if( !mp_discoveryAgent )
  {
    mp_discoveryAgent = new QBluetoothDeviceDiscoveryAgent( this );
    // Until stopScanning(): the caller's window decides, and a scan without
    // an end reports every advertisement heard, which renews a contact near.
    mp_discoveryAgent->setLowEnergyDiscoveryTimeout( 0 );
    connect( mp_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this, &BluetoothDiscoverer::onDeviceDiscovered );
    connect( mp_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceUpdated, this, &BluetoothDiscoverer::onDeviceUpdated );
    connect( mp_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::errorOccurred, this, &BluetoothDiscoverer::onDiscoveryErrorOccurred );
  }
  m_scanWatchdog.listeningStarted( m_clock.elapsed() );
  armScanWatchdog();
  if( mp_discoveryAgent->isActive() )
    return true; // listening already: a scan without an end has no next pass to make
  m_otherDevices.clear();
  m_beebeepDevices.clear();
  mp_discoveryAgent->start( QBluetoothDeviceDiscoveryAgent::LowEnergyMethod );
  return true;
}

void BluetoothDiscoverer::resetScanner()
{
  if( !mp_discoveryAgent )
    return;
  // **Deliberately a new agent at the next scan**: on Android, with the
  // adapter off, the scan ends without a word and Qt's agent still calls
  // itself active, so startScanning() would take it as listening for good.
  m_scanWatchdog.listeningStopped( m_clock.elapsed() );
  armScanWatchdog();
  QBluetoothDeviceDiscoveryAgent* agent = std::exchange( mp_discoveryAgent, nullptr );
  agent->disconnect( this );
  agent->deleteLater();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the scanner is dropped -- the next scan makes a new one";
}

void BluetoothDiscoverer::stopScanning()
{
  m_scanWatchdog.listeningStopped( m_clock.elapsed() );
  armScanWatchdog();
  if( !mp_discoveryAgent || !mp_discoveryAgent->isActive() )
    return;
  mp_discoveryAgent->stop();
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "scan stopped --" << m_beebeepDevices.size() << "BeeBEEP device(s) and"
                       << m_otherDevices.size() << "other device(s) heard";
}

void BluetoothDiscoverer::setDialsOnSight( bool dials_on_sight )
{
  if( dials_on_sight && !m_dialsOnSight )
    m_linkedSeenThisSearch.clear(); // a new search says each linked device once again
  m_dialsOnSight = dials_on_sight;
}

void BluetoothDiscoverer::setMeshConfig( const MeshConfig& config )
{
  m_meshConfig = config;
  m_scanWatchdog.setSilenceLimitMsecs( qint64( config.bluetoothScanSilenceSecs ) * 1000 );
  armScanWatchdog();
  for( PeerConnection* peer : std::as_const( m_connections ) )
  {
    if( peer->writeQueue )
      peer->writeQueue->setConfig( config );
  }
}

bool BluetoothDiscoverer::dial( const QString& device_key )
{
  const auto heard = m_heardDevices.constFind( device_key );
  if( heard == m_heardDevices.cend() )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( device_key ) << "-- not heard";
    return false;
  }
  if( connectionTo( device_key ) )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "not dialing" << qPrintable( device_key ) << "-- a link to it is still open";
    return false;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dialing BeeBEEP device" << qPrintable( device_key ) << "on demand";
  dialDevice( heard.value(), false );
  return true;
}

void BluetoothDiscoverer::cancelDial( const QString& device_key )
{
  PeerConnection* peer = connectionTo( device_key );
  if( !peer || peer->link )
    return;
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "giving up the dial to" << qPrintable( device_key );
  m_connections.removeOne( peer );
  detach( peer );
  retireController( peer->controller ); // the service with it
  delete peer;
}

bool BluetoothDiscoverer::closingEndsSharedConnection() const noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_LINUX )
  return true;
#else
  return false;
#endif
}

bool BluetoothDiscoverer::waitingDialTakesTheirLink() const noexcept
{
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  return true;
#else
  return false;
#endif
}

BluetoothDiscoverer::PeerConnection* BluetoothDiscoverer::connectionTo( const QString& device_key ) const
{
  for( PeerConnection* peer : m_connections )
  {
    if( deviceKey( peer->device ) == device_key )
      return peer;
  }
  return nullptr;
}

QString BluetoothDiscoverer::deviceKey( const QBluetoothDeviceInfo& info )
{
  // iOS and macOS never give an address, only an identifier of their own.
  return info.address().isNull() ? info.deviceUuid().toString( QUuid::WithoutBraces ) : info.address().toString();
}

QThread* BluetoothDiscoverer::scanThread() const
{
  return mp_discoveryAgent ? mp_discoveryAgent->thread() : nullptr;
}

QStringList BluetoothDiscoverer::dialedDevices() const
{
  QStringList devices;
  for( const PeerConnection* peer : std::as_const( m_connections ) )
    devices.append( deviceKey( peer->device ) );
  return devices;
}

void BluetoothDiscoverer::onDeviceDiscovered( const QBluetoothDeviceInfo& info )
{
  m_lastLoggedDiscoveryError = QBluetoothDeviceDiscoveryAgent::NoError;
  m_scanWatchdog.heard( m_clock.elapsed() );
  considerSighting( info );
}

void BluetoothDiscoverer::onDeviceUpdated( const QBluetoothDeviceInfo& info, QBluetoothDeviceInfo::Fields updated_fields )
{
  m_scanWatchdog.heard( m_clock.elapsed() );
  // A device the system remembered, first reported without a signal, is
  // heard now: its RSSI arrives as an update.
  if( updated_fields.testFlag( QBluetoothDeviceInfo::Field::RSSI ) )
    considerSighting( info );
}

void BluetoothDiscoverer::considerSighting( const QBluetoothDeviceInfo& info )
{
  const QString device_key = deviceKey( info );
  if( !info.serviceUuids().contains( BluetoothDefaults::c_serviceUuid ) )
  {
    if( info.rssi() != 0 )
      m_otherDevices.insert( device_key );
    return;
  }

  // **Deliberately not dialed without a signal**: at a scan's start BlueZ
  // reports every device it remembers, with an RSSI of 0 -- an Android
  // phone's address of an earlier search among them, gone since (a new
  // random address comes with each advertisement), and a dial to it waits
  // half a minute for nothing. Heard now, the same device comes back with
  // its RSSI as an update.
  if( info.rssi() == 0 )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "BeeBEEP device" << qPrintable( device_key )
                         << "is only remembered by the system, not heard now -- not dialed";
    return;
  }
  m_beebeepDevices.insert( device_key );
  if( m_heardDevices.contains( device_key ) )
    m_heardOrder.removeOne( device_key );
  else if( m_heardDevices.size() >= c_heardDevicesKept )
    m_heardDevices.remove( m_heardOrder.takeFirst() );
  m_heardDevices.insert( device_key, info );
  m_heardOrder.append( device_key );

  if( m_observer )
    m_observer->onBeaconHeard( device_key, BluetoothBeaconId::fromServiceUuids( info.serviceUuids() ), info.rssi() );

  // Dialed already: every update of its signal comes here.
  if( !m_dialsOnSight )
    return;
  if( connectionTo( device_key ) )
  {
    if( !m_linkedSeenThisSearch.contains( device_key ) )
    {
      m_linkedSeenThisSearch.insert( device_key );
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "BeeBEEP device" << qPrintable( device_key ) << "is linked already -- not dialed again";
    }
    return;
  }

  if( m_observer && !m_observer->dialsOnSight( device_key, BluetoothBeaconId::fromServiceUuids( info.serviceUuids() ) ) )
    return; // its presence is read first: the manager dials that read, whose link carries the connection
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "discovered BeeBEEP device" << qPrintable( device_key ) << "at" << info.rssi()
                       << "dBm, dialing out";
  dialDevice( info, true );
}

void BluetoothDiscoverer::dialDevice( QBluetoothDeviceInfo info, bool is_on_sight )
{
  // On Windows Qt turns the event loop in here while it waits for the adapter: the search may end meanwhile.
  QLowEnergyController* controller = QLowEnergyController::createCentral( info, this );
  if( is_on_sight && !m_dialsOnSight )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the search ended while the dial to" << qPrintable( deviceKey( info ) ) << "was being made -- not dialed";
    controller->deleteLater();
    return;
  }
  auto* peer = new PeerConnection();
  peer->device = info;
  peer->controller = controller;
  m_connections.append( peer );

  connect( peer->controller, &QLowEnergyController::connected, this, [ this, peer ]()
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "connected to" << qPrintable( deviceKey( peer->device ) ) << "-- discovering its services";
    peer->controller->discoverServices();
  } );

  // **Deliberately a failed dial at once** when the device serves no
  // BeeBEEP service though it advertised one (a phone advertising again
  // on a GATT server that lost it): the dialer's own pause spaces the next
  // try, instead of a wait for a service that is not coming.
  connect( peer->controller, &QLowEnergyController::discoveryFinished, this, [ this, peer ]()
  {
    if( peer->service )
      return;
    const QString device_key = deviceKey( peer->device );
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << qPrintable( device_key ) << "has no BeeBEEP service";
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
    // BlueZ: hanging up now would end the link that device holds to this side too. Held until that one goes.
    peer->isReportedFailed = m_observer && m_observer->isCarriedByItsOwnLink( device_key );
    if( !peer->isReportedFailed )
      forgetDial( peer );
    if( m_observer )
      m_observer->onDialFoundNoService( device_key );
#else
    failDial( peer );
#endif
  } );

  connect( peer->controller, &QLowEnergyController::serviceDiscovered, this, [ this, peer ]( const QBluetoothUuid& service_uuid )
  {
    if( service_uuid != BluetoothDefaults::c_serviceUuid || peer->service )
      return;

    peer->service = peer->controller->createServiceObject( service_uuid, peer->controller );
    if( !peer->service )
      return;

    connect( peer->service, &QLowEnergyService::stateChanged, this, [ this, peer ]( QLowEnergyService::ServiceState state )
    {
      onServiceStateChanged( peer, state );
    } );
    connect( peer->service, &QLowEnergyService::characteristicChanged, this, [ this, peer ]( const QLowEnergyCharacteristic& characteristic, const QByteArray& value )
    {
      if( !peer->link || !m_observer )
        return;

      if( characteristic.uuid() == BluetoothDefaults::c_notifyCharacteristicUuid )
        m_observer->onChunkReceived( *peer->link, value );
      else if( characteristic.uuid() == BluetoothDefaults::c_meshNotifyCharacteristicUuid )
        m_observer->onMeshChunkReceived( *peer->link, value );
    } );
    connect( peer->service, &QLowEnergyService::descriptorWritten, this, [ this, peer ]( const QLowEnergyDescriptor& descriptor, const QByteArray& value )
    {
      // This central's own subscription to the mesh notify characteristic, confirmed.
      if( !peer->link || !m_observer || !BluetoothDefaults::isNotificationSubscription( value ) )
        return;
      const QLowEnergyDescriptor mesh_notify_configuration = peer->service->characteristic( BluetoothDefaults::c_meshNotifyCharacteristicUuid )
                                                               .descriptor( QBluetoothUuid( QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ) );
      if( mesh_notify_configuration.isValid() && descriptor == mesh_notify_configuration )
        m_observer->onMeshSubscribed( *peer->link );
    } );
    connect( peer->service, &QLowEnergyService::characteristicRead, this, [ this, peer ]( const QLowEnergyCharacteristic& characteristic, const QByteArray& value )
    {
      if( peer->link && m_observer && characteristic.uuid() == BluetoothDefaults::c_presenceCharacteristicUuid )
        m_observer->onPresenceRead( *peer->link, value );
    } );
    // The link's writes, with response and in order, through one queue: it sees the lost ones.
    const QString who = QStringLiteral( "BluetoothDiscoverer link to %1" ).arg( deviceKey( peer->device ) );
    auto* gatt_service = new BluetoothGattService( *peer->service, who );
    peer->writeQueue = new BluetoothGattWriteQueue( *gatt_service, who, gatt_service );
    peer->writeQueue->setConfig( m_meshConfig );
    gatt_service->report( *peer->writeQueue );
    connect( peer->writeQueue, &BluetoothGattWriteQueue::writeLost, this, [ this, peer ]( const QBluetoothUuid& characteristic )
    {
      if( peer->link && m_observer )
        m_observer->onWriteLost( *peer->link, characteristic );
    } );
    connect( peer->service, &QLowEnergyService::errorOccurred, this, [ this, peer ]( QLowEnergyService::ServiceError error )
    {
      // A failed read still answers: the reader waits for nothing.
      if( error == QLowEnergyService::CharacteristicReadError && peer->link && m_observer )
        m_observer->onPresenceRead( *peer->link, QByteArray() );
    } );

    peer->service->discoverDetails();
  } );

  // The MTU exchange often ends after the link was reported (Android asks for it once connected).
  // The value first: the observer reads the link's mtu(), which must not ask the controller from inside its signal.
  connect( peer->controller, &QLowEnergyController::mtuChanged, this, [ this, peer ]( int att_mtu )
  {
    if( !peer->link )
      return;
    peer->link->setReportedMtu( att_mtu );
    if( m_observer )
      m_observer->onLinkMtuChanged( *peer->link );
  } );

  connect( peer->controller, &QLowEnergyController::disconnected, this, [ this, peer ]()
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "peer disconnected";

    if( !peer->link )
    {
      failDial( peer ); // connected, but the BeeBEEP service never came
      return;
    }

    endLink( peer );
  } );

  connect( peer->controller, &QLowEnergyController::errorOccurred, this, [ this, peer ]( QLowEnergyController::Error error )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth central controller error:" << error;
    // A link established reports its end through disconnected(), unless the adapter itself is gone.
    if( !peer->link )
    {
      failDial( peer );
    }
    else if( isAdapterLoss( error ) )
    {
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the adapter is gone -- the link to" << qPrintable( deviceKey( peer->device ) ) << "ends here";
      endLink( peer );
    }
  } );

  peer->controller->connectToDevice();
}

void BluetoothDiscoverer::onServiceStateChanged( PeerConnection* peer, QLowEnergyService::ServiceState state )
{
  if( state != QLowEnergyService::RemoteServiceDiscovered || peer->link )
    return;

  const QLowEnergyCharacteristic write_characteristic = peer->service->characteristic( BluetoothDefaults::c_writeCharacteristicUuid );
  const QLowEnergyCharacteristic notify_characteristic = peer->service->characteristic( BluetoothDefaults::c_notifyCharacteristicUuid );

  if( !write_characteristic.isValid() || !notify_characteristic.isValid() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "discovered peer is missing the expected BeeBEEP GATT characteristics";
    peer->controller->disconnectFromDevice();
    return;
  }

  // Required for this side to actually receive notifications: writing the
  // Client Characteristic Configuration descriptor is how a GATT central
  // subscribes to a characteristic's Notify property.
  const QLowEnergyDescriptor notify_configuration = notify_characteristic.descriptor( QBluetoothUuid( QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ) );
  if( notify_configuration.isValid() )
    BluetoothGattWriter::writeDescriptor( *peer->service, notify_configuration, QByteArray::fromHex( "0100" ), objectName() );
  else
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "notify characteristic has no Client Characteristic Configuration descriptor -- notifications will not arrive";

  // The mesh pair, when the peer has it: subscribed the same way, but only
  // when the manager keeps the link for the mesh (Link::subscribeMesh()).
  const QLowEnergyCharacteristic mesh_write_characteristic = peer->service->characteristic( BluetoothDefaults::c_meshWriteCharacteristicUuid );
  const QLowEnergyCharacteristic mesh_notify_characteristic = peer->service->characteristic( BluetoothDefaults::c_meshNotifyCharacteristicUuid );
  const QLowEnergyDescriptor mesh_notify_configuration = mesh_notify_characteristic.descriptor( QBluetoothUuid( QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ) );

  const QLowEnergyCharacteristic presence_characteristic = peer->service->characteristic( BluetoothDefaults::c_presenceCharacteristicUuid );
  peer->link = new Link( deviceKey( peer->device ), *peer->controller, *peer->service, *peer->writeQueue, write_characteristic,
                         mesh_notify_configuration.isValid() ? mesh_write_characteristic : QLowEnergyCharacteristic(), mesh_notify_configuration,
                         presence_characteristic );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "GATT service ready, link established";

  if( m_observer )
    m_observer->onLinkEstablished( *peer->link );

  // Qt's BlueZ central never fills mtu(): the platform says what the exchange ended at, a turn later.
  if( mp_mtuSource && peer->controller->mtu() <= 0 )
  {
    Link* link = peer->link;
    mp_mtuSource->requestMtu( deviceKey( peer->device ), this, [ this, peer, link ]( int att_mtu )
    {
      if( att_mtu <= 0 || !m_connections.contains( peer ) || peer->link != link )
        return; // unknown, or that link is gone
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the platform names MTU" << att_mtu << "for the link to" << qPrintable( link->deviceKey() );
      link->setPlatformMtu( att_mtu );
      if( m_observer )
        m_observer->onLinkMtuChanged( *link );
    } );
  }
}

BluetoothSearchProblem BluetoothDiscoverer::searchProblemOf( QBluetoothDeviceDiscoveryAgent::Error error ) noexcept
{
  switch( error )
  {
  case QBluetoothDeviceDiscoveryAgent::NoError:
    return BluetoothSearchProblem::None;
  case QBluetoothDeviceDiscoveryAgent::PoweredOffError:
    return BluetoothSearchProblem::PoweredOff;
  case QBluetoothDeviceDiscoveryAgent::InvalidBluetoothAdapterError:
  case QBluetoothDeviceDiscoveryAgent::UnsupportedPlatformError:
  case QBluetoothDeviceDiscoveryAgent::UnsupportedDiscoveryMethod:
    return BluetoothSearchProblem::NoAdapter;
  case QBluetoothDeviceDiscoveryAgent::LocationServiceTurnedOffError:
    return BluetoothSearchProblem::LocationOff;
  case QBluetoothDeviceDiscoveryAgent::MissingPermissionsError:
    return BluetoothSearchProblem::Permission;
  default:
    return BluetoothSearchProblem::Refused; // InputOutputError, UnknownError, one added later
  }
}

bool BluetoothDiscoverer::isAdapterLoss( QLowEnergyController::Error error ) noexcept
{
  return error == QLowEnergyController::InvalidBluetoothAdapterError;
}

void BluetoothDiscoverer::onDiscoveryErrorOccurred( QBluetoothDeviceDiscoveryAgent::Error error )
{
  // Once until something is heard: each retry of a scan the system refuses ends in this same error.
  if( error != m_lastLoggedDiscoveryError )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth device discovery error:" << error;
  m_lastLoggedDiscoveryError = error;
  // Every error of the agent ends its scan.
  m_scanWatchdog.listeningStopped( m_clock.elapsed() );
  armScanWatchdog();
  const BluetoothSearchProblem problem = searchProblemOf( error );
  if( problem != BluetoothSearchProblem::None && m_observer )
    m_observer->onSearchProblem( problem );
}

void BluetoothDiscoverer::forgetDial( PeerConnection* peer )
{
  m_connections.removeOne( peer );
  // Inside the controller's own signal: detached now, deleted a turn later at the soonest.
  detach( peer );
  retireController( peer->controller ); // the service with it
  delete peer;
}

void BluetoothDiscoverer::failDial( PeerConnection* peer )
{
  const QString device_key = deviceKey( peer->device );
  const bool is_reported = peer->isReportedFailed;
  forgetDial( peer );
  if( is_reported )
    return;

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dial to" << qPrintable( device_key ) << "failed";
  if( m_observer )
    m_observer->onDialFailed( device_key );
}

void BluetoothDiscoverer::endLink( PeerConnection* peer )
{
  if( m_observer )
    m_observer->onLinkClosed( *peer->link );

  m_connections.removeOne( peer );
  release( peer );
}

void BluetoothDiscoverer::release( PeerConnection* peer )
{
  // **Deliberately never deleted here**: this runs inside the controller's
  // own disconnected(), which BlueZ's backend emits from the slot of a
  // D-Bus call watcher the controller owns -- deleting the controller now
  // frees that watcher under its own slot, and its deleteLater() right after
  // posts an event to a freed object. Detached now, deleted a turn later.
  detach( peer );
  retireController( peer->controller ); // the service with it
  delete peer->link;
  delete peer;
}

void BluetoothDiscoverer::teardown( PeerConnection* peer )
{
  // **Deliberately detached before the delete**: a controller destroyed
  // while it connects may emit disconnected() from its own destructor
  // (Windows' backend does), and that handler frees peer -- which this
  // frees again below.
  detach( peer );
  delete peer->link;
  delete peer->controller; // cascades delete of peer->service, parented to it
  delete peer;
}

bool BluetoothDiscoverer::isDeletableNow( QLowEnergyController::ControllerState state ) noexcept
{
  return state == QLowEnergyController::UnconnectedState;
}

void BluetoothDiscoverer::retireController( QLowEnergyController* controller )
{
  // Always a later turn: this may run inside one of the controller's own signals.
  if( isDeletableNow( controller->state() ) )
  {
    controller->deleteLater();
    return;
  }
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "a controller let go of in state" << controller->state() << "-- deleted once it is unconnected";
  connect( controller, &QLowEnergyController::stateChanged, controller, [ controller ]( QLowEnergyController::ControllerState state )
  {
    if( isDeletableNow( state ) )
      controller->deleteLater();
  } );
  connect( controller, &QLowEnergyController::disconnected, controller, &QObject::deleteLater );
  QTimer::singleShot( c_retireTimeoutMs, controller, &QObject::deleteLater );
  if( controller->state() != QLowEnergyController::ClosingState )
    controller->disconnectFromDevice();
}

void BluetoothDiscoverer::armScanWatchdog()
{
  const qint64 msecs = m_scanWatchdog.msecsUntilDead( m_clock.elapsed() );
  if( msecs < 0 )
    mp_scanWatchdogTimer->stop();
  else
    mp_scanWatchdogTimer->start( static_cast<int>( std::min<qint64>( msecs, std::numeric_limits<int>::max() ) ) );
}

void BluetoothDiscoverer::onScanWatchdogTimeout()
{
  const qint64 now_msecs = m_clock.elapsed();
  if( !m_scanWatchdog.isDead( now_msecs ) )
  {
    armScanWatchdog(); // something was heard meanwhile
    return;
  }
  const bool calls_itself_active = mp_discoveryAgent && mp_discoveryAgent->isActive();
  // The first restart of a silence warns; its repeats, with nothing heard since (a room where nothing advertises), are
  // debug lines -- counted all the same in mesh_stats' scanRestarts.
  if( m_scanWatchdog.repeatsARestart() )
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the scan heard no device for" << m_meshConfig.bluetoothScanSilenceSecs << "s of listening again, its agent"
                          << ( calls_itself_active ? "calling itself active" : "not active" ) << "-- started again with a new agent";
  else
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "the scan heard no device for" << m_meshConfig.bluetoothScanSilenceSecs << "s of listening, its agent"
                           << ( calls_itself_active ? "calling itself active" : "not active" ) << "-- started again with a new agent; repeats with nothing heard are logged at debug level";
  if( mp_meshStats )
    mp_meshStats->countScanRestart();
  resetScanner();
  m_scanWatchdog.restarted( now_msecs );
  static_cast<void>( startScanning() );
}

void BluetoothDiscoverer::detach( PeerConnection* peer )
{
  disconnect( peer->controller, nullptr, this, nullptr );
  if( peer->service )
    disconnect( peer->service, nullptr, this, nullptr );
  if( peer->writeQueue )
    disconnect( peer->writeQueue, nullptr, this, nullptr );
}
