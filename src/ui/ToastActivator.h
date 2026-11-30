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

#ifndef MM_TOASTACTIVATOR_H
#define MM_TOASTACTIVATOR_H

#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

/**
 * @class ToastActivator
 * @brief Windows only: the COM object Windows calls when a toast is clicked in the notification center, or after BeeBEEP quit.
 *
 * A toast's own click event reaches only the running process, and only
 * while its banner is up: a click in the notification center reaches
 * nobody. With a toast activator -- a COM class the installer registers
 * (`LocalServer32` = beebeep.exe) and names on the Start-menu shortcut
 * (`ToastActivatorCLSID`) -- Windows calls this object's Activate() with
 * the toast's argument: in the running BeeBEEP, or in one it starts with
 * `-Embedding` when none runs. **The installer writes all of it**;
 * BeeBEEP only registers the object while it runs, and only when the
 * shortcut names its class (a portable copy has none).
 *
 * Activate() comes on a thread of COM's: the argument is queued to this
 * object's thread and emitted there as activated(); one that arrives
 * before anyone listens (a start through `-Embedding`) waits in
 * takePending().
 */
class ToastActivator : public QObject
{
  Q_OBJECT

public:
  /** @brief BeeBEEP's toast activator class, fixed for ever: the installer registers it under this CLSID. */
  [[nodiscard]] static QString beebeepClsid();

  /**
   * @param clsid The class to serve, braced text: beebeepClsid(), or a test's own.
   * @param parent Optional QObject parent.
   */
  explicit ToastActivator( const QString& clsid, QObject* parent = nullptr );
  ~ToastActivator() override;

  /** @brief Registers the class object for this process; true when Windows can now hand clicks here. Call on the GUI thread. */
  bool registerClassObject();

  [[nodiscard]] bool isRegistered() const noexcept;

  /** @brief A click's argument, from any thread: emitted as activated() on this object's thread. */
  void deliver( const QString& argument );

  /** @brief The arguments delivered while nothing listened, oldest first; the list is emptied. */
  [[nodiscard]] QStringList takePending();

signals:
  /** @brief A toast was clicked, with its launch argument (untrusted text). */
  void activated( const QString& argument );

private:
  struct Private; // the COM registration, kept out of this header
  std::unique_ptr<Private> mp_private;
  QStringList m_pending;
};

#endif // MM_TOASTACTIVATOR_H
