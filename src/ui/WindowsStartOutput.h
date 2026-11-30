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

#ifndef MM_WINDOWSSTARTOUTPUT_H
#define MM_WINDOWSSTARTOUTPUT_H

#include <QString>

#include <cstdio>

/**
 * @class WindowsStartOutput
 * @brief Windows only: where `beebeep.exe`'s text goes when nobody reads its standard streams -- a GUI program has none.
 *
 * `beebeep.exe` is a GUI program (`WIN32_EXECUTABLE`): started from a
 * terminal, the terminal does not wait for it and gives it no standard
 * streams, so `--help`, `--version` and every refusal at start went nowhere.
 * **Only streams nobody connected are touched**: a scenario that reads
 * standard error, a `2> file`, keeps exactly what it had. Then, by mode:
 * - **Terminal** (`--no-gui`, `--help`, `--version`): the parent's console,
 *   when there is one (`AttachConsole( ATTACH_PARENT_PROCESS )`), takes the
 *   unconnected streams -- what a console program would have written. The
 *   terminal's prompt is already back by then: the text comes after it.
 * - **Refusal box** (the GUI): standard error is written to a temporary
 *   file until the start is done (startSucceeded()); a start that ends
 *   before shows what it said (StartRefusalText) in a native message box,
 *   whose text Ctrl+C copies -- there may be no Qt application yet -- and
 *   then the process ends. **Deliberately never in `beebeep-relay`**, a
 *   console program a service may run, where no one would press OK.
 */
class WindowsStartOutput
{
public:
  enum class Mode
  {
    Terminal,
    RefusalBox
  };

  /** @brief Takes the unconnected standard streams for mode, at once: the first thing main() does. */
  explicit WindowsStartOutput( Mode mode );
  /** @brief A start that never reached startSucceeded() shows its refusal, if it said one; the temporary file goes. */
  ~WindowsStartOutput();

  WindowsStartOutput( const WindowsStartOutput& ) = delete;
  WindowsStartOutput& operator=( const WindowsStartOutput& ) = delete;

  /** @brief The start is done: standard error goes nowhere again, as before, and nothing will be shown. */
  void startSucceeded();

  /** @brief Whether a stream of this process reaches anything: a console, a file, a pipe. */
  [[nodiscard]] static bool isConnected( unsigned long std_handle_id );

private:
  void endCapture();

  QString m_capturePath;
  std::FILE* mp_capture = nullptr;
};

#endif // MM_WINDOWSSTARTOUTPUT_H
