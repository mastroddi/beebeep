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

#ifndef MM_USERLISTMODEL_H
#define MM_USERLISTMODEL_H

#include "CoreTypes.h"
#include "VNumberSet.h"

#include <QAbstractListModel>
#include <QList>
#include <QVariantMap>

class CoreClient;
class CoreStateUsers;
class ShownRowValues;
class User;

/**
 * @class UserListModel
 * @brief QML-facing live list of known remote peers, read from the users Core published last.
 *
 * Populated at construction from the published remoteUsers(), and
 * again in full (reload()) on Core::savedDataLoaded() -- the database's
 * own startup seed almost always lands *after* construction (see that
 * signal's own doc comment), so the construction-time read alone is
 * frequently just an empty list. From then on kept live via
 * Core::userConnected()/userDisconnected()/userUpdated(): a small
 * per-user cache of the fields displayed, diffed against a fresh
 * findUser() lookup, emitting Qt's own targeted
 * dataChanged() rather than resetting the whole model.
 * Core::userRemoved() (Core::removeInactiveUsers()'s own cleanup sweep)
 * additionally removes the row outright -- the one lifecycle event where
 * there is nothing left to re-fetch.
 *
 * **Every read is CoreClient's state**: a role's value is the user and
 * Core's verdicts on it (UserFacts) of one same turn, and each signal it
 * reacts to is CoreClient's, emitted after that state is in place. A
 * change (setContact(), requestProfileDetails()) is posted to Core and
 * comes back the same way.
 *
 * Row order is plain insertion order: the Users screen shows it through a
 * UserCircleSectionModel (a person under each circle we share, when the
 * list is grouped by circle) and a PrefixFilterProxyModel that filters
 * (search, pills) and sorts it (UserListSorting: online, through a relay,
 * offline, favorites first inside each, then the name -- or by name).
 */
