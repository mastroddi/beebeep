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

#include "BluetoothAdvertiser.h"
#include "BlueZAdvertisements.h"
#include "BluetoothBeaconId.h"
#include "BluetoothDefaults.h"
#include "BluetoothGattWriter.h"
#include "BluetoothNotifyPacer.h"
#include "BluetoothWriteProof.h"
#include "BluetoothLinkInterface.h"
#include "BluetoothLinkObserverInterface.h"
#include "Log.h"

#include <QLowEnergyAdvertisingParameters>
#include <QLowEnergyCharacteristicData>
#include <QLowEnergyDescriptorData>
#include <QLowEnergyService>
#include <QLowEnergyServiceData>
#include <QTimer>

#include <utility>

namespace
{

/** A central dropped by this side: how long the controller's own disconnected() is waited for before it is replaced all the same. */
constexpr int c_dropDisconnectedTimeoutMs = 2000;

} // anonymous namespace

/**
 * @class BluetoothAdvertiser::Link
 * @brief The one active connection's BluetoothLinkInterface: writing a chunk means notifying it through the local notify characteristic.
 *
 * Its central reads our presence; a peripheral reads nothing of a central
 * (readPresence() keeps the interface's refusal). Once closed it refuses
 * every write: the controller may still be there, the central no longer.
 */
class BluetoothAdvertiser::Link : public BluetoothLinkInterface
{
public:
  Link( BluetoothAdvertiser& advertiser, QLowEnergyService& service, const QLowEnergyCharacteristic& notify_characteristic,
        const QLowEnergyCharacteristic& mesh_notify_characteristic, quint64 generation, const QString& device_key )
    : m_advertiser( advertiser )
    , m_service( service )
    , m_notifyCharacteristic( notify_characteristic )
    , m_meshNotifyCharacteristic( mesh_notify_characteristic )
    , m_generation( generation )
    , m_deviceKey( device_key )
  {
  }

  bool writeChunk( const QByteArray& chunk ) override
  {
    if( m_isClosing || !m_notifyCharacteristic.isValid() )
      return false;

    return m_advertiser.notify( m_service, m_notifyCharacteristic, chunk );
  }

  void close() override
  {
    m_isClosing = true;
    m_advertiser.mp_notifyPacer->hurryOut();
    m_advertiser.scheduleDropCentral( m_generation );
  }

  /** The MTU the controller's mtuChanged() last reported, else asked of it -- never from inside that signal (BluetoothAdvertiser::m_reportedMtu) -- else what the central's writes proved. */
  [[nodiscard]] int mtu() const override
  {
    if( m_advertiser.m_reportedMtu > 0 )
      return m_advertiser.m_reportedMtu;
    return m_writeProof.linkMtu( m_advertiser.mp_controller ? m_advertiser.mp_controller->mtu() : BluetoothDefaults::c_defaultAttMtu );
  }

  /**
   * @brief Takes a write of the central.
   * @return True when it raised what mtu() answers: the platform says nothing, and the write proved more than before.
   */
  [[nodiscard]] bool noteWrite( qsizetype value_size )
  {
    return m_writeProof.noteWrite( value_size ) && m_advertiser.m_reportedMtu <= 0 && m_advertiser.mp_controller
           && m_advertiser.mp_controller->mtu() <= 0;
  }

  bool writeMeshChunk( const QByteArray& chunk ) override
  {
    if( m_isClosing || !m_meshNotifyCharacteristic.isValid() )
      return false;

    return m_advertiser.notify( m_service, m_meshNotifyCharacteristic, chunk );
  }

  [[nodiscard]] QString deviceKey() const override { return m_deviceKey; }

  /** The next central proves its own MTU and gives its own address. */
  void centralReplaced() override
  {
    m_writeProof = BluetoothWriteProof();
    m_deviceKey.clear();
    m_advertiser.mp_notifyPacer->clear(); // what waited was for the one before
  }

  [[nodiscard]] bool takesFrames() const override { return m_advertiser.mp_notifyPacer->hasRoom(); }
  void notePeerMissedChunks() override
  {
    if( BluetoothDefaults::c_platformPacesNotifications )
      m_advertiser.mp_notifyPacer->notePeerMissedChunks();
  }

