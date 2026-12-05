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

#include "WindowsToastNotifier.h"
#include "Log.h"
#include "ToastActivator.h"
#include "ToastLaunchArgument.h"
#include "ToastShortcut.h"
#include "WindowsToastXml.h"

#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Notifications.h>

#include <map>
#include <optional>

namespace
{

namespace notifications = winrt::Windows::UI::Notifications;

/** HRESULT_FROM_WIN32( ERROR_NOT_FOUND ): what ToastNotifier::Setting() throws for an id Windows has no switch for. */
constexpr quint32 c_elementNotFound = 0x80070490;

/** @brief A Windows Runtime error as one line for the log. */
[[nodiscard]] QString describe( const winrt::hresult_error& error )
{
  return QStringLiteral( "0x%1 %2" )
    .arg( static_cast<quint32>( error.code() ), 8, 16, QLatin1Char( '0' ) )
    .arg( QString::fromWCharArray( error.message().c_str() ) );
}

} // anonymous namespace

struct WindowsToastNotifier::Private
{
  /** A toast shown, with its handlers, kept while its click may come. */
  struct KeptToast
  {
    notifications::ToastNotification toast{ nullptr };
    QUuid messageUuid;
    winrt::event_token activated;
    winrt::event_token dismissed;
    winrt::event_token failed;
  };

  QString appUserModelId;
  QStringList shortcutPaths;
  bool shortcutFound{ false };
  QElapsedTimer sinceShortcutRead;
  std::optional<notifications::ToastNotifier> notifier;
  std::map<quint64, KeptToast> toasts; // in showing order: the oldest first
  quint64 nextToastKey{ 1 };

  /** @brief Withdraws a kept toast's handlers: Windows reports nothing more of it. */
  static void withdraw( KeptToast& kept ) noexcept
  {
    try
    {
      kept.toast.Activated( kept.activated );
      kept.toast.Dismissed( kept.dismissed );
      kept.toast.Failed( kept.failed );
    }
    catch( ... )
    {
      // Nothing to withdraw from any more.
    }
  }
};

WindowsToastNotifier::WindowsToastNotifier( const QString& app_user_model_id, const QStringList& shortcut_paths, DesktopNotifier* p_fallback, QObject* parent )
 : DesktopNotifier( parent ),
   mp_private( std::make_unique<Private>() ),
   mp_fallback( p_fallback )
{
  setObjectName( QStringLiteral( "WindowsToastNotifier" ) );
  mp_private->appUserModelId = app_user_model_id;
  mp_private->shortcutPaths = shortcut_paths;
  refreshShortcut();
  if( mp_fallback )
    connect( mp_fallback, &DesktopNotifier::clicked, this, &DesktopNotifier::clicked );
}

WindowsToastNotifier::~WindowsToastNotifier()
{
  for( auto& entry : mp_private->toasts )
    Private::withdraw( entry.second );
}

void WindowsToastNotifier::show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  refreshShortcut();
  if( !mp_private->shortcutFound )
  {
    showOnFallback( title, text, chat_id, message_uuid );
    return;
  }

  try
  {
    winrt::Windows::Data::Xml::Dom::XmlDocument document;
    document.LoadXml( WindowsToastXml::build( title, text, ToastLaunchArgument::build( chat_id, message_uuid ), systemSoundForNext() ).toStdWString() );
    Private::KeptToast kept;
    kept.toast = notifications::ToastNotification( document );
    kept.messageUuid = message_uuid;
    if( const QString tag = toastTag( message_uuid ); !tag.isEmpty() )
    {
      kept.toast.Tag( tag.toStdWString() );
      kept.toast.Group( c_toastGroup );
    }

    // Windows calls these on a thread of its own: each one only queues to this object's thread.
    const quint64 key = mp_private->nextToastKey++;
    kept.activated = kept.toast.Activated( [ this, key ]( const notifications::ToastNotification&, const winrt::Windows::Foundation::IInspectable& event_arguments )
    {
      QString argument;
      if( const auto activated = event_arguments.try_as<notifications::ToastActivatedEventArgs>() )
        argument = QString::fromWCharArray( activated.Arguments().c_str() );
      QMetaObject::invokeMethod( this, [ this, key, argument ]() { onToastActivated( key, argument ); }, Qt::QueuedConnection );
    } );
    kept.dismissed = kept.toast.Dismissed( [ this, key ]( const notifications::ToastNotification&, const notifications::ToastDismissedEventArgs& )
    {
      QMetaObject::invokeMethod( this, [ this, key ]() { onToastGone( key ); }, Qt::QueuedConnection );
    } );
    kept.failed = kept.toast.Failed( [ this, key ]( const notifications::ToastNotification&, const notifications::ToastFailedEventArgs& event_arguments )
    {
      const auto code = static_cast<quint32>( event_arguments.ErrorCode().value );
      QMetaObject::invokeMethod( this, [ this, key, code ]()
      {
        qCWarning( lcUi ) << qPrintable( objectName() ) << "toast" << key << "failed:" << Qt::hex << code;
        onToastGone( key );
      }, Qt::QueuedConnection );
    } );

    if( !mp_private->notifier )
      mp_private->notifier = notifications::ToastNotificationManager::CreateToastNotifier( mp_private->appUserModelId.toStdWString() );
    mp_private->notifier->Show( kept.toast );

    mp_private->toasts.emplace( key, std::move( kept ) );
    while( static_cast<int>( mp_private->toasts.size() ) > c_maximumKeptToasts )
    {
      Private::withdraw( mp_private->toasts.begin()->second );
      mp_private->toasts.erase( mp_private->toasts.begin() );
    }
    m_lastWentToFallback = false;
  }
  catch( const winrt::hresult_error& error )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "Windows refused the toast:" << qPrintable( describe( error ) ) << "-- the tray shows it";
    showOnFallback( title, text, chat_id, message_uuid );
  }
}

