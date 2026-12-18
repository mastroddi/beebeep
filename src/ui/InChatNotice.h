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

#ifndef MM_INCHATNOTICE_H
#define MM_INCHATNOTICE_H

#include "ChatNotice.h"
#include "CoreTypes.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUuid>

/**
 * @class InChatNotice
 * @brief The line on top of an open chat that says a message of another chat arrived, while the chat list is not in sight.
 *
 * On one column -- a phone, a narrow window -- the chat covers the list, and
 * the count beside its Back alone was missed. One line at a time: a newer
 * message takes the place and the time of the one shown. It goes by itself,
 * once its chat is read or on screen, and when its message is deleted.
 *
 * **Deliberately only what is shown and for how long**: whether a message is
 * said here or by the system is NotificationController's, the one place that
 * decides it, so the same message is never said twice.
 */
class InChatNotice : public QObject
{
  Q_OBJECT
  Q_PROPERTY( bool shown READ isShown NOTIFY changed )
  Q_PROPERTY( VNumber chatId READ chatId NOTIFY changed )
  Q_PROPERTY( QString text READ text NOTIFY changed )

public:
  /** Long enough to read two lines, the time of a notice with something to do in it. */
  static constexpr int c_shownMsecs = 6000;
  /** What is kept of a message's text: more than two lines show at any width. */
  static constexpr int c_maxTextLength = 200;

  /**
   * @param parent Optional QObject parent.
   * @param shown_msecs How long a line stays (a test's is shorter).
   */
  explicit InChatNotice( QObject* parent = nullptr, int shown_msecs = c_shownMsecs );

  [[nodiscard]] bool isShown() const noexcept { return !m_messageUuid.isNull(); }
  /** @brief The chat the line is about; ID_INVALID when none is shown. */
  [[nodiscard]] VNumber chatId() const noexcept { return m_chatId; }
  [[nodiscard]] const QString& text() const noexcept { return m_text; }

  /** @brief Shows notice, in place of the line shown if any. */
  void show( const ChatNotice& notice );
  /** @brief chat_id is read, or on screen: its line goes. */
  void withdrawChat( VNumber chat_id );
  /** @brief The message was deleted for everyone: its line goes. */
  void withdraw( const QUuid& message_uuid );

  /** @brief The line was pressed: it goes, then openRequested(). */
  Q_INVOKABLE void open();

  /**
   * @brief The words of notice: who wrote, then the message -- "Laura: ...", "Sales - Laura: ..." in a group.
   *
   * A title that says why it came ("Laura mentioned you in Sales") takes the
   * place of who wrote.
   */
  [[nodiscard]] static QString lineFor( const ChatNotice& notice );

signals:
  void changed();
  /** @brief A line came, or a newer one took its place: said to a screen reader. */
  void said( const QString& text );
  /** @brief The person wants the chat of the line pressed. */
  void openRequested( VNumber chat_id, const QUuid& message_uuid );

private:
  void hide();

  QTimer m_timer;
  VNumber m_chatId{ ID_INVALID };
  QUuid m_messageUuid;
  QString m_text;
};

#endif // MM_INCHATNOTICE_H
