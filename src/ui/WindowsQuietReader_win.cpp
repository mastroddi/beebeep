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

#include "WindowsQuietReader.h"

#include <QElapsedTimer>

#include <windows.h> // before the shell and session headers, which need its types

#include <shellapi.h>
#include <wrl/client.h>
#include <wtsapi32.h>

namespace
{

using Microsoft::WRL::ComPtr;

/**
 * The Focus ("quiet hours") objects: undocumented, so declared here, in
 * vtable order, up to the last method called. Their identifiers and
 * order are those Rafael Rivera published (MIT) and Telegram Desktop
 * builds on.
 */
struct __declspec( uuid( "e813fe81-62b6-417d-b951-9d2e08486ac1" ) ) IQuietHoursProfile : IUnknown
{
  virtual HRESULT STDMETHODCALLTYPE get_DisplayName( LPWSTR* display_name ) = 0;
  virtual HRESULT STDMETHODCALLTYPE get_ProfileId( LPWSTR* profile_id ) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetSetting( int setting, int* value ) = 0;
  virtual HRESULT STDMETHODCALLTYPE PutSetting( int setting, int value ) = 0;
  virtual HRESULT STDMETHODCALLTYPE get_IsCustomizable( BOOL* result ) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetAllowedContacts( UINT32* count, LPWSTR* allowed_contacts ) = 0;
  virtual HRESULT STDMETHODCALLTYPE AddAllowedContact( LPWSTR allowed_contact ) = 0;
  virtual HRESULT STDMETHODCALLTYPE RemoveAllowedContact( LPWSTR allowed_contact ) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetAllowedApps( UINT32* count, LPWSTR** allowed_apps ) = 0;
};

struct __declspec( uuid( "6bff4732-81ec-4ffb-ae67-b6c1bc29631f" ) ) IQuietHoursSettings : IUnknown
{
  virtual HRESULT STDMETHODCALLTYPE get_UserSelectedProfile( LPWSTR* profile_id ) = 0;
  virtual HRESULT STDMETHODCALLTYPE put_UserSelectedProfile( LPWSTR profile_id ) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetProfile( LPWSTR profile_id, IQuietHoursProfile** profile ) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetAllProfileData( UINT32* count, void* data ) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetDisplayNameForProfile( LPWSTR profile_id, LPWSTR* display_name ) = 0;
  virtual HRESULT STDMETHODCALLTYPE get_QuietMomentsManager( IUnknown** manager ) = 0;
  virtual HRESULT STDMETHODCALLTYPE get_OffProfileId( LPWSTR* profile_id ) = 0;
  virtual HRESULT STDMETHODCALLTYPE get_ActiveQuietMomentProfile( LPWSTR* profile_id ) = 0;
  virtual HRESULT STDMETHODCALLTYPE put_ActiveQuietMomentProfile( LPWSTR profile_id ) = 0;
  virtual HRESULT STDMETHODCALLTYPE get_ActiveProfile( LPWSTR* profile_id ) = 0;
};

const CLSID c_quietHoursSettingsClsid = { 0xf53321fa, 0x34f8, 0x4b7f, { 0xb9, 0xa3, 0x36, 0x18, 0x77, 0xcb, 0x94, 0xcf } };

/** @brief Takes a string COM allocated, frees it, returns its text. */
[[nodiscard]] QString takeCoTaskString( LPWSTR text )
{
  if( !text )
    return QString();
  const QString result = QString::fromWCharArray( text );
  CoTaskMemFree( text );
  return result;
}

[[nodiscard]] WindowsQuietFacts::NotificationState notificationState()
{
  QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
  if( FAILED( SHQueryUserNotificationState( &state ) ) )
    return WindowsQuietFacts::NotificationState::Unread;
  const int value = static_cast<int>( state );
  if( value < static_cast<int>( WindowsQuietFacts::NotificationState::NotPresent ) || value > static_cast<int>( WindowsQuietFacts::NotificationState::App ) )
    return WindowsQuietFacts::NotificationState::Unread;
  return static_cast<WindowsQuietFacts::NotificationState>( value );
}

[[nodiscard]] bool isSessionLocked()
{
  LPWSTR buffer = nullptr;
  DWORD bytes = 0;
  if( !WTSQuerySessionInformationW( WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx, &buffer, &bytes ) || !buffer )
    return false;
  bool locked = false;
  if( bytes >= sizeof( WTSINFOEXW ) )
  {
    const auto* info = reinterpret_cast<const WTSINFOEXW*>( buffer );
    locked = info->Level == 1 && info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK;
  }
  WTSFreeMemory( buffer );
  return locked;
}

/** @brief True when app_user_model_id is among the allowed apps of the profile named profile_id. */
[[nodiscard]] bool isAllowedByProfile( IQuietHoursSettings* settings, const QString& profile_id, const QString& app_user_model_id )
{
  std::wstring id = profile_id.toStdWString();
  ComPtr<IQuietHoursProfile> profile;
  if( FAILED( settings->GetProfile( id.data(), &profile ) ) || !profile )
    return false;
  UINT32 count = 0;
  LPWSTR* apps = nullptr;
  if( FAILED( profile->GetAllowedApps( &count, &apps ) ) || !apps )
    return false;
  bool allowed = false;
  for( UINT32 i = 0; i < count; ++i )
  {
    if( takeCoTaskString( apps[i] ).compare( app_user_model_id, Qt::CaseInsensitive ) == 0 )
      allowed = true;
  }
  CoTaskMemFree( apps );
  return allowed;
}

} // namespace

struct WindowsQuietReader::Private
{
  QString appUserModelId;
  ComPtr<IQuietHoursSettings> settings;
  QElapsedTimer sinceFailedCreation;
};

WindowsQuietReader::WindowsQuietReader( const QString& app_user_model_id )
 : mp_private( std::make_unique<Private>() )
{
  mp_private->appUserModelId = app_user_model_id;
}

WindowsQuietReader::~WindowsQuietReader() = default;

WindowsQuietFacts WindowsQuietReader::read()
{
  WindowsQuietFacts facts;
  facts.notificationState = notificationState();
  facts.sessionLocked = isSessionLocked();

  if( !mp_private->settings && ( !mp_private->sinceFailedCreation.isValid() || mp_private->sinceFailedCreation.elapsed() >= c_settingsRetryMsecs ) )
  {
    if( FAILED( CoCreateInstance( c_quietHoursSettingsClsid, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS( &mp_private->settings ) ) ) )
    {
      mp_private->settings.Reset();
      mp_private->sinceFailedCreation.start();
    }
  }

  if( mp_private->settings )
  {
    LPWSTR profile_text = nullptr;
    if( SUCCEEDED( mp_private->settings->get_ActiveProfile( &profile_text ) ) )
    {
      const QString profile_id = takeCoTaskString( profile_text );
      facts.activeProfile = WindowsQuietFacts::focusProfileFromId( profile_id );
      if( facts.activeProfile == WindowsQuietFacts::FocusProfile::PriorityOnly )
        facts.allowedByProfile = isAllowedByProfile( mp_private->settings.Get(), profile_id, mp_private->appUserModelId );
    }
    else
    {
      // The object's server went away (Explorer restarted): a new one next time.
      mp_private->settings.Reset();
    }
  }
  return facts;
}
