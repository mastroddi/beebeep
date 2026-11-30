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

#include "WindowsCommunicationDevice.h"
#include "AudioLog.h"

#include <QString>

#include <mmdeviceapi.h>
#include <objbase.h>
#include <wrl/client.h>

QByteArray WindowsCommunicationDevice::defaultId( QAudioDevice::Mode mode )
{
  // COM for this question only: a thread already in another apartment (RPC_E_CHANGED_MODE) is still in COM, and is left as it was.
  const HRESULT entered = CoInitializeEx( nullptr, COINIT_MULTITHREADED );
  const bool leave = SUCCEEDED( entered );
  QByteArray id;
  {
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    HRESULT result = CoCreateInstance( __uuidof( MMDeviceEnumerator ), nullptr, CLSCTX_ALL, IID_PPV_ARGS( enumerator.GetAddressOf() ) );
    Microsoft::WRL::ComPtr<IMMDevice> device;
    if( SUCCEEDED( result ) )
      result = enumerator->GetDefaultAudioEndpoint( mode == QAudioDevice::Input ? eCapture : eRender, eCommunications, device.GetAddressOf() );
    LPWSTR endpoint_id = nullptr;
    if( SUCCEEDED( result ) )
      result = device->GetId( &endpoint_id );
    if( SUCCEEDED( result ) && endpoint_id != nullptr )
      id = QString::fromWCharArray( endpoint_id ).toUtf8();
    else if( result != HRESULT_FROM_WIN32( ERROR_NOT_FOUND ) ) // no device at all is an answer, not a failure
      qCWarning( lcAudio ) << "WindowsCommunicationDevice: Windows did not name its default communication"
                           << ( mode == QAudioDevice::Input ? "microphone" : "speaker" ) << "( HRESULT" << Qt::hex << static_cast<unsigned long>( result ) << ")";
    CoTaskMemFree( endpoint_id );
  }
  if( leave )
    CoUninitialize();
  return id;
}
