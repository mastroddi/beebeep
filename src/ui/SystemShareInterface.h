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


#ifndef MM_SYSTEMSHAREINTERFACE_H
#define MM_SYSTEMSHAREINTERFACE_H

#include <QRectF>
#include <QString>

#include <functional>

class QWindow;

/**
 * @class SystemShareInterface
 * @brief What SystemShare needs from the platform: the system's own share sheet, opened on one file.
 *
 * The same shape as MediaPickerBackendInterface: one real adapter per
 * platform that has such a sheet (AndroidSystemShare; iOS, macOS and
 * Windows each their own), one fake for the tests, and SystemShare's own
 * rules (the file still there, its type, the anchor in the window) proven
 * against the fake. Where no adapter exists the action is not shown.
 */
class SystemShareInterface
{
public:
  virtual ~SystemShareInterface() = default;

  /** @brief Whether the platform has a share sheet here. */
  [[nodiscard]] virtual bool isAvailable() const = 0;
  /**
   * @brief Opens the system's share sheet on file_path; what the person picks there, and whether anything is sent, is the system's.
   * @param file_path A local file that is whole on this device.
   * @param mime_type The file's type, never empty.
   * @param window The window the sheet belongs to; nullptr when none is known.
   * @param anchor_rect What the sheet points at, in the window's coordinates: the iPad's popover and the Mac's picker need one; empty when none is known.
   * @param done Called once, on the thread that called share(): an empty error once the sheet is open, else why it could not open, in English for the log.
   */
  virtual void share( const QString& file_path, const QString& mime_type, QWindow* window, const QRectF& anchor_rect,
                      std::function<void( const QString& error )> done ) = 0;
};

#endif // MM_SYSTEMSHAREINTERFACE_H
