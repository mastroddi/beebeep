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

#ifndef MM_E2EIDENTITYCONTROLLER_H
#define MM_E2EIDENTITYCONTROLLER_H

#include "CoreTypes.h"

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QVariantMap>

class CoreClient;

/**
 * @class E2EIdentityController
 * @brief Holds every E2E key warning still waiting for the user and applies their decision.
 *
 * Core reports a changed E2E key the moment it learns it (connect-time
 * identity or gossip, at any time) through Core::e2eIdentityMismatchDetected()
 * and Core::e2eIdentityUpdateRejected(), and keeps no pending state of its
 * own, plus Core::e2eIdentityKeyChanged() once a new key is actually in use
 * (accepted automatically -- the default, Core::autoAcceptsE2EKeyChanges()
 * -- or by the user). This controller keeps them for the UI: at most one
 * per contact, shown as a bar at the top of that contact's private chat
 * (ConversationScreen.qml).
 *
 * **Deliberately never a popup of its own**: a report arrives whenever the
 * peer connects, usually while the user is doing something else, and a dialog
 * springing up then invites a distracted tap. The only dialog is the
 * confirmation the user opens themselves by choosing to accept the new key (a
 * plain yes/no confirmation).
 *
 * **Closing a warning lasts for this session only**: a mismatch the user
 * closed without changing the key is remembered in memory, so the same key
 * reported again at the next reconnect raises nothing, while a restart -- or
 * a different key -- asks again (Core keeps re-reporting a key that is not
 * the pinned one, see Core::onUserIdentityMessageReceived()). Nothing is
 * written to disk. Duplicates of an already pending warning are folded into
 * it rather than re-announced.
 */
class E2EIdentityController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantMap warningsByUserId READ warningsByUserId NOTIFY warningsChanged )

public:
  /**
   * @brief Constructs the controller and subscribes to Core's E2E identity signals, as CoreClient re-emits them.
   * @param client The door to Core, to listen to and apply decisions through; must outlive this controller.
   * @param parent Optional QObject parent.
   */
  explicit E2EIdentityController( CoreClient& client, QObject* parent = nullptr );

  /**
   * @brief Every warning still waiting for the user, keyed by user id as a string (a private chat's own chatId).
   *
   * Each value is a map with `kind` -- `"mismatch"` (a different key
   * waiting for the user to change to it; relaying with that contact fails
   * meanwhile), `"unconfirmed"` (a new key already in use that replaced
   * another without the person: what they write waits until they confirm
   * it, User::isE2eKeyChangeUnconfirmed(), persisted, so the bar is back
   * after a restart and cannot be closed), `"changed"` (a new key already
   * in use, a neutral note) or
   * `"rejected"` (a network-sourced key for a contact verified in person,
   * already ignored by Core) -- `inPerson`, **reserved** for a check two
   * people make together, which is not built: always false, a Bluetooth
   * link being a radio near, not a meeting -- and `presented`, true when a
   * direct link's handshake proved the other key, over the network or
   * Bluetooth (Core::TrustSource::Handshake, Bluetooth): someone presented
   * this identity with it, which a report relayed by a third peer cannot say --
   * and, for `unconfirmed`, `movedToNew`: the key is the first one of a
   * colleague known as a 5.x user, who now uses the new BeeBEEP (or someone
   * presenting their identity), confirmed or refused (refuseKeyChange()).
   *
   * **Deliberately no fourth kind**: a proven different key is
   * the `mismatch` or `rejected` bar with `presented`, whose text says so;
   * an accepted change stays the neutral `changed` note -- a reinstall is
   * its usual cause, and the key-change suspension already withholds the
   * authority.
   */
  [[nodiscard]] QVariantMap warningsByUserId() const;

  /**
   * @brief Pins the pending mismatched key for user_id -- see Core::acknowledgeE2EIdentityMismatch(). Call only after the user confirmed it.
   * @param user_id The contact whose pending key to accept; a no-op if none is pending.
   */
  Q_INVOKABLE void acceptNewKey( VNumber user_id );

  /**
   * @brief Drops the pending mismatch for user_id and ignores that same key for the rest of this session.
   * @param user_id The contact whose pending key to refuse; a no-op if none is pending.
   */
  Q_INVOKABLE void keepCurrentKey( VNumber user_id );

  /**
   * @brief Hides user_id's informational note ("changed" or "rejected") for the rest of this session.
   * @param user_id The contact whose note to dismiss; a no-op if none is shown.
   */
  Q_INVOKABLE void dismissNotice( VNumber user_id );

  /**
   * @brief The person confirms user_id's new key -- see Core::confirmE2EKeyChange(): the held messages leave.
   * @param user_id The contact whose new key to confirm; a no-op unless its change waits for the person.
   */
  Q_INVOKABLE void confirmKeyChange( VNumber user_id );

  /**
   * @brief The person says user_id's first key is not theirs ("Not <name>") -- see Core::refuseE2EKeyChange().
   * @param user_id The 5.x user whose first key to refuse; a no-op unless its entry is `movedToNew`.
   */
  Q_INVOKABLE void refuseKeyChange( VNumber user_id );

signals:
  /** @brief Emitted whenever warningsByUserId() changes. */
  void warningsChanged();

private:
  /** @brief Whether user_id's unconfirmed key is the first one of a 5.x user (Core::isFirstKeyToConfirm()): "moved to the new BeeBEEP". */
  [[nodiscard]] bool isMovedToNew( VNumber user_id ) const;
  void onMismatchDetected( VNumber user_id, const QByteArray& new_key, int source );
  void onUpdateRejected( VNumber user_id, bool presented );
  void onKeyChanged( VNumber user_id );
  void onUserUpdated( VNumber user_id );
  void onPictureApplied();
  void onUserRemoved( VNumber user_id );
  /** @brief Reads every user's User::isE2eKeyChangeUnconfirmed() from the state into m_unconfirmedKeys; warningsChanged() when it differs. */
  void refreshUnconfirmedKeys();
  /**
   * @brief Takes every decision Core holds (UserFacts::pendingE2eKey) as if its mismatch were just heard: at the start and after a picture.
   *
   * **Deliberately read, not only heard**: the network starts before this
   * object exists, and a key proved in between was said to nobody.
   */
  void takePendingMismatches();

  struct PendingMismatch
  {
    QByteArray newKey;
    int source = 0; /**< The Core::TrustSource it came from, carried back to Core::acknowledgeE2EIdentityMismatch(). */
  };

  CoreClient& m_client;
  QHash<VNumber, PendingMismatch> m_pendingMismatches;
  QHash<VNumber, QSet<QByteArray>> m_keptCurrentAgainst; /**< Per contact, every new key the user chose not to accept this session. */
  QHash<VNumber, bool> m_rejectedUpdates; /**< Per contact, whether the rejected key was presented on a direct link. */
  QHash<VNumber, bool> m_dismissedRejections; /**< Per contact, the rejection notice closed this session and whether it was a presented one: closing a report's never hides a later presented key. */
  QSet<VNumber> m_changedKeys; /**< A new key in use since this session started, until its note is dismissed. */
  QSet<VNumber> m_unconfirmedKeys; /**< The state's users whose key change waits for the person: a mirror, never decided here. */
};

#endif // MM_E2EIDENTITYCONTROLLER_H