  /** @brief Names the central once its address is known: a key already set never changes. */
  void setDeviceKey( const QString& device_key )
  {
    if( m_deviceKey.isEmpty() )
      m_deviceKey = device_key;
  }

private:
  BluetoothAdvertiser& m_advertiser;
  QLowEnergyService& m_service;
  QLowEnergyCharacteristic m_notifyCharacteristic;
  QLowEnergyCharacteristic m_meshNotifyCharacteristic;
  quint64 m_generation; /**< Which connected central this link is, so a late close never drops a newer one. */
  QString m_deviceKey;  /**< The central's address, empty where the platform names none. */
  bool m_isClosing = false;
  BluetoothWriteProof m_writeProof; /**< Here, not in the advertiser: it dies with the central that wrote it. */
};

BluetoothAdvertiser::BluetoothAdvertiser( bool sends_scan_response, QObject* parent )
  : QObject( parent )
  , m_sendsScanResponse( sends_scan_response )
  , mp_notifyPacer( new BluetoothNotifyPacer( [ this ]( const QBluetoothUuid& characteristic, const QByteArray& value )
  {
    if( mp_service )
      static_cast<void>( BluetoothGattWriter::writeCharacteristic( *mp_service, mp_service->characteristic( characteristic ), value,
                                                                   QLowEnergyService::WriteWithResponse, objectName() ) );
  }, this ) )
{
  setObjectName( "BluetoothAdvertiser" );
  connect( mp_notifyPacer, &BluetoothNotifyPacer::roomMade, this, [ this ]()
  {
    if( mp_link && m_observer )
      m_observer->onLinkTakesFrames( *mp_link );
  } );
}

BluetoothAdvertiser::~BluetoothAdvertiser()
{
  teardownController();
}

void BluetoothAdvertiser::setObserver( BluetoothLinkObserverInterface* observer )
{
  m_observer = observer;
}

void BluetoothAdvertiser::setMeshConfig( const MeshConfig& config )
{
  mp_notifyPacer->setConfig( config );
}

bool BluetoothAdvertiser::notify( QLowEnergyService& service, const QLowEnergyCharacteristic& characteristic, const QByteArray& value )
{
  if( !BluetoothDefaults::c_platformPacesNotifications || !BluetoothGattWriter::fitsOneWrite( value ) )
    return BluetoothGattWriter::writeCharacteristic( service, characteristic, value, QLowEnergyService::WriteWithResponse, objectName() );
  mp_notifyPacer->enqueue( characteristic.uuid(), value );
  return true;
}

void BluetoothAdvertiser::forgetLink()
{
  mp_notifyPacer->clear();
  delete mp_link;
  mp_link = nullptr;
}

QLowEnergyAdvertisingData BluetoothAdvertiser::buildAdvertisingData() const
{
  QLowEnergyAdvertisingData advertising_data;
  advertising_data.setDiscoverability( QLowEnergyAdvertisingData::DiscoverabilityGeneral );
  advertising_data.setIncludePowerLevel( true );
  advertising_data.setServices( { BluetoothDefaults::c_serviceUuid } );
  return advertising_data;
}

bool BluetoothAdvertiser::sendsScanResponse() const noexcept
{
  return m_sendsScanResponse;
}

QLowEnergyAdvertisingData BluetoothAdvertiser::scanResponseData() const
{
  QLowEnergyAdvertisingData scan_response;
  if( !m_sendsScanResponse )
    return scan_response;
  const QBluetoothUuid beacon_uuid = BluetoothBeaconId::toServiceUuid( m_beaconId );
  if( !beacon_uuid.isNull() )
    scan_response.setServices( { beacon_uuid } );
  return scan_response;
}

void BluetoothAdvertiser::advertise()
{
  if( mp_controller )
    mp_controller->startAdvertising( QLowEnergyAdvertisingParameters(), buildAdvertisingData(), scanResponseData() );
}

void BluetoothAdvertiser::setPresence( const QByteArray& value )
{
  m_presence = value;
  if( !mp_service )
    return;
  const QLowEnergyCharacteristic presence = mp_service->characteristic( BluetoothDefaults::c_presenceCharacteristicUuid );
  if( presence.isValid() )
    BluetoothGattWriter::writeCharacteristic( *mp_service, presence, m_presence, QLowEnergyService::WriteWithResponse, objectName() );
}

