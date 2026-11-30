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


#include "WindowsWindowGrabber.h"

#include <QRect>

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h> // before dwmapi.h, which needs its types

#include <dwmapi.h>

#include <algorithm>
#include <string>

namespace
{

/** @brief PrintWindow's flag for the content DirectComposition draws (a browser, a video, Qt Quick); not in every SDK's headers. */
constexpr UINT c_printWindowRenderFullContent = 0x00000002;

[[nodiscard]] QString titleOf( HWND hwnd )
{
  const int length = GetWindowTextLengthW( hwnd );
  if( length <= 0 )
    return QString();
  std::wstring buffer( static_cast<size_t>( length ) + 1, L'\0' );
  const int copied = GetWindowTextW( hwnd, buffer.data(), length + 1 );
  buffer.resize( static_cast<size_t>( std::max( 0, copied ) ) );
  return QString::fromStdWString( buffer ).trimmed();
}

/** @brief What Windows draws of hwnd, without the invisible resize border; its whole rectangle when DWM does not say. */
[[nodiscard]] RECT frameOf( HWND hwnd )
{
  RECT frame{};
  if( FAILED( DwmGetWindowAttribute( hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof( frame ) ) ) )
    GetWindowRect( hwnd, &frame );
  return frame;
}

[[nodiscard]] bool isCloaked( HWND hwnd )
{
  DWORD cloaked = 0;
  return SUCCEEDED( DwmGetWindowAttribute( hwnd, DWMWA_CLOAKED, &cloaked, sizeof( cloaked ) ) ) && cloaked != 0;
}

[[nodiscard]] bool isPickable( HWND hwnd )
{
  if( !IsWindowVisible( hwnd ) || IsIconic( hwnd ) || isCloaked( hwnd ) || IsHungAppWindow( hwnd ) )
    return false;
  const LONG_PTR ex_style = GetWindowLongPtrW( hwnd, GWL_EXSTYLE );
  const bool on_taskbar = ( ex_style & WS_EX_APPWINDOW ) != 0;
  if( ( ex_style & WS_EX_TOOLWINDOW ) != 0 && !on_taskbar )
    return false;
  if( GetWindow( hwnd, GW_OWNER ) != nullptr && !on_taskbar )
    return false;
  const RECT frame = frameOf( hwnd );
  return frame.right > frame.left && frame.bottom > frame.top;
}

/**
 * @brief The calling thread made per-monitor DPI aware while it lives, its own awareness given back after.
 *
 * **Deliberately per grab, not trusted from the process**: DWM gives the frame in physical pixels whatever the
 * caller is, while GetWindowRect and PrintWindow answer a caller that is not DPI aware in scaled pixels; at 150 %
 * the crop then cut a third of the window away. Made aware, all three speak physical pixels.
 */
class PhysicalPixels
{
public:
  PhysicalPixels() noexcept : m_previous( SetThreadDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ) ) {}
  ~PhysicalPixels()
  {
    if( m_previous != nullptr )
      SetThreadDpiAwarenessContext( m_previous );
  }
  PhysicalPixels( const PhysicalPixels& ) = delete;
  PhysicalPixels& operator=( const PhysicalPixels& ) = delete;
  PhysicalPixels( PhysicalPixels&& ) = delete;
  PhysicalPixels& operator=( PhysicalPixels&& ) = delete;

private:
  DPI_AWARENESS_CONTEXT m_previous;
};

struct Listing
{
  DWORD exceptProcessId = 0;
  QList<ScreenshotWindow> windows;
};

BOOL CALLBACK collect( HWND hwnd, LPARAM data )
{
  Listing& listing = *reinterpret_cast<Listing*>( data );
  if( listing.exceptProcessId != 0 )
  {
    DWORD process_id = 0;
    GetWindowThreadProcessId( hwnd, &process_id );
    if( process_id == listing.exceptProcessId )
      return TRUE;
  }
  if( !isPickable( hwnd ) )
    return TRUE;
  const QString title = titleOf( hwnd );
  if( title.isEmpty() )
    return TRUE;
  listing.windows.append( ScreenshotWindow{ QString::number( reinterpret_cast<quintptr>( hwnd ), 16 ), title } );
  return TRUE;
}

} // namespace

QList<ScreenshotWindow> WindowsWindowGrabber::windows( quint32 except_process_id )
{
  Listing listing;
  listing.exceptProcessId = except_process_id;
  EnumWindows( collect, reinterpret_cast<LPARAM>( &listing ) );
  return listing.windows;
}

QImage WindowsWindowGrabber::grab( const QString& window_id, QString* error )
{
  bool ok = false;
  const HWND hwnd = reinterpret_cast<HWND>( static_cast<quintptr>( window_id.toULongLong( &ok, 16 ) ) );
  if( !ok || hwnd == nullptr || !IsWindow( hwnd ) )
  {
    *error = QStringLiteral( "the window is gone" );
    return QImage();
  }
  if( IsIconic( hwnd ) )
  {
    *error = QStringLiteral( "the window is minimized" );
    return QImage();
  }
  const PhysicalPixels physical_pixels;
  RECT window_rect{};
  GetWindowRect( hwnd, &window_rect );
  const int width = window_rect.right - window_rect.left;
  const int height = window_rect.bottom - window_rect.top;
  if( width <= 0 || height <= 0 )
  {
    *error = QStringLiteral( "the window has no area" );
    return QImage();
  }

  HDC screen_dc = GetDC( nullptr );
  HDC memory_dc = CreateCompatibleDC( screen_dc );
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof( info.bmiHeader );
  info.bmiHeader.biWidth = width;
  info.bmiHeader.biHeight = -height; // top-down, as QImage
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  HBITMAP bitmap = CreateDIBSection( screen_dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0 );
  QImage picture;
  if( bitmap != nullptr )
  {
    HGDIOBJ previous = SelectObject( memory_dc, bitmap );
    // **Deliberately once per grab, never the state of the window**: nothing says whether the compositor has drawn it, and
    // PrintWindow gives a window it has not drawn yet all black, with success. One composition pass, about 17 ms, is what a
    // window shown a moment ago needs.
    DwmFlush();
    if( PrintWindow( hwnd, memory_dc, c_printWindowRenderFullContent ) )
    {
      const RECT frame = frameOf( hwnd );
      const QRect drawn = QRect( frame.left - window_rect.left, frame.top - window_rect.top, frame.right - frame.left, frame.bottom - frame.top )
                            .intersected( QRect( 0, 0, width, height ) );
      // The bitmap goes with the device context: the picture is a copy.
      picture = QImage( static_cast<const uchar*>( bits ), width, height, width * 4, QImage::Format_RGB32 ).copy( drawn );
    }
    else
      *error = QStringLiteral( "PrintWindow failed (%1)" ).arg( GetLastError() );
    SelectObject( memory_dc, previous );
    DeleteObject( bitmap );
  }
  else
    *error = QStringLiteral( "no bitmap of %1x%2" ).arg( width ).arg( height );
  DeleteDC( memory_dc );
  ReleaseDC( nullptr, screen_dc );
  return picture;
}
