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

#ifndef MM_MAINTHREADSTAGE_H
#define MM_MAINTHREADSTAGE_H

/**
 * @class MainThreadStage
 * @brief The main thread's named stage at a risky point -- what a stall's line and a forced end name as the place it stood.
 *
 * An object of this class marks a stage for its lifetime: made at a point that may wait on the system (the first window's
 * load, a call to the system's bus, Core's end), it publishes its name, and its end puts back the stage it found, so stages
 * nest. **Only the watchdogs read it** (GuiStallWatchdog's stall lines, ShutdownSignalHandler's forced end), from their own
 * threads: one atomic store and load, nothing else, so a stage costs nothing where nothing stalls.
 *
 * **Deliberately a string literal, never a built string**: the watchdog reads the pointer from another thread at any time,
 * so what it points to must live for the whole process (static storage) and never change.
 */
class MainThreadStage
{
public:
  /** @param name A string literal naming the stage ("loading the main window"). */
  explicit MainThreadStage( const char* name ) noexcept;
  ~MainThreadStage();

  MainThreadStage( const MainThreadStage& ) = delete;
  MainThreadStage& operator=( const MainThreadStage& ) = delete;

  /** @brief The innermost stage now, or null outside every stage; from any thread. */
  [[nodiscard]] static const char* current() noexcept;

  /** @brief current() for a log line: the name, or "no named stage". */
  [[nodiscard]] static const char* currentForLog() noexcept;

private:
  const char* mp_previous;
};

#endif // MM_MAINTHREADSTAGE_H
