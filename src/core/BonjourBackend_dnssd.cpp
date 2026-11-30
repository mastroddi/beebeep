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

#include "BonjourBackend.h"
#include "BonjourObserverInterface.h"
#include "Log.h"

#include <QHash>
#include <QHostAddress>
#include <QSocketNotifier>
#include <QTimer>
#include <QtEndian>

#include <dns_sd.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <functional>
#include <utility>

namespace
{

constexpr auto c_serviceType = "_beebeep._tcp";

/** How long one found instance may take to resolve to its addresses before the attempt is dropped; the next browse event tries again. */
constexpr int c_resolveTimeoutMs = 10000;

/** How long the preferred address family may stay silent before the other one is looked up too; within c_resolveTimeoutMs. */
constexpr int c_familyFallbackMs = 5000;

/** `kDNSServiceErr_PolicyDenied`, by its number: an older dns_sd.h (Bonjour for Windows, Avahi's compatibility layer) lacks the name. */
constexpr DNSServiceErrorType c_policyDenied = -65570;

/**
 * @brief One running DNS-SD request and the notifier that feeds its replies.
 *
 * **Never ended from inside its own reply**: `DNSServiceRefDeallocate()`
 * while `DNSServiceProcessResult()` is still running for the same ref is
 * not allowed, so a request that is done is only marked finished there and
 * released later.
 *
 * **A broken connection is not watched again**: when
 * `DNSServiceProcessResult()` fails, the ref's link to the daemon is gone
 * (iOS cuts it while the application is suspended:
 * kDNSServiceErr_DefunctConnection, then kDNSServiceErr_BadReference on
 * every later call). Its socket stays readable, so the notifier is turned
 * off at once and on_broken told; the ref must be deallocated and the
 * request made again, never processed further.
 */
class Operation
{
public:
  Operation() = default;
  Operation( const Operation& ) = delete;
  Operation& operator=( const Operation& ) = delete;
  ~Operation() { end(); }

  /** @brief Watches ref's socket from parent's thread, processing each reply as it arrives; on_broken, if set, is called once the connection fails. */
  bool begin( DNSServiceRef ref, QObject* parent, const char* what, std::function<void()> on_broken = {} )
  {
    end();
    const int socket_descriptor = DNSServiceRefSockFD( ref );
    if( socket_descriptor < 0 )
    {
      qCWarning( lcNetwork ) << "BonjourBackend" << what << "has no socket to watch";
      DNSServiceRefDeallocate( ref );
      return false;
    }

    m_ref = ref;
    mp_notifier = new QSocketNotifier( socket_descriptor, QSocketNotifier::Read, parent );
    QSocketNotifier* notifier = mp_notifier;
    QObject::connect( mp_notifier, &QSocketNotifier::activated, parent, [ ref, what, notifier, on_broken = std::move( on_broken ) ]()
    {
      const DNSServiceErrorType error = DNSServiceProcessResult( ref );
      if( error == kDNSServiceErr_NoError )
        return;
      qCWarning( lcNetwork ) << "BonjourBackend" << what << "failed to process a reply, error" << error << "-- its connection is no longer watched";
      notifier->setEnabled( false );
      if( on_broken )
        on_broken();
    } );
    return true;
  }

  void end()
  {
    if( mp_notifier )
    {
      mp_notifier->setEnabled( false );
      mp_notifier->deleteLater();
      mp_notifier = nullptr;
    }
    if( m_ref )
      DNSServiceRefDeallocate( std::exchange( m_ref, nullptr ) );
  }

  [[nodiscard]] bool isRunning() const noexcept { return m_ref != nullptr; }

private:
  DNSServiceRef m_ref{ nullptr };
  QSocketNotifier* mp_notifier{ nullptr };
};

} // anonymous namespace

struct BonjourBackend::Private
{
  /**
   * One browsed instance on one interface being resolved to its port, TXT record and addresses.
   *
   * **One family, then the other**: the preferred family is looked up
   * first; the other one only when the preferred one answers that it has no
   * record, fails, or stays silent for c_familyFallbackMs. Asking for both
   * at once would report an IPv4 and an IPv6 address of the same host, two
   * dials and two links on the same wire, one of them retired right after.
   */
  struct Resolution;

  /** One address lookup of a Resolution, the context its replies carry: the replies of the two lookups are told apart. */
  struct AddressLookup
  {
    Resolution* resolution{ nullptr };
    bool isOtherFamily{ false };
  };

  struct Resolution
  {
    Resolution() = default;
    Resolution( const Resolution& ) = delete;
    Resolution& operator=( const Resolution& ) = delete;

