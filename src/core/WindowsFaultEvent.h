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

#ifndef MM_WINDOWSFAULTEVENT_H
#define MM_WINDOWSFAULTEVENT_H

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

/**
 * @class WindowsFaultEvent
 * @brief One "Application Error" event 1000 of Windows' Application log: which module of which program failed, at what offset, with what code.
 *
 * **Built on every platform**: reading the event's XML and choosing a run's own event are plain logic, only asking the log is Windows' (CrashPlatformFacts).
 *
 * **Deliberately no paths in toJson()**: the event's AppPath and ModulePath hold the person's user name, and module and offset are all a crash needs.
 */
class WindowsFaultEvent
{
public:
  /**
   * @brief Reads one event as the log renders it.
   *
   * **By name, or by position where the event names no field**: Windows 11 names each `Data`, older releases give the same fields in the same order, unnamed.
   * @param xml The event's XML.
   * @return The event; nothing when it is not well formed, not an Application Error 1000, or names no program.
   */
  [[nodiscard]] static std::optional<WindowsFaultEvent> fromXml( const QString& xml );

  /**
   * @brief The event of the run that started at started_at, among events.
   *
   * **A run is told by its process's creation time**, the one thing the event and the marker can compare: another instance of the same program has its own.
   * @param events The events read, in any order.
   * @param program_name The program's file name, in any case.
   * @param started_at When the run wrote its marker; invalid when it could not be read, which finds nothing.
   * @return The event whose process was created closest to started_at, within c_maxStartLeadSecs before it.
   */
  [[nodiscard]] static std::optional<WindowsFaultEvent> matching( const QList<WindowsFaultEvent>& events, const QString& program_name, const QDateTime& started_at );

  /** @brief The facts for the crash report: the program's and the module's names and versions, offset, exception code, process id, the event's time. */
  [[nodiscard]] QJsonObject toJson() const;

  /** How long before its marker a run's process may have been created: Windows' loader, the instance guard and the log come first. */
  static constexpr qint64 c_maxStartLeadSecs = 60;

private:
  QString m_programName;
  QString m_programVersion;
  QString m_moduleName;
  QString m_moduleVersion;
  QString m_exceptionCode;
  QString m_faultOffset;
  qint64 m_processId{ 0 };
  QDateTime m_processCreatedAt;
  QDateTime m_recordedAt;
};

#endif // MM_WINDOWSFAULTEVENT_H
