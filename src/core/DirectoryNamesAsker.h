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
#ifndef MM_DIRECTORYNAMESASKER_H
#define MM_DIRECTORYNAMESASKER_H

#include "DirectoryNames.h"

#include <QObject>

#include <functional>
#include <memory>
#include <mutex>

class QThread;

/**
 * @class DirectoryNamesAsker
 * @brief Asks the domain for the person's names on a thread of its own: nobody waits for the answer, neither the start nor the quit.
 *
 * Windows gives no time limit for the question, and a laptop away from the
 * office may wait long for a controller it cannot reach. The answer comes
 * as answered(), on this object's thread. **Once this object is gone
 * nothing comes any more**: a thread still asking is left running and what
 * it learns is dropped, so a late answer never finds the settings closed.
 */
class DirectoryNamesAsker : public QObject
{
  Q_OBJECT
public:
  /**
   * @param ask The question, run once on the other thread: it reaches nothing of its caller.
   * @param parent The QObject parent.
   */
  explicit DirectoryNamesAsker( std::function<DirectoryNames()> ask, QObject* parent = nullptr );

  /** @brief Drops the answer still to come and returns at once, the thread ended or not. */
  ~DirectoryNamesAsker() override;

  /** @brief Asks; call once, after connecting answered(). */
  void start();

signals:
  /** @brief The domain answered: its names, all empty when it gave none. */
  void answered( const DirectoryNames& names );

private:
  /** @brief The way back, shared with the thread: receiver is null once the asker is gone. */
  struct WayBack
  {
    std::mutex mutex;
    DirectoryNamesAsker* receiver{ nullptr };
  };

  std::shared_ptr<WayBack> mp_wayBack;
  std::unique_ptr<QThread> mp_thread;
};

#endif // MM_DIRECTORYNAMESASKER_H