    Private* owner{ nullptr };
    quint64 id{ 0 };
    QString instanceName;
    quint16 port{ 0 };
    QByteArray txtRecord;
    uint32_t interfaceIndex{ 0 };
    QByteArray hostTarget;
    bool isIPv6First{ false };
    Operation resolve;
    Operation addresses;
    Operation otherFamilyAddresses;
    AddressLookup firstLookup{ this, false };
    AddressLookup otherFamilyLookup{ this, true };
    bool hasFoundAddress{ false };
    bool hasTriedOtherFamily{ false };
    bool isFinished{ false };
  };

  explicit Private( BonjourBackend& backend ) : q( backend ) {}

  static void DNSSD_API onRegisterReply( DNSServiceRef, DNSServiceFlags, DNSServiceErrorType error, const char* name, const char*, const char*, void* context );
  static void DNSSD_API onBrowseReply( DNSServiceRef, DNSServiceFlags flags, uint32_t interface_index, DNSServiceErrorType error,
                                       const char* name, const char* type, const char* domain, void* context );
  static void DNSSD_API onResolveReply( DNSServiceRef, DNSServiceFlags, uint32_t interface_index, DNSServiceErrorType error,
                                        const char*, const char* host_target, uint16_t port, uint16_t txt_length, const unsigned char* txt_record, void* context );
  static void DNSSD_API onAddressReply( DNSServiceRef, DNSServiceFlags flags, uint32_t, DNSServiceErrorType error,
                                        const char*, const struct sockaddr* address, uint32_t, void* context );

  void startResolution( const char* name, const char* type, const char* domain, uint32_t interface_index );

  /** @brief Starts looking up resolution's host in one family (IPv6 when ipv6) into operation; false if the request could not start. */
  bool startAddressLookup( AddressLookup& lookup, bool ipv6, Operation& operation );

  /** @brief Looks up the other family once the preferred one gave no address; finishes the resolution when that was already tried. */
  void lookUpOtherFamily( quint64 id );

  /** @brief Marks a resolution done and releases it on a later turn -- see Operation's class comment. */
  void finishResolution( quint64 id );

  /**
   * @brief request's connection to the daemon broke: on a later turn (never inside its own reply) it is released and the observer told.
   *
   * Reported once: a broken request is no longer running when a second
   * sign of the same break (the callback's error, then the processing's)
   * comes to the queue.
   */
  void requestBroken( BonjourObserverInterface::Request request, bool policy_denied = false );

  BonjourBackend& q;
  BonjourObserverInterface* observer{ nullptr };
  Operation registration;
  Operation browsing;
  QHash<quint64, Resolution*> resolutions;
  quint64 nextResolutionId{ 1 };
  bool preferIPv6{ false };
};

BonjourBackend::BonjourBackend( QObject* parent )
  : QObject( parent )
  , mp( std::make_unique<Private>( *this ) )
{
  setObjectName( "BonjourBackend" );
}

BonjourBackend::~BonjourBackend()
{
  mp->browsing.end();
  mp->registration.end();
  qDeleteAll( mp->resolutions );
  mp->resolutions.clear();
}

void BonjourBackend::setObserver( BonjourObserverInterface* observer )
{
  mp->observer = observer;
}

bool BonjourBackend::registerService( const QString& instance_name, quint16 port, const QByteArray& txt_record )
{
  unregisterService();

  DNSServiceRef ref = nullptr;
  const QByteArray name = instance_name.toUtf8();
  const DNSServiceErrorType error = DNSServiceRegister( &ref, 0, kDNSServiceInterfaceIndexAny, name.constData(), c_serviceType, nullptr, nullptr,
                                                        qToBigEndian( port ), static_cast<uint16_t>( txt_record.size() ), txt_record.constData(),
                                                        &Private::onRegisterReply, mp.get() );
  if( error != kDNSServiceErr_NoError )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to register" << c_serviceType << "on port" << port << "-- error" << error;
    return false;
  }
  return mp->registration.begin( ref, this, "registration", [ this ]() { mp->requestBroken( BonjourObserverInterface::Request::Registration ); } );
}

void BonjourBackend::unregisterService()
{
  mp->registration.end();
}

bool BonjourBackend::startBrowsing()
{
  stopBrowsing();

  DNSServiceRef ref = nullptr;
  const DNSServiceErrorType error = DNSServiceBrowse( &ref, 0, kDNSServiceInterfaceIndexAny, c_serviceType, nullptr, &Private::onBrowseReply, mp.get() );
  if( error != kDNSServiceErr_NoError )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "unable to browse" << c_serviceType << "-- error" << error;
    return false;
  }
  return mp->browsing.begin( ref, this, "browsing", [ this ]() { mp->requestBroken( BonjourObserverInterface::Request::Browsing ); } );
}