class UserListModel : public QAbstractListModel
{
  Q_OBJECT
  /**
   * @brief Live count of remote users reachable now -- User::Online, or reported through a relay (IsReachableRole) -- for the Users tab's "%n online" and the splash's "%n online user(s)".
   *
   * **The relayed ones too**: their rows say "Online
   * through Massimo", and a count that left them out would contradict the
   * list it sits on. A plain scan over m_userIds rather than a running tally kept in step
   * with every insert/update/remove -- this model's own row churn is
   * connect/disconnect-rate, not render-rate, so the O(n) rescan on each
   * of those (same rarity refreshUser()/removeUserRow() already assume)
   * costs nothing a running counter would meaningfully save, for one less
   * thing to keep consistent.
   */
  Q_PROPERTY( int onlineCount READ onlineCount NOTIFY onlineCountChanged )
  /**
   * @brief The users whose row says "Nearby over Bluetooth": recognised one Bluetooth hop away (IsNearbyRole), neither online nor reached through a relay.
   *
   * The Users list's notice counts them when nobody is online -- "Nobody
   * online. 2 reachable." -- since a message to them dials over Bluetooth.
   * Re-announced with onlineCount, on which it depends, and on every
   * Nearby claim made or ended.
   */
  Q_PROPERTY( int nearbyCount READ nearbyCount NOTIFY nearbyCountChanged )
  /** @brief Every user listed, online or not: zero only for someone who has never met anyone here (the Users tab's first-contact explanation). */
  Q_PROPERTY( int count READ count NOTIFY countChanged )

public:
  enum Role
  {
    UserIdRole = Qt::UserRole + 1,
    DisplayNameRole,
    ColorHexRole,
    IsOnlineRole,
    AvatarVersionRole,
    LastConnectionRole,
    IsContactRole,          /**< Stored as a Contact (User::relationship()), whatever this network allows -- the Contacts filter. */
    IsEffectiveContactRole, /**< Counts as a Contact right now (Core::effectiveRelationship()) -- a filled or an outlined tag. */
    ContactSuspendedRole,   /**< User::isContactSuspendedByKeyChange(). */
    IsLegacyRole,           /**< Reached through the BeeBEEP 5.x bridge, now or the last time (Core::isLegacyPeer()); always false in a build without the bridge. */
    IsAddableToGroupRole,   /**< Core::isAddableToGroup(): one of our Contacts not suspended by a key change, or a 5.x peer -- who may be added to a group. */
    IsFavoriteRole,         /**< User::isFavorite() -- the Favorites filter pill; a favorite only orders the list. */
    IsBlockedRole,          /**< Core::isUserBlocked(): its connections are refused for good -- the row's "Blocked" tag and the Blocked pill. Patched in place on Core::userBlockedChanged(). */
    IsNotRespondingRole,    /**< Online, but every link to it stopped answering (Core::isUserNotResponding()) -- a grey dot and "Not responding" instead of "Online". Runtime only, never a status. */
    LegacyVersionRole,      /**< Core::legacyPeerVersion(): the version a 5.x peer announced on its current bridge connection, empty when none is known now -- the "5.x" tag's tooltip names it. */
    RelayNameRole,          /**< The name of the relay Core::reportedRelayHopFor() names, empty when none -- "Online through Massimo" for a user reached only that way. Patched in place on Core::userRelayHopChanged(). */
    InDefaultChatReachRole, /**< A message to the room reaches this user now, directly or through a relay (Core::defaultChatReachableUsers()) -- the people BEEP's header lists. Patched in place on Core::defaultChatReachChanged(). */
    IsReachedThroughRelayRole, /**< Not on a direct link but reported through a relay (Core::reportedRelayHopFor() names one) -- the Users list's middle level, between online and offline. Patched with RelayNameRole. */
    IsReachableRole,        /**< Online or reached through a relay: the "Online" pill, as the row's "Online through Massimo" says. Patched with RelayNameRole. */
    IsInvitableAsNewContactRole, /**< Core::isInvitableAsNewContact(): a peer met directly, not a Contact, whom an invitation to a group makes one -- "Becomes your contact". */
    IsGroupCandidateRole,   /**< IsAddableToGroupRole or IsInvitableAsNewContactRole: whoever the invitation page's "All" pill lists. */
    IsOverBluetoothRole,    /**< Online with Bluetooth its primary link (Core::isOverBluetooth()) -- "Online via Bluetooth" and the avatar's Bluetooth badge. Patched in place on Core::userTransportChanged(). */
    PresenceRole,           /**< ShownPresence::keyOf(): "" (nothing shown), "busy", "inCall" or "other" -- only on a contact that counts. Follows userUpdated() (each status and its end). */
    IsNearbyRole,           /**< Recognised one Bluetooth hop away (Core::isNearby()) -- "Nearby over Bluetooth" when neither online nor reached through a relay; a hint, never the "Online" pill. Patched in place on Core::nearbyHeard()/nearbyLost(). */
    IsGroupRole,            /**< A group's row, always false here: the Users list joins UserGroupRowsModel's rows, which share these roles, after this model's (the "Groups" pill, "Groups first"). */
    MemberCountRole,        /**< A group's members, always 0 here (UserGroupRowsModel's rows). */
    HasOwnNameRole,         /**< TextRules::isOwnName() of the display name: false for "Bee-123456" or none -- sorted after every named row. Always true for a group's row. */
    DeviceNameRole,         /**< The name of the device they are on, or were last (DeviceName); empty when they told none, or blocked. Always empty for a group's row. */
    StateCaughtUpRole,      /**< No value and no name for QML: told once over every row after a picture, so whoever reads the state beyond the rows (a screen's onDataChanged) reads it again, while no delegate repaints. */
  };

  /**
   * @brief Constructs the model and subscribes to the user lifecycle signals CoreClient re-emits.
   * @param client The door to Core, whose state the rows are read from; must outlive this model.
   * @param parent Optional QObject parent.
   */
  explicit UserListModel( CoreClient& client, QObject* parent = nullptr );

  /**
   * @brief The name the GUI shows for user -- a translatable placeholder while its real identity hasn't arrived yet.
   *
   * **Deliberately not user.profile().displayName() verbatim**: resolveOrMintUserId()
   * (Core::resolveIncomingPeerIdentity()'s helper) mints a brand-new User with an
   * entirely empty UserProfile the instant a never-before-seen peer becomes
   * reachable, well before the UserIdentityRequest/response round trip fills in a
   * real name -- refreshUser() inserts the row off that same signal, so without this
   * fallback the row briefly rendered with a blank name and Avatar's own "XX"
   * empty-name fallback instead of reading as still connecting. Public so that a
   * sentence naming a row's user (ChatListModel::inviteToGroup()) names it as the row
   * does.
   */
  [[nodiscard]] static QString displayNameOf( const User& user );

  [[nodiscard]] int rowCount( const QModelIndex& parent = QModelIndex() ) const override;
  [[nodiscard]] QVariant data( const QModelIndex& index, int role = Qt::DisplayRole ) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
  /** @brief roleNames(), without a model: whatever shares these roles (UserGroupRowsModel) names them the same. */
  [[nodiscard]] static QHash<int, QByteArray> sharedRoleNames();

