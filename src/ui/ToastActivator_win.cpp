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

#include "ToastActivator.h"
#include "Log.h"

#include <QMetaMethod>
#include <QPointer>

#include <utility>

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <unknwn.h> // before winrt/base.h: it then implements classic COM interfaces too

#include <NotificationActivationCallback.h>
#include <winrt/base.h>

namespace
{

/**
 * @brief What Windows calls: hands the argument to the ToastActivator.
 *
 * Holds a QPointer, so a call that comes after the ToastActivator is gone
 * (between its revocation and COM's last call) reaches nothing.
 */
struct ActivationCallback : winrt::implements<ActivationCallback, INotificationActivationCallback>
{
  explicit ActivationCallback( ToastActivator* p_activator ) : mp_activator( p_activator ) {}

  HRESULT STDMETHODCALLTYPE Activate( LPCWSTR /*app_user_model_id*/, LPCWSTR invoked_args, const NOTIFICATION_USER_INPUT_DATA* /*data*/, ULONG /*count*/ ) noexcept override
  {
    const QString argument = invoked_args ? QString::fromWCharArray( invoked_args ) : QString();
    if( ToastActivator* p_activator = mp_activator.data() )
      p_activator->deliver( argument );
    return S_OK;
  }

  QPointer<ToastActivator> mp_activator;
};

/** @brief The class object COM asks for an ActivationCallback. */
struct ActivationCallbackFactory : winrt::implements<ActivationCallbackFactory, IClassFactory>
{
  explicit ActivationCallbackFactory( ToastActivator* p_activator ) : mp_activator( p_activator ) {}

  HRESULT STDMETHODCALLTYPE CreateInstance( IUnknown* outer, REFIID iid, void** result ) noexcept override
  {
    if( !result )
      return E_POINTER;
    *result = nullptr;
    if( outer )
      return CLASS_E_NOAGGREGATION;
    return winrt::make_self<ActivationCallback>( mp_activator.data() )->QueryInterface( iid, result );
  }

  HRESULT STDMETHODCALLTYPE LockServer( BOOL /*lock*/ ) noexcept override { return S_OK; }

  QPointer<ToastActivator> mp_activator;
};

} // anonymous namespace

struct ToastActivator::Private
{
  CLSID clsid{};
  bool clsidValid{ false };
  DWORD cookie{ 0 };
};

QString ToastActivator::beebeepClsid()
{
  return QStringLiteral( "{70B9140F-CD76-48BF-B17D-8BA0BCB09884}" );
}

ToastActivator::ToastActivator( const QString& clsid, QObject* parent )
 : QObject( parent ),
   mp_private( std::make_unique<Private>() )
{
  setObjectName( QStringLiteral( "ToastActivator" ) );
  mp_private->clsidValid = SUCCEEDED( CLSIDFromString( reinterpret_cast<LPCOLESTR>( clsid.utf16() ), &mp_private->clsid ) );
}

ToastActivator::~ToastActivator()
{
  if( mp_private->cookie )
    CoRevokeClassObject( mp_private->cookie );
}

bool ToastActivator::registerClassObject()
{
  if( mp_private->cookie )
    return true;
  if( !mp_private->clsidValid )
    return false;
  const auto factory = winrt::make<ActivationCallbackFactory>( this );
  const HRESULT result = CoRegisterClassObject( mp_private->clsid, factory.as<IUnknown>().get(), CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &mp_private->cookie );
  if( FAILED( result ) )
  {
    mp_private->cookie = 0;
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot register its class:" << Qt::hex << static_cast<quint32>( result )
                      << "-- a click in the notification center opens nothing";
    return false;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "serves the toasts' clicks";
  return true;
}

bool ToastActivator::isRegistered() const noexcept
{
  return mp_private->cookie != 0;
}

void ToastActivator::deliver( const QString& argument )
{
  QMetaObject::invokeMethod( this, [ this, argument ]()
  {
    if( isSignalConnected( QMetaMethod::fromSignal( &ToastActivator::activated ) ) )
      emit activated( argument );
    else
      m_pending.append( argument );
  }, Qt::QueuedConnection );
}

QStringList ToastActivator::takePending()
{
  return std::exchange( m_pending, {} );
}