void BonjourBackend::stopBrowsing()
{
  mp->browsing.end();
  const QList<quint64> ids = mp->resolutions.keys();
  for( quint64 id : ids )
    mp->finishResolution( id );
}

void BonjourBackend::setPreferIPv6( bool prefer_ipv6 )
{
  mp->preferIPv6 = prefer_ipv6;
}

void DNSSD_API BonjourBackend::Private::onRegisterReply( DNSServiceRef, DNSServiceFlags, DNSServiceErrorType error, const char* name, const char*, const char*, void* context )
{
  auto* self = static_cast<Private*>( context );
  if( error != kDNSServiceErr_NoError )
  {
    qCWarning( lcNetwork ) << qPrintable( self->q.objectName() ) << "registration failed, error" << error;
    self->requestBroken( BonjourObserverInterface::Request::Registration, error == c_policyDenied );
    return;
  }
  if( self->observer )
    self->observer->onServiceRegistered( QString::fromUtf8( name ) );
}

void DNSSD_API BonjourBackend::Private::onBrowseReply( DNSServiceRef, DNSServiceFlags flags, uint32_t interface_index, DNSServiceErrorType error,
                                                       const char* name, const char* type, const char* domain, void* context )
{
  auto* self = static_cast<Private*>( context );
  if( error != kDNSServiceErr_NoError )
  {
    qCWarning( lcNetwork ) << qPrintable( self->q.objectName() ) << "browsing reported error" << error;
    self->requestBroken( BonjourObserverInterface::Request::Browsing, error == c_policyDenied );
    return;
  }
  if( !( flags & kDNSServiceFlagsAdd ) )
    return; // an instance went away: nothing to undo, its links report their own end

  self->startResolution( name, type, domain, interface_index );
}

void BonjourBackend::Private::startResolution( const char* name, const char* type, const char* domain, uint32_t interface_index )
{
  auto* resolution = new Resolution();
  resolution->owner = this;
  resolution->id = nextResolutionId++;
  resolution->instanceName = QString::fromUtf8( name );
  resolutions.insert( resolution->id, resolution );

  const quint64 id = resolution->id;
  DNSServiceRef ref = nullptr;
  const DNSServiceErrorType error = DNSServiceResolve( &ref, 0, interface_index, name, type, domain, &Private::onResolveReply, resolution );
  if( error != kDNSServiceErr_NoError || !resolution->resolve.begin( ref, &q, "resolve" ) )
  {
    qCWarning( lcNetwork ) << qPrintable( q.objectName() ) << "unable to resolve" << qPrintable( resolution->instanceName ) << "-- error" << error;
    finishResolution( id );
    return;
  }

  QTimer::singleShot( c_resolveTimeoutMs, &q, [ this, id ]() { finishResolution( id ); } );
}

void BonjourBackend::Private::finishResolution( quint64 id )
{
  Resolution* resolution = resolutions.value( id, nullptr );
  if( !resolution || resolution->isFinished )
    return;

  resolution->isFinished = true;
  QTimer::singleShot( 0, &q, [ this, id ]() { delete resolutions.take( id ); } );
}

void BonjourBackend::Private::requestBroken( BonjourObserverInterface::Request request, bool policy_denied )
{
  QTimer::singleShot( 0, &q, [ this, request, policy_denied ]()
  {
    const bool is_registration = request == BonjourObserverInterface::Request::Registration;
    if( !( is_registration ? registration : browsing ).isRunning() )
      return; // already released, or ended by its owner meanwhile
    qCWarning( lcNetwork ) << qPrintable( q.objectName() ) << "lost its" << ( is_registration ? "registration" : "browsing" ) << "-- released";
    if( is_registration )
      registration.end();
    else
      q.stopBrowsing();
    if( observer )
      observer->onRequestFailed( request, policy_denied );
  } );
}

