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

#ifndef MM_WINDOWSQUIETPROBE_H
#define MM_WINDOWSQUIETPROBE_H

#include "SystemQuietProbe.h"

#include <QElapsedTimer>
#include <QObject>
#include <QString>

class WindowsQuietReaderInterface;

/**
 * @class WindowsQuietProbe
 * @brief Windows' quiet for NotificationSound: the reader's facts, SmartWindowsQuietJudge's verdict, kept for a second.
 *
 * isQuiet() reads the facts and asks the judge, then answers from that
 * verdict for c_cacheMsecs: the question comes right before each beep,
 * and beeps are already at least two seconds apart, so the cache only
 * spares a burst of questions. **Logs the facts when they change**, so a
 * beep that did or did not sound can be explained from the log.
 *
 * Compiled on every desktop platform: it knows Windows only through the
 * reader, and its tests run on a fake one.
 */
class WindowsQuietProbe : public QObject, public SystemQuietProbe
{
  Q_OBJECT

public:
  /** @brief How long one reading answers: one second, the most a person waits after turning "Do not disturb" on. */
  static constexpr qint64 c_cacheMsecs = 1000;

  /**
   * @param reader Reads the facts; not owned, must outlive this object.
   * @param cache_msecs How long one reading answers: c_cacheMsecs, 0 in a test that wants every question read.
   * @param parent Optional QObject parent.
   */
  explicit WindowsQuietProbe( WindowsQuietReaderInterface& reader, qint64 cache_msecs = c_cacheMsecs, QObject* parent = nullptr );

  /** @brief True when Windows' facts, read at most c_cacheMsecs ago, ask for no sound. */
  [[nodiscard]] bool isQuiet() override;

  /** @brief True when the same reading says nobody can be looking. */
  [[nodiscard]] bool isPersonAway() override;

private:
  /** @brief Reads the facts and judges them, unless the last reading still answers. */
  void readIfOld();

  WindowsQuietReaderInterface& m_reader;
  const qint64 m_cacheMsecs;
  QElapsedTimer m_sinceLastRead;
  bool m_isQuiet{ false };
  bool m_isPersonAway{ false };
  QString m_lastSummary;
};

#endif // MM_WINDOWSQUIETPROBE_H
