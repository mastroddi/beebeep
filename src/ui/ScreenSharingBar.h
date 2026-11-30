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


#ifndef MM_SCREENSHARINGBAR_H
#define MM_SCREENSHARINGBAR_H

#include "PluginSessionControlPayload.h"

#include <QObject>
#include <QStringList>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>

class CoreClient;
struct PluginSession;

/**
 * @class ScreenSharingBar
 * @brief The bar on top of every page while this side shares its screen (context property `screenSharingBar`): with whom, and Stop.
 *
 * **Generic**: it reads PluginHost::isCapturingScreen() -- a mode that
 * captures the screen (PluginMode::capturesScreen), opened here -- never
 * what the plugin is. **The host's, not the plugin's**: an honest plugin
 * cannot share a screen without this bar in view, nor keep one going after
 * its Stop (PluginHost::endSession()). One bar: one live session per
 * plugin makes two shares at once rare -- the first keeps it. The same
 * sentence is the tray's tooltip line (text), so a window hidden in the
 * tray still says it. **The mode's options** (PluginMode::sessionOptions,
 * "Optimize for video") are switches beside Stop: their names are the
 * plugin's, their meaning too -- the bar only passes a press on
 * (PluginHost::setSessionOption()). An option on that names a state
 * (PluginSessionOption::stateWord, "paused") ends the sentence in brackets,
 * on the bar and in the tray alike.
 */
class ScreenSharingBar : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantMap share READ share NOTIFY shareChanged )
  Q_PROPERTY( QString text READ text NOTIFY shareChanged )
public:
  explicit ScreenSharingBar( CoreClient& client, QObject* parent = nullptr );

  /** @brief {sessionId, names, text, options: [{id, name, description, on}]}; empty while this side shares nothing. */
  [[nodiscard]] QVariantMap share() const;
  /** @brief "You are sharing your screen with Laura", "... with Laura (paused)" while an option naming a state is on; empty while nothing is shared. */
  [[nodiscard]] QString text() const;

  /** @brief Stops the share for everybody. */
  Q_INVOKABLE void stop();
  /** @brief Turns one of the share's options on or off (a switch on the bar). */
  Q_INVOKABLE void setOption( const QString& option_id, bool on );

signals:
  void shareChanged();

private:
  void onSessionStarted( const PluginSession& session );
  void onSessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason );
  [[nodiscard]] QStringList viewerNames() const;
  [[nodiscard]] QVariantList options() const;
  /** @brief The state words of the options on now, in the mode's order. */
  [[nodiscard]] QStringList stateWords() const;

  CoreClient& m_client;
  QUuid m_sessionId;
};

#endif // MM_SCREENSHARINGBAR_H
