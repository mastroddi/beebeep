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

#ifndef MM_WINDOWSQUIETREADER_H
#define MM_WINDOWSQUIETREADER_H

#include "WindowsQuietReaderInterface.h"

#include <QString>

#include <memory>

/**
 * @class WindowsQuietReader
 * @brief Windows only: reads the user notification state, the active Focus profile and the session's lock.
 *
 * - `SHQueryUserNotificationState()`: full screen, presentation, locked.
 * - The Focus profile through `IQuietHoursSettings`, the undocumented COM
 *   object behind Windows' own "Do not disturb" and Focus (its interface as
 *   Rafael Rivera described it, the one Telegram Desktop uses), created
 *   once and **held**: its creation crosses into another process (one to
 *   twenty milliseconds), a call on the held object about thirty
 *   microseconds. A creation that fails is tried again at most once every
 *   c_settingsRetryMsecs. **Its active profile, not the selected one**:
 *   a Focus session and the full-screen rule change only the active one.
 *   For a priority profile, its allowed apps are searched for our
 *   AppUserModelID.
 * - The session's lock through `WTSQuerySessionInformation()`.
 *
 * Each read costs well under a millisecond once warm, so it runs on the
 * GUI thread, in the apartment Qt opened there; nothing waits.
 */
class WindowsQuietReader : public WindowsQuietReaderInterface
{
public:
  /** @brief How long after a failed creation of the Focus object the next read tries again. */
  static constexpr qint64 c_settingsRetryMsecs = 60000;

  /** @param app_user_model_id Our AppUserModelID, looked for among a priority profile's allowed apps. */
  explicit WindowsQuietReader( const QString& app_user_model_id );
  ~WindowsQuietReader() override;

  WindowsQuietReader( const WindowsQuietReader& ) = delete;
  WindowsQuietReader& operator=( const WindowsQuietReader& ) = delete;
  WindowsQuietReader( WindowsQuietReader&& ) = delete;
  WindowsQuietReader& operator=( WindowsQuietReader&& ) = delete;

  [[nodiscard]] WindowsQuietFacts read() override;

private:
  struct Private; // the COM object, kept out of this header with windows.h
  std::unique_ptr<Private> mp_private;
};

#endif // MM_WINDOWSQUIETREADER_H