void BluetoothAdvertiser::setBeaconId( const QByteArray& beacon_id )
{
  if( beacon_id == m_beaconId )
    return;
  m_beaconId = beacon_id;
  if( !m_sendsScanResponse )
    return; // nothing of it goes on the air
  // **Deliberately a fresh controller**, as for a search after an earlier
  // one: the advertisement restarts with the new scan response, and on
  // Android with a new random address too. A connected central keeps its
  // link; the next advertisement carries the new id.
  if( m_isAdvertising && !mp_link && mp_controller )
  {
    teardownController();
    startAdvertising();
  }
}

bool BluetoothAdvertiser::startAdvertising()
{
  m_isAdvertising = true;
  if( mp_controller )
  {
    // A central connected (one at a time, see the class comment):
    // onControllerDisconnected() resumes once it leaves. On the air already:
    // nothing to do.
    if( mp_link || mp_controller->state() == QLowEnergyController::AdvertisingState )
      return true;
    // **Deliberately a fresh controller** for a search after an earlier one,
    // as after a dropped central: BlueZ refuses to register the same GATT
    // application on a controller a second time ("Peripheral application
    // object registration failed"), so starting to advertise again on the
    // kept one leaves the device off the air.
    teardownController();
  }

  mp_controller = QLowEnergyController::createPeripheral( this );
  ++m_controllerGeneration;
  m_reportedMtu = -1;
  connect( mp_controller, &QLowEnergyController::connected, this, &BluetoothAdvertiser::onControllerConnected );
  connect( mp_controller, &QLowEnergyController::stateChanged, this, &BluetoothAdvertiser::onControllerStateChanged );
  connect( mp_controller, &QLowEnergyController::disconnected, this, &BluetoothAdvertiser::onControllerDisconnected );
  connect( mp_controller, &QLowEnergyController::errorOccurred, this, &BluetoothAdvertiser::onErrorOccurred );
  // The central's MTU exchange often ends after it connected.
  // The value first: the observer reads the link's mtu(), which must not ask the controller from inside its signal.
  connect( mp_controller, &QLowEnergyController::mtuChanged, this, [ this ]( int att_mtu )
  {
    m_reportedMtu = att_mtu;
    if( mp_link && m_observer )
      m_observer->onLinkMtuChanged( *mp_link );
  } );

  QLowEnergyCharacteristicData write_characteristic;
  write_characteristic.setUuid( BluetoothDefaults::c_writeCharacteristicUuid );
  write_characteristic.setProperties( QLowEnergyCharacteristic::Write | QLowEnergyCharacteristic::WriteNoResponse );
  write_characteristic.setValue( QByteArray() );
  write_characteristic.setValueLength( 0, 512 );

  QLowEnergyDescriptorData client_configuration( QBluetoothUuid( QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ), QByteArray( 2, 0 ) );
  client_configuration.setWritePermissions( true );

  QLowEnergyCharacteristicData notify_characteristic;
  notify_characteristic.setUuid( BluetoothDefaults::c_notifyCharacteristicUuid );
  notify_characteristic.setProperties( QLowEnergyCharacteristic::Notify );
  notify_characteristic.addDescriptor( client_configuration );
  notify_characteristic.setValue( QByteArray() );

  QLowEnergyServiceData service_data;
  service_data.setType( QLowEnergyServiceData::ServiceTypePrimary );
  service_data.setUuid( BluetoothDefaults::c_serviceUuid );
  service_data.addCharacteristic( write_characteristic );
  service_data.addCharacteristic( notify_characteristic );

  QLowEnergyCharacteristicData presence_characteristic;
  presence_characteristic.setUuid( BluetoothDefaults::c_presenceCharacteristicUuid );
  presence_characteristic.setProperties( QLowEnergyCharacteristic::Read );
  presence_characteristic.setValue( m_presence );
  presence_characteristic.setValueLength( 0, 512 );
  service_data.addCharacteristic( presence_characteristic );

  QLowEnergyCharacteristicData mesh_write_characteristic = write_characteristic;
  mesh_write_characteristic.setUuid( BluetoothDefaults::c_meshWriteCharacteristicUuid );
  service_data.addCharacteristic( mesh_write_characteristic );

  QLowEnergyCharacteristicData mesh_notify_characteristic = notify_characteristic;
  mesh_notify_characteristic.setUuid( BluetoothDefaults::c_meshNotifyCharacteristicUuid );
  service_data.addCharacteristic( mesh_notify_characteristic );

  mp_service = mp_controller->addService( service_data, mp_controller );
  if( !mp_service )
  {
    // The controller's error names the cause: a missing permission, no adapter.
    const QLowEnergyController::Error error = mp_controller->error();
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "failed to add the BeeBEEP GATT service:" << error;
    const BluetoothSearchProblem problem = searchProblemOf( error );
    if( m_observer )
      m_observer->onSearchProblem( problem == BluetoothSearchProblem::None ? BluetoothSearchProblem::Refused : problem );
    teardownController();
    m_isAdvertising = false;
    return false;
  }

  connect( mp_service, &QLowEnergyService::characteristicChanged, this, &BluetoothAdvertiser::onCharacteristicChanged );
  connect( mp_service, &QLowEnergyService::descriptorWritten, this, &BluetoothAdvertiser::onDescriptorWritten );
  BluetoothGattWriter::watchWriteErrors( *mp_service, *this, [ this ]()
  {
    if( mp_link && m_observer )
      m_observer->onWriteLost( *mp_link, QBluetoothUuid() ); // Qt says no characteristic
  }, objectName() );

  advertise();
  return true;
}

