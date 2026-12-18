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

#ifndef MM_KEEPMESSAGESCONTROLLER_H
#define MM_KEEPMESSAGESCONTROLLER_H

#include "CoreTypes.h"
#include "MessageRetention.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUuid>

#include <optional>

class CoreClient;

/**
 * @class KeepMessagesController
 * @brief "Auto-delete messages", as the screens show it: the general rule, a chat's own, and the question before a rule that deletes.
 *
 * The rules are Core's (Core::keepMessagesRule(), Core::chatKeepMessagesRule()).
 * They cross to QML as their saved words (MessageRetention::wordOf()) and
 * as they count here: on a phone, which closes its apps by itself, "when
 * BeeBEEP closes" is neither offered nor shown.
 *
 * **A rule that deletes asks first, with the number**: choose() has the
 * messages counted by the predicate that will delete them, and
 * confirmationNeeded() brings the count; nothing changes before confirm().
 * "Never", or a rule that would delete nothing now, is set at once. **Every
 * other is counted, a longer one too**: the one in force may not have
 * deleted yet what it would -- "when BeeBEEP closes" waits for a quit, a
 * message may have been unread, the date not trusted.
 *
 * **One choice at a time**: a count takes a moment on a large chat, and
 * countingWord names the choice it is for until the answer is there; every
 * other choose() is refused meanwhile, the same one tapped twice too.
 *
 * **The answer is the asker's**: each tab keeps its pages alive, so the
 * general page and a chat's can exist together, the same chat's twice too.
 * A choice carries the page that made it: the signals name it, and only
 * that page can confirm() or cancel() it. A page cancels its own when it
 * is no longer shown, or the next one could choose nothing.
 */
class KeepMessagesController : public QObject
{
  Q_OBJECT
  /** @brief The general rule's word. */
  Q_PROPERTY( QString rule READ rule NOTIFY rulesChanged )
  /** @brief How many chats have a rule of their own, which the general one never touches. */
  Q_PROPERTY( int chatsWithOwnRule READ chatsWithOwnRule NOTIFY rulesChanged )
  /** @brief The rules offered here, as they are shown: never, at the close, then the shortest age first. **Not their order by length** (MessageRetention::longerOf()). */
  Q_PROPERTY( QStringList choices READ choices CONSTANT )
  /** @brief The choice whose messages are being counted, "AsInSettings" included; empty when none is. */
  Q_PROPERTY( QString countingWord READ countingWord NOTIFY countingWordChanged )
  /** @brief The page whose choice is being counted; null when none is. */
  Q_PROPERTY( QObject* countingAsker READ countingAsker NOTIFY countingWordChanged )
  /** @brief True when the administrator sets the rule: shown, changed by nobody here. */
  Q_PROPERTY( bool locked READ isLocked NOTIFY rulesChanged )

public:
  /**
   * @brief Follows the published rules.
   * @param core_client Must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit KeepMessagesController( CoreClient& core_client, QObject* parent = nullptr );

  [[nodiscard]] QString rule() const;
  [[nodiscard]] int chatsWithOwnRule() const;
  [[nodiscard]] QStringList choices() const;
  [[nodiscard]] QString countingWord() const;
  [[nodiscard]] QObject* countingAsker() const;
  [[nodiscard]] bool isLocked() const;

  /** @brief A chat's own choice: its rule's word, or "AsInSettings" when it has none. */
  [[nodiscard]] Q_INVOKABLE QString choiceOf( VNumber chat_id ) const;

  /** @brief The word of the rule a chat's messages go by: its own, else the general one. */
  [[nodiscard]] Q_INVOKABLE QString ruleOf( VNumber chat_id ) const;

  /**
   * @brief Chooses a rule: set at once, or after confirmationNeeded() and confirm().
   * @param asker The page choosing, to which the answer goes.
   * @param chat_id The chat it is for; 0 for the general rule.
   * @param word One of choices(), or "AsInSettings" for a chat.
   * @return False, nothing done, while locked, while another choice is counted or asked about, for an unknown word and for the choice in force.
   */
  Q_INVOKABLE bool choose( QObject* asker, VNumber chat_id, const QString& word );

  /** @brief The person said yes to confirmationNeeded(): the rule is set, the messages go. Nothing for a page that did not ask. */
  Q_INVOKABLE void confirm( QObject* asker );

  /** @brief The person said no, or left the page: its choice is forgotten, nothing changes. Nothing for a page that did not ask. */
  Q_INVOKABLE void cancel( QObject* asker );

signals:
  void rulesChanged();
  void countingWordChanged();

  /**
   * @brief The rule chosen deletes messages: ask before confirm().
   * @param asker The page that chose: the others show nothing.
   * @param rule_word The rule the messages will go by; the general one's for "AsInSettings".
   * @param count How many go now, at least 1.
   */
  void confirmationNeeded( QObject* asker, const QString& rule_word, int count );

  /** @brief The messages could not be counted: nothing changed, and asker says so. */
  void countFailed( QObject* asker );

private:
  /** @brief A choice waiting for its count, then for the person's answer. */
  struct PendingChoice
  {
    QPointer<QObject> asker;                         /**< The page that chose; null once it is gone. */
    VNumber chatId{ ID_INVALID };                    /**< ID_INVALID for the general rule. */
    std::optional<MessageRetention::Rule> rule;      /**< None for "as in the settings". */
    MessageRetention::Rule effective{ MessageRetention::Rule::Forever };
    QString word;
    QUuid requestId;                                 /**< Null once counted. */
  };

  void onCounted( const QUuid& request_id, qint64 count );
  void apply( VNumber chat_id, std::optional<MessageRetention::Rule> rule );
  /** @brief The rule in force for a chat, or the general one for ID_INVALID, as it counts here. */
  [[nodiscard]] MessageRetention::Rule effectiveRuleOf( VNumber chat_id ) const;

  CoreClient& m_coreClient;
  std::optional<PendingChoice> m_pending;
};

#endif // MM_KEEPMESSAGESCONTROLLER_H
