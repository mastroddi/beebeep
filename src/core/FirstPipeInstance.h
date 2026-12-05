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

#ifndef MM_FIRSTPIPEINSTANCE_H
#define MM_FIRSTPIPEINSTANCE_H

#include <QString>

/**
 * @brief Windows: a named pipe's first instance, held by us until QLocalServer has its own.
 *
 * Pipe names are one namespace for every account of the computer, and a
 * pipe's security descriptor is the one its **first** instance was created
 * with: an instance added later joins under that descriptor, whatever it
 * asked for. QLocalServer never asks to be first, so behind a pipe another
 * account made first, UserAccessOption means nothing: the listen succeeds
 * if that account allowed it, and clients, passwords included, land on
 * either program.
 *
 * take() creates the pipe with FILE_FLAG_FIRST_PIPE_INSTANCE, which fails
 * on a name that exists, so there is no moment between a check and the
 * listen for someone to step in. Its descriptor is what UserAccessOption
 * would have written (this user as owner, and alone in the DACL), which is
 * the one every later instance then lives under.
 *
 * **Deliberately no check of who owns a pipe already there**: any pipe of
 * that name is refused. A second BeeBEEP of this user is caught earlier by
 * the lock; what is left is a stranger, or a program of this user's that a
 * client would reach by mistake.
 *
 * **Deliberately disconnected at once**: a new instance takes clients
 * before anyone calls ConnectNamedPipe(), and this one would never answer
 * them. Disconnected it still holds the name, and a client reads "busy"
 * (ERROR_PIPE_BUSY) for the instant until QLocalServer's first instance.
 * release() is called once that exists: the pipe stays, under the same
 * descriptor, as long as an instance does. A client that outlives its
 * server does not count: a restart finds the name free.
 *
 * It only protects a name BeeBEEP takes: a client connecting while BeeBEEP
 * is not running has to look at the pipe's owner itself.
 */
class FirstPipeInstance
{
public:
  FirstPipeInstance() = default;
  ~FirstPipeInstance();
  FirstPipeInstance( const FirstPipeInstance& ) = delete;
  FirstPipeInstance& operator=( const FirstPipeInstance& ) = delete;
  FirstPipeInstance( FirstPipeInstance&& ) = delete;
  FirstPipeInstance& operator=( FirstPipeInstance&& ) = delete;

  /**
   * @brief Creates the pipe; false with *error set when the name exists or Windows refuses.
   * @param pipe_name The whole name, starting with `\\.\pipe\`.
   * @param error Left as it is on success; one text naming the pipe and what went wrong, to which the caller adds what to do. Must not be null.
   */
  [[nodiscard]] bool take( const QString& pipe_name, QString* error );

  /** @brief Closes this instance; the name stays taken only if another instance holds it. */
  void release() noexcept;

  /** @brief True between a take() that succeeded and release(). */
  [[nodiscard]] bool isHeld() const noexcept { return mp_handle != nullptr; }

private:
  void* mp_handle = nullptr;   /**< The instance's HANDLE; this header stays free of windows.h. */
};

#endif // MM_FIRSTPIPEINSTANCE_H
