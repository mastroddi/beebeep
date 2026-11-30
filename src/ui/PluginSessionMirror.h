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

#ifndef MM_PLUGINSESSIONMIRROR_H
#define MM_PLUGINSESSIONMIRROR_H

#include <QQmlPropertyMap>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>

class CoreClient;

/**
 * @class PluginSessionMirror
 * @brief What a plugin's screen binds to as `session`: the values of the session's state object as Core last published them, and its invokables by name.
 *
 * One per running session whose screen is shown, owned by
 * PluginController, on the GUI thread. The state object itself stays on
 * Core's thread; its properties arrive here as values with the plugins
 * domain (CoreStatePlugins::sessionState()), so plugin QML keeps reading
 * `session.state`, `session.muted` and binding to them. A key whose value
 * did not change is not written again: a binding re-evaluates only on its
 * own property.
 *
 * **Read-only to QML**: a write from QML is refused with a warning and
 * the published value stays. **Methods by name**: invoke() asks Core to
 * call one of the state class's own Q_INVOKABLEs and answers every call
 * with invokeFinished(), with the method's value or why nothing was
 * called. A property named like one of this class's members (invoke,
 * monotonicMsecs, invokeFinished) cannot be mirrored.
 */
class PluginSessionMirror : public QQmlPropertyMap
{
  Q_OBJECT

public:
  PluginSessionMirror( CoreClient& client, const QUuid& session_id, QObject* parent = nullptr );

  [[nodiscard]] const QUuid& sessionId() const noexcept { return m_sessionId; }

  /** @brief Takes the session's published values: the keys whose value changed are written, each told as it is (in no promised order), a key gone is cleared. */
  void apply( const QVariantMap& state );

  /**
   * @brief Asks Core to call the state object's Q_INVOKABLE name with args.
   * @return The request's id, the first argument of its invokeFinished().
   */
  Q_INVOKABLE QString invoke( const QString& name, const QVariantList& args = QVariantList() );
  /** @brief The monotonic clock in milliseconds (std::chrono::steady_clock): the base of the `...AtMsecs` values a plugin publishes, so a screen can measure from one. */
  Q_INVOKABLE [[nodiscard]] qint64 monotonicMsecs() const;

signals:
  /** @brief What invoke() request_id did: ok with the method's value (undefined for a void one), or not ok with why nothing was called. */
  void invokeFinished( const QString& request_id, const QString& name, bool ok, const QVariant& value, const QString& refusal );

protected:
  QVariant updateValue( const QString& key, const QVariant& input ) override;

private:
  CoreClient& m_client;
  QUuid m_sessionId;
  QVariantMap m_applied; /**< What apply() wrote last. */
};

#endif // MM_PLUGINSESSIONMIRROR_H