void BluetoothAdvertiser::stopAdvertising()
{
  m_isAdvertising = false;
  if( mp_controller )
    takeOffTheAir( *mp_controller );
}

void BluetoothAdvertiser::takeOffTheAir( QLowEnergyController& controller )
{
  const QStringList advertisements = BlueZAdvertisements::current(); // read first: Qt forgets their names
  controller.stopAdvertising();
  BlueZAdvertisements::takeDown( advertisements );
}

bool BluetoothAdvertiser::isOnAir() const
{
  return mp_controller && mp_controller->state() == QLowEnergyController::AdvertisingState;
}

void BluetoothAdvertiser::onControllerConnected()
{
  if( mp_link )
  {
    takeCentralAddress(); // Android's connected(), after its stateChanged(): the address is set by now
    return;
  }
  if( !mp_service )
    return;

  const QLowEnergyCharacteristic notify_characteristic = mp_service->characteristic( BluetoothDefaults::c_notifyCharacteristicUuid );
  const QLowEnergyCharacteristic mesh_notify_characteristic = mp_service->characteristic( BluetoothDefaults::c_meshNotifyCharacteristicUuid );
  // The central's address is the key a dial of this side names it by, so
  // the manager can tell its own connection reported back as a central.
  const QBluetoothAddress central_address = centralAddress();
  const QString device_key = central_address.isNull() ? QString() : central_address.toString();
  mp_link = new Link( *this, *mp_service, notify_characteristic, mesh_notify_characteristic, ++m_linkGeneration, device_key );

  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "central connected:" << ( device_key.isEmpty() ? QStringLiteral( "no address" ) : device_key );

  if( m_observer )
    m_observer->onLinkEstablished( *mp_link );

  // **Deliberately asked again a turn later**: Qt's BlueZ D-Bus backend
  // reports the central connected at its first attribute access and sets
  // its address right after, in the same call. A read gives no signal of
  // its own, so a central that only reads would otherwise stay nameless --
  // and an accepted link with no address cannot be told from a stranger's.
  if( device_key.isEmpty() )
  {
    const quint64 link_generation = m_linkGeneration;
    QTimer::singleShot( 0, this, [ this, link_generation ]()
    {
      if( link_generation == m_linkGeneration )
        takeCentralAddress();
    } );
  }
}

void BluetoothAdvertiser::takeCentralAddress()
{
  if( !mp_link || !mp_link->deviceKey().isEmpty() )
    return;
  const QBluetoothAddress central_address = centralAddress();
  if( central_address.isNull() )
    return;
  mp_link->setDeviceKey( central_address.toString() );
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central's address is known now:" << qPrintable( mp_link->deviceKey() );
}

QBluetoothAddress BluetoothAdvertiser::centralAddress() const
{
  if( m_remoteAddressSource )
    return m_remoteAddressSource();
  return mp_controller ? mp_controller->remoteAddress() : QBluetoothAddress();
}