bool WindowsToastNotifier::playsItsOwnSound() const noexcept
{
  return m_lastWentToFallback && mp_fallback && mp_fallback->playsItsOwnSound();
}

bool WindowsToastNotifier::canPlaySystemSound() const noexcept
{
  return !m_lastWentToFallback; // the toast's default sound; the tray's balloon has none of its own
}

QString WindowsToastNotifier::toastTag( const QUuid& message_uuid )
{
  return message_uuid.isNull() ? QString() : message_uuid.toString( QUuid::WithoutBraces );
}

void WindowsToastNotifier::withdraw( const QUuid& message_uuid )
{
  if( mp_fallback )
    mp_fallback->withdraw( message_uuid );
  const QString tag = toastTag( message_uuid );
  if( tag.isEmpty() )
    return;
  for( auto it = mp_private->toasts.begin(); it != mp_private->toasts.end(); )
  {
    if( it->second.messageUuid != message_uuid )
    {
      ++it;
      continue;
    }
    Private::withdraw( it->second );
    it = mp_private->toasts.erase( it );
  }
  // **Deliberately whenever toasts are shown, kept or not**: a toast whose banner timed out is no longer kept, yet sits in
  // the notification center until taken back. Windows answers nothing for a tag it does not hold.
  if( !mp_private->shortcutFound )
    return;
  try
  {
    notifications::ToastNotificationManager::History().Remove( tag.toStdWString(), c_toastGroup, mp_private->appUserModelId.toStdWString() );
    qCDebug( lcUi ) << qPrintable( objectName() ) << "asked Windows to withdraw the toast of message" << qPrintable( tag );
  }
  catch( const winrt::hresult_error& error )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not withdraw the toast of message" << qPrintable( tag ) << ":" << qPrintable( describe( error ) );
  }
}

bool WindowsToastNotifier::isShortcutFound() const noexcept
{
  return mp_private->shortcutFound;
}

int WindowsToastNotifier::keptCount() const noexcept
{
  return static_cast<int>( mp_private->toasts.size() );
}

void WindowsToastNotifier::refreshShortcut()
{
  if( mp_private->sinceShortcutRead.isValid() && mp_private->sinceShortcutRead.elapsed() < c_shortcutRecheckMsecs )
    return;

  const bool found = ToastShortcut::anyCarries( mp_private->shortcutPaths, mp_private->appUserModelId );
  mp_private->sinceShortcutRead.start();
  if( found != mp_private->shortcutFound || !mp_private->notifier )
    qCDebug( lcUi ) << qPrintable( objectName() ) << ( found ? "finds the shortcut carrying" : "finds no shortcut carrying" ) << mp_private->appUserModelId
                    << ( found ? "-- notifications as toasts" : "-- notifications in the tray" );
  mp_private->shortcutFound = found;
}

bool WindowsToastNotifier::reachesThePerson()
{
  refreshShortcut();
  if( !mp_private->shortcutFound )
    return false;
  try
  {
    if( !mp_private->notifier )
      mp_private->notifier = notifications::ToastNotificationManager::CreateToastNotifier( mp_private->appUserModelId.toStdWString() );
    const notifications::NotificationSetting setting = mp_private->notifier->Setting();
    if( setting == notifications::NotificationSetting::Enabled )
      return true;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "Windows does not show our toasts now -- setting" << static_cast<int>( setting );
    return false;
  }
  catch( const winrt::hresult_error& error )
  {
    // **Deliberately Enabled when Windows knows no switch for our id**: it makes one at the id's first toast, and
    // loses it at an uninstall -- every fresh installation starts without it. Nobody can have turned off a switch
    // Settings does not list; taking this for "no" would never show the toast that makes it.
    if( static_cast<quint32>( error.code() ) == c_elementNotFound )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "Windows has no switch for our toasts yet -- the first toast makes it";
      return true;
    }
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not read whether Windows shows our toasts:" << qPrintable( describe( error ) );
    return false;
  }
}

void WindowsToastNotifier::showOnFallback( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  m_lastWentToFallback = true;
  if( mp_fallback )
    mp_fallback->show( title, text, chat_id, message_uuid );
}

void WindowsToastNotifier::setActivator( ToastActivator* p_activator )
{
  if( !p_activator )
    return;
  connect( p_activator, &ToastActivator::activated, this, &WindowsToastNotifier::handleClick );
  for( const QString& argument : p_activator->takePending() )
    handleClick( argument );
}

void WindowsToastNotifier::onToastActivated( quint64 toast_key, const QString& argument )
{
  onToastGone( toast_key );
  handleClick( argument );
}

void WindowsToastNotifier::handleClick( const QString& argument )
{
  if( argument == m_lastClickArgument && m_sinceLastClick.isValid() && m_sinceLastClick.elapsed() < c_duplicateClickMsecs )
    return; // the same click, reported by the toast and by the activator
  m_lastClickArgument = argument;
  m_sinceLastClick.start();

  VNumber chat_id = ID_INVALID;
  QUuid message_uuid;
  if( !ToastLaunchArgument::parse( argument, &chat_id, &message_uuid ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "ignores a toast click whose argument is not ours:" << argument.left( 80 );
    return;
  }
  emit clicked( chat_id, message_uuid );
}

void WindowsToastNotifier::onToastGone( quint64 toast_key )
{
  const auto it = mp_private->toasts.find( toast_key );
  if( it == mp_private->toasts.end() )
    return;
  Private::withdraw( it->second );
  mp_private->toasts.erase( it );
}
