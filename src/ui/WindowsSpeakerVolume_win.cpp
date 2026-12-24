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

#include "WindowsSpeakerVolume.h"

#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <objbase.h>
#include <wrl/client.h>

namespace
{

QString inWords( const char* whose, HRESULT result, float volume, BOOL muted )
{
  if( FAILED( result ) )
    return QStringLiteral( "%1 not told (HRESULT %2)" ).arg( QLatin1String( whose ), QString::number( static_cast<quint32>( result ), 16 ) );
  return QStringLiteral( "%1 %2%3" ).arg( QLatin1String( whose ), QString::number( static_cast<double>( volume ), 'f', 2 ), muted ? QStringLiteral( " (muted)" ) : QString() );
}

} // anonymous namespace

QString WindowsSpeakerVolume::describe( const QByteArray& device_id )
{
  // COM for this question only: a thread already in another apartment (RPC_E_CHANGED_MODE) is still in COM, and is left as it was.
  const HRESULT entered = CoInitializeEx( nullptr, COINIT_MULTITHREADED );
  const bool leave = SUCCEEDED( entered );
  QString words;
  {
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    Microsoft::WRL::ComPtr<IMMDevice> device;
    HRESULT found = CoCreateInstance( __uuidof( MMDeviceEnumerator ), nullptr, CLSCTX_ALL, IID_PPV_ARGS( enumerator.GetAddressOf() ) );
    if( SUCCEEDED( found ) )
      found = enumerator->GetDevice( reinterpret_cast<LPCWSTR>( QString::fromUtf8( device_id ).utf16() ), device.GetAddressOf() );

    // The session of this program every stream without one of its own joins, Qt's sink among them.
    Microsoft::WRL::ComPtr<IAudioSessionManager> sessions;
    Microsoft::WRL::ComPtr<ISimpleAudioVolume> ours;
    float volume = 0;
    BOOL muted = FALSE;
    HRESULT result = found;
    if( SUCCEEDED( result ) )
      result = device->Activate( __uuidof( IAudioSessionManager ), CLSCTX_ALL, nullptr, reinterpret_cast<void**>( sessions.GetAddressOf() ) );
    if( SUCCEEDED( result ) )
      result = sessions->GetSimpleAudioVolume( nullptr, 0, ours.GetAddressOf() );
    if( SUCCEEDED( result ) )
      result = ours->GetMasterVolume( &volume );
    if( SUCCEEDED( result ) )
      result = ours->GetMute( &muted );
    words = inWords( "this program", result, volume, muted );

    Microsoft::WRL::ComPtr<IAudioEndpointVolume> everyones;
    volume = 0;
    muted = FALSE;
    result = found;
    if( SUCCEEDED( result ) )
      result = device->Activate( __uuidof( IAudioEndpointVolume ), CLSCTX_ALL, nullptr, reinterpret_cast<void**>( everyones.GetAddressOf() ) );
    if( SUCCEEDED( result ) )
      result = everyones->GetMasterVolumeLevelScalar( &volume );
    if( SUCCEEDED( result ) )
      result = everyones->GetMute( &muted );
    words += QStringLiteral( ", " ) + inWords( "the speaker", result, volume, muted );
  }
  if( leave )
    CoUninitialize();
  return words;
}
