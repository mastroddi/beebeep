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


#ifndef MM_UNIXSTARTOUTPUT_H
#define MM_UNIXSTARTOUTPUT_H

#include <QByteArray>
#include <QString>

#include <functional>

/**
 * @class UnixStartOutput
 * @brief Linux and macOS desktop: a refused start of the window is shown in a box, not only written where nobody reads it.
 *
 * Started from the Dock, Finder, a desktop launcher, BeeBEEP's standard error
 * reaches nothing a person sees (`/dev/null`, the journal), so a refused
 * start -- a damaged secrets file, a data folder that cannot be made -- ended
 * in silence. From construction to startSucceeded() standard error is
 * written to a temporary file; at either end every byte caught is written
 * to the standard error of before, so a terminal, a `2> file` or the journal
 * receives each line, only later. **Deliberately never when standard error is
 * a terminal** (capturesFor()): a person there reads the refusal already,
 * and a start that hangs or crashes before startSucceeded() must never hide
 * its lines from that terminal. **Deliberately removed only after the
 * replay**: a process that dies before leaves the file, whose name
 * capturePath() gives to the log.
 * A start that ends before startSucceeded() hands what it said
 * (StartRefusalText) to show_refusal, Windows' box with the same words.
 * **Deliberately never for `--no-gui`, `--help`, `--version`** (the caller
 * does not construct one) nor in `beebeep-relay`: their reader is a terminal
 * or a service.
 */
class UnixStartOutput
{
public:
  /** @brief Whether a start writing to fd is caught: not when it is a terminal. */
  [[nodiscard]] static bool capturesFor( int fd ) noexcept;

  /** @brief With capture, takes standard error at once: the first thing main() does. show_refusal receives a refusal's text, never empty. */
  UnixStartOutput( bool capture, std::function<void( const QString& )> show_refusal );
  /** @brief A start that never reached startSucceeded() gives back what it caught and shows its refusal, if it said one. */
  ~UnixStartOutput();

  UnixStartOutput( const UnixStartOutput& ) = delete;
  UnixStartOutput& operator=( const UnixStartOutput& ) = delete;

  /** @brief The start is done: standard error is the one of before again, with everything caught written to it; nothing will be shown. */
  void startSucceeded();

  /** @brief The temporary file standard error goes to, empty when nothing is caught. */
  [[nodiscard]] QString capturePath() const { return m_capturePath; }

  /** @brief The box itself: BeeBEEP's title, the text selectable, from an application object of its own -- the start's is gone by then. */
  static void showRefusalBox( const QString& text, int argc, char* argv[] );

private:
  [[nodiscard]] QByteArray endCapture();

  std::function<void( const QString& )> m_showRefusal;
  QString m_capturePath;
  int m_savedStderr = -1;
  int m_captureFd = -1;
};

#endif // MM_UNIXSTARTOUTPUT_H
