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


#ifndef MM_CLOSEACTIONSETTING_H
#define MM_CLOSEACTIONSETTING_H

#include "CloseAction.h"

#include <QObject>
#include <QString>

#include <optional>

class QSettings;

/**
 * @class CloseActionSetting
 * @brief Desktop-only. The one place that decides what the window's close button does: SystemTray/CloseAction, its default per platform.
 *
 * **Minimize by default on Windows**: Windows 11 puts a tray icon
 * in the "^" overflow, so the tray's unread disk goes unseen, while the
 * taskbar button keeps the overlay count and flashes. **Hide in the tray
 * elsewhere**, as Telegram on Linux. **Deliberately always HideInTray on
 * macOS, whatever the settings say**: there the window closes and BeeBEEP
 * stays in the Dock, as every Mac application; Settings shows no row.
 *
 * Written by name ("Minimize", "HideInTray", "Quit"); an unknown name reads
 * as the platform's default. **The retired SystemTray/MinimizeToTray is
 * never read**: it is removed from the settings at construction, once,
 * so everyone starts from the new default.
 */
class CloseActionSetting : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QString action READ actionName WRITE setActionName NOTIFY actionChanged )
  Q_PROPERTY( QString defaultAction READ defaultActionName CONSTANT )

public:
  /**
   * @param settings This installation's settings; must outlive this object. The retired key is removed from it here.
   * @param parent Optional QObject parent.
   */
  explicit CloseActionSetting( QSettings& settings, QObject* parent = nullptr );

  /** @brief The close button's action now: the settings' value, else the platform's default; always HideInTray on macOS. */
  [[nodiscard]] CloseAction action() const;

  /** @brief action() by name, as QML reads it. */
  [[nodiscard]] QString actionName() const;

  /** @brief Sets the action by name; an unknown name is refused, nothing written. Nothing on macOS. */
  void setActionName( const QString& name );

  /** @brief This platform's default: Minimize on Windows, HideInTray elsewhere. */
  [[nodiscard]] static CloseAction defaultAction() noexcept;

  /** @brief defaultAction() by name, for the choice marked as the default. */
  [[nodiscard]] static QString defaultActionName();

  /** @brief The name a CloseAction is written with: "Minimize", "HideInTray", "Quit". */
  [[nodiscard]] static QString nameOf( CloseAction action );

  /** @brief The CloseAction a name stands for; none for an unknown name. */
  [[nodiscard]] static std::optional<CloseAction> fromName( const QString& name );

signals:
  void actionChanged();

private:
  QSettings& m_settings;
};

#endif // MM_CLOSEACTIONSETTING_H