void BluetoothAdvertiser::setRemoteAddressSourceForTest( std::function<QBluetoothAddress()> source )
{
  m_remoteAddressSource = std::move( source );
}

void BluetoothAdvertiser::onControllerStateChanged( QLowEnergyController::ControllerState state )
{
  if( state == QLowEnergyController::AdvertisingState )
    m_lastLoggedError = QLowEnergyController::NoError;
  if( state == QLowEnergyController::ConnectedState )
    onControllerConnected();
}

void BluetoothAdvertiser::onControllerDisconnected()
{
  qCDebug( lcNetwork ) << qPrintable( objectName() ) << "central disconnected";

  if( mp_link )
  {
    if( m_observer )
      m_observer->onLinkClosed( *mp_link );

    forgetLink();
  }

  // Most backends support only one peripheral-role connection per
  // QLowEnergyController at a time (see class comment) -- resume
  // advertising so the next central can connect, while a search is on:
  // once it ended, the device stays off the air until the next one.
  // **Deliberately on a fresh controller**, as after a dropped central:
  // Qt's Android peripheral closes its GATT server when the last central
  // leaves, and advertising again on the same controller opens an empty
  // one -- the advertisement naming a service nobody serves. A turn later:
  // the controller is not deleted inside its own signal.
  if( !mp_controller || !m_isAdvertising )
    return;
  // Once, however many signals say it: a platform may report the end of the
  // central's subscription, then its disconnection.
  const quint64 link_generation = m_linkGeneration;
  const quint64 controller_generation = m_controllerGeneration;
  QTimer::singleShot( 0, this, [ this, link_generation, controller_generation ]()
  {
    if( !m_isAdvertising || mp_link || link_generation != m_linkGeneration || controller_generation != m_controllerGeneration )
      return; // stopped, replaced already, or another central connected meanwhile
    teardownController();
    startAdvertising();
  } );
}

void BluetoothAdvertiser::scheduleDropCentral( quint64 link_generation )
{
  QTimer::singleShot( BluetoothDefaults::c_linkCloseDelayMs, this, [ this, link_generation ]()
  {
    if( !mp_link || link_generation != m_linkGeneration )
      return; // that central is already gone

    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "dropping the connected central";

    // The whole controller goes: disconnectFromDevice() in the peripheral
    // role also removes the service. The closure is reported here, and
    // onControllerDisconnected() advertises again on a fresh controller.
    // **Deliberately at the controller's own disconnected(), not at
    // once**: on Android only the state change that follows the
    // disconnection stops the advertising set, and it comes queued -- a
    // controller deleted now keeps its set on the air. Whether
    // disconnected() comes at all differs per platform: past a timeout
    // the controller is replaced all the same.
    if( m_observer )
      m_observer->onLinkClosed( *mp_link );
    forgetLink();
    const quint64 controller_generation = m_controllerGeneration;
    mp_controller->disconnectFromDevice();
    QTimer::singleShot( c_dropDisconnectedTimeoutMs, this, [ this, controller_generation ]()
    {
      if( controller_generation != m_controllerGeneration || mp_link )
        return; // replaced already, or a central connected meanwhile
      qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the dropped central's controller never reported it gone -- replacing it";
      teardownController();
      if( m_isAdvertising )
        startAdvertising();
    } );
  } );
}

void BluetoothAdvertiser::onCharacteristicChanged( const QLowEnergyCharacteristic& characteristic, const QByteArray& value )
{
  takeCentralAddress(); // BlueZ's D-Bus backend names the central only at its first attribute write
  if( !mp_link || !m_observer )
    return;

  // Before the chunk goes up: an answer to it may already use the room it proved.
  if( mp_link->noteWrite( value.size() ) )
    m_observer->onLinkMtuChanged( *mp_link );

  if( characteristic.uuid() == BluetoothDefaults::c_writeCharacteristicUuid )
    m_observer->onChunkReceived( *mp_link, value );
  else if( characteristic.uuid() == BluetoothDefaults::c_meshWriteCharacteristicUuid )
    m_observer->onMeshChunkReceived( *mp_link, value );
}

