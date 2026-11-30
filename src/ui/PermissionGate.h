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


#ifndef MM_PERMISSIONGATE_H
#define MM_PERMISSIONGATE_H

#include <QObject>
#include <QPermission>
#include <QString>

#include <functional>

/**
 * @class PermissionGate
 * @brief Asks the system for one permission before something that needs it goes ahead: the microphone for a call, Bluetooth for a search.
 *
 * Granted: the action runs at once. Undetermined: the system's own question,
 * the action runs if it says yes. Denied: the action never runs, and
 * denied() lets the interface say how to allow it. **The plugin never
 * asks** (PluginMode::needsMicrophone is BeeBEEP's to honour): a call
 * plugin running headless has no one to ask.
 *
 * **Deliberately one class for any QPermission**: the question, the answer
 * and the refusal are the same whatever is asked; what differs is the
 * permission and the words the interface says when it is refused, which
 * belong to whoever owns the gate.
 *
 * **The test seam is two functions** -- the status and the request --, Qt's
 * own for the permission by default; a test sets them and never touches the
 * system's permissions.
 */
class PermissionGate : public QObject
{
  Q_OBJECT
public:
  /** @brief The permission now: granted, denied, or not asked yet. */
  enum class Status { Undetermined, Granted, Denied };
  using StatusFunction = std::function<Status()>;
  /** @brief Asks the system; the answer comes to the callback, on this object's thread. */
  using RequestFunction = std::function<void( QObject* context, std::function<void( bool granted )> answered )>;

  /**
   * @brief Constructs a gate for permission.
   * @param permission What the system is asked for (QMicrophonePermission, QBluetoothPermission, ...).
   * @param what The permission in the log's words ("microphone", "Bluetooth").
   * @param parent Owner; null for a parentless object.
   */
  PermissionGate( const QPermission& permission, const QString& what, QObject* parent = nullptr );

  /** @brief Test seam: replaces Qt's own status and request for the permission. */
  void setSystem( StatusFunction status, RequestFunction request );

  /** @brief Runs action once the permission is granted; never when it is refused (denied() then). */
  void whenAllowed( const std::function<void()>& action );

  /** @brief The permission now, read without asking -- e.g. again when the app comes back from the system's settings. */
  [[nodiscard]] Status status() const;

signals:
  /** @brief The permission is refused: what needed it did not happen. */
  void denied();

private:
  QString m_what;
  StatusFunction m_status;
  RequestFunction m_request;
};

#endif // MM_PERMISSIONGATE_H
