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

#include "ToastShortcut.h"

#include <QDir>
#include <QFileInfo>

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h> // before the shell headers, which need its types

#include <propkey.h>
#include <propvarutil.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

namespace
{

using Microsoft::WRL::ComPtr;

/**
 * @brief An apartment for the calling thread while it lives, when none was open.
 *
 * Before the application object exists nothing has opened one; on the GUI
 * thread Qt has, and this only borrows it.
 */
class ApartmentScope
{
public:
  ApartmentScope() noexcept : m_hresult( CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE ) ) {}
  ~ApartmentScope()
  {
    if( SUCCEEDED( m_hresult ) )
      CoUninitialize(); // S_FALSE too: every successful call is paired
  }
  ApartmentScope( const ApartmentScope& ) = delete;
  ApartmentScope& operator=( const ApartmentScope& ) = delete;
  ApartmentScope( ApartmentScope&& ) = delete;
  ApartmentScope& operator=( ApartmentScope&& ) = delete;

private:
  HRESULT m_hresult;
};

} // anonymous namespace

QString ToastShortcut::appUserModelId()
{
  return QStringLiteral( "net.beebeep.beebeep" );
}

bool ToastShortcut::setProcessAppUserModelId( const QString& app_user_model_id )
{
  return SUCCEEDED( SetCurrentProcessExplicitAppUserModelID( reinterpret_cast<PCWSTR>( app_user_model_id.utf16() ) ) );
}

QStringList ToastShortcut::installerShortcutPaths()
{
  PWSTR folder = nullptr;
  if( FAILED( SHGetKnownFolderPath( FOLDERID_CommonPrograms, 0, nullptr, &folder ) ) || !folder )
  {
    CoTaskMemFree( folder );
    return {};
  }
  const QDir programs( QDir::fromNativeSeparators( QString::fromWCharArray( folder ) ) );
  CoTaskMemFree( folder );
  // The two names the installer gives it (beebeep.iss, ShortcutName).
  return { programs.filePath( QStringLiteral( "BeeBEEP.lnk" ) ), programs.filePath( QStringLiteral( "BeeBEEP 6.lnk" ) ) };
}

namespace
{

/** @brief One property of the shortcut at shortcut_path as text (a string as it is, a CLSID braced in upper case); empty when absent. */
[[nodiscard]] QString shortcutProperty( const QString& shortcut_path, const PROPERTYKEY& key )
{
  if( !QFileInfo::exists( shortcut_path ) )
    return QString();

  ApartmentScope apartment;
  ComPtr<IShellLinkW> link;
  if( FAILED( CoCreateInstance( CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS( &link ) ) ) )
    return QString();
  ComPtr<IPersistFile> file;
  if( FAILED( link.As( &file ) ) || FAILED( file->Load( reinterpret_cast<LPCOLESTR>( QDir::toNativeSeparators( shortcut_path ).utf16() ), STGM_READ ) ) )
    return QString();
  ComPtr<IPropertyStore> store;
  if( FAILED( link.As( &store ) ) )
    return QString();

  PROPVARIANT value;
  PropVariantInit( &value );
  QString text;
  if( SUCCEEDED( store->GetValue( key, &value ) ) && value.vt != VT_EMPTY )
  {
    if( value.vt == VT_CLSID && value.puuid )
    {
      wchar_t braced[ 40 ] = {};
      if( StringFromGUID2( *value.puuid, braced, 40 ) > 0 )
        text = QString::fromWCharArray( braced ).toUpper();
    }
    else
    {
      // Any string type: Inno Setup writes the id as a BSTR, the shell's own API as an LPWSTR.
      PWSTR converted = nullptr;
      if( SUCCEEDED( PropVariantToStringAlloc( value, &converted ) ) && converted )
        text = QString::fromWCharArray( converted );
      CoTaskMemFree( converted );
    }
  }
  PropVariantClear( &value );
  return text;
}

} // anonymous namespace

QString ToastShortcut::appUserModelIdOf( const QString& shortcut_path )
{
  return shortcutProperty( shortcut_path, PKEY_AppUserModel_ID );
}

QString ToastShortcut::toastActivatorClsidOf( const QString& shortcut_path )
{
  return shortcutProperty( shortcut_path, PKEY_AppUserModel_ToastActivatorCLSID );
}

bool ToastShortcut::anyNamesActivator( const QStringList& shortcut_paths, const QString& clsid )
{
  if( clsid.isEmpty() )
    return false;
  for( const QString& path : shortcut_paths )
  {
    if( toastActivatorClsidOf( path ).compare( clsid, Qt::CaseInsensitive ) == 0 )
      return true;
  }
  return false;
}

bool ToastShortcut::anyCarries( const QStringList& shortcut_paths, const QString& app_user_model_id )
{
  if( app_user_model_id.isEmpty() )
    return false; // a missing shortcut reads as an empty id too
  for( const QString& path : shortcut_paths )
  {
    if( appUserModelIdOf( path ).compare( app_user_model_id, Qt::CaseInsensitive ) == 0 )
      return true;
  }
  return false;
}