  /** @brief See the class's own onlineCount Q_PROPERTY doc comment. */
  [[nodiscard]] int onlineCount() const;

  /** @brief See the class's own nearbyCount Q_PROPERTY doc comment. */
  [[nodiscard]] int nearbyCount() const;

  /** @brief See the class's own count Q_PROPERTY doc comment. */
  [[nodiscard]] int count() const noexcept;

  /**
   * @brief The full field set for one remote user, for ContactDetailScreen.qml -- deliberately not extra list-model roles.
   *
   * Mirrors ConsoleServer::userToJson()'s own already-settled field set,
   * just shaped for QML instead of the wire. A detail screen needs every
   * UserProfile field and all three UserPreferences bools, which
   * ContactDelegate's own list rows never display -- adding ten more
   * roles every row would carry data nothing renders. An invokable
   * fetched on demand (and re-fetched whenever this model's own
   * dataChanged() fires -- see ContactDetailScreen.qml) fits the "one
   * full record for one screen" shape better than the list model's own
   * per-row roles. Also carries the relationship: `isContact`,
   * `isEffectiveContact`, `relationshipOrigin`
   * ("Undecided"/"Manual"), `contactByPolicy`,
   * `contactSuspended`, and what it allows right now --
   * `seesProfileDetails`, `relaysThroughYou` (Core's own
   * checks) and `filesDownloadAutomatically` (a Contact right now, with
   * file transfers accepted locally; the size limit is AppController's).
   * And the circles: `outOfSight` (out of our circles by what it declared
   * lately) and `circles`, the ones it shares with us
   * (CircleList::sharedWith(), our spelling and order).
   * And its build, as its preferences last announced it: `appVersion` and
   * `operatingSystemName` (operatingSystemName()), both "" until then.
   * @param user_id The remote user to look up.
   * @return An empty map if user_id is not currently known.
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap userAsMap( VNumber user_id ) const;

  /**
   * @brief The name a person reads for an operating system a peer announced (UserSystemInfo::operatingSystem()).
   *
   * Android, iOS, macOS and Windows by their own names; **every other
   * system reads as Linux**, the one target left, whose distributions each
   * announce their own id ("debian", "ubuntu"). Empty for nothing announced.
   */
  [[nodiscard]] static QString operatingSystemName( const QString& product_type );

  /**
   * @brief Asks user_id for a fresh copy of its extended profile fields and avatar -- see Core::requestUserProfileDetails().
   *
   * Backs ContactDetailScreen.qml's own Component.onCompleted -- opening
   * that screen is exactly the "UI action" Core::requestUserProfileDetails()'s
   * own doc comment anticipated to force a sooner answer than whatever
   * this installation already has cached (from connect time, or a much
   * earlier visit to this same screen). Fire-and-forget: Core itself
   * already no-ops if user_id isn't
   * currently online, and any answer arrives the same way it always does,
   * via userUpdated(user_id) -- which this model already reconciles into
   * refreshUser(), the same path userAsMap()'s own caller
   * (ContactDetailScreen.qml) already re-reads from on that signal.
   * @param user_id The peer whose extended profile/avatar to request.
   */
  Q_INVOKABLE void requestProfileDetails( VNumber user_id );

  /**
   * @brief Makes user_id a Contact or not, by hand -- Core::setUserRelationship(), so a private network never overrides it.
   *
   * Also the answer to a key-change suspension: confirming a paused contact
   * sets it by hand again, which lifts the suspension. Posted: the row and
   * userAsMap() say it once Core has done it.
   */
  Q_INVOKABLE void setContact( VNumber user_id, bool contact );