void BluetoothAdvertiser::onDescriptorWritten( const QLowEnergyDescriptor& descriptor, const QByteArray& value )
{
  // In the peripheral role the connected central wrote it: a subscription
  // when it switches a notify characteristic's notifications on.
  // On BlueZ a subscription never comes here: BlueZ serves the
  // configuration descriptor itself and tells Qt only StartNotify() or
  // StopNotify(), naming nobody. Only another descriptor's write names
  // the central there.
  takeCentralAddress();
  if( !mp_link || !m_observer || !mp_service )
    return;

  const QLowEnergyDescriptor notify_configuration = mp_service->characteristic( BluetoothDefaults::c_notifyCharacteristicUuid )
                                                      .descriptor( QBluetoothUuid( QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ) );
  const bool is_subscription = BluetoothDefaults::isNotificationSubscription( value );
  if( notify_configuration.isValid() && descriptor == notify_configuration )
  {
    if( is_subscription )
    {
      m_observer->onMessageSubscribed( *mp_link );
      return;
    }
    // **The end of the Message pair's subscription is the central's going**:
    // our central never unsubscribes on a link it keeps, and Qt's Apple
    // peripheral, which never emits disconnected() for a central, reports
    // this one thing when the last one went.
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the central's subscription ended";
    onControllerDisconnected();
    return;
  }
  if( !is_subscription )
    return;

  const QLowEnergyDescriptor mesh_notify_configuration = mp_service->characteristic( BluetoothDefaults::c_meshNotifyCharacteristicUuid )
                                                           .descriptor( QBluetoothUuid( QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ) );
  if( mesh_notify_configuration.isValid() && descriptor == mesh_notify_configuration )
    m_observer->onMeshSubscribed( *mp_link );
}

BluetoothSearchProblem BluetoothAdvertiser::searchProblemOf( QLowEnergyController::Error error ) noexcept
{
  switch( error )
  {
  case QLowEnergyController::InvalidBluetoothAdapterError:
    return BluetoothSearchProblem::NoAdapter;
  case QLowEnergyController::MissingPermissionsError:
    return BluetoothSearchProblem::Permission;
  case QLowEnergyController::AdvertisingError:
  case QLowEnergyController::UnknownError:
    return BluetoothSearchProblem::Refused;
  default:
    return BluetoothSearchProblem::None;
  }
}

void BluetoothAdvertiser::onErrorOccurred( QLowEnergyController::Error error )
{
  // Once until the air is reached: each retry of an advertisement the system refuses ends in this same error.
  if( error != m_lastLoggedError )
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "Bluetooth peripheral controller error:" << error;
  m_lastLoggedError = error;
  const BluetoothSearchProblem problem = searchProblemOf( error );
  // **Deliberately the central's link ends here when the adapter is gone**:
  // no disconnected() may follow (macOS, across a sleep), and a write on the
  // link would reach what the platform already let go. The controller is
  // replaced a turn later, out of its own signal, as after a disconnection.
  if( mp_link && problem == BluetoothSearchProblem::NoAdapter )
  {
    qCDebug( lcNetwork ) << qPrintable( objectName() ) << "the adapter is gone -- the central's link ends here";
    if( m_observer )
      m_observer->onLinkClosed( *mp_link );
    forgetLink();
    const quint64 controller_generation = m_controllerGeneration;
    QTimer::singleShot( 0, this, [ this, controller_generation ]()
    {
      if( controller_generation != m_controllerGeneration || mp_link )
        return; // replaced already, or a central connected meanwhile
      teardownController();
      if( m_isAdvertising )
        startAdvertising();
    } );
  }
  // With a central connected the error is its link's; after the search, nobody waits.
  if( m_isAdvertising && !mp_link && problem != BluetoothSearchProblem::None && m_observer )
    m_observer->onSearchProblem( problem );
}

void BluetoothAdvertiser::teardownController()
{
  forgetLink();
  mp_service = nullptr; // owned by mp_controller, deleted along with it below

  // Detached first: a controller may still report disconnected() while it
  // is destroyed, and onControllerDisconnected() would advertise on it.
  QLowEnergyController* controller = std::exchange( mp_controller, nullptr );
  if( !controller )
    return;
  controller->disconnect( this );
  // **Deliberately stopped before it goes**: on Android a controller
  // deleted while advertising only closes its GATT server, and its
  // advertising set stays on the air -- an old beacon id heard after its
  // rotation, one more set at each.
  if( controller->state() == QLowEnergyController::AdvertisingState )
    takeOffTheAir( *controller );
  delete controller;
}