void DNSSD_API BonjourBackend::Private::onResolveReply( DNSServiceRef, DNSServiceFlags, uint32_t interface_index, DNSServiceErrorType error,
                                                        const char*, const char* host_target, uint16_t port, uint16_t txt_length, const unsigned char* txt_record, void* context )
{
  auto* resolution = static_cast<Resolution*>( context );
  if( resolution->isFinished || resolution->addresses.isRunning() || resolution->hasTriedOtherFamily )
    return;

  Private* self = resolution->owner;
  if( error != kDNSServiceErr_NoError )
  {
    qCWarning( lcNetwork ) << qPrintable( self->q.objectName() ) << "unable to resolve" << qPrintable( resolution->instanceName ) << "-- error" << error;
    self->finishResolution( resolution->id );
    return;
  }

  resolution->port = qFromBigEndian( port );
  resolution->txtRecord = QByteArray( reinterpret_cast<const char*>( txt_record ), txt_length );
  resolution->interfaceIndex = interface_index;
  resolution->hostTarget = QByteArray( host_target );
  resolution->isIPv6First = self->preferIPv6;

  const quint64 id = resolution->id;
  if( !self->startAddressLookup( resolution->firstLookup, resolution->isIPv6First, resolution->addresses ) )
  {
    self->lookUpOtherFamily( id );
    return;
  }

  QTimer::singleShot( c_familyFallbackMs, &self->q, [ self, id ]()
  {
    const Resolution* pending = self->resolutions.value( id, nullptr );
    if( pending && !pending->isFinished && !pending->hasFoundAddress && !pending->hasTriedOtherFamily )
      self->lookUpOtherFamily( id );
  } );
}

bool BonjourBackend::Private::startAddressLookup( AddressLookup& lookup, bool ipv6, Operation& operation )
{
  const Resolution* resolution = lookup.resolution;

  // kDNSServiceFlagsReturnIntermediates: a family the host has no record of
  // answers kDNSServiceErr_NoSuchRecord at once, instead of the query just
  // waiting for a record that never comes.
  DNSServiceRef ref = nullptr;
  const DNSServiceErrorType error = DNSServiceGetAddrInfo( &ref, kDNSServiceFlagsReturnIntermediates, resolution->interfaceIndex,
                                                           ipv6 ? kDNSServiceProtocol_IPv6 : kDNSServiceProtocol_IPv4,
                                                           resolution->hostTarget.constData(), &Private::onAddressReply, &lookup );
  if( error != kDNSServiceErr_NoError || !operation.begin( ref, &q, "address lookup" ) )
  {
    qCWarning( lcNetwork ) << qPrintable( q.objectName() ) << "unable to look up the" << ( ipv6 ? "IPv6" : "IPv4" ) << "addresses of"
                            << resolution->hostTarget.constData() << "-- error" << error;
    return false;
  }
  return true;
}

void BonjourBackend::Private::lookUpOtherFamily( quint64 id )
{
  Resolution* resolution = resolutions.value( id, nullptr );
  if( !resolution || resolution->isFinished )
    return;

  if( resolution->hasTriedOtherFamily )
  {
    finishResolution( id );
    return;
  }

  // Started, never ended here: this may run inside the first lookup's own
  // reply, which must not deallocate its ref (see Operation). Both end with
  // the resolution.
  resolution->hasTriedOtherFamily = true;
  const bool ipv6 = !resolution->isIPv6First;
  qCDebug( lcNetwork ) << qPrintable( q.objectName() ) << "found no" << ( ipv6 ? "IPv4" : "IPv6" ) << "address for" << qPrintable( resolution->instanceName )
                        << "-- looking up its" << ( ipv6 ? "IPv6" : "IPv4" ) << "addresses";
  if( !startAddressLookup( resolution->otherFamilyLookup, ipv6, resolution->otherFamilyAddresses ) )
    finishResolution( id );
}

void DNSSD_API BonjourBackend::Private::onAddressReply( DNSServiceRef, DNSServiceFlags flags, uint32_t, DNSServiceErrorType error,
                                                        const char*, const struct sockaddr* address, uint32_t, void* context )
{
  const auto* lookup = static_cast<AddressLookup*>( context );
  Resolution* resolution = lookup->resolution;
  if( resolution->isFinished )
    return;

  Private* self = resolution->owner;
  const bool is_address = error == kDNSServiceErr_NoError && ( flags & kDNSServiceFlagsAdd ) && address
                          && ( address->sa_family == AF_INET || address->sa_family == AF_INET6 );
  if( is_address )
  {
    resolution->hasFoundAddress = true;
    if( self->observer )
      self->observer->onServiceResolved( resolution->instanceName, QHostAddress( address ), resolution->port, resolution->txtRecord );
  }
  else if( !resolution->hasFoundAddress )
  {
    // kDNSServiceErr_NoSuchRecord, or a failed lookup: this family has
    // nothing. The first lookup saying so again, once the other family is
    // already being looked up, changes nothing.
    if( lookup->isOtherFamily || !resolution->hasTriedOtherFamily )
      self->lookUpOtherFamily( resolution->id );
    return;
  }

  if( !( flags & kDNSServiceFlagsMoreComing ) )
    self->finishResolution( resolution->id );
}
