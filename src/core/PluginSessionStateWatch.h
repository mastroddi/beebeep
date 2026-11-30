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

#ifndef MM_PLUGINSESSIONSTATEWATCH_H
#define MM_PLUGINSESSIONSTATEWATCH_H

#include "PluginInvokeResult.h"

#include <QList>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <utility>

/**
 * @class PluginSessionStateWatch
 * @brief One session's state object (PluginSessionInterface::stateObject()) as the host mirrors it: its readable properties as values, and its own invokables called by name.
 *
 * Owned by the session's PluginSessionRuntime, on Core's thread. It
 * connects every NOTIFY signal of the properties it mirrors; a NOTIFY
 * only marks the state "maybe changed" (maybeChanged(), once until the
 * next read), and refresh() reads the properties once, at the turn's
 * end, telling whether a value differs from the last read. So a share
 * that notifies thirty times a second is read once per turn, and a
 * notification that changes no mirrored value publishes nothing.
 *
 * **What is mirrored**: every readable property the state object's class
 * declares (QObject's own `objectName` left out), except a `QObject*` one
 * -- an object never crosses to the interface, a value does -- and the
 * names its class lists, space separated, in
 * `Q_CLASSINFO( "BeeBEEP-NotMirrored", "..." )`: what moves too often to
 * be published (counters, a length that moves at every read) and is the
 * console's alone, read on Core's side from the object itself.
 *
 * **Deliberately only the class's own Q_INVOKABLEs** for invoke(): a method
 * from QObject's offset on whose type is QMetaMethod::Method. A slot, a
 * signal, deleteLater() or anything QObject declares is refused as unknown
 * and nothing is called: what the interface may ask is exactly what the
 * plugin chose to offer.
 *
 * In a Debug build a state that changes more than c_busyChangesPerSecond
 * times a second over c_busyWindowMsecs gets one warning naming the
 * properties that changed: a new busy property belongs in the
 * "BeeBEEP-NotMirrored" list.
 */
class PluginSessionStateWatch : public QObject
{
  Q_OBJECT

public:
  static constexpr const char* c_notMirroredClassInfo = "BeeBEEP-NotMirrored";
  static constexpr int c_busyChangesPerSecond = 4;
  static constexpr qint64 c_busyWindowMsecs = 3000;

  /**
   * @param state_object The session's state object, owned by the session; the watch never outlives it on purpose, and reads nothing once it is gone.
   * @param now_msecs The host's monotonic clock, for the busy warning.
   * @param parent The owner; null for a parentless watch.
   */
  PluginSessionStateWatch( QObject* state_object, std::function<qint64()> now_msecs, QObject* parent = nullptr );

  /** @brief The state object, or nullptr once it is gone. */
  [[nodiscard]] QObject* stateObject() const noexcept { return mp_stateObject.data(); }
  /** @brief The mirrored values as last read, by property name. */
  [[nodiscard]] const QVariantMap& state() const noexcept { return m_state; }
  /** @brief The state object has a `QObject*` property the mirror leaves out (a screen that needs it binds to a GUI part instead). */
  [[nodiscard]] bool hasObjectProperties() const noexcept { return m_hasObjectProperties; }
  /** @brief A NOTIFY fired since the last read. */
  [[nodiscard]] bool isMaybeChanged() const noexcept { return m_maybeChanged; }

  /** @brief Reads the mirrored properties when a NOTIFY fired since the last read; true when a value differs from it. */
  bool refresh();

  /** @brief Calls the state object's own Q_INVOKABLE name with args, each converted to its parameter's type; a refusal calls nothing and warns. */
  [[nodiscard]] PluginInvokeResult invoke( const QString& name, const QVariantList& args );

signals:
  /** @brief The first NOTIFY since the last read: refresh() at the turn's end. */
  void maybeChanged();

private slots:
  void onNotify();

private:
  [[nodiscard]] QVariantMap read() const;
  /** @brief Debug builds: remembers which properties a read changed, and warns once when they change too often. */
  void noteChange( const QVariantMap& before, const QVariantMap& after );

  QPointer<QObject> mp_stateObject;
  std::function<qint64()> m_nowMsecs;
  QList<int> m_mirroredProperties; /**< Property indexes in the state object's meta-object. */
  bool m_hasObjectProperties{ false };
  QVariantMap m_state;
  bool m_maybeChanged{ false };
  QList<std::pair<qint64, QStringList>> m_recentChanges; /**< Debug: when a read changed something and what, inside c_busyWindowMsecs. */
  bool m_busyWarned{ false };
};

#endif // MM_PLUGINSESSIONSTATEWATCH_H
