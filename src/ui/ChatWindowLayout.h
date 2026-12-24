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

#ifndef MM_CHATWINDOWLAYOUT_H
#define MM_CHATWINDOWLAYOUT_H

#include "CoreTypes.h"

#include <QObject>
#include <QString>

class ChatWindowsSetting;
class QWindow;
class WindowGeometryController;

/**
 * @class ChatWindowLayout
 * @brief Desktop-only. Which chats were detached and where their windows were: "Remember the state of the windows and their position".
 *
 * A detached chat is remembered until it is attached: its window's own
 * close button does not forget it, nor does the end of BeeBEEP. **It opens
 * no window**: the chat is opened by the person, and only then goes where
 * it was.
 *
 * One group per chat in the settings file, `ChatWindowPlaces/<id>`, as
 * WindowGeometryController writes any window's: the group being there is the
 * memory, the place in it. The id is this installation's and never used
 * again for another chat.
 *
 * **With the option off nothing is remembered, and turned off it forgets
 * all**: turned on again it starts from the windows open then. So does
 * "Open every chat in its own window" turned off: the chats it had opened
 * were not detached by anybody, but for those still open.
 */
class ChatWindowLayout : public QObject
{
  Q_OBJECT

public:
  /** @brief How long a window must stay still before its place is written. */
  static constexpr int c_saveDelayMsecs = 1000;

  /**
   * @param geometry What writes and reads a window's place; must outlive this object, as setting.
   * @param setting The person's options.
   * @param parent Optional QObject parent.
   */
  ChatWindowLayout( WindowGeometryController& geometry, ChatWindowsSetting& setting, QObject* parent = nullptr );

  /** @brief Whether chat_id was detached and not attached since. */
  [[nodiscard]] bool isRemembered( VNumber chat_id ) const;

  /**
   * @brief Puts window, not shown yet, where chat_id's was, on a screen that exists, maximized if it was.
   * @return False when no place is known: the caller's to choose.
   */
  bool restore( QWindow& window, VNumber chat_id );

  /** @brief From now on chat_id is detached: its window's place is written now and each time it settles, until it is gone. */
  void follow( QWindow& window, VNumber chat_id );

  /** @brief window goes: nothing more is written of it. */
  static void unfollow( QWindow& window );

  /** @brief Writes window's place now; a window hidden or minimized keeps the one it had. */
  void save( QWindow& window, VNumber chat_id );

  /** @brief chat_id is attached, or gone: it opens in the main window. */
  void forget( VNumber chat_id );

  void forgetAll();

private:
  [[nodiscard]] static QString groupOf( VNumber chat_id );

  WindowGeometryController& m_geometry;
  ChatWindowsSetting& m_setting;
};

#endif // MM_CHATWINDOWLAYOUT_H