  /**
   * @brief Says new_id is old_id under a new identity: the contact, its chat and its place in the groups managed here move to new_id -- Core::linkContact().
   *
   * Posted: the rows and userAsMap() say it once Core has done it, and the
   * open chat is read again (chatMerged()).
   */
  Q_INVOKABLE void linkContact( VNumber new_id, VNumber old_id );
  /** @brief "Keep both" to the suggestion shown in new_id's chat (userAsMap()'s linkSuggestionId) -- Core::keepBoth(). */
  Q_INVOKABLE void keepBoth( VNumber new_id );
  /** @brief The private chat with from_id joins the chat with to_id, anyone not blocked -- Core::associateChat(). */
  Q_INVOKABLE void associateChat( VNumber from_id, VNumber to_id );
  /**
   * @brief Everyone met other than user_id, contact or not, most recently seen first: each a map of userId, displayName, colorHex, avatarVersion, lastConnection.
   *
   * What the link and the association pickers offer: neither blocked nor
   * hidden. **Deliberately never a hidden one**: to the
   * person, someone the inactive sweep hid was removed, and is met again.
   */
  [[nodiscard]] Q_INVOKABLE QVariantList otherPeople( VNumber user_id ) const;

signals:
  void onlineCountChanged();
  void nearbyCountChanged();
  void countChanged();

private:
  /**
   * @brief Inserts user_id as a new row, or refreshes an existing one, from Core's current data.
   *
   * The single entry point for userConnected()/userDisconnected()/
   * userUpdated() alike: all three just mean "go re-fetch
   * userManager().findUser(user_id) and reconcile" -- no per-signal
   * special-casing needed since a freshly-connected peer that wasn't
   * already a known row (e.g. never persisted, first-ever contact) is
   * handled by the same insert-if-missing path a profile update would take.
   */
  void refreshUser( VNumber user_id );

  /**
   * @brief refreshUser() without the count notices: the row patched, added or removed.
   * @return Whether a row was added or removed.
   *
   * **Deliberately silent on the counts**: a picture patches every row,
   * and its caller announces the counts once, not once per user.
   * **A picture signals only the roles that changed** (Repaint::ChangedRoles):
   * it reads every row, and most have not changed. One user updated repaints
   * every role of its row, as a sign to the models that follow the list
   * (circle sections, recipients) that this user changed in what no role
   * says.
   */
  enum class Repaint
  {
    EveryRole,   /**< One user's own change: the row's every role, whether or not its value moved. */
    ChangedRoles /**< A picture: only the roles that differ from what the views were told; nothing when none does. */
  };
  bool patchUser( VNumber user_id, Repaint repaint );

  /** @brief RelayNameRole's value: the name of the relay Core::reportedRelayHopFor() names, as its own row shows it; empty when none. */
  [[nodiscard]] QString relayNameOf( VNumber user_id ) const;

  /**
   * @brief Removes user_id's row outright, in response to Core::userRemoved().
   *
   * A no-op if user_id has no row (e.g. removed before this model ever
   * saw it, or an already-stale/duplicate signal).
   */
  void removeUserRow( VNumber user_id );

  /** @brief removeUserRow() without the count notices. @return Whether user_id had a row. */
  bool takeUserRow( VNumber user_id );

  /**
   * @brief Full reset-model repopulation from the published remoteUsers() -- the constructor's own initial population, factored out so Core::savedDataLoaded() can trigger it again.
   *
   * Construction-time population alone isn't enough -- see
   * Core::savedDataLoaded()'s own doc comment on why the database's
   * startup seed can land after this model already did its one-time
   * initial read.
   */
  void reload();

  /**
   * @brief Re-announces every row's relationship roles, for a change no userUpdated() reports: a network joined or left.
   *
   * Core::effectiveRelationship() reads the network a peer is connected
   * from, so it moves with LocalNetworks alone.
   */
  void refreshRelationships();

  /** @brief Re-announces every row's IsLegacyRole and IsAddableToGroupRole (a 5.x peer is added directly), for Core::legacyPeersChanged(): 5.x contacts known while offline, with no userUpdated() to say so. */
  void refreshLegacy();

  /** @brief Re-announces InDefaultChatReachRole of the rows that came into the room's reach or left it since m_defaultChatReach, for Core::defaultChatReachChanged(). */
  void refreshDefaultChatReach();

  /** @brief Re-announces IsNearbyRole of user_id's row, for Core::nearbyHeard() and nearbyLost(). */
  void refreshNearby( const QUuid& uuid, VNumber user_id );

  /** @brief Re-announces IsOverBluetoothRole of user_id's row, for Core::userTransportChanged(). */
  void refreshTransport( VNumber user_id );

  [[nodiscard]] int rowForUser( VNumber user_id ) const;

  /** @brief The users as Core published them last. */
  [[nodiscard]] const CoreStateUsers& users() const;

  CoreClient& m_client;
  QList<VNumber> m_userIds;
  /** Core::defaultChatReachableUsers() as last announced to the rows -- refreshDefaultChatReach() compares against it. */
  VNumberSet m_defaultChatReach;
  ShownRowValues* mp_shownRows{ nullptr }; /**< Owned as a child; what the views were told of each row, for patchUser(). */

};

#endif // MM_USERLISTMODEL_H
