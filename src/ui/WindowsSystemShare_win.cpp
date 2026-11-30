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


#include "WindowsSystemShare.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFileInfo>
#include <QWindow>

// unknwn.h before C++/WinRT: its com_ptr then speaks classic COM (IDataTransferManagerInterop).
#include <unknwn.h>
#include <shobjidl_core.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.h>

#include <map>
#include <vector>

namespace
{

namespace data_transfer = winrt::Windows::ApplicationModel::DataTransfer;
namespace storage = winrt::Windows::Storage;
using winrt::Windows::Foundation::AsyncStatus;
using winrt::Windows::Foundation::IAsyncOperation;

/** @brief What every log line of this class starts with: it is no QObject, so it has no objectName(). */
constexpr const char* c_logName = "WindowsSystemShare";

/** @brief A Windows Runtime error as one line for the log. */
[[nodiscard]] QString describe( const winrt::hresult_error& error )
{
  return QStringLiteral( "0x%1 %2" )
    .arg( static_cast<quint32>( error.code() ), 8, 16, QLatin1Char( '0' ) )
    .arg( QString::fromWCharArray( error.message().c_str() ) );
}

/** @brief Completes a request's deferral; the request may already be gone (the sheet closed). */
void complete( const data_transfer::DataRequestDeferral& deferral ) noexcept
{
  try
  {
    deferral.Complete();
  }
  catch( ... )
  {
    // Nobody waits for it any more.
  }
}

} // anonymous namespace

struct WindowsSystemShare::Private
{
  /** A window's DataTransferManager, with the handler registered on it. */
  struct Registration
  {
    data_transfer::DataTransferManager manager{ nullptr };
    winrt::event_token dataRequested;
  };

  std::map<HWND, Registration> registrations;
  std::map<HWND, QString> pendingPaths; // the file, with native separators, each window's next request is for

  /** @brief Windows asks a window for what to share: the file recorded for it, through a deferral. Runs on the window's thread. */
  void onDataRequested( HWND hwnd, const data_transfer::DataRequestedEventArgs& arguments )
  {
    const auto pending = pendingPaths.find( hwnd );
    if( pending == pendingPaths.end() )
    {
      qCWarning( lcUi ) << c_logName << "a share request with no file recorded for its window: nothing offered";
      return;
    }
    const QString path = pending->second;
    pendingPaths.erase( pending );

    data_transfer::DataRequestDeferral deferral{ nullptr };
    try
    {
      const data_transfer::DataRequest request = arguments.Request();
      request.Data().Properties().Title( winrt::hstring( QFileInfo( path ).fileName().toStdWString() ) );
      deferral = request.GetDeferral();
      // Completed comes on a thread of the pool: it touches only its own copies, never this object.
      storage::StorageFile::GetFileFromPathAsync( winrt::hstring( path.toStdWString() ) ).Completed(
        [ request, deferral, path ]( const IAsyncOperation<storage::StorageFile>& operation, AsyncStatus status )
      {
        try
        {
          if( status == AsyncStatus::Completed )
          {
            std::vector<storage::IStorageItem> items{ operation.GetResults() };
            request.Data().SetStorageItems( winrt::single_threaded_vector( std::move( items ) ) );
          }
          else
          {
            qCWarning( lcUi ) << c_logName << "the file could not be opened for the sheet:" << qPrintable( LogText::path( path ) )
                              << "-- status" << static_cast<int>( status );
          }
        }
        catch( const winrt::hresult_error& error )
        {
          qCWarning( lcUi ) << c_logName << "the file could not be handed to the sheet:" << qPrintable( LogText::path( path ) ) << "--" << describe( error );
        }
        complete( deferral );
      } );
    }
    catch( const winrt::hresult_error& error )
    {
      qCWarning( lcUi ) << c_logName << "the share request could not be answered:" << qPrintable( LogText::path( path ) ) << "--" << describe( error );
      if( deferral )
        complete( deferral );
    }
  }
};

WindowsSystemShare::WindowsSystemShare()
 : mp_private( std::make_unique<Private>() )
{
}

WindowsSystemShare::~WindowsSystemShare()
{
  for( auto& entry : mp_private->registrations )
  {
    try
    {
      entry.second.manager.DataRequested( entry.second.dataRequested );
    }
    catch( ... )
    {
      // The window is gone, and its manager with it: nothing left to revoke.
    }
  }
}

void WindowsSystemShare::share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
                                std::function<void( const QString& error )> done )
{
  Q_UNUSED( mime_type )   // Windows reads the type from the StorageFile
  Q_UNUSED( anchor_rect ) // Windows places its sheet itself
  if( !window )
  {
    if( done )
      done( QStringLiteral( "no window to show the sheet in" ) );
    return;
  }

  const HWND hwnd = reinterpret_cast<HWND>( window->winId() );
  QString error;
  try
  {
    const auto interop = winrt::get_activation_factory<data_transfer::DataTransferManager, IDataTransferManagerInterop>();
    if( !mp_private->registrations.contains( hwnd ) )
    {
      Private::Registration registration;
      winrt::check_hresult( interop->GetForWindow( hwnd, winrt::guid_of<data_transfer::DataTransferManager>(), winrt::put_abi( registration.manager ) ) );
      Private* p_private = mp_private.get();
      registration.dataRequested = registration.manager.DataRequested(
        [ p_private, hwnd ]( const data_transfer::DataTransferManager&, const data_transfer::DataRequestedEventArgs& arguments )
      {
        p_private->onDataRequested( hwnd, arguments );
      } );
      mp_private->registrations.emplace( hwnd, registration );
    }
    mp_private->pendingPaths[ hwnd ] = QDir::toNativeSeparators( file_path );
    winrt::check_hresult( interop->ShowShareUIForWindow( hwnd ) );
  }
  catch( const winrt::hresult_error& hresult )
  {
    mp_private->pendingPaths.erase( hwnd );
    error = describe( hresult );
  }
  if( done )
    done( error );
}
