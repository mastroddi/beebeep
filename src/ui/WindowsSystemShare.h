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


#ifndef MM_WINDOWSSYSTEMSHARE_H
#define MM_WINDOWSSYSTEMSHARE_H

#include "SystemShareInterface.h"

#include <memory>

/**
 * @class WindowsSystemShare
 * @brief SystemShareInterface on Windows' share sheet: the window's DataTransferManager, offered one file.
 *
 * A desktop window reaches its DataTransferManager through
 * IDataTransferManagerInterop (GetForWindow() on the window's HWND), and
 * ShowShareUIForWindow() opens the sheet; Windows then asks for the data
 * in DataRequested, on the window's own thread -- Qt's main one. The
 * request gets the file's name as its title (without one the sheet shows
 * an error) and the file as a StorageFile, which Windows hands out only
 * asynchronously: the request's **deferral** is taken and completed once
 * the file is set, so Qt's thread never waits on it. done() is called
 * once, before share() returns: empty when ShowShareUIForWindow()
 * succeeded, else the HRESULT and its message. What fails later, inside
 * DataRequested, can only go to the log: the sheet then says itself that
 * there is nothing to share.
 *
 * **Deliberately one handler per window, for this object's life**: the
 * first share() on a window registers its DataRequested handler and keeps
 * its token, the destructor revokes it. share() only records which file
 * the window's next request is for; **a second share() before the first's
 * request came replaces the file**, and a request with no file recorded
 * (one Windows starts on its own) offers nothing.
 *
 * **Deliberately no anchor**: Windows places its sheet itself, whatever
 * the rect says. **No window, no sheet**: with a nullptr window share()
 * refuses rather than guess one.
 */
class WindowsSystemShare : public SystemShareInterface
{
public:
  WindowsSystemShare();
  ~WindowsSystemShare() override;
  WindowsSystemShare( const WindowsSystemShare& ) = delete;
  WindowsSystemShare& operator=( const WindowsSystemShare& ) = delete;
  WindowsSystemShare( WindowsSystemShare&& ) = delete;
  WindowsSystemShare& operator=( WindowsSystemShare&& ) = delete;

  [[nodiscard]] bool isAvailable() const override { return true; }
  void share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
              std::function<void( const QString& error )> done ) override;

private:
  struct Private;
  std::unique_ptr<Private> mp_private;
};

#endif // MM_WINDOWSSYSTEMSHARE_H
