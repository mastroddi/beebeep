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

#ifndef MM_CORE_H
#define MM_CORE_H

#include "SetAsideEntry.h"
#include "SightDeclarationPayload.h"
#include "LocalDisplayName.h"
#include "FirstKeyToConfirm.h"
#include "BackupExport.h"
#include "BackupExportResult.h"
#include "BackupRestoreResult.h"
#include "AnnounceConfig.h"
#include "AnnounceCounter.h"
#include "ActiveDayCalendar.h"
#include "ClockGuard.h"
#include "BlockedUser.h"
#include "BluetoothLinkStart.h"
#include "BluetoothRecognisedBy.h"
#include "BluetoothRecognition.h"
#include "BluetoothSearchProblem.h"
#include "SearchAskedBy.h"
#include "ChatActivity.h"
#include "ChatDraft.h"
#include "AttachmentForwardSource.h"
#include "ChatForwardItem.h"
#include "ForwardedAttachmentOrigin.h"
#include "ChatLastReaction.h"
#include "ChatMessage.h"
#include "ChatMessageChangeAckPayload.h"
#include "ChatMessagePayload.h"
#include "ChatMessageReadMark.h"
#include "ChatMessageReceiptReason.h"
#include "DatabaseOpenFailure.h"
#include "ChatMessageReceiptSummary.h"
#include "ChatMessageReceiptUpdate.h"
#include "GivenUpOwedAct.h"
#include "ChatMessageSaveOutcome.h"
#include "ChatMessageWithdrawalReason.h"
#include "ChatPollBlock.h"
#include "ChatTextSearch.h"
#include "CircleRefusal.h"
#include "CircleSight.h"
#include "AnnounceBindingPayload.h"
#include "AnnounceBindingTable.h"
#include "CirclesHeard.h"
#include "FarSightTable.h"
#include "GroupSightRule.h"
#include "OfficeOffer.h"
#include "OfficeSwitches.h"
#include "OutOfSightRedials.h"
#include "KeptLinkWord.h"
#include "LinkDeclaration.h"
#include "LiveLinkWord.h"
#include "OwnAnnounceScope.h"
#include "CirclesPolicy.h"
#include "PublicAnnouncementsPolicy.h"
#include "CompactMessageIdCounter.h"
#include "CompactAckQueue.h"
#include "CompactInbox.h"
#include "CompactOutbox.h"
#include "E2EIdentityKeyExchange.h"
#include "FileTransferIOWorker.h"
#include "FileTransferLookupBatcher.h"
#include "FileTransferPreparationResult.h"
#include "FileChunkAckPayload.h"
#include "FileTransferControlPayload.h"
#include "FileTransferPolicy.h"
#include "FileTransferRecord.h"
#include "TranslatableText.h"
#include "TrustSource.h"
#include "ConsoleConfig.h"
#include "DatabaseConfig.h"
#include "DefaultChatConfig.h"
#include "DefaultChatRefusal.h"
#include "DiagnosticsConfig.h"
#include "DialConfig.h"
#include "NetworkLimitsConfig.h"
#include "ConnectionTestConfig.h"
#include "ConnectionTestRunner.h"
#include "DialReason.h"
#include "GossipConfig.h"
#include "KeepaliveConfig.h"
#include "OutboxConfig.h"
#include "GossipEntry.h"
#include "GroupManager.h"
#include "GroupRefusal.h"
#include "GroupsConfig.h"
#include "KeepMessagesHold.h"
#include "MessageRetention.h"
#include "MessageRetentionBatch.h"
#include "MessageRetentionClock.h"
#include "MessageRetentionSweep.h"
#include "MessageChangeConfig.h"
#include "MeshConfig.h"
#include "MeshStats.h"
#include "GroupInvitation.h"
#include "GroupInvitationRecord.h"
#include "GroupInvitationAnswer.h"
#include "GroupAcceptance.h"
#include "PluginConfig.h"
#include "PluginInvitation.h"
#include "PluginInvitationAnswer.h"
#include "PluginMissedAttempt.h"
#include "PluginOutboxEntry.h"
#include "PluginSession.h"
#include "GroupPayload.h"
#include "IdentityCardPayload.h"
#include "IdentityInUseKind.h"
#include "InboxMessageManager.h"
#include "InterfaceVerdictLog.h"
#include "HeardAnnounce.h"
#include "JoinedNetwork.h"
#include "LanEndpoint.h"
#include "LanFromBluetoothOutcome.h"
#include "HostEndpoint.h"
#include "KnownAddress.h"
#include "LinkByeReason.h"
#include "LocalIdentity.h"
#include "FirewallWatcher.h"
#include "LocalNetworks.h"
#include "NetworkDefaults.h"
#include "AddedAddresses.h"
#include "AddedAddressRow.h"
#include "AddressFieldReader.h"
#include "ListedHostsPolicy.h"
#include "SearchDistance.h"
#include "SearchMechanisms.h"
#include "NetworkMonitor.h"
#include "NetworkStartProblem.h"
#include "NetworkStats.h"
#include "Notification.h"
#include "SmartAttachmentQuality.h"
#include "SmartChatMessagePlacement.h"
#include "SmartDefaultChatCap.h"
#include "SmartMemberCardRequests.h"
#include "SmartPasswordProtection.h"
#include "SmartDefaultChatPace.h"
#include "SmartStrangerChatPace.h"
#include "SmartNewIdentityPace.h"
#include "StrangerChatConfig.h"
#include "SmartHeardUnreached.h"
#include "SmartLanFromBluetooth.h"
#include "SmartMeshBeep.h"
#include "SmartMeshRoute.h"
#include "SmartOutbox.h"
#include "SmartNewestPace.h"
#include "PresenceStatus.h"
#include "SmartMessageChange.h"
#include "SmartPollRules.h"
#include "SmartPeerCheck.h"
#include "SmartPresenceSlots.h"
#include "SmartSendClass.h"
#include "SendPriority.h"
#include "PeerLinkTable.h"
#include "PendingSightTable.h"
#include "SightPeer.h"
#include "UnreadCounts.h"
#include "UserIdentityPayload.h"
#include "PeerListDigestPayload.h"
#include "PowerSaveProbeInterface.h"
#include "PresetMessageList.h"
#include "RelayEnvelopeDeduplicator.h"
#include "RelayReplayCounter.h"
#include "RelayReplayWindow.h"
#include "RelayDrop.h"
#include "RelayEnvelopeHold.h"
#include "RelayEnvelopeTracker.h"
#include "RelayRateLimiter.h"
#include "RelayRefusalPayload.h"
#include "UnknownTypeLedger.h"
#include "PeerWarnOnce.h"
#include "ReachabilityLeaseTable.h"
#include "RelayRoutingTable.h"
#include "RemovalFromList.h"
#include "SecurityManager.h"
#include "LocalAnnounce.h"
#include "SigningIdentity.h"
#include "UserManager.h"
#include "VNumberManager.h"
#include "WaitingMessages.h"
#include "WakeConfig.h"
#include "CatalogueReader.h"
#include "SearchRunProgress.h"
#include "SmartSearchProgress.h"
#include "UpdateChecker.h"
#include "UpdatePolicy.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QNetworkAddressEntry>
#include <QObject>
#include <QPair>
#include <QSet>
#include <QTimer>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>

class BluetoothConnection;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
class LegacyConnection;
#endif
class ChatMessagePayload;
class CompactBeepPayload;
class Connection;
class GossipPayload;
class PluginHost;
class QFile;
class QSettings;
class RelayEnvelopePayload;
class SecretStoreInterface;
class UserPreferencesPayload;

/**
 * @class Core
 * @brief Owns the local user repository and turns an announced peer QUuid into a userId.
 *
 * Core, not NetworkManager, owns the user repository, so the uuid a
 * link announces is resolved here. Meant to live on its own thread,
 * separate from NetworkManager's; the Connection* passed around is an
 * opaque token, never dereferenced.
 *
 * **Member implementations are split by topic across `Core.cpp`
 * (construction, the tick-driven heartbeat), `CoreUser.cpp` (User
 * identity/profile/avatar), `CoreGroup.cpp` (CustomGroup
 * lifecycle), `CoreConnection.cpp` (connect/disconnect, identity
 * resolution, message dispatch), and `CoreChat.cpp` (ChatMessage
 * send/receive, receipts)** -- one class, one header, pure source
 * organization.
 */
class Core : public QObject
{
  Q_OBJECT

public:
  /** @brief How an E2E identity-anchor update was learned (TrustSource.h). */
  using TrustSource = ::TrustSource;

  /** @brief What an answer to a group invitation came to, on the side that received it. Local only (a signal's argument), never persisted. */
  enum class InvitationAnswerOutcome
  {
    Joined,        /**< Inviter: the invitee accepted and was added. */
    AlreadyMember, /**< Inviter: she accepted and was a member already (another admin completed first). */
    Declined,      /**< Inviter: she declined. */
    NoLongerValid, /**< Inviter: the invitation could not be completed, "no longer valid" answered; invitee: the inviter said so. */
    Refused        /**< Inviter: the acceptance did not verify (signature or card) -- the invitation stays pending. */
  };

  /** @brief What blockUser() takes with the person blocked. Local only, never persisted. */
  enum class BlockOption
  {
    EmptyKeptData = 0x1,    /**< The private chat's messages, the photo, the profile's details. */
    RemoveFromGroups = 0x2  /**< Their place in every group the local user administers. */
  };
  Q_DECLARE_FLAGS( BlockOptions, BlockOption )

  explicit Core( VNumberManager& vnumber_manager, QObject* parent = Q_NULLPTR );
  ~Core() override;

  /**
   * @brief Loads (or creates, on the very first run) the local User and installs it in the user repository.
   * @param settings Backing store; must already be open/usable. See LocalUserStore.
   * @param secret_store Backing store for the E2E identity keypair, the process's one store (CoreServices::secretStore()) -- see E2EIdentityStore.
   * @param identity_override When non-null, forces the local user's uuid to this value instead of
   * whatever LocalUserStore/LocalIdentity would otherwise derive -- meant for running multiple
   * independent identities under one OS account (e.g. --identity-seed on the command line), never
   * a normal-run code path.
   * @param app_version This build's own QCoreApplication::applicationVersion(), stored on the local
   * User's own UserSystemInfo and from then on synced to every peer
   * (`UserPreferencesPayload`). Left empty (the default) in a bare-Core unit
   * test with no real QCoreApplication -- harmless, same "stays empty until
   * something sets it" shape UserSystemInfo already has for every field.
   * @param build_epoch_secs HEAD's commit date in whole seconds (BEEBEEP_BUILD_EPOCH_SECS, handed
   * down from main() so `core` never includes Version.h) -- ClockGuard's one certain floor, 0 for none.
   */
  void initializeLocalUser( QSettings& settings, SecretStoreInterface& secret_store, const QUuid& identity_override = QUuid(),
                            const QString& app_version = QString(), qint64 build_epoch_secs = 0 );

  /**
   * @brief The account and domain the local uuid was derived from, the only OS account this installation ever announces.
   *
   * Set by CoreServices from LocalIdentityStore::resolve() -- stored
   * with the uuid, so it keeps deriving it after the network's DNS
   * suffix changes. Empty for a seeded, random or mobile identity, and
   * in a bare Core: nothing is announced then
   * (LocalIdentity::accountToAnnounce(), used by
   * localPreferencesPayload() and by ServiceHost's legacy HELLO alike).
   */
  void setLocalIdentitySeed( const LocalIdentity::OsAccountInfo& seed );

  /** @brief See setLocalIdentitySeed(). */
  [[nodiscard]] const LocalIdentity::OsAccountInfo& localIdentitySeed() const noexcept;

  /**
   * @brief Replaces the local user's own UserProfile, persists it, and proactively re-announces it: the full profile to every connected peer this installation canShareProfileWith(), and -- when displayName or color changed -- the UserIdentity alone to every other connected peer.
   *
   * A no-op if field-for-field identical to the current profile
   * (`UserProfile::operator==()` ignores `lastModified()`). Otherwise
   * stamps `lastModified()` to now itself, never trusting a caller-supplied
   * timestamp -- the conditional-fetch protocol depends on it meaning
   * "when this really changed" (see `UserProfileRequestPayload`).
   * @param new_profile The profile to adopt; only its lastModified() is ignored/overwritten.
   * @return True if anything actually changed.
   */
  bool updateLocalProfile( const UserProfile& new_profile );

  /**
   * @brief Replaces the local user's own UserPreferences, persists them, and proactively re-announces them to every currently connected peer.
   * @return True if anything actually changed (UserPreferences::operator==()).
   */
  bool updateLocalPreferences( const UserPreferences& new_preferences );

  // Circles

  /**
   * @brief The administrator's `[Circles]`: a list it sets replaces the user's own and locks it.
   *
   * Called once at start, before or after initializeLocalUser(); the
   * user's own list stays saved and comes back the day the rc stops
   * setting it. The headless relay gets CirclesPolicy::none(): it has no
   * circles at all.
   */
  void setCirclesPolicy( const CirclesPolicy& policy );

  /**
   * @brief What kind of node this installation is: its Announce and its preferences say so. Call before the network starts.
   *
   * NodeClass::Relay for the headless relay product, which every
   * installation accepts whatever its circles; Standard otherwise.
   */
  void setLocalNodeClass( NodeClass node_class ) noexcept;

  /** @brief See setLocalNodeClass(). */
  [[nodiscard]] inline NodeClass localNodeClass() const noexcept { return m_localNodeClass; }

  /**
   * @brief The operating system this installation runs on, as its preferences tell every peer. Call before initializeLocalUser().
   *
   * QSysInfo::productType(): "android", "ios", "macos", "windows", a Linux
   * distribution's id. Handed in rather than read here, like the versions
   * initializeLocalUser() takes, so a test poses as any system.
   */
  void setLocalOperatingSystem( const QString& operating_system );

  /**
   * @brief The interface's language, as the loaded translation names it ("it", "pt_BR"; empty for none). Call before the update checks start.
   *
   * Fixed for the run (a language chosen applies at the next start): the
   * update check's `lang` and the support file's language read it.
   */
  void setInterfaceLanguage( const QString& translation_language );

  /** @brief See setInterfaceLanguage(). */
  [[nodiscard]] QString interfaceLanguage() const;

  /**
   * @brief The picture types this installation can draw, as its preferences tell every peer. Call before the network starts.
   *
   * QImageReader::supportedMimeTypes(), handed in by the interface: Core
   * links no image decoder, and the relay, which never shows a picture,
   * hands in none -- an empty list, which a sender reads as unknown.
   */
  void setLocalReadableImageTypes( const QStringList& mime_types );

  /** @brief See setLocalReadableImageTypes(). */
  [[nodiscard]] inline const QStringList& localReadableImageTypes() const noexcept { return m_localReadableImageTypes; }

  /**
   * @brief The LinkCapability bits this build announces in its preferences: what it can open or understand beyond the LAN.
   *
   * A bit is set only by a build that has what it names.
   */
  [[nodiscard]] quint32 localLinkCapabilities() const noexcept;

  /**
   * @brief Replaces how this installation reads its own LAN addresses (the interfaces NetworkInterfaceFilter accepts), for a test that poses on a network.
   *
   * Read again at every refreshLocalLanEndpoints().
   */
  void setOwnLanAddressesReaderForTest( const std::function<QList<QNetworkAddressEntry>()>& reader );

  /** @brief The LAN endpoints user_id last sent over its Bluetooth link this run (LanEndpointsPayload); empty when none. */
  [[nodiscard]] QList<LanEndpoint> peerLanEndpoints( VNumber user_id ) const;

  /**
   * @brief The circles in use: circleNames() while they count, none while paused or Office is off (OfficeSwitches).
   *
   * **Every judgement of sight reads this one**: the Announce, our
   * declarations and lists, the verdicts, the group rule. With none in use
   * we act as an installation with no circles.
   */
  [[nodiscard]] CircleList circles() const;

  /** @brief The local user's circles as kept, in use or not: the administrator's when the rc sets them, else the user's own. What Settings lists and edits. */
  [[nodiscard]] CircleList circleNames() const;

  /** @brief Settings > Office's master switch as it reads: the stored one, or on while the administrator locks Office. */
  [[nodiscard]] bool isOfficeEnabled() const;

  /** @brief True when the administrator's `[Office] Locked` holds Office on: the switches shown, none changeable. */
  [[nodiscard]] inline bool isOfficeLocked() const noexcept { return m_officeLocked; }

  /** @brief The circles' own switch as stored: true while the person paused them (the names kept). */
  [[nodiscard]] bool areCirclesPaused() const;

  /**
   * @brief Turns Office's master switch on or off; refused (false) while locked or when nothing changes.
   *
   * Off, neither the network password nor the circles apply, each keeping
   * its own switch for the master's return. A change of what applies is
   * applied at once: the circles judged again, the network restarted when
   * the password's use changed.
   */
  bool setOfficeEnabled( bool enabled );

  /** @brief Pauses the circles or takes them up again, the names kept; refused (false) while Office is locked, the rc sets the circles, or nothing changes. */
  bool setCirclesPaused( bool paused );

  /** @brief The administrator's `[Office] Locked`, read at start before the network (RcPolicy::officeLocked()). */
  void setOfficeLockedByPolicy( bool locked );

  /** @brief True when the rc sets the list: shown, not editable. */
  [[nodiscard]] inline bool isCirclesLocked() const noexcept { return m_circlesPolicy.circles.has_value(); }

  /**
   * @brief Replaces the local user's circles, persists them and announces them like any preference.
   * @param circles Built with CircleList::add(), so every name already passed the rules.
   * @return CircleRefusal::Locked when the rc sets the list, else CircleRefusal::None (changed or not).
   */
  CircleRefusal setCircles( const CircleList& circles );

  /** @brief What the Announces of bound ids last declared of their circles (tokens) and class, in sight or not; expired with their claims. */
  [[nodiscard]] inline const CirclesHeard& circlesHeard() const noexcept { return m_circlesHeard; }

  /** @brief Whose each anonymous Announce id is, as linked peers proved it, and the stamps they told. */
  [[nodiscard]] inline const AnnounceBindingTable& announceBindings() const noexcept { return m_announceBindings; }

  /**
   * @brief True when uuid is out of our sight (CircleSight) by what it declared lately: its Announce heard or the preferences of a link still up, the later.
   *
   * **The later of the two words**: what an Announce declared and what a
   * link's preferences declared, whichever arrived last
   * (declaredInSight()) -- an Announce heard before a change must not
   * discard what the link admitted after it, nor stale preferences hide a
   * peer whose newer Announce came first.
   *
   * **False when nothing fresh is known**: a peer known only from a gossip
   * entry, a group's members or an introduction is not presumed to have
   * no circles, and **neither is one gone offline**: the circles its last
   * link brought stay saved with its row, to be shown, but it may have
   * changed them since -- a dial reaches it and the link judges it, at the
   * cost of that one dial. What asks for a dial without an Announce of the
   * peer in hand (a saved address, a gossip entry, a queue) asks this
   * first.
   */
  [[nodiscard]] bool isKnownOutOfSight( const QUuid& uuid ) const;

  /**
   * @brief Whether user_id is in our sight across a hop, either way: declaredInSight(), and with nothing declared, as having no circles.
   *
   * **No entry at all reads as a list of none**, as an entry with no list
   * does: with circles of ours, what such a person relays to us is dropped
   * and nothing of ours goes to them through a hop (usableRelayHopFor(),
   * reportedRelayHopFor()) until a word -- a link, an Announce, their own
   * list -- says they are in sight. Their own end judges us as well.
   */
  [[nodiscard]] bool isInSightAcrossAHop( VNumber user_id ) const;

  /** @brief The same question by uuid, for someone who may have no row yet: what is asked before a relayed message makes one. */
  [[nodiscard]] bool isInSightAcrossAHop( const QUuid& uuid ) const;

  /** @brief isKnownOutOfSight() for a remote user's row; false for the local user and for an id with no row. */
  [[nodiscard]] bool isUserKnownOutOfSight( VNumber user_id ) const;

  /** @brief How many messages wait in the outbox for user_id -- what reaches it once it is reachable. */
  [[nodiscard]] inline int queuedMessageCount( VNumber user_id ) const { return m_outbox.countFor( user_id ); }
  /**
   * @brief Whether Core owes user_id something it would send again once they are online: what a Nearby dial is worth making for.
   *
   * Asked at every Nearby hearing, so it stops at the first source found,
   * cheapest first: the outbox's queue for them (a hash look-up); a vote
   * and an edit or deletion dispatched and unacknowledged
   * (m_pendingVoteTicksSinceAttempt, m_pendingChangeTicksSinceAttempt: a
   * look-up per item owed, O(items owed)); a plugin session's datum
   * unacknowledged (PluginHost::hasPendingDataFor(), O(running sessions x
   * pending)); last, a chat message dispatched and unacknowledged
   * (m_pendingDeliveryAcks in the Sent state for them, O(messages owed),
   * the largest). **Deliberately left out**: a reaction, which leaves its
   * map once dispatched and is never sent again (queued, it is in the
   * outbox); a file's chunks, which resume on the receiver's own request;
   * a plugin's durable rows of a session not running, sent when the session
   * starts, not when they come online; and what every connection sends
   * anyway (preferences, identity requests, group definitions, read
   * cursors, read acks), which no dial is worth making for.
   */
  [[nodiscard]] bool hasDeliveriesAwaitingFor( VNumber user_id ) const;

  /**
   * @brief Whether a transfer with user, paused by its lost link and small enough for Bluetooth, waits for a connection there.
   *
   * **Once per pause**: the first connection that comes up, on any link,
   * ends the asking (onFileTransferActiveRowsForPeerLoaded()). The
   * receiver asks for its file on it; a send whose receiver asks nothing
   * would otherwise open a connection after each idle close, for good.
   */
  [[nodiscard]] bool hasTransferAwaitingBluetooth( const User& user );
  /** @brief How many items hasDeliveriesAwaitingFor() would find for user_id, each source counted whole: for the log only. */
  [[nodiscard]] int deliveriesAwaitingCount( VNumber user_id ) const;

  /**
   * @brief The pairs of group_id's members, ourselves left out, that share none of our circles (GroupSightRule).
   *
   * What an admin is told of the group: two such members may not see each
   * other, and each receives the group only from the members in its own
   * sight. Judged as groupSightBlockerOf() judges, on the circles each last
   * shared with us; nobody is apart while we have no circles. Each pair
   * once, the smaller id first.
   * @return Empty for a group not known, or not a custom group.
   */
  [[nodiscard]] QList<std::pair<VNumber, VNumber>> groupMembersOutOfSightOfEachOther( VNumber group_id ) const;

  /**
   * @brief Whether a peer linked for the first time is held until the circles its preferences declare are judged (CircleSight).
   *
   * Held, it is not Online, not shown and asked nothing: our own
   * preferences go out on its first link at once, and its own decide --
   * in sight, it arrives as any peer does; out of sight, or silent for
   * KeepaliveConfig::circlesHoldWaitMsecs, every link of it closes with a
   * Bye that says so, as when what it sends meanwhile passes the hold's
   * room (circlesHoldBytesPerPeer, circlesHoldBytesTotal; makeRoomInCirclesHold()).
   * An Announce of it already heard judges it as soon as its link is up.
   *
   * **Deliberately off in a bare Core**: on in every installation
   * (CoreServices turns it on), off where a test feeds a link's events
   * without the preferences a real peer always sends first, so a test of
   * anything else connects a peer in one call.
   * @param holds Whether to hold.
   */
  void setHoldsPeersUntilJudged( bool holds ) noexcept;

  /** @brief See setHoldsPeersUntilJudged(). */
  [[nodiscard]] inline bool holdsPeersUntilJudged() const noexcept { return m_holdsPeersUntilJudged; }

  /**
   * @brief True while user_id's row was made by a link whose circles are not judged yet (or judged out of sight, the links closing): no list shows it.
   *
   * A peer known from before keeps its row while held, offline as it was.
   */
  [[nodiscard]] inline bool isHiddenUntilJudged( VNumber user_id ) const noexcept { return m_pendingSight.isUserMinted( user_id ); }

  /**
   * @brief Sets png_bytes as the local user's own avatar, persists it, and proactively re-announces it to every currently connected peer this installation currently canShareProfileWith().
   *
   * **Deliberately takes ready PNG bytes and never decodes**: preparing a
   * picked file (any format, EXIF orientation, the square the person
   * cropped, downscaling to at most 512x512, PNG encoding) is the GUI's job
   * (AvatarCropper, AvatarImagePreparer); core only checks the bytes with
   * PngImage::isAcceptableAvatar(), so a headless node never needs an image
   * decoder -- and takes any proportions a console or a plugin hands it.
   * @param png_bytes The new avatar as PNG bytes.
   * @return True if png_bytes is an acceptable avatar PNG that differs from the current avatar (by content hash); false otherwise, with nothing changed or sent.
   */
  bool updateLocalAvatar( const QByteArray& png_bytes );

  /**
   * @brief Takes the local user's own avatar away, persists it, and tells every currently connected peer: they draw the initials again.
   *
   * A change as any other, with its own lastModified(): a peer away now asks at
   * its next connection, and is answered with no picture.
   * @return True if there was an avatar; false otherwise, with nothing changed or sent.
   */
  bool removeLocalAvatar();

  /**
   * @brief True once the local user has gone through the UI's blocking first-run review screen -- see LocalUserStore::hasBeenConfigured().
   *
   * Also true (never blocks) if initializeLocalUser() was never given a
   * real QSettings -- a bare Core in a unit test.
   */
  [[nodiscard]] bool isLocalProfileConfigured() const;

  /**
   * @brief Records that the local user has gone through the first-run review screen.
   *
   * Emits userUpdated( ID_LOCAL_USER ) so the UI dismisses the review
   * screen even with no accompanying profile/avatar edit, then
   * localProfileConfirmed() -- at every call, whatever the flag was before:
   * see that signal's own doc comment for what it exists to trigger.
   */
  void confirmLocalProfile();

  /**
   * @brief "Use a separate identity on this computer": this data folder becomes a new identity from the next start
   * (SeparateIdentity::apply(): the database password carried over, new keys then), and separateIdentityReady() says
   * whether it did. Nothing running changes: the caller restarts BeeBEEP.
   */
  void useSeparateIdentity();

  /**
   * @brief Asks CoreServices to abandon the database that currently won't open and start a brand new one.
   *
   * The explicit, user-confirmed "start fresh" action: CoreServices
   * renames the existing file aside (never deletes it -- recoverable
   * later if the password is ever remembered) before creating a new
   * one. Fire-and-forget; only meaningful while databaseReady(false,
   * true) is the last thing this installation heard from ServiceHost.
   */
  void startFreshDatabase();

  /**
   * @brief "Start with new keys" for DatabaseOpenFailure::KeyMissing: asks CoreServices to set beebeep.secrets, the
   * database and the cache aside (".old-keys-<time>", never deleted); databaseNewKeysSetAside() answers, and the window
   * closes -- the next start is a first run with new keys. Refused (nothing done) in any other state.
   */
  void startWithNewKeys();

  /**
   * @brief Starts a backup of this installation into target_path (BackupTarget::newFilePath(), shown to the person first);
   * backupExportProgress() and backupExportFinished() follow when it returns true, and only then.
   * @param target_path The file to write, in the folder the person chose.
   * @param password Moved in and handed on by move: wiped by the export in the buffer it holds. Blank: not sealed.
   * @return False with nothing started: no export wired (setBackupExportStarter()), one already runs, or this run
   * writes nothing into its data folder.
   */
  [[nodiscard]] bool startBackupExport( const QString& target_path, QString&& password );

  /** @brief Asks the running backup to stop; backupExportFinished( Cancelled ) when it has. Nothing when none runs. */
  void cancelBackupExport();

  /**
   * @brief The restore screen's password, while databaseOpenFailure() is RestorePending: the backup restored with it.
   * @param password Moved in and handed on by move, wiped where it is held.
   * @param needed_bytes Set for NotEnoughSpace: the whole amount needed on the data folder's volume.
   * @return WrongPassword (another may be tried); Done or Failed (the restore ended: this run starts again); Damaged,
   * NewerBuild, NotEnoughSpace, FailedNothingMoved (nothing restored, nothing moved), the last also when no restore waits.
   */
  [[nodiscard]] BackupRestoreResult restoreBackup( QString&& password, qint64* needed_bytes );

  /** @brief CoreBootstrap's hook while a restore waits for its password (BackupRestoreAtStart::tryPassword()). */
  void setBackupRestorer( std::function<BackupRestoreResult( QString&& password, qint64* needed_bytes )> restore );

  /** @brief CoreServices's hook: what starts and cancels an export (CoreServices::startBackupExport(), BackupExport::cancel()). */
  void setBackupExportStarter( std::function<bool( const QString& target_path, QString&& password )> start, std::function<void()> cancel );

  /** @brief The running export's step and percentage (-1: none to say) -- CoreServices's hook, from BackupExport::progress(). */
  void reportBackupExportProgress( BackupExport::Step step, int percent );

  /** @brief The running export's end -- CoreServices's hook, from BackupExport::finished(). */
  void reportBackupExportFinished( BackupExportResult result, qint64 needed_bytes );

  /**
   * @brief Records the database's current open state -- ServiceHost's own hook into Core for this, mirroring raiseSystemNotification()'s "external subsystem reports something the UI needs to know" shape (CoreServices's own ServiceHost::databaseReady() handler calls this).
   *
   * Unlike raiseSystemNotification() (a transient, fire-and-forget text
   * event), this is real queryable state: a wrong-password failure needs
   * to keep the UI showing a recovery screen (`isDatabaseUnavailable()`/
   * `isDatabaseWrongPassword()`) until it's actually resolved, not just
   * flash a banner once.
   * @param unavailable False once the database opens successfully (clears any earlier failure); true means it is not usable right now.
   * @param open_failure Why it is unavailable -- see databaseOpenFailure(); None while unavailable only because its password could not be kept or read (their own banners).
   */
  void reportDatabaseAvailability( bool unavailable, DatabaseOpenFailure open_failure );

  /** @brief True if the database is currently known to be unusable -- see reportDatabaseAvailability(). False until that is ever called, and again once it reports success. */
  [[nodiscard]] bool isDatabaseUnavailable() const noexcept;

  /** @brief Why the database did not open, while isDatabaseUnavailable(): each failure but None has its own screen. None while available. */
  [[nodiscard]] DatabaseOpenFailure databaseOpenFailure() const noexcept;

  /** @brief True only when databaseOpenFailure() is WrongPassword -- the one case that offers startFreshDatabase(). */
  [[nodiscard]] bool isDatabaseWrongPassword() const noexcept;

  /**
   * @brief Asks CoreServices to open the database again with the password it has: "Try again" for DatabaseOpenFailure::CannotOpen.
   *
   * The folder may be reachable now (a network drive connected, space
   * freed). Fire-and-forget: the outcome comes back through
   * reportDatabaseAvailability().
   */
  void retryDatabaseOpen();

  /**
   * @brief Records whether this installation's E2E identity could be read -- ServiceHost's hook, the identity's counterpart of reportDatabaseAvailability().
   *
   * **No identity, no network**: a link proves its uuid with the static
   * key, so a node whose stored key could not be read does not link at
   * all -- the same posture as a database that could not be opened.
   * **Rejected: a key made up for the session**: every restart would be
   * a key change at every peer, training users to accept key changes
   * and making a legitimate node look like an impostor.
   * @param unavailable True when ServiceHost found no E2E identity and left the network down; false otherwise.
   */
  void reportIdentityAvailability( bool unavailable );

  /** @brief True while ServiceHost left the network down because this installation's E2E identity could not be read -- see reportIdentityAvailability(). */
  [[nodiscard]] bool isIdentityUnavailable() const noexcept;

  /**
   * @brief Records whether the data folder could be written at ServiceHost's start -- the data folder's counterpart of reportDatabaseAvailability().
   *
   * **Deliberately a state, not a notification**: while it lasts nothing
   * the person does may be saved, so the UI keeps saying it on top of
   * every screen instead of flashing it once. Checked once per start, so
   * it clears at the next start that finds the folder writable.
   * @param folder The folder checked: the database's own.
   * @param writable False when the folder is not accessible or not writable.
   */
  void reportDataFolderWritable( const QString& folder, bool writable );

  /** @brief True while the data folder was found not writable at the last start -- see reportDataFolderWritable(). */
  [[nodiscard]] bool isDataFolderUnwritable() const noexcept;

  /** @brief The folder reportDataFolderWritable() last checked; what a message about it names. */
  [[nodiscard]] QString dataFolderChecked() const;

  /**
   * @brief How many ticks apart Core looks at the settings file's writability, so a file fixed by hand clears its banner within half a minute.
   *
   * Each look is QSettings::isWritable(): an open of the file for reading
   * and writing, closed at once -- and with no file, its folder made and a
   * temporary file opened beside it. **Never where that would write**: the
   * check does not run under a data folder this run does not write, nor
   * beside the data folder's own banner.
   */
  static constexpr int c_settingsFileCheckTicks = 30;

  /**
   * @brief Writes the settings to disk now and looks at whether the file still takes them: the one road for every sync Core asks.
   *
   * Qt's own deferred sync writes the rest and tells nobody: the tick's
   * check (c_settingsFileCheckTicks) covers it.
   */
  void syncSettings();

  /**
   * @brief Looks at whether the settings file can be written, and keeps the answer as a state -- at ServiceHost's start, in syncSettings() and every c_settingsFileCheckTicks ticks.
   *
   * **Deliberately the file's writability, not QSettings::status()**: a
   * status says a write failed once and keeps saying it after the file
   * is fixed, while a read-only file is exactly what loses a setting.
   * Never under a data folder this run does not write
   * (isDataFolderReadOnly()) nor beside the data folder's own banner
   * (isDataFolderUnwritable()): one banner for one cause.
   */
  void checkSettingsFileWritable();

  /** @brief True while the settings file was found read-only: a changed setting stays in this run's memory only -- see checkSettingsFileWritable(). */
  [[nodiscard]] bool isSettingsFileUnwritable() const noexcept;

  /** @brief The settings file checkSettingsFileWritable() last found read-only; what the banner names. */
  [[nodiscard]] QString settingsFileChecked() const;

  /**
   * @brief Reads the data folder's set-aside/ again, off Core's thread, and keeps the list -- at ServiceHost's start and after a delete.
   *
   * By the entries' names and a stat of their files alone (SetAside::entries()).
   * Nothing without a settings file: a bare Core has no data folder of its own.
   */
  void refreshSetAsideEntries();

  /** @brief What BeeBEEP kept instead of deleting, oldest first, as refreshSetAsideEntries() last read it: Settings > Data's Archive. */
  [[nodiscard]] const QList<SetAsideEntry>& setAsideEntries() const noexcept;

  /**
   * @brief Deletes one entry the person chose, off Core's thread (SetAside::remove()), then reads the list again.
   *
   * **The only way an entry goes**: BeeBEEP never deletes one on its own.
   * entry_name is checked by SetAside::remove(), which builds the path
   * itself.
   */
  void deleteSetAside( const QString& entry_name );

  /**
   * @brief Records whether the data folder could be made its owner's alone at this start -- CoreBootstrap's hook, once.
   *
   * **Deliberately a notice, not a state**: the place may be the person's
   * own choice (a FAT stick, a network share), where nothing in BeeBEEP can
   * change it; said once a start, closed by them, said again at the next.
   * @param is_private False when other users of the computer may read the folder.
   */
  void reportDataFolderPrivate( bool is_private );

  /** @brief True when the data folder could not be made private at this start -- see reportDataFolderPrivate(). */
  [[nodiscard]] bool isDataFolderNotPrivate() const noexcept;

  /**
   * @brief Tells Core whether this run's master secret is kept with the data: a portable copy's, in its own settings file.
   *
   * Whoever copies such a folder reads everything in it, wherever they open
   * it: said once per folder, in place of "cannot be made private"
   * (isMasterKeptWithData()). False with --secret-file, which keeps the
   * master elsewhere even in a portable folder.
   * @param kept_with_data True when the master came from the folder's own settings file.
   */
  void reportMasterKeptWithData( bool kept_with_data );

  /** @brief True when this run's master secret is kept with the data -- see reportMasterKeptWithData(). */
  [[nodiscard]] bool isMasterKeptWithData() const noexcept;

  /**
   * @brief Tells Core whether this run's master secret is in the settings file because this computer has no keyring: an installed BeeBEEP, not a portable copy.
   *
   * The data stays encrypted, the master readable only by its owner -- but
   * whoever copies the data folder opens everything. Said by a notice until
   * the person hides it (isMasterWithoutKeyring()). False with --secret-file
   * and in a portable copy (reportMasterKeptWithData() says that one).
   * @param without_keyring True when the master came from the settings file of an installed BeeBEEP.
   */
  void reportMasterWithoutKeyring( bool without_keyring );

  /** @brief True when this run's master secret is in the settings file for want of a keyring -- see reportMasterWithoutKeyring(). */
  [[nodiscard]] bool isMasterWithoutKeyring() const noexcept;

  /**
   * @brief Records the computers that run BeeBEEP under another network password, on any network -- the network thread's SmartOtherPasswordHosts.
   *
   * **Deliberately shown on no screen**: two groups on one network may be
   * on purpose. The log and the console's status say it; the evidence the
   * Users list's offers will weigh.
   * @param hosts Their addresses, the last confirmed first; empty when none is left.
   */
  void reportOtherPasswordHosts( const QStringList& hosts );

  /** @brief The addresses reportOtherPasswordHosts() last gave, the last confirmed first. */
  [[nodiscard]] const QStringList& otherPasswordHosts() const noexcept;

  /**
   * @brief Records the computers heard under our own saved network password while it does not apply (Settings > Office) -- the network thread's listen-only key.
   *
   * **Memory only**: no host and no count is stored; the evidence of the
   * Users list's offer to turn Office on again (officeOffer()).
   * @param hosts Their addresses, the last confirmed first; empty when none is left.
   */
  void reportOwnPasswordHosts( const QStringList& hosts );

  /** @brief The addresses reportOwnPasswordHosts() last gave, the last confirmed first. */
  [[nodiscard]] const QStringList& ownPasswordHosts() const noexcept;

  /** @brief How many peers are out of sight now: known so by what they declared, kept to be dialed again, or that closed a link on our declaration. */
  [[nodiscard]] int peersOutOfSightCount() const;

  /** @brief What the Users list, empty, offers about Office now (OfficeOffer): computed on each call. */
  [[nodiscard]] OfficeOffer::Offer officeOffer() const;

  /**
   * @brief Records whether the system refuses the local network -- the network thread's two roads: Bonjour refused by policy, every discovery write refused as unreachable.
   *
   * **Deliberately a state, not a notice**: nobody can be reached while it
   * lasts, and it ends by itself at the first registration the system
   * confirms, or the first write that goes. On macOS it is the Local
   * Network permission refused.
   * @param unreachable True while it is in force.
   */
  void reportLocalNetworkUnreachable( bool unreachable );

  /** @brief What reportLocalNetworkUnreachable() last said. */
  [[nodiscard]] bool isLocalNetworkUnreachable() const noexcept;

  /** @brief True once a BeeBEEP 5.x open with our own profile announced itself in this run (onLegacyIdentityResolutionRequested()). */
  [[nodiscard]] bool isLegacyOwnProfileSeen() const noexcept;

  /**
   * @brief The person is back in BeeBEEP, maybe from the system's settings: while the local network is refused, asked again at once (localNetworkRecheckRequested()).
   *
   * A no-op while it is not refused: nothing to learn, nothing sent.
   */
  void recheckLocalNetwork();

  /**
   * @brief Tells Core whether its secret store writes a file in the data folder (beebeep.secrets, or the settings file when there is no OS keyring) rather than the keyring -- CoreServices's hook, once, before ServiceHost starts.
   *
   * Only decides which words a refused database-password save gets: see
   * reportDatabasePasswordUnsaved().
   */
  void setSecretStoreIsFile( bool is_file ) noexcept;

  /**
   * @brief Tells Core that nothing may be written into the data folder this run -- CoreServices's hook, before initializeLocalUser().
   *
   * **One fact, every writer of the data folder asks it**
   * (isDataFolderReadOnly()): set when the data folder holds what this
   * build cannot read without harm (a later BeeBEEP's, or damaged) and when
   * the master secret is in a form this build cannot read. The screen says
   * nothing was changed: the local user, the active day, the clock's floor
   * and the update check's keys are kept in memory only. The log is still
   * written.
   */
  void setDataFolderReadOnly( bool read_only ) noexcept;

  /** @brief Whether this run writes nothing into the data folder -- see setDataFolderReadOnly(). */
  [[nodiscard]] bool isDataFolderReadOnly() const noexcept;

  /**
   * @brief Records that the database password could not be saved, so the database is not opened in this run -- ServiceHost's hook.
   *
   * **Never a database under a password nobody kept**: it would be lost
   * at the next start, and every message with it. In the OS keyring the
   * UI says so (isDatabasePasswordUnsavedInKeyring()); in a file in the
   * data folder the cause is the folder, so it is reported as unwritable
   * (reportDataFolderWritable()) and its banner says it. Cleared only by a
   * later save that succeeds, or by a new process.
   * @param folder The data folder, named by the data-folder banner when the store is a file.
   */
  void reportDatabasePasswordUnsaved( const QString& folder );

  /** @brief True once the database password could not be saved in this run: ServiceHost then leaves the database closed -- see reportDatabasePasswordUnsaved(). */
  [[nodiscard]] bool isDatabasePasswordUnsaved() const noexcept;

  /** @brief isDatabasePasswordUnsaved() in the OS keyring: what the UI's own banner says. A store in a file is the data-folder banner's. */
  [[nodiscard]] bool isDatabasePasswordUnsavedInKeyring() const noexcept;

  /**
   * @brief Records that the stored database password could not be read (a locked keyring, a declined prompt), so the database is not opened in this run -- ServiceHost's hook.
   *
   * **Never the wrong-password recovery screen**: the data is intact
   * under a password that exists, and that screen offers to start fresh.
   * In the OS keyring the UI says so
   * (isDatabasePasswordUnreadableInKeyring()); in a file in the data
   * folder it is reported as unwritable, as reportDatabasePasswordUnsaved()
   * does. Cleared only by a new process.
   * @param folder The data folder, named by the data-folder banner when the store is a file.
   */
  void reportDatabasePasswordUnreadable( const QString& folder );

  /** @brief True once the database password could not be read in this run: ServiceHost then leaves the database closed -- see reportDatabasePasswordUnreadable(). */
  [[nodiscard]] bool isDatabasePasswordUnreadable() const noexcept;

  /** @brief isDatabasePasswordUnreadable() in the OS keyring: what the UI's own banner says. A store in a file is the data-folder banner's. */
  [[nodiscard]] bool isDatabasePasswordUnreadableInKeyring() const noexcept;

  /**
   * @brief Records why the network did not start at ServiceHost's last start -- NetworkStartProblem::None when it did.
   *
   * **Deliberately a state, not a notification**, like the data folder's:
   * while it lasts BeeBEEP is offline and nobody finds it, so the window
   * keeps saying it on top, naming the cause, and the console's `status`
   * carries it. Reported at every start of the network thread, so it
   * clears at the next one that starts.
   * A discovery port held by another program (DiscoveryPortBusy) is the
   * one problem with the network up: it clears when NetworkManager's retry
   * binds the port, reported None then.
   * @param problem What NetworkManager::start() named.
   * @param discovery_port The discovery port, for DiscoveryPortBusy's words; 0 otherwise.
   */
  void reportNetworkStartProblem( NetworkStartProblem problem, quint16 discovery_port = 0 );

  /** @brief The discovery port networkStartProblem() names when it is DiscoveryPortBusy; 0 otherwise. */
  [[nodiscard]] quint16 networkStartProblemPort() const noexcept;

  /** @brief Why the network did not start, NetworkStartProblem::None while it did or has not been tried -- see reportNetworkStartProblem(). */
  [[nodiscard]] NetworkStartProblem networkStartProblem() const noexcept;

  /**
   * @brief How the platform says this installation's previous process ended, set once at the start (Android's record; empty elsewhere).
   *
   * Reported by network_stats as `previousExit`; nothing decides on it.
   * @param reason One English line, or empty when the platform keeps no record.
   */
  void setPreviousExitReason( const QString& reason );

  /** @brief See setPreviousExitReason(). */
  [[nodiscard]] const QString& previousExitReason() const noexcept;

  /**
   * @brief Says this start found that the last run did not end, set once at the start; the console's `status` reports it.
   * @param file_name The crash report made of it; empty when the last run ended, or on a phone.
   * @param kind CrashReportStore's word for it.
   */
  void setLastRunReport( const QString& file_name, const QString& kind );

  /** @brief See setLastRunReport(). */
  [[nodiscard]] const QString& lastRunReportFile() const noexcept;

  /** @brief See setLastRunReport(). */
  [[nodiscard]] const QString& lastRunReportKind() const noexcept;

  /**
   * @brief Records why the last Bluetooth search is off the air -- BluetoothManager::searchProblem(), None as each search starts.
   *
   * **A state, as networkStartProblem()**: Find users says it under its
   * switch and the console's `status` carries it; it clears at the next
   * search that goes on the air. **Deliberately the search shortens**: a
   * search lasts as long as its longest way, and with Bluetooth gone that
   * is the window without it -- what is left of it, ending at once if
   * nothing is.
   * @param problem What the Bluetooth backends named.
   */
  void reportBluetoothSearchProblem( BluetoothSearchProblem problem );

  /**
   * @brief This BeeBEEP leaves Bluetooth alone for the whole run (BluetoothTurnedOff): nothing of it is started, and bluetoothSearchProblem() says why from now on.
   *
   * ServiceHost then makes no Bluetooth thread, at the start nor at a
   * restart, so nothing here may wait for one: a search goes by its other
   * ways, and always-on Bluetooth never starts. **What the person chose
   * before stays in the settings, neither read as on nor written**: it
   * counts again in a BeeBEEP that uses Bluetooth. Nothing said to peers changes.
   * Call before the services start: while they run, setBluetoothUsed() alone.
   *
   * @param why TurnedOff, TurnedOffByAdministrator or TurnedOffByPerson: whom the interface names. Anything else turns nothing off.
   */
  void turnBluetoothOff( BluetoothSearchProblem why = BluetoothSearchProblem::TurnedOff );

  /** @brief True after turnBluetoothOff(), until the person turns their own switch on again. */
  [[nodiscard]] bool isBluetoothTurnedOff() const noexcept;

  /** @brief Whether "Use Bluetooth" is not the person's to change: the administrator or the system turned Bluetooth off. */
  [[nodiscard]] bool isBluetoothUseLocked() const noexcept;

  /**
   * @brief The person's "Use Bluetooth" switch: kept (`[Bluetooth] Enabled`) and applied at once.
   *
   * Off, all of Bluetooth goes as at a start with it off: its thread ends
   * (ServiceHost, bluetoothUseChanged()), a search under way goes on by its
   * other ways, and whoever was reached only over Bluetooth is offline
   * (forgetBluetoothPeople()). What was on its way over a link ends as when
   * a link is lost. On, everything is made again, and the search's and
   * "Bluetooth always on"'s own choices, never written by this one, count
   * as before.
   *
   * @return False, and nothing changes, while isBluetoothUseLocked(); true otherwise, also when used was the choice already.
   */
  bool setBluetoothUsed( bool used );

  /**
   * @brief Whoever is still reached over Bluetooth is offline from now, and nobody is near or heard over the mesh any more.
   *
   * ServiceHost calls it once the Bluetooth thread is gone, after what its
   * manager said at the last moment: nobody is left to say a link is down
   * or to hear a contact again, and a lease would show them near until it
   * ran out.
   */
  void forgetBluetoothPeople();

  /** @brief Why the last Bluetooth search is off the air, BluetoothSearchProblem::None while it is on or before any -- see reportBluetoothSearchProblem(). */
  [[nodiscard]] BluetoothSearchProblem bluetoothSearchProblem() const noexcept;

  /**
   * @brief Records whether the database is holding its writes in memory for lack of disk space -- ServiceHost's hook, reported after every sweep with the state that sweep found.
   *
   * **Deliberately the state each sweep finds, not its transitions**: a
   * write that reaches the floor before a sweep turns the degraded mode on
   * by itself, and that sweep then sees no transition at all; the state is
   * right either way.
   * @param writes_held True while new writes are held in memory.
   */
  void reportLowDiskSpace( bool writes_held );

  /** @brief True while the database holds its writes in memory for lack of disk space -- see reportLowDiskSpace(). */
  [[nodiscard]] bool isLowDiskSpace() const noexcept;
  /** @brief True when, during this low-disk hold, some of the user's own messages not yet saved were lost (the hold's own bound passed); false again when the hold ends. */
  [[nodiscard]] bool isLowDiskOwnMessagesLost() const noexcept;

  /**
   * @brief True once savedDataLoaded() was emitted in this run: the stored data has landed.
   *
   * **A fact, not only an event**: a client that attaches after the signal (the database opened before the UI, a
   * warm disk cache, a small database) never hears it, so it reads this from the state the attach brings
   * (CoreStateApp::savedDataLoaded()). Read on Core's thread only, where the publisher builds that state.
   */
  [[nodiscard]] bool isSavedDataLoaded() const noexcept;

  /**
   * @brief Where another installation presenting this identity was last told (an address, or "Bluetooth"); empty while none was in this run.
   *
   * **A fact, not only an event**: identityInUseElsewhere() tells each
   * other installation once, and the network starts before the UI
   * attaches, so a client that attaches later reads this from the state
   * (CoreStateApp::identityInUsePlace()). **Another key wins**: once one was
   * told, a copy of this installation (isIdentityInUseCopy()) does not take
   * its place -- the warning about security is not hidden by a copy.
   * Changes said by identityInUseChanged(). Read on Core's thread only.
   */
  [[nodiscard]] const QString& identityInUsePlace() const noexcept;

  /** @brief Whether identityInUsePlace() names a copy of this installation (our key, another run) rather than another key. */
  [[nodiscard]] bool isIdentityInUseCopy() const noexcept;

  /**
   * @brief Records whether beecache.db, the voice notes' vault and the pictures' previews, failed to open beside a beebeep.db this start opened -- ServiceHost's hook, once per start.
   *
   * **Deliberately a state, not an event**: every voice note sent or
   * received after it ends "Failed" and no preview is kept, while the
   * messages work; the bar on top says why for as long as it lasts, which
   * is until a start opens the file.
   * @param unavailable True when the file did not open.
   */
  void reportCacheUnavailable( bool unavailable );

  /** @brief True while beecache.db did not open this start -- see reportCacheUnavailable(). */
  [[nodiscard]] bool isCacheUnavailable() const noexcept;

  /**
   * @brief Records that a newer BeeBEEP is out: \p version, downloaded from \p page -- UpdateChecker's one way in, and the console's Debug seam.
   *
   * Kept only when SmartUpdateNotice::offers() it to this build: an equal
   * or older one, a version that is not one, or a beta to a stable build is dropped. Kept for the
   * run alone, never stored: the next run asks again.
   * newerVersionChanged() follows a real change.
   * @param version The version the signed file names for this platform.
   * @param page The download page, https on beebeep.net (ReleaseFile checked it).
   */
  void noteNewerVersion( const QString& version, const QString& page );

  /**
   * @brief "Not now": the newer version known is dismissed, stored as `[Updates] DismissedVersion`; the bar comes back only for a later one.
   *
   * Settings > About keeps saying it. A no-op while none is known.
   */
  void dismissNewerVersion();

  /** @brief The newer version known this run, empty while none -- see noteNewerVersion(). */
  [[nodiscard]] const QString& newerVersion() const noexcept;

  /** @brief Its download page, empty while none. */
  [[nodiscard]] const QString& newerVersionPage() const noexcept;

  /**
   * @brief Starts the check for a newer BeeBEEP under the administrator's \p policy -- CoreBootstrap's call, once, for a GUI or a `--no-gui` start; never for the relay.
   *
   * **Safe from any thread**: posted to Core's, where UpdateChecker and its
   * timer live. A bare Core never checks: nothing calls this.
   * @param policy RcPolicy::updatePolicy() of beebeep.rc.
   */
  void startUpdateChecks( const UpdatePolicy& policy );

  /**
   * @brief Sets the catalogue's reader up, reads its kept copy and arms its daily read (SmartCatalogueCheck).
   * @param policy The administrator's `[Catalogue]`.
   * @param folder Where its copy and downloads go: `<data folder>/catalogue`.
   * @param loopback_source **Debug only**: `--catalogue-source`, which also takes plain http on 127.0.0.1; empty for the policy's.
   *
   * **Safe from any thread**: posted to Core's.
   */
  void startCatalogue( const CataloguePolicy& policy, const QString& folder, const QString& loopback_source = QString() );

  /** @brief The catalogue's reader: Core's thread only. */
  [[nodiscard]] inline CatalogueReader& catalogueReader() noexcept;

  /** @brief The checker, for the console's Debug `check_updates_now` and the tests. */
  [[nodiscard]] inline UpdateChecker& updateChecker() noexcept;

  /** @brief The numbers of the check -- see UpdateConfig. */
  [[nodiscard]] inline const UpdateConfig& updateConfig() const noexcept;

  /** @brief Sets them; the checker reads them at its next arming. */
  void setUpdateConfig( const UpdateConfig& update_config );

  /** @brief True while the bar on top shows newerVersion(): SmartUpdateNotice::showsBanner() against the version dismissed. */
  [[nodiscard]] bool showsNewerVersionBanner() const;

  /**
   * @brief Installs every previously persisted remote User into the user repository.
   *
   * Called once, synchronously, by ServiceHost right after seeding
   * VNumberManager's counter from the same load, strictly before the
   * network thread starts -- so a returning peer resolves to its own
   * remembered VNumber via UserManager::findUserByUuid().
   * @param users Every User loaded from storage, as returned by DatabaseInterface::loadUsers().
   */
  void loadSavedUsers( const QList<User>& users );

  /**
   * @brief Installs every previously persisted CustomGroup into the group repository.
   *
   * Same calling contract as loadSavedUsers(). Uses GroupManager::setGroup()
   * (a raw overwrite -- there is no remote sender to authorize here), never
   * applyIncomingGroupUpdate().
   * @param groups Every Group loaded from storage, as returned by DatabaseInterface::loadGroups().
   */
  void loadSavedGroups( const QList<Group>& groups );

  /**
   * @brief Reaches every persisted known_addresses row whose peer this installation already recognizes: our Announce first, a dial only for who did not answer.
   *
   * **Unlike loadSavedUsers()/loadSavedGroups(), must run *after*
   * NetworkManager exists and its signals are wired**
   * (ServiceHost::onDatabaseOpened() calls this right after
   * startNetworkThread() returns): a signal emitted with nothing
   * connected yet is simply lost. The qualifying rows go to the network
   * thread at once (savedAddressesAnnounceRequested()), which announces
   * to them by unicast; `knownAddressDialWaitMsecs` after the last of those
   * Announces left (onSavedAddressesAnnounced()) a row is dialed
   * (DialReason::KnownAddress) only when its peer has not linked
   * meanwhile. A row the network thread cannot announce to
   * (onSavedAddressesNotAnnounced()) is dialed as soon as it says so.
   *
   * **Only a link answers, never an Announce heard**: the discovery dial
   * that Announce started may fail and is not retried alone, so the row's
   * dial is asked for anyway -- NetworkManager folds it into that dial
   * when it is still in flight to the same address, one dial retried
   * under the backoff. On a healthy network every live peer links inside
   * the wait and no saved address is dialed at all. Runs *alongside*,
   * never *instead of*, ordinary broadcast/multicast discovery.
   * @param known_addresses Every row loaded from storage, as returned by DatabaseInterface::loadKnownAddresses().
   */
  void loadSavedKnownAddresses( const QList<KnownAddress>& known_addresses );

  /**
   * @brief Seeds the resident blocked-peers cache from storage.
   *
   * Unlike loadSavedKnownAddresses(), carries no ordering requirement
   * relative to startNetworkThread() -- this only ever populates m_blockedUsers,
   * it never emits a signal toward NetworkManager, so it is safe to call as
   * soon as the database has answered (ServiceHost::onDatabaseOpened()),
   * before the network thread even exists. Must still run before any
   * connection can possibly reach resolveIncomingPeerIdentity(), which is
   * what actually checks this cache.
   * @param blocked_users Every row loaded from storage, as returned by DatabaseInterface::loadBlockedUsers().
   */
  void loadSavedBlockedUsers( const QList<BlockedUser>& blocked_users );

  /**
   * @brief Seeds the invitations we accepted whose group has not arrived yet -- beside the groups, before the network starts.
   *
   * An acceptance already past its invitation's expiry by our clock is
   * dropped here (and its row with it).
   * @param acceptances Every row loaded from storage, as returned by DatabaseInterface::loadGroupAcceptances().
   */
  void loadSavedGroupAcceptances( const QList<GroupAcceptance>& acceptances );

  /** @brief The invitation we accepted for group_uuid and whose group has not arrived yet ("joining..."); invalid when none. */
  [[nodiscard]] GroupAcceptance groupAcceptance( const QUuid& group_uuid ) const;
  /** @brief Every invitation we accepted whose group has not arrived yet. */
  [[nodiscard]] QList<GroupAcceptance> groupAcceptances() const;

  /**
   * @brief Seeds the resident per-chat unread-message and unread-mention count caches from storage.
   *
   * Same calling contract as loadSavedUsers(). Maintained incrementally
   * from here on by onChatMessageSaved()/onChatMessagesMarkedRead().
   * @param counts Per-chat unread counts, as returned by DatabaseInterface::loadUnreadMessageCounts().
   */
  void loadUnreadCounts( const UnreadCounts& counts );

  /**
   * @brief Seeds the resident set of chats that have at least one persisted ChatMessage.
   *
   * Backs ChatListModel's "active chats only" filter for a private 1:1
   * chat. Maintained incrementally from here on: a consumer re-checks
   * chatIdsWithMessages() after observing chatMessageAdded(), no separate
   * signal needed for "this chat just got its first message."
   * @param chat_ids Every chat with at least one message, as returned by DatabaseInterface::loadChatIdsWithMessages().
   */
  void loadChatIdsWithMessages( const QSet<VNumber>& chat_ids );

  /**
   * @brief Seeds the rows this device wrote in another user's name (DatabaseInterface::loadWrittenHereMessageUuids()), before savedDataLoaded().
   *
   * **Core holds the rule, not the interface**: a row written here was
   * never sent, so no reaction and no quotation ever names it to anyone
   * (sendChatMessageReaction(), sendChatMessage()); the delivery ack and
   * the read receipt are refused by the row itself.
   */
  void loadWrittenHereMessageUuids( const QSet<QUuid>& message_uuids );

  /** @brief True for a row this device wrote with another user as its sender (a missed attempt): nothing may name it to anyone. */
  [[nodiscard]] bool isWrittenHereMessage( const QUuid& message_uuid ) const;

  /**
   * @brief Seeds the resident per-chat "most recent message" cache from storage.
   *
   * Backs ChatListModel's own chat-list preview. Same calling contract as
   * loadChatIdsWithMessages(); maintained incrementally from here on
   * wherever a genuinely new message is added to a chat -- sendChatMessage(),
   * sendAutoResponseChatMessage(), and onChatMessageSaved()'s own two
   * outcomes (deferred and durable) -- never touched by a receipt-state-only
   * re-emission of chatMessageAdded() (delivery/read acks), since those
   * carry the same message, same timestamp, nothing to update.
   * @param last_messages Per-chat most recent message, as returned by DatabaseInterface::loadLastMessagePerChat().
   */
  void loadLastMessages( const QHash<VNumber, ChatMessage>& last_messages );

  /**
   * @brief Seeds lastReactions() from storage, once at startup.
   *
   * Same calling contract as loadLastMessages(), before savedDataLoaded();
   * from here on Core keeps it in memory (updateLastReaction()).
   * @param last_reactions Per-chat newest reaction, as returned by DatabaseInterface::loadLastReactionPerChat().
   */
  void loadLastReactions( const QHash<VNumber, ChatLastReaction>& last_reactions );

  /**
   * @brief Seeds m_pausedFileTransferKeys from every still-in-flight file_transfers row -- app-restart survival.
   *
   * Same calling contract as loadUnreadCounts() -- called once at startup,
   * no signal emitted (Core keeps no general-purpose FileTransferRecord
   * repository to broadcast from, see m_pendingIncomingFileOffers's own doc
   * comment; a UI/console surface queries these on demand instead). Records
   * a row whether it was Requesting/Transferring (an ungraceful shutdown
   * never got to mark it Paused), already Paused, or Accepted (a
   * Receive-side offer accepted while the concurrency cap was full, still
   * waiting for a slot -- its in-memory activation closure is gone) --
   * either way there is no resident
   * ActiveSendTransfer/ActiveReceiveTransfer for it anymore after a
   * restart, so treating all three as "paused, resumable" is simply
   * accurate; onFileTransferResumeLookupCompleted() is the one that later
   * tells an Accepted row apart from a genuine resume. resumeFileTransfer()
   * (explicit) and onFileTransferActiveRowsForPeerLoaded() (automatic, once
   * the peer reconnects) both resume from here.
   * @param records Whatever DatabaseInterface::loadActiveFileTransfers() returned.
   */
  void loadPersistedActiveFileTransfers( const QList<FileTransferRecord>& records );

  /**
   * @brief Seeds m_pendingIncomingFileOffers from every still-undecided incoming offer -- app-restart survival.
   *
   * Same calling contract as loadPersistedActiveFileTransfers(); without
   * this, an offer a peer sent before this installation's last restart
   * would be visible in chat history but acceptFileTransfer()/
   * rejectFileTransfer() would no longer recognize it.
   * @param records Whatever DatabaseInterface::loadPendingIncomingFileOffers() returned.
   */
  void loadPersistedPendingFileOffers( const QList<FileTransferRecord>& records );

  /**
   * @brief Re-queues every locally-sent message some recipient never acknowledged before the last shutdown, and tracks it again for its DeliveryAck.
   *
   * Same calling contract as loadPersistedActiveFileTransfers() -- after
   * loadSavedUsers()/loadSavedGroups(), before startNetworkThread().
   * Without this, m_outbox and m_pendingDeliveryAcks (both in-memory
   * only) forget an undelivered message on restart and it is never sent
   * again. Only recipients still Pending or Sent are re-queued, and only
   * those still known to UserManager.
   *
   * **Deliberately resets a pre-restart Sent back to Pending, on the
   * resident copy only** (never re-emitted, never re-persisted): whether
   * those bytes actually arrived is unknown, so the next drain dispatches
   * the message again and markChatMessageSentIfTracked() moves it back to
   * Sent, which also starts retryUnacknowledgedChatMessages()'s own
   * countdown from that dispatch. Enqueuing while leaving Sent in place
   * would send it once here and a second time from the retry path.
   *
   * Attachment offers go through the same path, exactly as they did while
   * the sender stayed up.
   *
   * **Never a message of the room of whoever is online now**: it queues
   * nothing across a restart. One whose copies were still Pending or
   * Sent when the previous run closed has them turned Failed ("not
   * delivered"), each written once (chatMessageReceiptChanged()), never
   * posted.
   * @param messages Whatever DatabaseInterface::loadUndeliveredOutgoingChatMessages() returned.
   */
  void loadUndeliveredOutgoingChatMessages( const QList<ChatMessage>& messages );

  /** @brief Returns the file-transfer chunk I/O worker this Core owns -- ServiceHost's only use of this is moveToThread(), never a direct call; see m_fileTransferIOWorker's own doc comment. */
  [[nodiscard]] inline FileTransferIOWorker& fileTransferIOWorker() noexcept;

  /** @brief Returns the user repository this Core owns. */
  [[nodiscard]] inline UserManager& userManager() noexcept;
  /** @brief Returns the user repository this Core owns (const). */
  [[nodiscard]] inline const UserManager& userManager() const noexcept;

  /** @brief Returns the calendar of this installation's own active days -- what removeInactiveUsers() counts in; mutable so a test can let days go by. */
  [[nodiscard]] inline ActiveDayCalendar& activeDayCalendar() noexcept;

  /** @brief The one thing that answers "what time is it" here -- see ClockGuard's own class comment. */
  [[nodiscard]] inline ClockGuard& clockGuard() noexcept;

  /** @brief True while the system clock is below one of ClockGuard's floors by more than the tolerance -- what the banner watches. */
  [[nodiscard]] inline bool clockLooksWrong() const noexcept;

  /** @brief **Testing only**: asks for clockStateChanged() to be emitted if the verdict changed, the way a tick or startup would. */
  void emitClockStateForTest();

  /**
   * @brief **Testing only**: asks for the waiting term's sweep (waitingCopiesExpiryRequested()) as if active_days_later more active days had passed.
   *
   * The console's debug run_waiting_copies_sweep: a scenario or a picture
   * gets a copy given up for waiting too long without living through the
   * term. 0 is today's own sweep, which stamps the copies not stamped yet;
   * nothing is asked while the term is 0 (waiting for ever).
   * @param active_days_later Added to today's active day, 0 or more.
   */
  void runWaitingCopiesSweepForTest( int active_days_later );
  [[nodiscard]] inline const ClockGuard& clockGuard() const noexcept;

  /** @brief Returns the group repository this Core owns. */
  [[nodiscard]] inline GroupManager& groupManager() noexcept;
  /** @brief Returns the group repository this Core owns (const). */
  [[nodiscard]] inline const GroupManager& groupManager() const noexcept;

  /** @brief Returns the preset messages this Core owns: the user's ready-made texts, in the user's order. */
  [[nodiscard]] inline PresetMessageList& presetMessages() noexcept;
  /** @brief Returns the preset messages this Core owns (const). */
  [[nodiscard]] inline const PresetMessageList& presetMessages() const noexcept;

  /** @brief Returns the network reachability monitor this Core owns -- AppController's own isOnline property is sourced directly from this, rather than Core re-emitting a redundant relay signal. */
  [[nodiscard]] inline NetworkMonitor& networkMonitor() noexcept;
  /** @brief Returns the network reachability monitor this Core owns (const). */
  [[nodiscard]] inline const NetworkMonitor& networkMonitor() const noexcept;

  /**
   * @brief Returns the classifier of the networks this machine is on (private, public, not yet classified).
   *
   * Refreshed every few ticks by onTickEvent() and whenever NetworkMonitor
   * reports a change; CoreServices gives it the real LocalNetworkProbe,
   * ServiceHost loads and persists its classifications.
   */
  [[nodiscard]] inline LocalNetworks& localNetworks() noexcept;
  /** @brief Returns the network classifier this Core owns (const). */
  [[nodiscard]] inline const LocalNetworks& localNetworks() const noexcept;

  /**
   * @brief Returns what the system's firewall does to our inbound traffic on the networks this machine is on.
   *
   * Read again once our listener is up and whenever the joined networks
   * change; CoreServices gives it the real FirewallProbe on Windows, so
   * everywhere else (and in a bare-Core unit test) its verdict stays
   * Unknown.
   */
  [[nodiscard]] inline FirewallWatcher& firewallWatcher() noexcept;
  /** @brief Returns the firewall watcher this Core owns (const). */
  [[nodiscard]] inline const FirewallWatcher& firewallWatcher() const noexcept;

  /**
   * @brief Returns the process-wide network counters, read out by the console's `network_stats`.
   *
   * **Owned here so everything that needs it already has it**: ServiceHost
   * hands it to each NetworkManager it starts (surviving a network restart,
   * which the manager itself does not), and ConsoleServer reads it through
   * the Core reference it already holds. It is thread-safe by construction
   * (NetworkStats), so no signal or cross-thread hop carries these numbers.
   */
  [[nodiscard]] inline NetworkStats& networkStats() noexcept;
  /** @brief Returns the network counters this Core owns (const). */
  [[nodiscard]] inline const NetworkStats& networkStats() const noexcept;

  /** @brief Returns the counters of the Bluetooth mesh pair, read out by the console's `mesh_stats`: owned here as networkStats() is, ServiceHost hands them to each BluetoothManager it starts. */
  [[nodiscard]] inline MeshStats& meshStats() noexcept;
  /** @brief Returns the mesh counters this Core owns (const). */
  [[nodiscard]] inline const MeshStats& meshStats() const noexcept;

  /**
   * @brief Returns the tunable numbers behind the peer-list digest.
   *
   * Loaded from beebeep6.ini's `[Scaling]` section by
   * initializeLocalUser(), then changed by `--param=` and the
   * administrator's beebeep.rc at startup (RcParameterLayer) or by the
   * console's `set_parameter` while running -- never a name the rc set. A plain getter on Core's own
   * (main) thread; see GossipConfig on why there is no snapshot store.
   */
  [[nodiscard]] inline const GossipConfig& gossipConfig() const noexcept;

  /**
   * @brief Replaces every gossip parameter at once -- the seam tests set their own numbers through.
   * @param gossip_config The new values, already validated (GossipConfigStore::clampAndWarn()).
   */
  void setGossipConfig( const GossipConfig& gossip_config );

  /** @brief The numbers behind "is this peer still there" and the outbox drain -- see KeepaliveConfig. */
  [[nodiscard]] inline const KeepaliveConfig& keepaliveConfig() const noexcept;

  /** @brief The tunable numbers behind the tick-driven outbox. */
  [[nodiscard]] inline const OutboxConfig& outboxConfig() const noexcept;

  /**
   * @brief Sets both, and announces the keepalive half so the sockets built from now on use it.
   *
   * Injectable in tests by construction, exactly like setGossipConfig().
   */
  void setKeepaliveConfig( const KeepaliveConfig& keepalive_config, const OutboxConfig& outbox_config );

  /**
   * @brief Sets the effort level (Normal / High / Max), re-filling the two budgets it presets, and announces the result.
   *
   * **The settings page's entry point** (EffortLevelScreen.qml): with
   * persist true it is written as `[Network] EffortLevel`, read back at
   * the next start. `set_parameter effortLevel` goes through
   * setNamedParameter() instead and changes the running node only, like
   * every `[Scaling]` number.
   * @param level The level; an out-of-range value is refused.
   * @param persist Whether to write it to the settings.
   * @return False for an out-of-range level.
   */
  bool setEffortLevel( EffortLevel level, bool persist );

  /** @brief The numbers of the dial discipline -- see DialConfig. */
  [[nodiscard]] inline const DialConfig& dialConfig() const noexcept;

  /**
   * @brief Sets them, and announces them to the network thread, where the dialer reads them (dialConfigChanged()).
   *
   * Injectable in tests by construction, exactly like setGossipConfig().
   * @param dial_config The new values, already validated (DialConfigStore::clampAndWarn()).
   */
  void setDialConfig( const DialConfig& dial_config );

  /** @brief How many identified links and new identities this node takes -- see NetworkLimitsConfig. */
  [[nodiscard]] inline const NetworkLimitsConfig& networkLimitsConfig() const noexcept;

  /**
   * @brief Sets them: the new identities' pace here, the link limits announced to the network thread (networkLimitsConfigChanged()).
   * @param limits_config The new values, already validated (NetworkLimitsConfigStore::clampAndWarn()).
   */
  void setNetworkLimitsConfig( const NetworkLimitsConfig& limits_config );

  /** @brief The numbers of the lease's sender and of the network thread's receiver -- see AnnounceConfig. */
  [[nodiscard]] inline const AnnounceConfig& announceConfig() const noexcept;

  /** @brief The plugin host's numbers (`[Plugins]`) -- held by the host, reported here for network_stats. */
  [[nodiscard]] const PluginConfig& pluginConfig() const noexcept;
  void setPluginConfig( const PluginConfig& plugin_config );

  /**
   * @brief The plugin host: the registry, the sessions, every PluginData in or out.
   *
   * **Deliberately owned here and not a singleton**: built in Core's own
   * constructor with a reference to it, so that the host asks Core what
   * it knows about the peers rather than the other way round; the UI and
   * the console reach it through this accessor.
   */
  [[nodiscard]] PluginHost& pluginHost() noexcept;
  [[nodiscard]] const PluginHost& pluginHost() const noexcept;

  /** @brief The plugin_outbox rows loaded at start, handed to the host (PluginHost::loadSavedOutbox()). */
  void loadSavedPluginOutbox( const QList<PluginOutboxEntry>& entries );

  /**
   * @brief Thin forwarder to post() for the plugin host: the call site states the message's kind, SmartOutbox does the rest.
   * @param recipient_id The peer; never one isPluginPeerRefused() names.
   * @param message The plugin's message, already framed.
   * @param kind How the outbox treats it: whether it waits for an unreachable peer.
   * @param priority The plugin's own SendPriority, turned into the link's class hint (SmartSendClass::hintFor()) -- it may only lower a PluginData below chat.
   */
  void postPluginMessage( VNumber recipient_id, const Message& message, SmartOutbox::Kind kind, SendPriority priority = SendPriority::Chat );

  /** @brief True for a peer no plugin message may go to or come from: a 5.x peer on the legacy bridge -- plugins exist from 6.0.0 on. */
  [[nodiscard]] bool isPluginPeerRefused( VNumber user_id ) const;

  /**
   * @brief True once this user's own UserPreferences -- and with them its plugins -- reached us on a direct link at least once.
   *
   * A user met on a direct link has a lastConnection() from that link's
   * identity on, but its preferences follow a moment later: **until they
   * arrive, a user met for the first time is not known**, or its empty
   * plugin list would read as "has none". Not persisted: a user met before
   * keeps the preferences stored with its row; one whose first link closed
   * before they came reads as known with none after a restart, until it
   * declares again.
   */
  [[nodiscard]] bool knowsPreferencesOf( VNumber user_id ) const;

  /** @brief The plugin_sessions rows loaded at start, handed to the host (PluginHost::loadSavedSessions()). */
  void loadSavedPluginSessions( const QList<PluginSession>& records );

  /**
   * @brief Seeds the drafts from the chat_drafts rows loaded at start, before savedDataLoaded().
   *
   * A row whose chat this installation no longer has (its user row gone)
   * is dropped and its removal requested, so an orphan never lingers.
   * Needs the users and the groups already loaded.
   */
  void loadSavedChatDrafts( const QList<ChatDraft>& drafts );

  /** @brief For the plugin host: an invitation to a plugin session in the private chat with to_user_id, on the pipeline every message rides; an invalid ChatMessage when it could not be built. */
  ChatMessage sendPluginInvitation( VNumber to_user_id, const PluginInvitation& invitation );

  /** @brief For the plugin host: the answer to a plugin session invitation, in the private chat with to_user_id. */
  ChatMessage sendPluginInvitationAnswer( VNumber to_user_id, const PluginInvitationAnswer& answer );

  /** @brief For the plugin host: a missed attempt sent to to_user_id (the pager: not reachable now; a 5.x peer, as a line of text), in the private chat with them, through the outbox. */
  ChatMessage sendPluginMissedAttempt( VNumber to_user_id, const PluginMissedAttempt& attempt );

  /**
   * @brief For the plugin host: a missed attempt written here, in the private chat with from_user_id, with them as its sender.
   *
   * **Saved as a received message, never sent**: the unread count, the
   * notification, the chat list and the search treat it as the one row of
   * that attempt, and it is marked writtenHere so that no delivery ack,
   * read receipt or forward ever names it to anyone.
   */
  void addPluginMissedAttempt( VNumber from_user_id, const PluginMissedAttempt& attempt, const QUuid& message_uuid, bool read_already = false );

private:
  /**
   * @brief The one shape every plugin chat message takes: a message in the private chat with to_user_id, no text, the block set_block puts on it, finished like any outgoing message.
   *
   * Refused to a 5.x peer (isPluginPeerRefused()) unless to_legacy_peer_too: the missed attempt only, which the legacy bridge words as text.
   */
  ChatMessage sendPluginChatMessage( VNumber to_user_id, const std::function<void( ChatMessage& )>& set_block, bool to_legacy_peer_too = false );

public:

  /** @brief For the plugin host: a system line into chat_id (a peer's private chat, or a group) -- addSystemLine(). */
  void addPluginSystemLine( VNumber chat_id, const QString& text );

  /** @brief True when the relay routing table knows a next hop toward user_id -- a peer not Online may still be reached through it. */
  [[nodiscard]] bool hasRelayRouteTo( VNumber user_id ) const;

  /**
   * @brief The peer last seen at host whom we reach only through a relay right now: not Online, with a hop usable toward it (relayHopFor()).
   *
   * What a dial to host left unanswered is then certain of: the peer runs,
   * a third one talks to both, and only the direct way is closed -- the
   * network keeps the two devices apart. Its address is the one the
   * peer-list gossip reported, or the one of its last direct link.
   * @return Its id, or ID_INVALID when no such peer is known.
   */
  [[nodiscard]] VNumber relayedUserAt( const QHostAddress& host ) const;

  /** @brief The relay a message to user_id would go through right now (outboxRelayHopFor()); ID_INVALID when user_id is Online, or no hop is usable. */
  [[nodiscard]] VNumber relayHopFor( VNumber user_id ) const;

  /**
   * @brief The relay user_id is reported reachable through right now: a hop the peer-list gossip named toward it, online and relaying; ID_INVALID when user_id is Online, or no such hop is.
   *
   * What the Users list and a chat's header say ("Online through Massimo").
   * **Deliberately the gossip's routes alone**, not relayHopFor()'s: the
   * outbox also tries a group's admin it merely hopes knows the way, which
   * is no evidence the user runs at all. userRelayHopChanged() tells a
   * change, at the next tick.
   */
  [[nodiscard]] VNumber reportedRelayHopFor( VNumber user_id ) const;

  /**
   * @brief reportedRelayHopFor( user_id ) as userRelayHopChanged() last announced it: ID_INVALID when no hop was.
   *
   * **Deliberately what was told, not what is true now**: what the
   * interface holds of the hop must agree with the signal that says it
   * changed, and that signal comes at the next tick.
   */
  [[nodiscard]] inline VNumber announcedRelayHopFor( VNumber user_id ) const { return m_reportedRelayHops.value( user_id, ID_INVALID ); }

  /**
   * @brief True while the message being dispatched came in a relay envelope that was not end-to-end encrypted: its origin is only the envelope's claim, and the relay read it.
   *
   * For PluginHost: a Start or an Ack( 0 ) carrying LiveChannel key material this way is not taken at all.
   */
  [[nodiscard]] inline bool isDeliveringPlaintextRelay() const noexcept { return m_deliveringPlaintextRelay; }

  /** @brief The user rows heard in broadcast under their pinned signing key -- what a NetworkManager built after a restart is seeded with. */
  [[nodiscard]] inline const QSet<VNumber>& heardInBroadcastUserIds() const noexcept;

  /** @brief The lease's claims per uuid, for the console's list_leases. */
  [[nodiscard]] inline const ReachabilityLeaseTable& leases() const noexcept;

  /** @brief Whether user_id is recognised one Bluetooth hop away now: a Nearby claim, a hint shown as a mark, never Online. */
  [[nodiscard]] bool isNearby( VNumber user_id ) const;

  /**
   * @brief Whether user_id's primary link is Bluetooth now: online, with no network link to carry it -- "Online via Bluetooth".
   *
   * userTransportChanged() tells when it flips.
   */
  [[nodiscard]] bool isOverBluetooth( VNumber user_id ) const;

  /** @brief Whether user_id's presence came over the Bluetooth mesh and is still valid: a Mesh claim, a hint shown as a mark, never Online. */
  [[nodiscard]] bool isMeshReachable( VNumber user_id ) const;

  /**
   * @brief Whether the mesh is the only way to user_id now: no link and no relay, but a Mesh or Nearby claim.
   *
   * What the composer reads to disable what the mesh does not carry
   * (files, edits, reactions, polls) and to count a text's packets.
   */
  [[nodiscard]] bool isReachableOnlyOverMesh( VNumber user_id ) const;

  /**
   * @brief The UI's fact: the system allows Bluetooth. Read by the UI, never asked for here -- a search asks.
   *
   * **Always on the air only once it is granted**: until then nothing
   * here would get past the system, and asking at start, unprompted, is
   * not this class's to do.
   */
  void setBluetoothPermissionGranted( bool granted );

  /**
   * @brief The adapter watch's fact: this machine's Bluetooth adapter is powered (each read, a change or not).
   *
   * What a desktop's never-chosen "Search by Bluetooth" follows -- see
   * searchMechanisms(); searchMechanismsChanged() when that value moves.
   * Never reported where there is no adapter, nor on macOS before the
   * permission: off until then. **Deliberately never a search**: a search
   * is a window a person opens, and one started by the adapter coming on
   * would dial every BeeBEEP device around.
   */
  void setBluetoothAdapterPowered( bool powered );

  /**
   * @brief ServiceHost's fact: the Bluetooth manager is made and wired, so a decision to go on the air reaches it.
   *
   * **Deliberately a condition of always-on**: before it, Core logged
   * "goes on the air" and rotated a presence for a radio nobody had
   * started -- a window waiting on its first-run screen never started any.
   * Cleared when the Bluetooth thread stops, set again when it starts:
   * a restart goes on the air again, with a fresh beacon id.
   */
  void setBluetoothServicesStarted( bool started );

  /** @brief The UI's fact on a phone: the application is in front, neither Suspended nor Hidden. A desktop never says otherwise: a window without focus is in front. */
  void setApplicationForeground( bool in_front );

  /** @brief `[Network] BluetoothAlwaysOn`: whether this device goes on the air between searches when it may -- until the person chooses, BluetoothDefaults::c_alwaysOnByDefault (a phone or a tablet: on; a desktop: off). */
  [[nodiscard]] bool isBluetoothAlwaysOnEnabled() const;

  /** @brief Sets `[Network] BluetoothAlwaysOn`, persisted if mp_settings is available; bluetoothAlwaysOnSettingsChanged() follows a real change. */
  void setBluetoothAlwaysOnEnabled( bool enabled );

  /** @brief `[Privacy] RecogniseMeOverBluetooth`: who may recognise this device over Bluetooth, BluetoothDefaults::c_recognisedByDefault unless set (Everyone on a phone or a tablet, Contacts on a desktop); an unknown word reads as Contacts. */
  [[nodiscard]] BluetoothRecognisedBy bluetoothRecognisedBy() const;

  /** @brief Sets `[Privacy] RecogniseMeOverBluetooth`, persisted if mp_settings is available, even when it equals the default; a real change makes the presence served again at once, and bluetoothAnswersStrangersChanged() and bluetoothAlwaysOnSettingsChanged() follow it. */
  void setBluetoothRecognisedBy( BluetoothRecognisedBy recognised_by );

  /**
   * @brief The administrator's `[PublicAnnouncements]`: each switch it sets wins over the person's and is locked; any time, applied at once.
   */
  void setPublicAnnouncementsPolicy( const PublicAnnouncementsPolicy& policy );

  /** @brief `[Privacy] HearPeopleNearbyOverBluetooth`, or the rc's: whether strangers' beeps over Bluetooth are heard. On by default; a contact's are heard whatever it says. */
  [[nodiscard]] bool hearsPeopleNearbyOverBluetooth() const;

  /** @brief Sets the person's hearsPeopleNearbyOverBluetooth(), persisted; false (nothing changed) while the rc locks it. */
  bool setHearsPeopleNearbyOverBluetooth( bool hears );

  /** @brief True when the rc sets hearsPeopleNearbyOverBluetooth(): shown, not editable. */
  [[nodiscard]] inline bool isHearPeopleNearbyLocked() const noexcept { return m_publicAnnouncementsPolicy.hearsPeopleNearby.has_value(); }

  /** @brief `[Privacy] ShowBusinessesAnnouncements`, or the rc's: whether venues' announcements are shown in BEEP -- and relayed by this phone. Off by default. */
  [[nodiscard]] bool showsBusinessesAnnouncements() const;

  /** @brief Sets the person's showsBusinessesAnnouncements(), persisted; false (nothing changed) while the rc locks it. meshRelaysVenuesChanged() on a change. */
  bool setShowsBusinessesAnnouncements( bool shows );

  /** @brief True when the rc sets showsBusinessesAnnouncements(): shown, not editable. */
  [[nodiscard]] inline bool isShowBusinessesLocked() const noexcept { return m_publicAnnouncementsPolicy.showsBusinesses.has_value(); }

  /**
   * @brief How far this person's BEEPs travel over Bluetooth, as its word: "Near" (1 relay), "Normal" (3) or "Far" (5) -- read from meshPublicBeepHopLimit now; empty for another number (a --param, a measurement).
   *
   * **One choice, never a number** (`[Privacy] BeepDistanceOverBluetooth`,
   * Normal by default): it sets meshPublicBeepHopLimit, which also bounds
   * what this device relays of others' BEEPs. A call for help travels
   * meshSosHopLimit whatever it says. Applied as beebeep6.ini is read, so a
   * --param and the administrator's rc still win, the rc locking it
   * (isBeepDistanceLocked()).
   */
  [[nodiscard]] QString beepDistanceOverBluetooth() const;

  /** @brief Sets beepDistanceOverBluetooth() by its word, saved and applied at once; false for another word or while the rc sets meshPublicBeepHopLimit. bluetoothAlwaysOnSettingsChanged() on a change. */
  bool setBeepDistanceOverBluetooth( const QString& word );

  /** @brief True while the administrator's rc sets meshPublicBeepHopLimit: shown, not editable. */
  [[nodiscard]] inline bool isBeepDistanceLocked() const { return isParameterLocked( QStringLiteral( "meshPublicBeepHopLimit" ) ); }

  /**
   * @brief The earlier BEEPs of the square this device takes and hands on over Bluetooth -- read from meshSquareHistoryBeeps now.
   *
   * `[Privacy] EarlierBeepsOverBluetooth`: 0 (None), 5, 10 (the default) or
   * 20, **the same number both ways**: at most that many served here within
   * the square's quarter of an hour over every link, at most that many
   * newest served in answer to a neighbour. 0 neither asks nor answers.
   * Applied as beebeep6.ini is read, so a --param and the rc still win, the
   * rc locking it (isEarlierBeepsLocked()); a number no choice gives shows as
   * it is.
   */
  [[nodiscard]] int earlierBeepsOverBluetooth() const;

  /** @brief Sets earlierBeepsOverBluetooth() to one of 0, 5, 10, 20, saved and applied at once; false for another number or while the rc sets meshSquareHistoryBeeps. bluetoothAlwaysOnSettingsChanged() on a change. */
  bool setEarlierBeepsOverBluetooth( int beeps );

  /** @brief True while the administrator's rc sets meshSquareHistoryBeeps: shown, not editable. */
  [[nodiscard]] inline bool isEarlierBeepsLocked() const { return isParameterLocked( QStringLiteral( "meshSquareHistoryBeeps" ) ); }

  /** @brief Whether a stranger's call for help over Bluetooth is heard: always, unless the administrator's rc says no. */
  [[nodiscard]] inline bool hearsSosOverBluetooth() const noexcept { return m_publicAnnouncementsPolicy.hearsSos; }

  /**
   * @brief "Hide this sender for now": a stranger's beeps under sender_key are dropped from now on.
   *
   * **Deliberately in memory only**: a session key rotates every
   * bluetoothBeaconRotateSecs, so the hide lasts as long as the key can, and
   * nothing is kept that could not be removed. A key not 32 bytes long is
   * ignored.
   */
  void hidePublicSender( const QByteArray& sender_key );

  /** @brief Whether hidePublicSender() hides sender_key in this run. */
  [[nodiscard]] inline bool isPublicSenderHidden( const QByteArray& sender_key ) const { return m_hiddenPublicSenders.contains( sender_key ); }

#if !defined( QT_NO_DEBUG )
  /**
   * @brief A Debug build's call for help over the mesh (the console's send_sos): a PublicUrgent beep under the session key, the contacts' slots in it, at meshSosHopLimit.
   *
   * Only the envelope: no row here and no copy on the LAN; the "Ask for
   * help" button is designed later.
   * @return The beep's uuid; null for an empty text, one over the room's bytes, or one that does not fit.
   */
  QUuid sendDebugCallForHelp( const QString& text );

  /**
   * @brief A Debug build's venue announcement over the mesh (the console's send_public_announcement), authorised by AnnouncerKey::debugTestAnnouncer() for 30 days, at meshPublicHopLimit.
   * @param venue_name The venue's name, at most CompactAnnouncementPayload::c_maxNameBytes of UTF-8.
   * @param text At most CompactAnnouncementPayload::c_maxWrittenTextBytes of UTF-8, not empty.
   * @param valid_secs How long it stands from its sending.
   * @param venue_seed A 32-byte seed for the venue's key; empty: this run's own venue, the same at every send.
   * @return The announcement's uuid; null when refused.
   */
  QUuid sendDebugPublicAnnouncement( const QString& venue_name, const QString& text, quint16 valid_secs, const QByteArray& venue_seed );

  /**
   * @brief A Debug build's row of the square with no radio (the console's note_public_row): an envelope made here as a stranger's, a venue's or a call for help would arrive, then received.
   *
   * For the screenshots and the GUI tests, as note_nearby is: it takes the
   * receiver's whole path, switches and pace included.
   * @param kind "person", "sos" or "venue".
   * @param name The name the packet carries: the writer's for "person" and "sos", the venue's for "venue".
   * @param text The row's text: the beep's, or the venue's announcement.
   * @param key_seed A 32-byte seed for the writer's key, the same writer across rows; empty: a fresh key.
   * @return The row's uuid; null for another kind, a seed that is not one, or an envelope that cannot be made.
   */
  QUuid noteDebugPublicRow( const QString& kind, const QString& name, const QString& text, const QByteArray& key_seed );
#endif

  /** @brief `[Privacy] BlockedVenues`: the venues whose announcements are dropped, by their stable keys, in the order blocked; persisted, each removable by unblockVenue(). */
  [[nodiscard]] QList<QByteArray> blockedVenues() const;

  /** @brief The name venue_key's announcement carried when it was blocked, for the list of blocked businesses; empty when none was given or it is not blocked. */
  [[nodiscard]] QString blockedVenueName( const QByteArray& venue_key ) const;

  /** @brief Whether venue_key is among blockedVenues(). */
  [[nodiscard]] bool isVenueBlocked( const QByteArray& venue_key ) const;

  /**
   * @brief Blocks a venue by its key, persisted with the name its row showed; false (nothing kept) for a key not 32 bytes long, true when it is blocked now.
   *
   * **The name is kept** (the person's list reads it, as Telegram's
   * blocked list shows names) and goes with unblockVenue(): nothing is
   * kept that cannot be removed. bluetoothAlwaysOnSettingsChanged() on a
   * change.
   */
  bool blockVenue( const QByteArray& venue_key, const QString& name = QString() );

  /** @brief Removes a venue from blockedVenues(); false when it was not blocked. */
  bool unblockVenue( const QByteArray& venue_key );

  /** @brief Whether this device is on the air between searches now: the permission granted, in front, not switched off. */
  [[nodiscard]] inline bool isBluetoothAlwaysOn() const noexcept;

  /** @brief The beacon id this device puts on the air now; empty while off the air or for BluetoothRecognisedBy::Nobody. */
  [[nodiscard]] inline const QByteArray& ownBluetoothBeaconId() const noexcept;

  /** @brief The presence served behind ownBluetoothBeaconId(); empty when it is. */
  [[nodiscard]] inline const QByteArray& ownBluetoothPresence() const noexcept;

  /** @brief Now on the monotonic clock the lease's expiries are on -- to turn LeaseClaim::expiresAtMsecs into "in how long". */
  [[nodiscard]] inline qint64 leaseClockMsecs() const;

  /**
   * @brief Sets them, and announces them to the network thread, where PresenceAnnouncer reads them (announceConfigChanged()).
   * @param announce_config The new values, already validated (AnnounceConfigStore::clampAndWarn()).
   */
  void setAnnounceConfig( const AnnounceConfig& announce_config );

  /** @brief What this node's Announce says of the local profile: the display name and the profile's and avatar's versions. */
  [[nodiscard]] LocalAnnounce localAnnounce() const;

  /**
   * @brief The counter this installation's Bluetooth IK message 1s are stamped from, for one start of the Bluetooth thread.
   *
   * Built from `[Network] BluetoothHelloEpoch` and the clock (ClockGuard,
   * so floored at the build date): a contact answers a message 1 only with a stamp
   * greater than the last one it accepted from us, so the stamps must grow
   * across our restarts and a clock set backwards. One settings write per
   * start, which a backup carries (never lowered by a restore).
   */
  [[nodiscard]] AnnounceCounter takeBluetoothHelloCounter();

  /** @brief The numbers of the room of whoever is online now: its cap, the deadline of a copy, the sender's pace -- see DefaultChatConfig. */
  [[nodiscard]] inline const DefaultChatConfig& defaultChatConfig() const noexcept;

  /**
   * @brief Sets them; SmartDefaultChatCap judges the next count it is told against them.
   *
   * Injectable in tests by construction, exactly like setGossipConfig().
   * @param default_chat_config The new values, already validated (DefaultChatConfigStore::clampAndWarn()); defaultChatConfigChanged() follows.
   */
  void setDefaultChatConfig( const DefaultChatConfig& default_chat_config );

  /** @brief The pace of what a non-contact sends in a private chat -- see StrangerChatConfig. */
  [[nodiscard]] inline const StrangerChatConfig& strangerChatConfig() const noexcept;

  /**
   * @brief Sets them; SmartStrangerChatPace judges every bucket against them from its next use.
   * @param stranger_chat_config The new values, already validated (StrangerChatConfigStore::clampAndWarn()).
   */
  void setStrangerChatConfig( const StrangerChatConfig& stranger_chat_config );

  /** @brief The message database's numbers: how many active days an undelivered copy waits -- see DatabaseConfig. */
  [[nodiscard]] inline const DatabaseConfig& databaseConfig() const noexcept;
  /** @brief Sets them, and announces them to the database thread (databaseConfigChanged()); the next sweep of the waiting copies (a new active day, the next start) judges by the new term. */
  void setDatabaseConfig( const DatabaseConfig& database_config );

  /** @brief The console's numbers: how long its farewell may take -- see ConsoleConfig. ConsoleServer reads them when it says goodbye. */
  [[nodiscard]] inline const ConsoleConfig& consoleConfig() const noexcept;
  /** @brief Sets them; the next farewell spends the new budget. */
  void setConsoleConfig( const ConsoleConfig& console_config );

  /** @brief The numbers of the compact codec's links -- the reassembler, Bluetooth one hop, the Bluetooth mesh: see MeshConfig. */
  [[nodiscard]] inline const MeshConfig& meshConfig() const noexcept;
  /** @brief Sets them; each class that uses them reads them at its next packet, rotation or link. */
  void setMeshConfig( const MeshConfig& mesh_config );

  /** @brief The numbers of a phone's periodic wake in the background: how often, the probe's wait, the CPU's hold -- see WakeConfig. */
  [[nodiscard]] inline const WakeConfig& wakeConfig() const noexcept;
  /** @brief Sets them; wakeConfigChanged() tells the platform's alarm, which arms the next wake with them. */
  void setWakeConfig( const WakeConfig& wake_config );

  /** @brief The numbers of BeeBEEP's own health checks: the main thread's probe and its stall threshold -- see DiagnosticsConfig. */
  [[nodiscard]] inline const DiagnosticsConfig& diagnosticsConfig() const noexcept;
  /** @brief Sets them; diagnosticsConfigChanged() tells GuiStallWatchdog, on its own thread. */
  void setDiagnosticsConfig( const DiagnosticsConfig& diagnostics_config );

  /** @brief The numbers of group membership by invitation: the invitation's expiry -- see GroupsConfig. */
  [[nodiscard]] inline const GroupsConfig& groupsConfig() const noexcept;
  /** @brief Sets them; the next invitation written carries the new expiry, the ones already sent keep theirs. */
  void setGroupsConfig( const GroupsConfig& groups_config );

  /** @brief How long after writing it the local user may edit an own message or delete it for everyone -- see MessageChangeConfig. */
  [[nodiscard]] inline const MessageChangeConfig& messageChangeConfig() const noexcept;
  /** @brief Sets them; the next change asked for is judged by the new windows. */
  void setMessageChangeConfig( const MessageChangeConfig& message_change_config );

  /** @brief How long a connection test waits and how many dials back this node gives -- see ConnectionTestConfig. */
  [[nodiscard]] inline const ConnectionTestConfig& connectionTestConfig() const noexcept;
  /** @brief Sets them; the next test and the next answer use them. */
  void setConnectionTestConfig( const ConnectionTestConfig& connection_test_config );
  /**
   * @brief Locks the named parameters the administrator's `beebeep.rc` set (RcParameterLayer): setNamedParameter() refuses them from now on, every family alike.
   * @param names The locked parameter names.
   */
  void lockParameters( const QStringList& names );
  /** @brief Whether the administrator's rc set name (lockParameters()). */
  [[nodiscard]] bool isParameterLocked( const QString& name ) const;

  /**
   * @brief Whether a new message to the room of whoever is online now may be sent now, as far as its cap goes (SmartDefaultChatCap::maySend()).
   *
   * **Refused above the cap, with the reason**:
   * sendChatMessage() to ID_DEFAULT_CHAT returns an
   * invalid ChatMessage while this is false, and nothing is stored or
   * shown as sent. The room itself stays readable, and receiving into it
   * is never refused.
   */
  [[nodiscard]] inline bool isDefaultChatSendingAllowed() const noexcept;

  /**
   * @brief Why the latest sendChatMessage() came back invalid for a reason of the room's own: too long, nobody to receive it, too many people, too fast; None otherwise.
   *
   * **Recorded, not inferred**: a caller that asked
   * isDefaultChatSendingAllowed() after a failed send would blame the cap
   * for an empty text or an opted-out local user too. Reset at the start
   * of every such send.
   */
  [[nodiscard]] inline DefaultChatRefusal lastDefaultChatRefusal() const noexcept;

  /** @brief The words of lastDefaultChatRefusal(), in English for the console (the interface words it itself); empty when it is None. */
  [[nodiscard]] inline const QString& lastDefaultChatRefusalReason() const noexcept;

  /** @brief How many people online the room of whoever is online now would fan out to, as last counted (every tick, at each arrival and departure, before a send). */
  [[nodiscard]] inline int defaultChatOnlineUsers() const noexcept;

  /** @brief The recent peak of that count, which the cap is judged on. */
  [[nodiscard]] inline int defaultChatOnlineUsersPeak() const noexcept;

  /**
   * @brief How many bytes of UTF-8 a message to the room may hold now: the writer's limit, the only place that says it.
   *
   * TextRules::c_maxMeshBeepUtf8Bytes while Bluetooth may carry it,
   * TextRules::c_maxDefaultChatUtf8Bytes otherwise. **Bluetooth may carry
   * it** when this BeeBEEP uses Bluetooth and "Bluetooth always on" is
   * chosen, whatever the radio, the permission or the foreground say now
   * (each comes back by itself), or a Bluetooth search is under way.
   *
   * **The short one also for whoever is linked on the LAN**: one message
   * has one uuid, and who got a cut text from the air first would keep it.
   * A change is announced by maxDefaultChatTextBytesChanged(); a send and
   * an edit are judged by what it says at that instant.
   */
  [[nodiscard]] int maxDefaultChatTextBytes() const;

  /**
   * @brief How many people a message to the room would reach this instant: the count of its recipients, 0 while the local user does not take part.
   *
   * **The recipients' own rule, never the online count**: participating,
   * in sight, online over a direct link or through a relay
   * (applyDefaultGroupMembership(), resolveChatParticipants()) -- so the
   * number shown beside the room's name is the one a message would really
   * go to, each person counted once. Announced by defaultChatReachChanged().
   */
  [[nodiscard]] int defaultChatReach() const;

  /**
   * @brief Who a message to the room would reach this instant: the recipients defaultChatReach() counts, empty while the local user does not take part.
   *
   * The people the room's header lists; each in it once, whether over a
   * direct link or through a relay (reportedRelayHopFor() says which).
   * As last counted (every tick, at each arrival and departure, before a
   * send); a change is announced by defaultChatReachChanged(), and a
   * member's new path by userRelayHopChanged().
   */
  [[nodiscard]] inline const VNumberSet& defaultChatReachableUsers() const noexcept;

  /**
   * @brief Sets one named runtime parameter -- the single entry point `--param=<name>=<value>` and the console's `set_parameter` both go through.
   *
   * **Deliberately generic, and deliberately not a framework**: it
   * forwards to one store per family of numbers -- GossipConfigStore
   * (the gossip numbers), KeepaliveConfigStore (the keepalive and the
   * outbox), DialConfigStore (the dial discipline) and
   * DefaultChatConfigStore (the chat with all contacts) -- and a later
   * family adds one more forward here, renaming nothing a script, an rc
   * file or a measurement CSV already spells. Each store owns its own
   * names, so the two can never disagree about how one is written.
   * @param name A parameter name, as GossipConfigStore::parameterNames(), KeepaliveConfigStore::parameterNames(), DialConfigStore::parameterNames(), AnnounceConfigStore::parameterNames(), DefaultChatConfigStore::parameterNames(), GroupsConfigStore::parameterNames(), DatabaseConfigStore::parameterNames(), LocalNetworksConfigStore::parameterNames(), PluginConfigStore::parameterNames(), ConsoleConfigStore::parameterNames(), MeshConfigStore::parameterNames(), WakeConfigStore::parameterNames(), UpdateConfigStore::parameterNames() or DiagnosticsConfigStore::parameterNames() spells it.
   * @param value The new value as text.
   * @param error Optional; set to a human-readable reason when this returns false.
   * @return False for an unknown name or an unparsable value; nothing changes then.
   */
  bool setNamedParameter( const QString& name, const QString& value, QString* error = nullptr );

  /**
   * @brief How long this node's own set of directly reachable peers has been unchanged, on a monotonic clock.
   *
   * **Exposed once, for two callers** (the user list's "Searching"
   * status line): the digest waits for this before acting on a
   * disagreement, and the user list's header shows "Searching for
   * colleagues..." until it is quiet. A plain getter, read on Core's
   * own (main) thread like every other.
   * @return Milliseconds since a peer last appeared in or left the network-reachable set; 0 at startup, when nothing has ever been reachable.
   */
  [[nodiscard]] qint64 msecsSinceReachablePeerSetChanged() const noexcept;

  /** @brief True once msecsSinceReachablePeerSetChanged() has reached GossipConfig::quietMsecs -- the signal both callers above actually ask for. */
  [[nodiscard]] bool isReachablePeerSetQuiet() const noexcept;

  /**
   * @brief Whether every link to user_id has stopped answering its probe.
   *
   * **Not a status**: the peer is still Online and its links are
   * still open; this only says it owes an answer and has not given
   * one for twice probeSilenceMsecs. Plain getter on Core's own
   * thread, for the console and for the UI's grey dot and "Not
   * responding" (UserListModel).
   */
  [[nodiscard]] bool isUserNotResponding( VNumber user_id ) const noexcept;

  /** @brief The system lines written into chat_id this run, oldest first -- see chatSystemLineAdded(). */
  [[nodiscard]] QList<ChatMessage> systemLines( VNumber chat_id ) const;

  /** @brief The local interfaces in "connection problems" right now; empty almost always. */
  [[nodiscard]] inline const QSet<QString>& connectionProblemInterfaces() const noexcept;

  /**
   * @brief This installation's own TCP listening port -- surfaced in a Profile "Network" section so a colleague outside LAN discovery range can be told how to connect manually.
   *
   * 0 until setLocalListenPort() is first called (ServiceHost, once
   * NetworkManager::start() actually succeeds) -- Core owns no
   * NetworkManager reference of its own (it lives on a separate thread),
   * so this is a cached copy, not a live reach-through.
   */
  [[nodiscard]] inline quint16 localListenPort() const noexcept;

  /**
   * @brief Records this installation's own TCP listening port once NetworkManager::start() has actually bound one.
   *
   * Called by onNetworkListeningStarted(), and directly by a bare-Core unit
   * test that never wires a real NetworkManager. A no-op (no signal
   * re-emitted) if listen_port already matches the cached value.
   * @param listen_port The TCP port NetworkManager::start() actually bound.
   */
  void setLocalListenPort( quint16 listen_port );

  /**
   * @brief Returns this installation's persistent E2E identity keypair, or nullptr.
   *
   * Only ever null in a bare-Core unit test that never calls
   * initializeLocalUser() -- see that method's own doc comment, same
   * pattern already established for mp_settings. Production code
   * (CoreServices::startServices()) always calls initializeLocalUser() before this could ever
   * be observed.
   */
  [[nodiscard]] inline const E2EIdentityKeyExchange* e2eIdentity() const noexcept;

  /**
   * @brief Returns this installation's Ed25519 signing identity, derived from e2eIdentity(), or nullptr.
   *
   * Null where e2eIdentity() is (a bare-Core unit test), and also when the
   * derivation failed -- logged, never fatal: a peer then simply learns no
   * signing key from us. Never persisted, see SigningIdentity.
   */
  [[nodiscard]] inline const SigningIdentity* signingIdentity() const noexcept;

  /**
   * @brief Returns the local user's own identity card, signed by signingIdentity().
   *
   * **Rebuilt only when it has gone stale**: the card is re-signed the
   * first time it is asked for after the display name, the color or the
   * profile's lastModified() moved, whichever path moved them
   * (updateLocalProfile(), the --name override, a fresh E2E
   * identity) -- one signature per profile change, none per call.
   * Invalid (not isWellFormed()) with no signing identity: such a
   * node's cards are simply not carried, and the members who never met
   * it keep it as a placeholder, as they would without identity cards.
   */
  [[nodiscard]] const IdentityCardPayload& localIdentityCard() const;

  /**
   * @brief Applies one identity card handed over in a group snapshot signed by introducer_id.
   *
   * The caller has verified the snapshot's signature under the
   * introducer's pinned signing key; this verifies the card's own
   * signature, then SmartIdentityJudge::judgeCard() decides: Introduce
   * (both keys pinned Unverified, introducedBy the introducer, name and
   * color applied), Consistent (a newer name and color only),
   * AddsSigningKey (the card's signing key pinned under the matching E2E
   * key, and a newer name and color), ReportsKey (another E2E key than
   * a pin gossip alone gave, isPinOnGossipAlone():
   * applyE2EIdentityUpdate() with TrustSource::Introduced, then completed
   * as an introduction if it replaced the pin), Discarded (another key
   * than any other pin, or another signing key: counted, never a rename
   * nor a re-pin). The card
   * is kept (User::identityCard()) whenever its keys are the pins. The
   * local user's own card and the introducer's are ignored. One
   * userUpdated() per card that changed something.
   *
   * **At gossip level** (source NetworkGossip): the snapshot's members
   * aspect counted by its sender under the sender rule, not by a
   * signature we could check -- nobody vouched for the keys, so the card
   * is a gossip report of its E2E key (applyE2EIdentityUpdate() with
   * NetworkGossip) and of a newer name and color, never an introduction:
   * no introducer, no signing key, not kept for forwarding.
   * @param card_bytes The card as it arrived (IdentityCardPayload bytes), kept as they are to be forwarded.
   * @param introducer_id The admin whose signed snapshot carried it.
   * @param source Introduced (an admin's signature we verified vouches for the keys) or NetworkGossip (see above).
   */
  void applyIdentityCard( const QByteArray& card_bytes, VNumber introducer_id, Core::TrustSource source = Core::TrustSource::Introduced );

  /**
   * @brief Decides whether a newly reported E2E public key for user_id may be pinned, promoted, or must wait for explicit acknowledgment.
   *
   * The full governing rule (TOFU pinning, trust-ordering between
   * `NetworkGossip`/`Bluetooth`, when a mismatch is rejected outright vs.
   * surfaced via `e2eIdentityMismatchDetected()`) is applied here.
   * **Gossip gives a first key, never another one**: a `NetworkGossip`
   * report that differs from a pin is counted and logged, nothing else --
   * one frame of a linked neighbour's would otherwise replace the key of
   * every contact not linked here. A changed key is presented by its
   * holder: a handshake (judgeProvenKey()), its own identity sealed under
   * the pinned key (`OwnIdentity`), an admin's card (`Introduced`). Public
   * (not a private helper) so a future Bluetooth identity-resolution path
   * can call it directly too.
   * @param user_id The peer this report is about.
   * @param new_key Raw X25519 public key just reported for user_id; must not be empty.
   * @param source Where this report came from.
   */
  void applyE2EIdentityUpdate( VNumber user_id, const QByteArray& new_key, Core::TrustSource source );

  /**
   * @brief Applies a mismatched E2E identity update after a future UI has obtained the user's explicit acknowledgment for it.
   *
   * Called only in response to a previous e2eIdentityMismatchDetected()
   * signal (or pendingE2eKey()), with that same new_key/source carried
   * forward by the caller. Does not itself verify the acknowledgment
   * is "genuine" against a still-pending mismatch -- that's the future
   * UI's own responsibility.
   * @param user_id The peer whose E2E identity update the user just confirmed.
   * @param new_key The raw X25519 public key to pin -- must match the one carried by the signal being acknowledged.
   * @param source Where this report came from -- must match the one carried by the signal being acknowledged. It no longer decides the trust level: the key is pinned Unverified whatever carried it.
   */
  void acknowledgeE2EIdentityMismatch( VNumber user_id, const QByteArray& new_key, Core::TrustSource source );

  /**
   * @brief The other key last reported for user_id while its change waits for the person (User::isE2eKeyChangePending()); empty otherwise.
   *
   * **The decision is a fact, not only an event**: e2eIdentityMismatchDetected()
   * may fire before any interface listens -- the network starts before
   * the window attaches -- so the interface reads this at its start too.
   * Kept in memory: after a restart the pending flag asks the peer again
   * at its next connection, which reports it again.
   */
  [[nodiscard]] QByteArray pendingE2eKey( VNumber user_id ) const;
  /** @brief Where pendingE2eKey() came from; meaningless while it is empty. */
  [[nodiscard]] Core::TrustSource pendingE2eKeySource( VNumber user_id ) const;

  /**
   * @brief The person confirms the new E2E key of user_id: what waited for it (isHeldForKeyChange()) leaves now.
   *
   * Clears User::isE2eKeyChangeUnconfirmed() and sends the held copies at
   * once, directly or through a relay, and the texts the Bluetooth mesh
   * carries. Confirming is the person's word on who holds the key, not a
   * verification: the trust level stays what it was.
   * @return False, and nothing done, for an unknown user or one with nothing to confirm.
   */
  bool confirmE2EKeyChange( VNumber user_id );

  /**
   * @brief Whether user_id's pinned key is a first key for a 5.x user that waits for the person: "moved to the new BeeBEEP".
   *
   * Unconfirmed (User::isE2eKeyChangeUnconfirmed()), never proven
   * natively, and still known as a 5.x user (isLegacyPeer()): the state
   * judgeProvenKey() leaves for SmartIdentityJudge's FirstPinToConfirm.
   * The interface words the bar by it and refuseE2EKeyChange() takes only it.
   */
  [[nodiscard]] bool isFirstKeyToConfirm( VNumber user_id ) const;
  /**
   * @brief Whether only gossip ever spoke for user's E2E pin: the one pin an admin's card may take the place of.
   *
   * False with no pin, a Verified one, one an admin introduced, one whose
   * identity proved itself natively (User::nativeProofAt()), and one on a
   * row known as 5.x -- no report gives such a row a key, so its key came
   * from a handshake the person was asked about.
   */
  [[nodiscard]] bool isPinOnGossipAlone( const User& user ) const;

  /**
   * @brief Whether a link of user proving proven_key is never refused by any link limit: it proves the pin of a Contact or of a Verified person.
   *
   * **Deliberately not any pin**: a relayed envelope proves the key of the
   * row it mints, and a neighbour's cards make rows with keys it holds --
   * a pin alone is something a stranger can make at the relay's pace.
   * @param user The row the link resolved to.
   * @param proven_key The key the link's handshake proved; empty proves nothing and is admitted (a fixture).
   */
  [[nodiscard]] bool isAlwaysAdmitted( const User& user, const QByteArray& proven_key ) const;

  /** @brief Whether a link of user is a new identity for the pace of its host (SmartNewIdentityPace): no row, or a row neither a Contact's, nor ever proved natively, nor a 5.x user's. */
  [[nodiscard]] bool isNewIdentity( const User& user ) const;

  /**
   * @brief The person says user_id's first key is not theirs ("Not <name>"): the key is dropped, refused from now on, and the row is a 5.x user's again.
   *
   * Only for isFirstKeyToConfirm(). The key goes to User::refusedE2eKeys()
   * and leaves the pin; its links are closed (closePeerLinksRequested())
   * and a handshake proving it is refused at resolution; what waited is
   * released, so it leaves through the bridge to the 5.x client, the
   * links to the refused key closed first; the chat says so once.
   * @return False, and nothing done, for any other state.
   */
  bool refuseE2EKeyChange( VNumber user_id );

  /**
   * @brief Every first key that waits for the person (isFirstKeyToConfirm()), with when and where it showed up: the review's rows.
   *
   * Read from the rows on demand (a few at most); whether each colleague's
   * BeeBEEP 5.x is online right now, and from where, comes from the
   * bridge's live links. firstKeysToConfirmChanged() says when to read
   * again. Empty without the bridge.
   */
  [[nodiscard]] QList<FirstKeyToConfirm> firstKeysToConfirm() const;

  /**
   * @brief "Confirm all": confirms every first key that waits, except one whose 5.x client is online right now from elsewhere (FirstKeyToConfirm::isFlagged()).
   *
   * Each confirmed as confirmE2EKeyChange() does. **A flagged row is left
   * for the person**: a contradiction was found, and only they can tell a
   * colleague on two computers from someone else.
   * @return The users left out, flagged, in the order of firstKeysToConfirm().
   */
  QList<VNumber> confirmAllFirstKeys();

  /** @brief Whether peer_static_key is one the person refused for peer_uuid: the handshake is refused and counted. */
  [[nodiscard]] bool isRefusedKeyFor( const QUuid& peer_uuid, const QByteArray& peer_static_key );

  /**
   * @brief Whether message waits instead of leaving for user_id: its key was replaced unconfirmed and SmartKeyChangeHold holds the type, unless it is written to everyone (BEEP).
   *
   * **The one check of every road out to one user**: the outbox's drain
   * (direct and relayed), the Bluetooth mesh's compact texts and the file
   * requests served all ask here, never a copy of the rule.
   */
  [[nodiscard]] bool isHeldForKeyChange( VNumber user_id, const Message& message ) const;

  /**
   * @brief Creates a brand new CustomGroup with the local user as its sole member and admin.
   *
   * A plain public method a future UI can call, not a UI itself -- same
   * shape as requestUserProfileDetails(). Mints the group's own VNumber via
   * VNumberManager::newGroupId().
   * @param name Initial display name.
   * @param color Optional explicit hex color; when empty (the default),
   * GroupManager auto-assigns one via ColorPalette::pickUnused().
   * @return The newly created, already-stored Group.
   */
  Group createCustomGroup( const QString& name, const QString& color = QString() );

  /**
   * @brief Creates a CustomGroup with the local user alone, and invites each of invitee_ids with text.
   *
   * **One invitation per Contact, never an addition**: the creator is the
   * only member until someone accepts; a 5.x peer, which cannot accept, is
   * added directly.
   * @return The group as it stands after the invitations (its pending list).
   */
  Group createCustomGroup( const QString& name, const QString& color, const QList<VNumber>& invitee_ids, const QString& text );

  /**
   * @brief Invites user_id to group_id: a ChatMessage in their private chat carrying the invitation block, and a pending record here.
   *
   * Admin-gated, and **only one's own Contacts** (isAddableToGroup()), not
   * a member already, never a 5.x peer (it cannot accept: added directly).
   * A peer met directly is made a Contact by the caller first
   * (isInvitableAsNewContact()): the GUI's choice, never this method's.
   * The message rides the ordinary pipeline -- persisted outbox, relay,
   * Bluetooth, history. One live invitation per invitee: a new one
   * withdraws the earlier. It expires after GroupsConfig::invitationExpirySecs.
   * @param group_id The group, of which the local user is an admin.
   * @param user_id The invitee, one of the local user's Contacts.
   * @param text The inviter's short text, shown with the invitation; may be empty.
   * @param refusal Set to why, when refused (GroupRefusal); to GroupRefusal::None otherwise.
   * @return The message sent; invalid when refused.
   */
  ChatMessage inviteToGroup( VNumber group_id, VNumber user_id, const QString& text, GroupRefusal* refusal = nullptr );

  /**
   * @brief Brings user_id into group_id the way that peer joins: a 5.x peer, which cannot accept, is added (addUserToGroup()); anyone else is invited (inviteToGroup()).
   *
   * **The one place this per-peer decision lives**: createCustomGroup()'s
   * invitees and the UI's single "Invite" action both ask here.
   * @param group_id The group, of which the local user is an admin.
   * @param user_id The peer to bring in.
   * @param text The inviter's short text, shown with an invitation; unused for a 5.x peer, which is added without one.
   * @param refusal Set to why, when refused (GroupRefusal); to GroupRefusal::None otherwise.
   * @return True when the invitation was sent or the 5.x peer added.
   */
  bool inviteOrAddToGroup( VNumber group_id, VNumber user_id, const QString& text, GroupRefusal* refusal = nullptr );

  /**
   * @brief Withdraws a pending invitation of group_id -- local only, no message: a late acceptance is answered "no longer valid".
   *
   * Our own record, whatever we are in the group now: an admin that left
   * or was demoted can still close what it sent (leaving withdraws them all).
   * @return False when there is no such pending invitation.
   */
  bool withdrawGroupInvitation( VNumber group_id, const QUuid& invitation_id );

  /**
   * @brief Answers an invitation shown in the private chat with inviter_id: accept or decline.
   *
   * The caller hands the invitation block it shows (the message itself is
   * not resident). Refused: an invitation already expired by our clock,
   * and an acceptance for a group we are a member of already ("you are
   * already in"), or with no signing identity to sign it. **Accept**: a
   * ChatMessage in the same private chat carrying a signed acceptance with
   * our identity card (SigningLabels::c_groupJoin over the group, the
   * invitation, the time), and a local GroupAcceptance -- the "joining..."
   * state, and what lets the group's snapshot in (adoption by invitation,
   * 9b). **Decline**: the answer alone, no record. Either rides the
   * persisted outbox until the inviter is reachable.
   * @param inviter_id The peer who invited us, whose private chat shows the invitation.
   * @param invitation The invitation block as shown in that chat.
   * @param accept True to join, false to decline.
   * @param automatic True for the acceptance acceptsGroupInvitationsFromContacts() sends by itself: the answer
   * message is marked an automatic reply (ChatMessage::isAutoResponse()), so each side says it was not asked.
   * @return The answer message sent; invalid when refused.
   */
  ChatMessage answerGroupInvitation( VNumber inviter_id, const GroupInvitation& invitation, bool accept, bool automatic = false );

  /**
   * @brief Admin-gated: adds user_id to group_id's membership, then immediately pushes the group's fresh snapshot to them if they're online.
   *
   * Checks Group::isAdmin( ID_LOCAL_USER ) first and refuses otherwise,
   * the same gate updateGroupIdentity()/updateGroupAvatar() already use --
   * the caller is never trusted outright as the group's creator: a
   * CustomGroup's creator is only its *sole* admin at the moment
   * createCustomGroup() returns, and can later be demoted by another
   * admin via an incoming Group snapshot. The immediate, direct send
   * (bypassing the tick-drained outbox) is deliberate: an explicit
   * action at a specific moment, not a background announcement tolerant of a tick's delay. If user_id is
   * currently offline, no snapshot is sent now -- they pick up the group
   * the same way any reconnecting member does, via onPeerConnected()'s
   * own proactive gossip loop.
   * @param group_id The CustomGroup to add user_id to; a no-op if not found or not a CustomGroup.
   * @param user_id The user to add.
   * @param refusal Set to why, when refused (GroupRefusal); to GroupRefusal::None otherwise.
   * @return True if the caller is an admin and user_id was not already a member.
   */
  bool addUserToGroup( VNumber group_id, VNumber user_id, GroupRefusal* refusal = nullptr );

  /**
   * @brief True when user_id may be added to a group by us: one of our own Contacts (the stored relationship, not suspended by a key change), or a legacy peer not blocked.
   *
   * **Only one's own Contacts**: whoever adds someone must really hold
   * her key, so the introduction the snapshot makes of her is worth
   * something. The stored relationship, on any network; a 5.x peer
   * through the bridge's own direct path, which cannot accept anything.
   */
  [[nodiscard]] bool isAddableToGroup( VNumber user_id ) const;

  /**
   * @brief The first member of group_id that user_id shares none of our circles with -- none when the group's sight allows it.
   *
   * **Only among people who surely see each other** (GroupSightRule): an
   * admin adds a member only if, with each member already there, ourselves
   * included, it shares one of our circles. Judged on the circles of ours
   * each one last shared with us, saved with its row: a contact offline is
   * judged on what it last said, one that never said reads as sharing none.
   * A 5.x peer's workgroups count the same way. Every way a member is added
   * asks it: addUserToGroup(), inviteToGroup(), the acceptance of an
   * invitation, the group's add rule; the pickers grey the person with its
   * answer.
   * **Those invited count as members**: two invitations out at once are
   * judged against each other, as they would be once both accepted.
   * @return The blocking person's id, ourselves first, then the members by id, then those invited; nullopt for an unknown group too.
   */
  [[nodiscard]] std::optional<VNumber> groupSightBlockerOf( VNumber group_id, VNumber user_id ) const;

  /**
   * @brief groupSightBlockerOf() for every person but ourselves not yet in group_id nor invited: who is refused, by whom.
   *
   * What the Invite page greys, asked once per change rather than per row.
   * @return Each refused person's id to its blocker's; empty for an unknown group, or while we have no circles.
   */
  [[nodiscard]] QHash<VNumber, VNumber> groupSightBlockers( VNumber group_id ) const;

  /**
   * @brief True when group has GroupPayload::c_maxMembers members: one more would make a list every reader refuses.
   *
   * **Checked where membership grows**: the local add, an invitation sent,
   * an acceptance completed; GroupManager refuses a received members
   * aspect over it whole, as a reader would.
   */
  [[nodiscard]] static bool isGroupFull( const Group& group );

  /**
   * @brief True when user_id is not addable to a group yet (isAddableToGroup()) but becomes so by being made a Contact: a peer met directly, its keys ours to hold.
   *
   * What the GUI's "All" list of invitees offers beyond the Contacts: the
   * invitation makes such a peer a Contact first, by hand, so the rule
   * "whoever adds someone holds her key" stays true. **Met directly**: an
   * E2E key and a signing key pinned, which only a link proving the key
   * pins, and not only introduced by a group's snapshot -- never a peer
   * known through gossip or a relay alone. Never one blocked, hidden, or
   * suspended by a key change; never a 5.x peer (isAddableToGroup()
   * already says yes or no for it). A peer once demoted by hand is
   * offered too: inviting is a new decision of the same person.
   */
  [[nodiscard]] bool isInvitableAsNewContact( VNumber user_id ) const;

  /**
   * @brief Admin-gated: renames a CustomGroup and/or changes its color, persists, and pushes the change to every currently online member.
   *
   * Same Group::isAdmin( ID_LOCAL_USER ) gate as addUserToGroup(), refusing
   * otherwise -- a real authorization gate, not an assumption. name and color are bundled
   * under one call/one nameLastModified() stamp, matching
   * GroupManager::applyIncomingGroupUpdate()'s own "color rides name"
   * precedent (see Group::color()'s doc comment) rather than two
   * separate methods for what is really one "identity" edit.
   * @param group_id The CustomGroup to edit.
   * @param new_name The group's new display name.
   * @param new_color_hex The group's new display color.
   * @return True if the caller is an admin and anything actually changed.
   */
  bool updateGroupIdentity( VNumber group_id, const QString& new_name, const QString& new_color_hex );

  /**
   * @brief Admin-gated: sets png_bytes as a CustomGroup's new avatar, persists, and pushes the change to every currently online member.
   *
   * Same admin gate as updateGroupIdentity(), and the same ready-PNG,
   * no-op-if-identical shape as updateLocalAvatar() -- see that method's own
   * doc comment.
   * @param group_id The CustomGroup to edit.
   * @param png_bytes The new avatar as PNG bytes.
   * @return True if the caller is an admin and png_bytes is an acceptable avatar PNG that differs from the current avatar.
   */
  bool updateGroupAvatar( VNumber group_id, const QByteArray& png_bytes );

  /**
   * @brief Removes the local user from a CustomGroup they belong to -- "leave group". Never admin-gated: leaving is always a member's own call.
   *
   * Unlike removeUserFromGroup()/setGroupAdmin(), this doesn't need
   * Group::isAdmin( ID_LOCAL_USER ) -- membership itself, not admin
   * status, is what authorizes leaving. The "I left" snapshot pushed to
   * the group's own remaining online members is trusted by
   * GroupManager::applyIncomingGroupUpdate() even when this local user
   * wasn't an admin, via its own narrowly-scoped self-removal exception
   * (see that method's own doc comment) -- the only kind of non-admin
   * group edit this protocol ever accepts. The group stays in this
   * installation's own GroupManager (and database) without the local user,
   * read-only, the same state an admin's removal leaves: its chat stays
   * readable, and from then on it accepts nothing but a re-add. A no-op if
   * group_id isn't a CustomGroup this local user is currently a member of.
   * @param group_id The CustomGroup to leave.
   */
  void leaveGroup( VNumber group_id );

  /**
   * @brief Admin-gated: removes user_id from a CustomGroup's membership (and admin set, if they held it), persists, and pushes the change to every currently online member.
   *
   * user_id == ID_LOCAL_USER is rejected outright -- that's leaveGroup()'s
   * job, kept as a separate, never-admin-gated action so a departing
   * member's own removal is never subject to (and never confused with)
   * this admin-only authorization gate.
   *
   * **The removed person is told at once**, with a signed GroupNotMember
   * (tellNotMember()), unless known out of sight: what it does before it
   * knows is newer than the removal, and wins with whoever was away.
   * @param group_id The CustomGroup to edit.
   * @param user_id The member to remove.
   * @param refusal Set to why, when refused (GroupRefusal); to GroupRefusal::None otherwise.
   * @return True if the caller is an admin and user_id was actually a member.
   */
  bool removeUserFromGroup( VNumber group_id, VNumber user_id, GroupRefusal* refusal = nullptr );

  /**
   * @brief Sets group_id's rules -- invite contacts by itself, remove members not seen for a while -- sends them to every member, and applies the invite rule at once.
   *
   * **An admin's word, for every member**: refused (NotAnAdmin) unless
   * the local user administers the group; the rules are the group's Rules
   * trailing aspect, stamped by LastWriterStamp over the one held, signed,
   * and sent as any change of the group. removeAfterDays is clamped to
   * [0, c_maxInactiveUserDays]. **Saving makes them ours**: the same rules
   * someone else signed are signed again by us -- the add rule then
   * invites our Contacts; the same rules we signed already change nothing.
   * @return False when refused.
   */
  bool setGroupRules( VNumber group_id, const GroupRules& rules, GroupRefusal* refusal = nullptr );

  /**
   * @brief Applies every group's rules this installation administers: invites the contacts the add rule names, removes the members not seen for the remove rule's days.
   *
   * **The add rule invites, never adds**: an ordinary invitation each
   * person accepts -- at once if they turned
   * acceptsGroupInvitationsFromContacts() on; a 5.x Contact is added
   * directly (inviteOrAddToGroup()). It skips whoever already has a
   * pending invitation, whoever declined the last one, a hidden user, and
   * whoever the remove rule would remove; it stops once members and
   * pending invitations reach GroupsConfig::groupAutoAddMaxMembers.
   * **The remove rule** counts this installation's active days
   * (User::lastSeenActiveDay(), never calendar days) and never removes
   * an online member, an admin, or a member never seen here.
   * **Who applies**: the remove rule every installation that administers
   * the group, on its own view; the add rule only the one whose local
   * user signed the rules (rulesSignedHere()) -- its Contacts, its records
   * of who declined. Called about
   * once an hour from onTickEvent(), the add rule also when a Contact
   * comes online and when a group's rules are set; groupRulesApplied()
   * reports what each group did.
   */
  void applyGroupRules();

  /** @brief The default remove-after days copied into each new group's rules -- `Cleanup/GroupMemberDays`, 90 by default, 0 for off; a resident value loaded by initializeLocalUser(). */
  [[nodiscard]] int groupMemberDays() const noexcept;
  /** @brief Sets groupMemberDays(), clamped to [0, c_maxInactiveUserDays], persisted; groupMemberDaysChanged() follows a real change. Existing groups keep their own value. */
  void setGroupMemberDays( int days );
  /** @brief groupMemberDays()' default: 90 active days, about eighteen weeks of a five-day office. */
  static constexpr int c_defaultGroupMemberDays = 90;

  /**
   * @brief Admin-gated: promotes or demotes user_id as an admin of a CustomGroup, persists, and pushes the change to every currently online member.
   * @param group_id The CustomGroup to edit.
   * @param user_id The member whose admin status changes; must already be a member.
   * @param is_admin True to promote, false to demote.
   * @param refusal Set to why, when refused (GroupRefusal); to GroupRefusal::None otherwise.
   * @return True if the caller is an admin, user_id is a member, and the requested state actually differs from the current one.
   */
  bool setGroupAdmin( VNumber group_id, VNumber user_id, bool is_admin, GroupRefusal* refusal = nullptr );

  /**
   * @brief Claims admin of a CustomGroup that currently has no admin at all, persists, and pushes the change to every currently online member.
   *
   * The recovery path for a group whose sole admin left (leaveGroup()
   * never checks whether it was leaving the last one, deliberately) --
   * otherwise every admin-gated action would be permanently impossible.
   * **Deliberately manual, not automatic**: nothing proactively claims
   * this on a member's behalf. Rejected outright if group_id already has
   * any admin -- never a way to seize admin from an existing one.
   * @param group_id The adminless CustomGroup to claim.
   * @param refusal Set to why, when refused (GroupRefusal); to GroupRefusal::None otherwise.
   * @return True if group_id is a CustomGroup with no current admin, the
   * local user is a member of it, and the claim was applied.
   */
  bool claimGroupAdmin( VNumber group_id, GroupRefusal* refusal = nullptr );

  /**
   * @brief Builds a ChatMessage for chat_id/text, enqueues it (via the outbox) to every current recipient, and emits chatMessageAdded().
   *
   * chat_id may be ID_DEFAULT_CHAT, a known CustomGroup id, or a peer's
   * userId (a private 1-to-1 chat -- lazily materializes its PrivateGroup
   * via GroupManager::privateGroupForUser()). Always enqueues via the
   * tick-drained outbox, even for an already-online recipient -- no
   * immediate/hybrid send path. **`chat_id == ID_LOCAL_USER` is
   * rejected**: `UserManager::findUser()` special-cases it to resolve
   * successfully (needed for every other caller), so without this guard
   * "messaging yourself" would materialize a self-keyed PrivateGroup
   * whose recipient set then silently empties, producing a phantom
   * zero-recipient message stuck at Pending forever. **`chat_id ==
   * ID_DEFAULT_CHAT` is likewise rejected when the local user's own
   * `UserPreferences::participatesInDefaultChat()` is off** --
   * `GroupManager`'s Default group always keeps `ID_LOCAL_USER` in its
   * own `usersId()` regardless of this preference (so a remote peer's
   * membership bookkeeping isn't disturbed by it), so this check can't be
   * folded into resolveChatParticipants()'s generic membership resolution
   * and needs its own explicit guard here, same shape as the
   * `ID_LOCAL_USER` one above. **Reply-to**: pass a non-null
   * reply_to_message_uuid to attach a denormalized snapshot of the
   * original message to both the persisted ChatMessage and the outgoing
   * wire payload. reply_to_sender_id is a local VNumber (the same
   * resolveOrMintUserId()'d id every other cross-peer identity in this
   * codebase already uses) -- resolved to *that* user's own uuid here
   * (`m_userManager.findUser( reply_to_sender_id ).privateUuid()`) before
   * it goes on the wire, since a local VNumber means nothing to the peer
   * receiving this. reply_to_text_excerpt is expected pre-truncated by
   * the caller (QML); this method doesn't itself enforce a length cap.
   * **The room of whoever is online now (ID_DEFAULT_CHAT) has four
   * refusals of its own** (admitDefaultChatSend(), recorded in
   * lastDefaultChatRefusal()): over maxDefaultChatTextBytes(), nobody in it to
   * receive the message, over its cap, over our pace. A reply there sends the quoted uuid alone; our own
   * copy keeps the quotation.
   * @param chat_id Target chat: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   * @param text Message text, sent with its ends trimmed (TextRules::outgoingChatText(), the inside kept); rejected (default-constructed, invalid, return value) if nothing is left.
   * @param reply_to_message_uuid The original message's own uuid; leave null for an ordinary, non-reply message.
   * @param reply_to_sender_id The original message's own sender, as a local VNumber; ignored if reply_to_message_uuid is null.
   * @param reply_to_text_excerpt A short snapshot of the original message's own text; ignored if reply_to_message_uuid is null.
   * @param reply_to_attachment The original message's own attachment snapshot (ChatMessage::replyToAttachment()); ignored if reply_to_message_uuid is null.
   * @param debug_timestamp_override **Testing only**: when valid,
   * stamps the message with this timestamp instead of
   * `QDateTime::currentDateTime()` -- e.g. the console's
   * `send_message` `timestamp` argument, so a script can build a
   * multi-day chat history (day separators, `%n online user(s)`
   * recency ordering, ...) without waiting real days or hand-editing
   * the encrypted database (the `payload` BLOB is encrypted, which is
   * exactly why direct DB timestamp tampering can't work --
   * `ChatMessage::timestamp()` is restored from the decrypted JSON
   * payload, never the plaintext indexed column). Left invalid (the
   * default) for every real send path.
   * @param mention_hints The people picked in the composer's "@" list, by uuid: they decide between members sharing one name.
   * **A group's message carries its mentions** (ChatMentionScanner, run on
   * text: the text decides, the hints only tell two people of one name
   * apart); the room and a private chat carry none.
   * @return The constructed ChatMessage, or a default-constructed (isValid() == false) one if chat_id/text was rejected.
   */
  ChatMessage sendChatMessage( VNumber chat_id, const QString& text,
                                const QUuid& reply_to_message_uuid = QUuid(),
                                VNumber reply_to_sender_id = ID_INVALID,
                                const QString& reply_to_text_excerpt = QString(),
                                const ChatMessageAttachment& reply_to_attachment = ChatMessageAttachment(),
                                const QDateTime& debug_timestamp_override = QDateTime(),
                                const QList<QUuid>& mention_hints = {} );

  /**
   * @brief A private text to user_id sent as sendChatMessage() does, and in the compact form over the Bluetooth mesh too, whatever link they have.
   *
   * What the console's Debug `send_mesh_text` runs: a test makes the mesh
   * carry a text to a contact a link reaches as well. The two copies share
   * the message's uuid, so the recipient keeps one row.
   * @return The message; invalid when sendChatMessage() refused it, or the mesh cannot carry it (no compact id, no pinned key, too long).
   */
  ChatMessage sendChatMessageOverMesh( VNumber user_id, const QString& text );

  /**
   * @brief Sends the text of the preset message preset_id to chat_id, as a message of its own -- the picker's tap and the console's send_preset_message.
   *
   * **The same path as Send**, sendChatMessage() with no reply: the room's
   * pause and limit and "nobody online" are judged the same, and
   * lastDefaultChatRefusal() says why it was refused. **The composer's
   * draft is never touched**: a preset is not what the user was writing.
   * @param chat_id Target chat, as sendChatMessage().
   * @param preset_id The preset message's id (presetMessages()).
   * @return The sent ChatMessage, or an invalid one when preset_id is unknown or the send was refused.
   */
  ChatMessage sendPresetMessage( VNumber chat_id, VNumber preset_id );

  /**
   * @brief Sends code to chat_id: a message whose text is source code, shown as it is, in the language its sender named.
   *
   * **The text as written, but its line endings**: every CRLF and lone CR
   * becomes LF (ChatTextFormat::normalizedCode()) before anything is
   * judged, so the code reads the same on every system; tabs, indentation,
   * trailing blanks and empty lines go as they are. **Never read as
   * prose**: no mention is looked for in it -- an "@Override" calls no
   * one. **Never in the room of whoever is online now**: ID_DEFAULT_CHAT
   * is refused before anything is built, as DefaultChatRefusal::TextOnly
   * (lastDefaultChatRefusal()) -- the room is one short line at a time,
   * and a long code would go as a file, which the room never takes.
   * Otherwise sendChatMessage()'s own rules: an empty or over-long text,
   * the local user's own id and an unknown chat are refused.
   * @param chat_id Target chat: a CustomGroup id, or a peer's userId.
   * @param code The code, as pasted.
   * @param language The language its sender named, cleaned as a peer's would be; empty when not told.
   * @return The sent ChatMessage, or an invalid one when the send was refused.
   */
  ChatMessage sendCode( VNumber chat_id, const QString& code, const QString& language = QString() );

  /**
   * @brief Forwards text to chat_id as a brand-new message carrying "Forwarded from <name>" attribution.
   *
   * Text-only for now: the resulting ChatMessage's own attachment stays
   * empty regardless of what the original message carried, even if that
   * original had one. A separate entry point from sendChatMessage()
   * rather than more trailing parameters there -- reply-to and
   * forward-from are unrelated concepts, and jamming both onto one
   * already-five-parameter method would only make ordinary sends harder
   * to read; the two share every other characteristic of an outgoing
   * send (rejection rules, outbox/delivery-ack bookkeeping) via the
   * private finishOutgoingChatMessage() helper both funnel through.
   * **Never into the room of whoever is online now**: ID_DEFAULT_CHAT is
   * refused outright. A message there is one short line written for the
   * moment, at a pace; a forwarded one is neither, and a text that must
   * reach the room can still be copied into its composer.
   * @param chat_id Target chat: a CustomGroup id, or a peer's userId.
   * @param text The forwarded message's own text body.
   * @param forwarded_from_sender_id The original message's own sender, as a local VNumber -- resolved to their own uuid for the wire the same way reply_to_sender_id is (see sendChatMessage()'s own doc comment).
   * @param forwarded_from_sender_name The original sender's own display name at forward time -- a fallback snapshot for a sender this installation has never actually met (see ChatMessage::forwardedFromSenderName()'s own doc comment).
   * @param text_format The original message's own ChatMessage::textFormat(): **a forwarded code stays code**, in its language.
   * @return The constructed ChatMessage, or a default-constructed (isValid() == false) one if chat_id/text was rejected.
   */
  ChatMessage forwardChatMessage( VNumber chat_id, const QString& text, VNumber forwarded_from_sender_id, const QString& forwarded_from_sender_name,
                                  const ChatTextFormat& text_format = ChatTextFormat() );

  /**
   * @brief Forwards each of items to chat_id as its own message, in order: forwardChatMessage() for each, as one call.
   *
   * **One call for the whole selection**: to a private chat with a pinned
   * key, the compact ids of all of them are reserved with one write and
   * one sync of the settings file before the first leaves, not one each.
   * @return One ChatMessage per item, in order; an invalid one for an item refused.
   */
  QList<ChatMessage> forwardChatMessages( VNumber chat_id, const QList<ChatForwardItem>& items );

  /**
   * @brief Sends text to each of user_ids as its own private message: sendChatMessage() to each peer's chat, in order.
   *
   * The compact ids of all of them are reserved with one write and one sync
   * of the settings file before the first leaves. A user id given twice is
   * sent to once.
   * @return One ChatMessage per user id kept, in order; an invalid one for a user unknown, local or refused.
   */
  QList<ChatMessage> sendChatMessageToUsers( const QList<VNumber>& user_ids, const QString& text );

  /**
   * @brief Writes back the real next compact id of each recipient whose reserved ids were not all taken: a clean quit.
   *
   * Only writes: the caller syncs the settings file once, after. A run that
   * ends without it (a crash) leaves the reserved ceiling, so a restart skips
   * the unused ids and never repeats one.
   */
  void keepUnusedCompactMessageIds();

  /** @brief How many times the compact ids' writes were synced to the settings file this run -- what a batch saves. */
  [[nodiscard]] inline int compactMessageIdSyncs() const noexcept;

  /**
   * @brief Stars or unstars one message for the local user -- the personal star, never on the wire.
   *
   * **Its own write, never a whole message rewritten**: the star is a
   * column of the message's row, so a receipt or a reaction saved later
   * can never put an older copy's star back. Emits
   * chatMessageStarredChanged(), which ServiceHost writes and every view
   * of the message repaints from; the caller (`ChatMessageListModel`) may
   * already have repainted its own row.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param starred The star wanted.
   */
  void setMessageStarred( VNumber chat_id, const QUuid& message_uuid, bool starred );

  /**
   * @brief Records that the local user started playing a received voice note -- the mic badge's color, never told to the sender.
   *
   * The same shape as setMessageStarred(): chatMessageVoicePlayed(), one
   * column written. Set once, never cleared.
   * @param chat_id The message's chat.
   * @param message_uuid The voice note's message.
   */
  void markVoicePlayed( VNumber chat_id, const QUuid& message_uuid );

  /**
   * @brief Records what is known of the call a ringing invitation started here -- its card after a restart.
   *
   * The same shape as markVoicePlayed(): chatMessageCallLengthWritten(), one
   * column written, never told to anyone. Called by the plugin host twice:
   * ChatMessage::c_callInterrupted when the call starts here, its length
   * when it ends -- so a call BeeBEEP never closed reads "Interrupted".
   * @param chat_id The invitation's chat.
   * @param message_uuid The invitation's message.
   * @param msecs ChatMessage::c_callInterrupted, or the call's length; nothing is written below -1.
   */
  void writeCallLength( VNumber chat_id, const QUuid& message_uuid, qint64 msecs );

  /**
   * @brief Deletes one message from this installation's own beebeep.db outright: the "delete for me" action.
   *
   * Local-only: the peer's own copy is completely untouched, no wire
   * message involved at all -- matches the legacy codebase's only precedent
   * (`Core::clearMessagesInChat()`, a whole-chat clear), just scoped to
   * one message. Fire-and-forget, same shape as setMessageStarred()
   * -- the caller (`ChatMessageListModel`) has already removed its own
   * resident row and needs nothing fed back.
   *
   * **An own copy that has not left never leaves**: a copy still Pending
   * is taken out of the outbox and announced withdrawn
   * (chatMessageRecipientsWithdrawn(), ChatMessageWithdrawalReason::DeletedBySender);
   * one already Sent is no longer retried. Nobody had read what never
   * arrived, so deleting it for oneself deletes it for them too.
   * @param message_uuid The message to delete.
   */
  void deleteMessageForMe( const QUuid& message_uuid );

  /**
   * @brief Deletes every message of one chat from this installation -- "delete conversation" in the chat's details.
   *
   * The other people keep theirs, and nothing is sent. What is owed for
   * the chat's messages is forgotten as deleteMessageForMe() forgets it
   * (a copy not yet delivered never leaves; an edit, a deletion, a reaction
   * or a read receipt still owed goes with it); the pinned message, the
   * system lines, the draft, the last message and the unread counts go;
   * the chat itself stays, with its mute and archive flags. The database
   * rows go in one statement (chatClearRequested(), then
   * onChatMessagesRemoved() with what went: the file transfer records,
   * BeeBEEP's own copies in the vault, a transfer still running
   * cancelled). The models are told once, by chatCleared().
   * **Files the person keeps stay**: a downloaded file, a kept
   * screenshot, an original that was sent are outside BeeBEEP.
   * @param chat_id A peer's id for the private chat, a group's id, or BEEP's.
   * @return False, and nothing done, when chat_id names no chat.
   */
  bool clearChat( VNumber chat_id );

  /** @brief How long the messages are kept here, for every chat without a rule of its own -- see MessageRetention. The administrator's while locked. */
  [[nodiscard]] MessageRetention::Rule keepMessagesRule() const noexcept { return m_keepMessagesPolicy.value_or( m_keepMessagesRule ); }

  /**
   * @brief The administrator's `[Chat] KeepMessages`: while set, it is the rule of every chat, the chats' own included.
   *
   * Called once at start, before initializeLocalUser(). **Deliberately
   * never saved over the person's choices**: the general one and the
   * chats' own are theirs again the day the rc drops the key.
   *
   * **It deletes nothing on the day it is first read**: nobody here chose
   * it and nobody is asked, so the chats say it a day before. From the
   * next active day it counts; a changed rule waits again. The day is an
   * active one, never a date: a computer off for a week has its day too.
   * @param rule None when the rc does not say.
   * @param warning Why the rc's word was refused, for the console; empty when it was not.
   */
  void setKeepMessagesPolicy( std::optional<MessageRetention::Rule> rule, const QString& warning = QString() );

  /** @brief True while the rc sets keepMessagesRule(): shown with the administrator's mark, not editable. */
  [[nodiscard]] bool isKeepMessagesLocked() const noexcept { return m_keepMessagesPolicy.has_value(); }

  /** @brief setKeepMessagesPolicy()'s warning. */
  [[nodiscard]] const QString& keepMessagesPolicyWarning() const noexcept { return m_keepMessagesPolicyWarning; }

  /**
   * @brief Sets and saves keepMessagesRule(), and deletes at once what it makes due. Nothing while locked.
   * @param rule The rule for every chat that has none of its own.
   * @param was_asked True when the messages were counted and the person agreed: the rule counts on a restore's first day
   * too. Without it, the console's way, only a rule shorter than the one in force does; a longer one waits that day.
   */
  void setKeepMessagesRule( MessageRetention::Rule rule, bool was_asked = false );

  /** @brief The rule of a chat that has its own; none when it follows keepMessagesRule(), as every chat does while locked. */
  [[nodiscard]] std::optional<MessageRetention::Rule> chatKeepMessagesRule( VNumber chat_id ) const;

  /** @brief The chats with a rule of their own; none while locked. */
  [[nodiscard]] QHash<VNumber, MessageRetention::Rule> chatKeepMessagesRules() const { return isKeepMessagesLocked() ? QHash<VNumber, MessageRetention::Rule>() : m_keepMessagesRuleByChatId; }

  /** @brief Gives a chat its own rule, or takes it away, as setKeepMessagesRule(). Nothing while locked. */
  void setChatKeepMessagesRule( VNumber chat_id, std::optional<MessageRetention::Rule> rule, bool was_asked = false );

  /** @brief True in the one run that first starts after a restore: no rule deletes today (KeepMessagesHold), and the window says so. */
  [[nodiscard]] bool keepMessagesHoldBegan() const noexcept { return m_keepMessagesHoldBegan; }

  /** @brief Whether today's date may make messages old -- see MessageRetentionClock. */
  [[nodiscard]] const MessageRetentionClock& messageRetentionClock() const noexcept { return m_messageRetentionClock; }

  /**
   * @brief What the database needs to judge the messages now: the rules' dates, the pinned messages, today.
   * @param moment Running, or Closed for the rule "until BeeBEEP closes" alone.
   */
  [[nodiscard]] MessageRetentionSweep messageRetentionSweep( MessageRetention::Moment moment ) const;

  /**
   * @brief Deletes the messages past their time, batch after batch on the database thread; nothing while the date is not trusted, asked again before each batch.
   *
   * At the start, at each new active day and when a rule changes. Only
   * this copy goes: nothing is sent to anyone.
   */
  void sweepDueMessages();

  /** @brief **Testing only**: the sweep as if days_later days had passed, whatever the clock's guard says. */
  void runDueMessagesSweepForTest( int days_later );

  /**
   * @brief Asks how many messages a rule would delete now, by the predicate that deletes them; answered by dueMessagesCounted().
   * @param chat_id The chat the rule is for; ID_INVALID for the general rule, which never touches a chat with its own.
   * @param rule The rule being chosen.
   * @param request_uuid The id the caller already gave the request; null for a new one.
   */
  [[nodiscard]] QUuid requestDueMessagesCount( VNumber chat_id, MessageRetention::Rule rule, const QUuid& request_uuid = QUuid() );

  /**
   * @brief The own messages of chat_id still waiting to be sent, for whom, and why -- the facts the chat's line and the chat list show.
   *
   * Read live from m_pendingDeliveryAcks, which holds every own message
   * with a copy owed, also after a start. **The room never counts**: its
   * copies end within seconds (Failed, "not delivered"), they never wait.
   * Each recipient's reason is SmartWaitingReason's, from the facts Core
   * holds now: our network, the recipient's sight, link and relay.
   * @param chat_id The chat.
   * @return messageCount 0 and no recipients when nothing waits.
   */
  [[nodiscard]] WaitingMessages waitingMessagesIn( VNumber chat_id ) const;

  /** @brief Every chat with at least one own message waiting, as refreshWaitingMessages() last saw them -- the chat list's filter, no scan of any history. */
  [[nodiscard]] QList<VNumber> chatsWithWaitingMessages() const;

  /** @brief How many own messages wait in chat_id, as refreshWaitingMessages() last saw them -- the chat list row's count, cheap enough for every repaint. */
  [[nodiscard]] int waitingMessageCount( VNumber chat_id ) const;

  /**
   * @brief Compares which messages wait in which chat with what was last announced; emits waitingMessagesChanged() for every chat that differs.
   *
   * **Deliberately one comparison, not a signal at every change**: some
   * fifteen places add a message to m_pendingDeliveryAcks, change a
   * recipient's state in it or drop it, and a count kept in step by each
   * would be wrong the day a sixteenth forgot. Instead this runs at the end
   * of every tick, and at once where a person waits for the answer --
   * a message sent, deleted, sent again, the start's re-queue -- so a
   * count is at most a tick late and always right. A chat's entry changes
   * when its count or its set of recipients does; a reason changes with
   * a user's state, which the views follow on their own.
   */
  void refreshWaitingMessages();

  /**
   * @brief "Send again" on an own message not delivered: its Failed recipients are owed it once more, the same messageUuid().
   *
   * Core holds no chat history, so this only emits
   * ownResendLookupRequested(); onOwnResendLookupCompleted() does the work
   * once ServiceHost has loaded the message. **Not in the room** (whoever
   * is online now: a new message is the way there), not for a message
   * deleted for everyone, and only to recipients still known. Each copy
   * goes back to Pending (chatMessageReceiptChanged(), which the database
   * writes as waiting again, its waiting day restarted) and leaves as a
   * new message does.
   * @param message_uuid The own message.
   */
  void sendChatMessageAgain( const QUuid& message_uuid );

  /**
   * @brief Sets, replaces, or removes the local user's own emoji reaction on one message and tells every participant of its chat.
   *
   * Core holds no chat history, so this only validates the request and
   * emits reactionSendLookupRequested(); the real work happens in
   * onReactionSendLookupCompleted() once ServiceHost has loaded the message
   * from the database -- the same look-up-then-act round-trip
   * markMessageRead()/onMessageMarkedRead() already uses. **The toggle rule
   * lives in Core, once**: asking for the emoji the local user already has
   * on that message removes it, a different emoji replaces it, so the QML
   * pill/chips and the console command share one behavior.
   * @param message_uuid The message to react to.
   * @param emoji The reaction, or an empty string to remove the local user's own reaction outright. Silently rejected if ChatMessageReaction::isValidEmoji() refuses it.
   */
  void sendChatMessageReaction( const QUuid& message_uuid, const QString& emoji );

  /**
   * @brief Replaces the text of an own message already sent, on every copy: the "edit" action.
   *
   * Core holds no chat history, so this only emits ownEditLookupRequested();
   * the work happens in onOwnEditLookupCompleted() once ServiceHost has
   * loaded the message -- the reactions' round trip. **The same messageUuid()**:
   * the message keeps its creation time and gains the edit's stamp
   * (ChatMessage::editedAt()). Refused by SmartMessageChange's rules --
   * the window, the kind of message, the text -- with
   * chatMessageChangeRefused(); otherwise every copy gets what
   * SmartMessageChange::treatmentOf() says, chatMessageEdited() announces
   * it and chatMessageChangePendingChanged() the recipients still owed it.
   * **No history**: the replaced text is kept nowhere.
   * @param message_uuid The own message.
   * @param text The new text.
   * @param mention_hints The users the composer picked with "@", as sendChatMessage() takes them.
   */
  void editChatMessage( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints = {} );

  /**
   * @brief Deletes an own message for everyone: each copy becomes the placeholder "This message was deleted".
   *
   * The same round trip as editChatMessage() (ownDeleteLookupRequested(),
   * onOwnDeleteLookupCompleted()). A copy not yet left is withdrawn
   * (chatMessageRecipientsWithdrawn(), ChatMessageWithdrawalReason::DeletedBySender),
   * a delivered one is sent the deletion, one that may have arrived waits
   * for its acknowledgment first. The local row keeps its place, emptied
   * (ChatMessage::markDeletedForEveryone()), and chatMessageDeleted()
   * announces it. **A completed file stays where it was saved**: only an
   * unfinished transfer of its attachment is cancelled.
   * @param message_uuid The own message.
   */
  void deleteChatMessageForEveryone( const QUuid& message_uuid );

  /**
   * @brief Why the local user may not edit message now, or SmartMessageChange::Refusal::None -- what the interface asks before it offers Edit.
   * @param message The message as the caller holds it, its receipts included.
   */
  [[nodiscard]] SmartMessageChange::Refusal editRefusalFor( const ChatMessage& message ) const;

  /** @brief Why the local user may not delete message for everyone now, or SmartMessageChange::Refusal::None -- see editRefusalFor(). */
  [[nodiscard]] SmartMessageChange::Refusal deleteRefusalFor( const ChatMessage& message ) const;

  /**
   * @brief Sends a poll to a group or a private chat: a ChatMessage whose text is the question, carrying a ChatPoll.
   *
   * **The same path as any message** (finishOutgoingChatMessage()): the
   * outbox, the relay, the receipts, the notification on the other side.
   * Refused by SmartPollRules (never the room of whoever is online now,
   * the author's limits); the answers are cleaned first
   * (SmartPollRules::cleanAnswers()). A BeeBEEP 5 peer reads the question
   * and the numbered answers as text, through the bridge.
   * @param chat_id The chat.
   * @param question The question; trimmed.
   * @param answers The answers, in order; the empty ones left out.
   * @param multiple_answers True when a voter may choose more than one.
   * @param out_refusal Optional: why it was refused, or Refusal::None.
   * @return The message sent; invalid when refused.
   */
  ChatMessage sendPoll( VNumber chat_id, const QString& question, const QStringList& answers, bool multiple_answers, SmartPollRules::Refusal* out_refusal = nullptr );

  /**
   * @brief Votes on a poll, or changes or takes back the local user's vote: the "tap an answer" action.
   *
   * The reactions' round trip (pollVoteLookupRequested(),
   * onPollVoteLookupCompleted()). **One vote per voter, last writer wins**
   * on a stamp minted by LastWriterStamp, sent to every other member of
   * the poll's electorate (pollElectorate()) and **owed until each
   * acknowledges it** -- which a receiver does only
   * once it holds the poll, so a vote that overtook its poll is sent again
   * (the change's retry interval, and at start). Refused by SmartPollRules
   * with chatPollActRefused().
   * @param message_uuid The poll's message.
   * @param answers The indexes chosen (the whole choice, not a toggle); empty takes the vote back.
   */
  void votePoll( const QUuid& message_uuid, const QList<quint8>& answers );

  /**
   * @brief Chooses answer_index on a poll, or lets it go: votePoll() with the local user's vote as Core holds it, that one answer toggled.
   *
   * **Judged here, after the look-up, on the vote this run gave last**:
   * two taps before the interface hears of the first build on each other,
   * never on a vote it published a turn before. A poll of one answer
   * takes answer_index alone, or nothing when it was the one chosen.
   * @param message_uuid The poll's message.
   * @param answer_index The answer tapped.
   */
  void togglePollAnswer( const QUuid& message_uuid, quint8 answer_index );

  /**
   * @brief Closes an own poll: no more votes, every copy takes this installation's count as final.
   *
   * The edit's round trip (ownPollCloseLookupRequested(),
   * onOwnPollCloseLookupCompleted()), then carryOutOwnChange(): **the
   * closing is the poll's one change**, owed and acknowledged as an edit is,
   * held for a copy not yet acknowledged, rewritten into a copy still
   * queued -- a copy that leaves after it carries the closing in its block.
   * The local user's own vote still owed is owed no more: the count carries it.
   * @param message_uuid The own poll's message.
   */
  void closePoll( const QUuid& message_uuid );

  /**
   * @brief Who may vote on a poll now: SmartPollRules::electorate() fed with this installation's facts.
   *
   * The chat's participants now (isPollParticipant()'s: a group's members,
   * the local user included, or a private chat's two), less a BeeBEEP 5
   * peer; the holders the poll names, matched by uuid among them -- **never
   * minted**: a holder this installation does not know is no participant
   * here. An own poll that names none (written before the holders) takes
   * its recipients for them: the author always knew who it sent it to.
   * @param message A message carrying a poll.
   * @return Its electorate; empty for no poll, or a chat that is gone.
   */
  [[nodiscard]] VNumberSet pollElectorate( const ChatMessage& message ) const;

  /**
   * @brief The poll as it counts now: among its electorate while it is open (ChatPoll::countedAmong()), whole once closed.
   *
   * **Whole when its chat is no longer known here** (a group gone, a
   * private chat's peer erased): nothing is left to judge an electorate
   * by, and hiding every vote would rewrite a past result.
   * @param message A message carrying a poll.
   */
  [[nodiscard]] ChatPoll countedPoll( const ChatMessage& message ) const;

  /**
   * @brief Returns every chat's own most recent reaction -- the chat list's "last activity" candidate.
   *
   * Seeded once from the database at startup (loadLastReactions()), kept
   * live by every applied reaction; ChatListModel compares each entry's own
   * timestamp against lastMessages() to decide the preview line and the
   * recency ordering. Same resident-cache reasoning as lastMessages().
   */
  [[nodiscard]] inline const QHash<VNumber, ChatLastReaction>& lastReactions() const noexcept;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Checks whether user_id is currently known to be reached through the legacy 5.x bridge.
   *
   * The first resident "this peer is legacy" fact in Core: filled by
   * onLegacyPeerConnected() and, for a peer still offline, by
   * onLegacyKnownPeersLoaded() (emitting legacyPeersChanged() when it adds
   * one); cleared again at the identity's first native proof
   * (noteNativeProof(), through closeLegacyLinkOf()), by a native
   * onPeerConnected() carrying a dialable address for a row that has that
   * proof (the peer upgraded), or by one proven over Bluetooth
   * (noteNativeProofOfLegacyPeer()). A first key on such a row proves
   * nothing until the person confirms it; once confirmed, a relay envelope
   * sealed with it is a proof too.
   * Today's only consumer is sendChatMessageReaction(): a reaction is never
   * even enqueued for such a peer (the old protocol has no equivalent and
   * LegacyProtocolTranslator would only drop it later anyway).
   * @param user_id The peer to check.
   */
  [[nodiscard]] inline bool isLegacyPeer( VNumber user_id ) const;

  /** @brief How long a 5.x's queue waits for a voice note's WAV facts (onLegacyVoiceFactsReady()) before the note is offered as recorded. */
  static constexpr int c_legacyVoiceFactsTimeoutMs = 30000;

  /**
   * @brief Whether a voice note offered to a 5.x goes as the WAV it plays in its own player (ServiceHost holds a converter) or as recorded.
   *
   * False by default and in a build without the audio library: the
   * offer leaves at once, as recorded.
   */
  void setLegacyVoiceConversionAvailable( bool available ) noexcept { m_legacyVoiceConversionAvailable = available; }

  /** @brief c_legacyVoiceFactsTimeoutMs, shortened by a test that must see the bound reached. */
  void setLegacyVoiceFactsTimeoutMsecs( int timeout_ms ) noexcept { m_legacyVoiceFactsTimeoutMs = timeout_ms; }

  /** @brief How long a 5.x's voice note received in memory waits for its conversion to Opus (onLegacyVoiceConverted()) before it is vaulted as it came. */
  static constexpr int c_legacyVoiceConversionTimeoutMs = 30000;

  /** @brief onLegacyVoiceFactsReady()'s size for a note longer than a 5.x shows a voice note: it goes to the 5.x as an ordinary file. */
  static constexpr qint64 c_legacyVoiceTooLong = -1;

  /** @brief c_legacyVoiceConversionTimeoutMs, shortened by a test that must see the bound reached. */
  void setLegacyVoiceConversionTimeoutMsecs( int timeout_ms ) noexcept { m_legacyVoiceConversionTimeoutMs = timeout_ms; }
#endif

  /**
   * @brief The BeeBEEP version a 5.x peer announced on its current bridge connection ("5.9.2"), or empty when none is known now.
   *
   * **Only while the peer is connected through the bridge**
   * (User::isLegacy()): the old HELLO's version reaches its systemInfo()
   * at the handshake and is never persisted, so an offline peer, or one
   * met before a restart, gives nothing rather than a remembered version
   * that may no longer be true. Only a version that reads as 5.x, written
   * as its number alone (the old build's suffix dropped). Always empty in
   * a build without the bridge.
   * @param user_id The peer.
   */
  [[nodiscard]] QString legacyPeerVersion( VNumber user_id ) const;

  /**
   * @brief Whether a peer on the bridge is a pre-native BeeBEEP 6 (today the 5.99.0 beta), met as a 5.x because it cannot link natively with this version.
   *
   * Read from legacyPeerVersion(), so only while it is connected; always
   * false in a build without the bridge.
   * @param user_id The peer.
   */
  [[nodiscard]] bool isLegacyPeerPreNative( VNumber user_id ) const;

  /**
   * @brief Whether a peer on the bridge runs a 5.x BeeBEEP no longer supports: before 5.8.6, 5.8.4 or 5.8.5.
   *
   * Read from its HELLO's protocol (below the delivery receipt's, 93),
   * which every old HELLO carries, rather than from its version, a free
   * text; like legacyPeerVersion(), only while it is connected, and
   * always false in a build without the bridge.
   * @param user_id The peer.
   */
  [[nodiscard]] bool isLegacyPeerTooOld( VNumber user_id ) const;

  /**
   * @brief Returns the one message currently pinned in chat_id, or a null QUuid if nothing is pinned there.
   *
   * A plain lookup in the resident `m_pinnedMessageByChatId` cache,
   * seeded once from `PinnedMessageStore` in `initializeLocalUser()`.
   * Deliberately not re-reading `mp_settings` on every call the way the
   * simpler `isProfileShareContactsOnly()`-style settings do: this is
   * read on every row of `ChatMessageListModel::data()` to decide
   * `IsPinnedRole`, a genuinely hot path a JSON re-parse per call would
   * not be.
   * @param chat_id The chat to check.
   */
  [[nodiscard]] QUuid pinnedMessageUuid( VNumber chat_id ) const;

  /**
   * @brief Pins message_uuid in chat_id, replacing whatever was pinned there before: exactly one pinned message per chat, always.
   *
   * Local-only for this pass (decision 1) -- nothing sent to peers, no new
   * `Message::Type`; persisted via `PinnedMessageStore::save()` if
   * `mp_settings` is available (a no-op-on-persistence, still-updates-the-
   * resident-cache fallback for a bare `Core` in a unit test, same shape
   * `setProfileShareContactsOnly()` already has -- except the resident
   * cache update itself is unconditional here, since `pinnedMessageUuid()`
   * must reflect it immediately either way).
   * @param chat_id The chat to pin a message in.
   * @param message_uuid The message to pin.
   */
  void pinMessage( VNumber chat_id, const QUuid& message_uuid );

  /**
   * @brief Unpins whatever is currently pinned in chat_id, if anything -- a silent no-op if nothing was pinned there.
   * @param chat_id The chat to clear the pin from.
   */
  void unpinMessage( VNumber chat_id );

  /**
   * @brief Whether chat_id is muted: its messages and reactions raise no OS notification.
   *
   * **Only the interruption is held**, WhatsApp's rule: a muted chat still
   * counts unread (the chat list's badge and the tab's) and still moves up
   * the list. A lookup in the resident set seeded from MutedChatStore by
   * initializeLocalUser(), like pinnedMessageUuid().
   * @param chat_id This installation's chat id: a peer's user id, a group's id, or ID_DEFAULT_CHAT.
   */
  [[nodiscard]] bool isChatMuted( VNumber chat_id ) const;

  /**
   * @brief Mutes or unmutes chat_id, persisted through MutedChatStore if mp_settings is available.
   *
   * Local only, never sent to anyone. Emits chatMutedChanged() when the
   * state actually changes.
   * @param chat_id The chat, as isChatMuted() takes it.
   * @param muted True to mute it.
   */
  void setChatMuted( VNumber chat_id, bool muted );

  /** @brief Every muted chat's id, ascending -- the console's `status` reads it back. */
  [[nodiscard]] QList<VNumber> mutedChatIds() const;

  /**
   * @brief Whether chat_id is archived: it leaves the chat list for "Archive", its messages untouched.
   *
   * **Two ways in, one answer**: the local user archived it
   * (isChatArchivedByHand()), or it is the private chat of a peer the
   * inactive-user sweep hid. **Deliberately a rule for the second, never
   * a stored flag**: a peer who comes back brings the chat back by
   * itself, and a chat archived by hand stays archived when its hidden
   * peer returns -- nothing has to be set in hideUser() and
   * cleared again, nothing can drift. **An archived chat stays
   * archived** when a message arrives (WhatsApp's "Keep chats
   * archived"): it raises no OS notification unless it mentions the
   * local user, and its unread count leaves the Chats tab's badge for the
   * Archive row's. The Default chat is never archived.
   * @param chat_id This installation's chat id: a peer's user id or a group's id.
   */
  [[nodiscard]] bool isChatArchived( VNumber chat_id ) const;

  /** @brief Whether the local user archived chat_id -- what setChatArchived() sets, without the hidden-peer rule of isChatArchived(). */
  [[nodiscard]] bool isChatArchivedByHand( VNumber chat_id ) const;

  /**
   * @brief Archives or unarchives chat_id by hand, persisted through ArchivedChatStore if mp_settings is available.
   *
   * Local only, never sent to anyone. Emits chatArchivedChanged() when
   * the hand flag actually changes. Unarchiving the chat of a hidden peer
   * clears the hand flag only: the chat stays archived by the rule until
   * the peer comes back.
   * @param chat_id The chat, as isChatArchived() takes it.
   * @param archived True to archive it.
   * @return False for an id that cannot be archived (invalid, the local user, the Default chat); true otherwise, changed or not.
   */
  bool setChatArchived( VNumber chat_id, bool archived );

  /** @brief Every chat archived by hand, ascending -- the console's `status` reads it back; a hidden peer's chat is not in it. */
  [[nodiscard]] QList<VNumber> archivedChatIds() const;

  /**
   * @brief The composer's unsent text of chat_id and the message it replies to; an empty ChatDraft when there is none.
   *
   * Resident, seeded by loadSavedChatDrafts(): the conversation reads it
   * back when it opens, the chat list's "Draft:" preview on every
   * chatDraftChanged().
   * @param chat_id This installation's chat id: a peer's user id, a group's id, or ID_DEFAULT_CHAT.
   */
  [[nodiscard]] ChatDraft chatDraft( VNumber chat_id ) const;

  /**
   * @brief Records what the composer of chat_id holds now: kept in memory at once, written to the database a moment after the last change.
   *
   * **Debounced, not written per keystroke**: the row is asked for
   * (chatDraftPersistRequested()) one second after the last change of any
   * draft, or at once by flushChatDraft()/flushChatDrafts() -- the
   * composer left, the application quitting. A blank text clears the
   * draft, and its row goes at once (chatDraftRemovalRequested()): that is
   * also how a sent message takes its draft with it, since sending empties
   * the composer. Emits chatDraftChanged() when the draft actually changed.
   * @param chat_id The chat, as chatDraft() takes it.
   * @param text The composer's text, kept untrimmed.
   * @param reply_to The message the composer replies to; null for none.
   */
  void setChatDraft( VNumber chat_id, const QString& text, const QUuid& reply_to );

  /** @brief Asks at once for the row of chat_id's draft if a change of it is still waiting for the debounce -- the composer of that chat was left. */
  void flushChatDraft( VNumber chat_id );

  /** @brief Asks at once for the row of every draft whose change is still waiting for the debounce -- ServiceHost::stop() calls it before the database closes. */
  void flushChatDrafts();

  /**
   * @brief Our own stop: every peer still online was last seen now -- ServiceHost::stop() calls it before the links close.
   *
   * **Deliberately our stop time, not the peer's**: when this BeeBEEP quits, its
   * peers' drops are never seen, and their rows would keep whatever was last
   * written. Asked as saves (userSaveRequested()) on the one write lane, so they
   * commit together, ahead of the database's last flush.
   */
  void stampLastSeenAtStop();

  /**
   * @brief Whether this installation shows OS notifications at all -- `Notifications/Enabled`, true unless the user turned it off.
   *
   * The global switch above every chat's own mute; the unread badges and
   * the chat list's order do not depend on it. A resident value loaded by
   * initializeLocalUser(), like autoAcceptsE2EKeyChanges().
   */
  [[nodiscard]] bool notificationsEnabled() const noexcept;

  /**
   * @brief Turns OS notifications on or off, persisted to `Notifications/Enabled` if mp_settings is available.
   * @param enabled False to hold every notification.
   */
  void setNotificationsEnabled( bool enabled );

  /**
   * @brief Whether a notification also plays BeeBEEP's own beep -- `Notifications/Sound`, true unless the user turned it off.
   *
   * Below notificationsEnabled(): no notification, no beep. A resident
   * value loaded by initializeLocalUser(), like notificationsEnabled().
   */
  [[nodiscard]] bool notificationSoundEnabled() const noexcept;

  /**
   * @brief Turns the beep on or off, persisted to `Notifications/Sound` if mp_settings is available.
   * @param enabled False to keep every notification silent.
   */
  void setNotificationSoundEnabled( bool enabled );

  /**
   * @brief Which sound a new message plays -- `Notifications/BeepSound`: one of BeepSoundNames, the rc's default or
   *        "beebeep" while the person has not chosen.
   *
   * Below notificationSoundEnabled(): off, no sound whatever this says. "own"
   * always has its copy (ownBeepFilePath()): a setting of "own" whose copy is
   * gone is rewritten at load (a restored backup carries the setting, never
   * the file). "system" is the person's choice even where the system cannot
   * sound now: the UI plays BeeBEEP's beep meanwhile.
   */
  [[nodiscard]] QString beepSound() const;

  /**
   * @brief Sets the sound of a new message to value, persisted; any value but "own" deletes the own copy.
   * @param value One of BeepSoundNames; "own" only while its copy is there (setOwnBeepFile() makes it).
   * @return False, with nothing changed, for an unknown value or "own" with no copy.
   */
  bool setBeepSound( const QString& value );

  /**
   * @brief Copies the WAV at source_path into the data folder as the own beep, replacing the last one, and chooses "own".
   * @param source_path The person's file; BeepFileCheck decides whether it can be a beep.
   * @param reason Set to why not, in English for the log; may be null.
   * @return False, with nothing changed, when the file is refused or cannot be copied.
   */
  bool setOwnBeepFile( const QString& source_path, QString* reason = nullptr );

  /** @brief Where the own beep's copy lives: `<data folder>/sounds/own-beep.wav`, there or not. */
  [[nodiscard]] QString ownBeepFilePath() const;

  /** @brief The rc's `[Notifications] BeepSound` (RcPolicy::beepSoundDefault()): the sound while the person has not chosen; nullopt "beebeep". Set before initializeLocalUser(). */
  void setBeepSoundDefault( const std::optional<QString>& value );

  /**
   * @brief Whether a notification also flashes the window -- `Notifications/FlashWindow`; while the person has not chosen, the rc's default, or true.
   *
   * The taskbar button, the Dock icon or the window manager's urgency hint,
   * until the window is activated: what tells someone back at the desk that
   * something arrived. Below notificationsEnabled(), like the beep; only a
   * desktop acts on it. A resident value loaded by initializeLocalUser().
   */
  [[nodiscard]] bool windowAlertEnabled() const noexcept;

  /**
   * @brief Turns the window's flash on or off, persisted to `Notifications/FlashWindow` if mp_settings is available.
   * @param enabled False to never flash the window.
   */
  void setWindowAlertEnabled( bool enabled );

  /** @brief The rc's `[Notifications] FlashWindow` (RcPolicy::flashWindowDefault()): the flash while the person has not chosen; nullopt on. Set before initializeLocalUser(). */
  void setWindowAlertDefault( const std::optional<bool>& enabled ) noexcept;

  /**
   * @brief Whether a new message also shows the window, without the keyboard's focus -- `Notifications/ShowWindow`; while the person has not chosen, the rc's default, or false.
   *
   * For who wants BeeBEEP itself in sight rather than its notification.
   * Below notificationsEnabled(), like the flash; only a computer acts on
   * it. A resident value loaded by initializeLocalUser().
   */
  [[nodiscard]] bool windowShownOnMessage() const noexcept;

  /**
   * @brief Turns it on or off, persisted to `Notifications/ShowWindow` if mp_settings is available.
   * @param shown True to have a new message show the window.
   */
  void setWindowShownOnMessage( bool shown );

  /** @brief The rc's `[Notifications] ShowWindow` (RcPolicy::showWindowDefault()): the value while the person has not chosen; nullopt off. Set before initializeLocalUser(). */
  void setWindowShownOnMessageDefault( const std::optional<bool>& shown ) noexcept;

  /**
   * @brief Whether a small bar by the taskbar's clock says how many new messages wait -- `Notifications/NewMessagesBar`; while the person has not chosen, the rc's default, or false.
   *
   * Below notificationsEnabled(), and below windowShownOnMessage(), which
   * brings the window itself; only a computer acts on it. A resident value
   * loaded by initializeLocalUser().
   */
  [[nodiscard]] bool newMessagesBarEnabled() const noexcept;

  /**
   * @brief Turns it on or off, persisted to `Notifications/NewMessagesBar` if mp_settings is available.
   * @param enabled True to have the bar.
   */
  void setNewMessagesBarEnabled( bool enabled );

  /** @brief The rc's `[Notifications] NewMessagesBar` (RcPolicy::newMessagesBarDefault()): the value while the person has not chosen; nullopt off. Set before initializeLocalUser(). */
  void setNewMessagesBarDefault( const std::optional<bool>& enabled ) noexcept;

  /**
   * @brief Notifies chat_id's own current members of what the local user is now doing there -- typing, recording a voice note, or nothing any more.
   *
   * Ephemeral and fire-and-forget, unlike sendChatMessage(): enqueued via
   * the outbox same as any other outgoing Message, but with no
   * m_pendingDeliveryAcks entry, nothing persisted, no
   * chatMessageAdded() -- a lost typing notice is fine, the receiving
   * side's own expiry (onTickEvent()) already has to tolerate that
   * regardless. **Never sent for the Default chat** (`chat_id ==
   * ID_DEFAULT_CHAT`): that chat's own membership is every
   * currently-discovered LAN peer, unbounded, and broadcasting typing
   * activity there would mean a burst toward a potentially large audience
   * every time anyone types anything -- rejected the same way `chat_id ==
   * ID_LOCAL_USER` already is.
   * @param chat_id Target chat: a CustomGroup id or a peer's userId -- never `ID_DEFAULT_CHAT`/`ID_LOCAL_USER`.
   * @param activity Typing or RecordingVoice to announce it started (or is still ongoing -- callers are expected to repeat it periodically while it continues); Idle to announce it stopped.
   */
  void sendTypingIndicator( VNumber chat_id, ChatActivity activity );

  /**
   * @brief Returns whoever is currently known to be typing in chat_id, and their own most-recent display name.
   *
   * One balloon, not a per-typer list: if more than one person is
   * currently typing in the same chat, this reports whichever one
   * *started* most recently. A plain lookup in the resident
   * `m_typingTicksSinceLastSignal` cache, kept live by
   * `onTypingIndicatorReceived()`/`onTickEvent()`'s own expiry
   * sweep/`onPeerDisconnected()`'s own cleanup -- never a database or
   * network round trip.
   * @param chat_id The chat to check.
   * @return The most-recently-started current typer's own VNumber, or ID_INVALID if nobody is currently typing there.
   */
  [[nodiscard]] VNumber currentlyTypingInChat( VNumber chat_id ) const;

  /**
   * @brief Returns everyone currently known to be typing in chat_id, oldest-start-first.
   *
   * The full-roster counterpart to currentlyTypingInChat() -- backs
   * ConversationScreen.qml's own header banner, which names everyone
   * currently typing rather than just the most recent one (superseding
   * the typing indicator's original "one balloon" framing, revised once a
   * per-person *colored* balloon turned out to need an honest multi-typer
   * answer anyway). Same resident `m_typingOrderByChatId` cache
   * currentlyTypingInChat() reads, no database/network round trip.
   * @param chat_id The chat to check.
   * @return Every sender_id currently typing there, oldest-start-first; empty if nobody is. "Typing" in the broad sense: any activity other than Idle, recording a voice note included -- see chatActivityOf().
   */
  [[nodiscard]] QList<VNumber> currentlyTypingUsersInChat( VNumber chat_id ) const;

  /**
   * @brief What sender_id is currently known to be doing in chat_id.
   * @param chat_id The chat to check.
   * @param sender_id The member to check.
   * @return Typing or RecordingVoice while their last notice is live; Idle if they sent none, stopped, expired or disconnected.
   */
  [[nodiscard]] ChatActivity chatActivityOf( VNumber chat_id, VNumber sender_id ) const;

  /**
   * @brief Replaces how a download measures the free space where it is written, for a test of a full disk.
   *
   * Unset, DiskSpace::hasEnoughFreeSpace().
   */
  void setFreeSpaceCheckForTest( const std::function<bool( const QString& folder_path, qint64 minimum_free_bytes )>& check );

  /**
   * @brief Where received files go -- the user's choice (`FileTransfer/DestinationFolder`) or the platform's Downloads folder.
   *
   * The public face of fileTransferDestinationFolderPath(), for the
   * desktop preferences' "Download folder" row and the 5.x import.
   */
  [[nodiscard]] QString downloadFolder() const;

  /** @brief Whether no folder was chosen: downloadFolder() is the platform's own. */
  [[nodiscard]] bool isDownloadFolderDefault() const;

  /**
   * @brief Saves the folder received files go to, or -- with an empty path -- goes back to the platform's Downloads folder; announced through downloadFolderChanged().
   *
   * **Never a folder the system runs at sign-in** (SignInFolders): a
   * contact's file is downloaded with no question, and there it would run
   * at the next sign-in. Refused here, for Settings, the console and the
   * 5.x import alike; a value saved anyway is judged again when read.
   * @param folder_path An absolute folder path, or empty for the platform default.
   * @return True if the choice changed; false without mp_settings, or for a folder SignInFolders::contains().
   */
  bool setDownloadFolder( const QString& folder_path );

  /**
   * @brief Offers a local file as a chat attachment to chat_id.
   *
   * Unlike sendChatMessage(), cannot enqueue synchronously: the
   * attachment's contentHash (the resume/dedup identity) needs the whole
   * file read first, too slow for Core's own thread. Validates
   * chat_id/local_path synchronously, mints and returns the message id
   * immediately, and kicks off `FileTransferPreparer::prepare()`
   * off-thread -- chatMessageAdded()/fileTransferRecordChanged() only
   * follow once that finishes (see finishSendingFile()). Rejects
   * `ID_DEFAULT_CHAT` (no durable membership to hold an offer against)
   * and `ID_LOCAL_USER`, and filters recipients by their last-synced
   * `acceptsFileTransfers()` as a courtesy (the authoritative check is
   * reactive, on actual receipt). Returns a null QUuid if rejected or if
   * filtering leaves no recipient.
   * @param chat_id Target chat: a CustomGroup id or a peer's userId. Never ID_DEFAULT_CHAT or ID_LOCAL_USER.
   * @param local_path Path to the local file to send; rejected synchronously if it doesn't exist or isn't a readable regular file.
   * @param reduced_for_bluetooth The file is a photo the interface reduced as attachmentQualityFor() said: the offer tells the peer, and both bubbles say so.
   * @param forwarded_from Set when the offer is a forward: whose it was, and what the original called it.
   * @param action_id What the person did as one action (a forward, an album): one same-file question for all of it. Null: this send alone.
   * @return The new attachment's message id immediately (the same id the eventual chatMessageAdded() carries), or a null QUuid if chat_id/local_path was rejected -- nothing is queued and no signal follows in that case.
   */
  QUuid sendFile( VNumber chat_id, const QString& local_path, bool reduced_for_bluetooth = false, const std::optional<ForwardedAttachmentOrigin>& forwarded_from = std::nullopt,
                  const QUuid& action_id = QUuid() );

  /**
   * @brief The person's answer to fileTransferSameFileAsked(): cancels the earlier sends, or this one.
   * @param action_id The question's action.
   * @param chat_id The question's chat.
   * @param cancel_previous True: the files held go and the earlier sends are cancelled. False: only the files held are dropped.
   */
  void answerSameFileQuestion( const QUuid& action_id, VNumber chat_id, bool cancel_previous );

  /**
   * @brief Finds where a file about to be forwarded is: answered by attachmentForwardSourceAnswered(), the person told here when it is not there.
   * @param chat_id The chat the forward is for, handed back with the answer.
   * @param source_message_uuid The message whose file is forwarded. Never a voice note: forwardVaultAttachment(); a file BeeBEEP made and sent from here answers AttachmentForwardSource::Outcome::InVault.
   */
  void findAttachmentForwardSource( VNumber chat_id, const QUuid& source_message_uuid );

  /**
   * @brief Forwards a file BeeBEEP made to chat_id, from the vault: a voice note, or a text, code or screenshot sent from here (findAttachmentForwardSource()'s InVault).
   *
   * **Deliberately here and not through the interface**: the vault's bytes never leave Core. The new
   * message is a new offer of the same content, of the same kind, put in the vault as any file BeeBEEP makes and
   * served from there. The kind is the message's (a voice note) or its Send rows'; none of them: not forwarded.
   * @param chat_id Target chat.
   * @param source_message_uuid The message forwarded.
   * @param forwarded_from_sender_id The original's sender.
   * @param forwarded_from_sender_name Their name at forward time.
   * @param is_voice_message A voice note: the chat's recipients are those who take voice messages, else files.
   * @param action_id See sendFile().
   * @return The new message's id at once, or a null QUuid if the chat takes none; later chatMessageAdded() or fileTransferError() carries it.
   */
  QUuid forwardVaultAttachment( VNumber chat_id, const QUuid& source_message_uuid, VNumber forwarded_from_sender_id, const QString& forwarded_from_sender_name,
                                bool is_voice_message = true, const QUuid& action_id = QUuid() );

  /**
   * @brief What a picture about to be offered to chat_id leaves as -- reduced, converted or as it is: SmartAttachmentQuality's verdict on Core's facts.
   *
   * The facts are the chat (one peer's, or a group), that peer's primary
   * link (isOverBluetooth()), whether its preferences say
   * LinkCapability::ReducedPhotos, the picture types each recipient's
   * preferences say it reads (the peer, or every other member of the
   * group; unknown when it never said), the file's size and type (QFileInfo
   * and QMimeDatabase: **never decoded here**) and the numbers in force
   * (meshConfig()). The interface reduces or converts when told, then calls
   * sendFile(), with reduced_for_bluetooth for a reduction.
   * @param chat_id The chat the file is for.
   * @param local_path The file the person chose.
   * @param readable_mime_types The types the interface's image readers take: Core links no image decoder, so it cannot know.
   * @param animated The picture has more than one frame, as the interface's reader counts them.
   * @param converts_unreadable The person's switch: a picture a recipient cannot read is converted.
   */
  [[nodiscard]] SmartAttachmentQuality::Verdict attachmentQualityFor( VNumber chat_id, const QString& local_path, const QStringList& readable_mime_types, bool animated,
                                                                      bool converts_unreadable = false ) const;

  /**
   * @brief The bit rate a voice note for chat_id is recorded at, asked once when the recording starts (SmartVoiceNoteRate).
   *
   * Core states the facts: whether any recipient -- the peer, or any other
   * member of the group -- has Bluetooth as its only link now
   * (isOverBluetooth()), and the Bluetooth rate in force (meshConfig()).
   * @param chat_id The chat the note is for.
   * @param configured_bitrate_bps The person's rate, `VoiceMessage/BitrateBps`.
   */
  [[nodiscard]] int voiceNoteBitrateFor( VNumber chat_id, int configured_bitrate_bps ) const;

  /**
   * @brief Offers a recorded voice note at local_path as a chat attachment to chat_id: read off this thread, then as sendCreatedFile() with VaultKind::Voice.
   *
   * **The file is read, never removed or served**: the note goes into the
   * vault and is served from there; the recording stays its owner's to
   * remove (the interface reads it itself and calls sendCreatedFile()).
   * Kept for the console and the tests, which name a file.
   * @param chat_id Target chat: a CustomGroup id or a peer's userId. Never ID_DEFAULT_CHAT or ID_LOCAL_USER.
   * @param local_path Path to the recorded audio file; rejected synchronously if it doesn't exist or isn't a readable regular file.
   * @param duration_ms The recording's own measured duration -- known upfront, unlike fileSize/contentHash, so no async round trip is needed to obtain it.
   * @param waveform The recording's own bar amplitudes, computed by the recorder (see ChatMessageAttachment::waveform's own doc comment); empty for none, truncated to ChatMessageAttachment::c_maxVoiceWaveformBars.
   * @return The new attachment's message id immediately, or a null QUuid if chat_id/local_path was rejected -- same contract as sendFile().
   */
  QUuid sendVoiceMessage( VNumber chat_id, const QString& local_path, qint64 duration_ms, const QByteArray& waveform = QByteArray() );

  /**
   * @brief Offers a file BeeBEEP made -- a voice note, a text or code sent as a file, a reduced or converted picture, a screenshot -- from its bytes, never from a file.
   *
   * Validation and recipients as sendFile() (a voice note gated on
   * acceptsVoiceMessages(), never on the administrator's file types);
   * then, off this thread, the SHA-256; then the vault takes the bytes
   * (createdFileVaultStoreRequested()) and only then is it offered, in
   * the chat's queue as any file. **Served from the vault**, restart,
   * retry and TTL alike: no plain file of it is ever written. A vault
   * that declines (a full disk) is told as fileTransferError(), as a
   * file that could not be read.
   * @param chat_id Target chat: a CustomGroup id or a peer's userId. Never ID_DEFAULT_CHAT or ID_LOCAL_USER.
   * @param file_name The name it is offered under.
   * @param bytes The whole file; empty is refused and told (fileTransferError(), "The voice message could not be sent." for a voice note: its name is ours, not the person's).
   * @param kind What BeeBEEP made it as.
   * @param duration_ms A voice note's length; ignored for the other kinds.
   * @param waveform A voice note's bars; ignored for the other kinds.
   * @param reduced_for_bluetooth The picture was reduced to fit Bluetooth (sendFile()).
   * @param forwarded_from Set when the offer is a forward (sendFile()).
   * @param action_id See sendFile().
   * @param original_path A reduced or converted picture's original, the person's file: what the bubble opens and a forward makes again (FileTransferRecord::sourcePath), never served.
   * @return The new attachment's message id immediately, or a null QUuid when refused -- same contract as sendFile().
   */
  QUuid sendCreatedFile( VNumber chat_id, const QString& file_name, const QByteArray& bytes, VaultKind kind, qint64 duration_ms = 0, const QByteArray& waveform = QByteArray(),
                         bool reduced_for_bluetooth = false, const std::optional<ForwardedAttachmentOrigin>& forwarded_from = std::nullopt, const QUuid& action_id = QUuid(),
                         const QString& original_path = QString() );

  /**
   * @brief Asks for the bytes of a file BeeBEEP made and sent in message_uuid, to show it in the app: answered by vaultAttachmentReady().
   *
   * **Keyed by the message, never by a content hash**: Core finds the
   * message's Send row, and only a row of a kind this build knows, other
   * than a voice note (played through requestVoiceMessagePlaybackBytes()),
   * is read; the vault is asked once per content however many reads,
   * sends and forwards wait for it, and the bytes are checked against the
   * hash before they are handed out. Requests for the same message while
   * one is in flight share it and its one answer.
   * @param message_uuid The attachment's message.
   */
  void requestVaultAttachment( const QUuid& message_uuid );

  /** @brief Tests only: how many contents' bytes Core holds for open sends (m_vaultBytes). */
  [[nodiscard]] int vaultBytesHeldForTest() const { return static_cast<int>( m_vaultBytes.size() ); }

  /** @brief Tests only: how many requests wait for their serve with the link count they came at (m_requestsNotedAtLinkLoss). */
  [[nodiscard]] int fileTransferRequestsNotedForTest() const { return static_cast<int>( m_requestsNotedAtLinkLoss.size() ); }

  /** @brief Tests only: how many sends wait for a lost link to count a request (m_sendsAskedSinceLostLink), and how many transfers hold a count (m_fruitlessTries). */
  [[nodiscard]] QPair<int, int> fileTransferTriesHeldForTest() const { return { static_cast<int>( m_sendsAskedSinceLostLink.size() ), static_cast<int>( m_fruitlessTries.size() ) }; }

  /**
   * @brief Asks beecache.db for a previously vaulted voice note's decrypted bytes, answered asynchronously via voiceMessagePlaybackBytesReady().
   *
   * The sole entry point `VoicePlaybackController` uses instead of opening
   * a `localPath` directly: once a voice attachment is Completed, its
   * `FileTransferRecord::localPath` is empty (see that field's own doc
   * comment) -- the only way back to the audio bytes is by content hash,
   * through this round trip. Fire-and-forget: correlated purely by
   * content_hash in the reply, since at most one playback request is ever
   * in flight in practice (VoicePlaybackController plays one note at a
   * time), though this method itself does not enforce that.
   * @param content_hash The voice attachment's own contentHash.
   */
  void requestVoiceMessagePlaybackBytes( const QByteArray& content_hash );

  /**
   * @brief Keeps a picture attachment's thumbnail in beecache.db, encrypted, under the attachment's content hash -- fire-and-forget.
   *
   * What keeps a chat's pictures in it for good: the bubble shows the
   * thumbnail, whatever became of the file (an original or a download
   * moved or deleted). **Core
   * never decodes a picture** (it links no QtGui, the relay is headless):
   * the interface makes the thumbnail and hands over opaque bytes. Stored
   * once per hash, never rewritten; removed with the last transfer row
   * that names the hash (a message deleted, the start's sweep).
   * @param content_hash The attachment's own contentHash.
   * @param thumbnail_bytes The encoded thumbnail; ignored when empty.
   */
  void storeAttachmentThumbnail( const QByteArray& content_hash, const QByteArray& thumbnail_bytes );

  /**
   * @brief Asks beecache.db for a picture attachment's stored thumbnail, answered asynchronously via attachmentThumbnailReady().
   *
   * Correlated by content_hash alone, as requestVoiceMessagePlaybackBytes()
   * is: the caller keeps its own set of hashes in flight.
   * @param content_hash The attachment's own contentHash.
   */
  void requestAttachmentThumbnail( const QByteArray& content_hash );

  /**
   * @brief Accepts a pending incoming file offer, previously surfaced via fileTransferOfferReceived().
   *
   * Pre-allocates the destination file (named by the attachment's
   * own already-known contentHash, under a dedicated "incoming"
   * cache folder), advances the Receive-side FileTransferRecord to
   * Requesting, and sends a FileTransferRequest (offset 0 --
   * resuming a previously-paused partial download by the same
   * content hash is activateResumedReceiveTransfer()'s job, not
   * this method's) to the offering peer. No bytes are exchanged
   * yet; onFileChunkMessageReceived() handles the FileChunk data
   * sent in response.
   * @param message_id The offer's own message id, as reported by fileTransferOfferReceived().
   * @return False if message_id names no currently-pending offer (already decided, never existed, or a dedup "already available" case that never needed a decision) or the destination file could not be created.
   */
  bool acceptFileTransfer( const QUuid& message_id );

  /**
   * @brief Declines a pending incoming file offer, previously surfaced via fileTransferOfferReceived().
   *
   * Advances the Receive-side FileTransferRecord to Rejected and notifies
   * the offering peer via a FileTransferControl{Reject} message, so its
   * own Send-side record reaches Rejected too (see
   * onFileTransferControlMessageReceived()).
   * @param message_id The offer's own message id, as reported by fileTransferOfferReceived().
   * @return False if message_id names no currently-pending offer.
   */
  bool rejectFileTransfer( const QUuid& message_id );

  /**
   * @brief Pauses a currently-active (Send or Receive) file transfer, notifying the peer.
   *
   * Tears down whichever resident ActiveSendTransfer/ActiveReceiveTransfer
   * exists for message_id (closing its file handle), records it in
   * m_pausedFileTransferKeys so resumeFileTransfer()/cancelFileTransfer()
   * can find it again later, advances local state to Paused, and sends
   * FileTransferControl{Pause} to the peer. The same teardown Core applies
   * to itself automatically on disconnect -- see
   * pauseFileTransfersForDisconnectedPeer() -- and to a peer-initiated
   * pause -- see onFileTransferControlMessageReceived().
   * @param message_id The transfer to pause.
   * @param peer_uuid Disambiguates *which* Send-side session when a group
   * send has more than one recipient sharing message_id -- irrelevant,
   * and safely omittable, on the Receive side, where at most one session
   * ever exists per message_id. Left null (the default), this method
   * resolves it automatically when exactly one Send-side session is
   * currently tracked for message_id (the common 1:1 case, unchanged from
   * before this parameter existed) -- see resolveSendTransferKey()'s own
   * doc comment for the exact rule.
   * @return False if message_id (+ peer_uuid, when the Send side is
   * genuinely ambiguous without it) names no currently-active transfer.
   */
  bool pauseFileTransfer( const QUuid& message_id, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief Resumes a previously-Paused (or restart-survived in-flight) file transfer.
   *
   * Looks message_id (+ peer_uuid, see pauseFileTransfer()'s own doc
   * comment on when it's needed) up in m_pausedFileTransferKeys (populated
   * by pauseFileTransfer(), the disconnect auto-pause, or
   * loadPersistedActiveFileTransfers() at startup) and kicks off an async
   * lookup of the full row, completed by
   * onFileTransferResumeLookupCompleted(). On the receiving side that
   * actually truncates the partial file to bytesCheckpoint and re-issues a
   * FileTransferRequest; on the sending side it only sends
   * FileTransferControl{Resume} and updates local state, since a fresh
   * request from the peer is what actually restarts the byte stream.
   * @param message_id The transfer to resume.
   * @param peer_uuid See pauseFileTransfer()'s own doc comment.
   * @return False if message_id (+ peer_uuid, when needed) names no currently-paused transfer.
   */
  bool resumeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief Asks the sender again for a received file or voice note whose download Failed -- the bubble's "Try again".
   *
   * The Receive row is looked up (fileTransferRetryLookupRequested(),
   * onFileTransferRetryLookupCompleted()) and resumed as a paused one is:
   * from its checkpoint while the partial is kept (a write that failed, a
   * move or a vaulting that failed -- a checkpoint at the file size is
   * verified and moved again, nothing downloaded), from 0 once a hash
   * mismatch deleted it. The request carries retry, so the sender serves a
   * row it already ended. **Posted through the outbox whatever the
   * sender's presence**: offline, it waits, and the row says Requesting
   * meanwhile (the bubble's "Waiting for"). Refused for a row the sender
   * said is no longer available (FileTransferControlPayload::Reason::NoLongerAvailable),
   * for a 5.x sender (the bridge forgets its offer once downloaded), and
   * while the transfer is active.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @return False if a transfer for message_id is already active here.
   */
  bool retryFileTransfer( const QUuid& message_id );

  /**
   * @brief Abandons a file transfer outright, deleting the partial file (Receive side) and ending its file_transfers row as Canceled.
   *
   * Works from whichever of the active maps, m_pausedFileTransferKeys,
   * the concurrency queue, or m_pendingIncomingFileOffers currently
   * tracks message_id (in that order); an undecided incoming offer is
   * simply rejected instead, the same net effect. Notifies the peer via
   * FileTransferControl{Cancel} so its own side cleans up too -- see
   * onFileTransferControlMessageReceived(). **An offer of ours the peer
   * has not decided on yet is held by no map**: it is only a database
   * row until a FileTransferRequest arrives. When nothing in memory
   * matches, the Send rows of message_id are looked up
   * (fileTransferSendOfferCancelRequested()) and every one still
   * unfinished -- only peer_uuid's, when given -- ends as a cancel ends
   * (onFileTransferSendOfferCancelLookupCompleted()); a message with no
   * such row is left as it is. The caller that must know beforehand
   * (the console) checks the row itself.
   * @param message_id The transfer to cancel.
   * @param peer_uuid See pauseFileTransfer()'s own doc comment; for an offer of ours, null means every recipient's.
   * @return True if a tracked transfer was cancelled, or the database was asked for an offer of ours; false only for a null message_id.
   */
  bool cancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief Requests a list of file_transfers rows, answered later via fileTransferListLoaded().
   *
   * Same shape as requestChatHistory() (no in-memory FileTransferRecord
   * repository, so this always means a genuine database round trip):
   * returns a correlation id immediately, the caller listens for
   * fileTransferListLoaded() carrying the same id, and no member state is
   * kept here to track the request.
   * @param message_id_filter When non-null, narrows to every row (any peer,
   * any direction, any state -- `Completed`/`Failed`/`Rejected`/`Canceled`
   * included) sharing that one announcing ChatMessage's own messageUuid()
   * -- more than one row in a group send, exactly one in a private chat.
   * Null (the default) instead returns every currently *active* row
   * (`Requesting`/`Transferring`/`Paused`, either direction) -- the same
   * set DatabaseInterface::loadActiveFileTransfers() itself already backs
   * for the restart-survival reload.
   * @return A correlation id, always non-null -- unlike requestChatHistory() there is no invalid-argument rejection to report synchronously.
   */
  QUuid requestFileTransfers( const QUuid& message_id_filter = QUuid() );

  /**
   * @brief Requests a page of persisted chat history for chat_id, answered later via chatHistoryLoaded().
   *
   * Core never keeps chat messages resident in memory (unlike User/Group
   * -- history can grow unbounded, see DatabaseInterface::loadChatMessages()'s
   * own paginated signature), so this always means a genuine round trip
   * to the database thread; the caller gets a correlation id back
   * immediately and must listen for chatHistoryLoaded() carrying the same
   * id. No new member state is kept here to track the request -- the
   * uuid threaded through the signal chain is the only correlation
   * needed, and an abandoned request (e.g. a caller that gave up waiting)
   * simply has nobody listening by the time its reply arrives.
   * chat_id == ID_LOCAL_USER is rejected the same way sendChatMessage()
   * rejects it, and for the same reason (see that method's own doc
   * comment) -- no request signal is emitted at all in that case.
   * @param chat_id Target chat: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   * @param oldest_message_id The boundary message id for backward pagination; ID_INVALID loads the most recent page. See DatabaseInterface::loadChatMessages().
   * @param limit The maximum number of messages to retrieve.
   * @param request_id The correlation id to answer with, minted by a caller that must know it before the request runs (CoreClient); null mints a fresh one here.
   * @return The correlation id, never repeated across calls; a null QUuid if chat_id was rejected (takesChatHistoryRequest()).
   */
  QUuid requestChatHistory( VNumber chat_id, VNumber oldest_message_id = ID_INVALID, int limit = 50, const QUuid& request_id = QUuid() );

  /** @brief Whether requestChatHistory() takes chat_id: every chat but ID_LOCAL_USER, what sendChatMessage() refuses too. */
  [[nodiscard]] static constexpr bool takesChatHistoryRequest( VNumber chat_id ) noexcept { return chat_id != ID_LOCAL_USER; }

  /**
   * @brief Requests the page of history that reaches one message, answered later via chatHistoryLoaded() like any page.
   *
   * What a search does to show a match not loaded yet: the database
   * thread counts the rows from just older than oldest_message_id down to
   * message_uuid (nothing decrypted) and loads that many, plus a few rows
   * of context so the match is not the topmost row -- one round trip,
   * whatever the distance. A message no longer there (deleted meanwhile)
   * answers an empty page. chat_id == ID_LOCAL_USER is rejected as in
   * requestChatHistory().
   * @param chat_id Target chat: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   * @param oldest_message_id The oldest message the caller holds (the page starts just older than it); ID_INVALID for the newest.
   * @param message_uuid The message the page must reach.
   * @param request_id As requestChatHistory()'s.
   * @return The correlation id; a null QUuid if chat_id was rejected or message_uuid is null (takesChatHistoryUntilRequest()).
   */
  QUuid requestChatHistoryUntil( VNumber chat_id, VNumber oldest_message_id, const QUuid& message_uuid, const QUuid& request_id = QUuid() );

  /** @brief Whether requestChatHistoryUntil() takes chat_id and message_uuid: a chat requestChatHistory() takes, and a message named. */
  [[nodiscard]] static bool takesChatHistoryUntilRequest( VNumber chat_id, const QUuid& message_uuid ) noexcept;

  /**
   * @brief The users whose name a search inside chat_id finds: their messages match whatever their text.
   *
   * Empty for a private chat (one name, the peer's, known to the person
   * already); for a group and BEEP, every user known here -- the local one
   * included, and a former member, whose old messages are still there --
   * whose profile().displayName(), the name a bubble shows, the search
   * matches.
   * @param chat_id The chat searched.
   * @param search What is looked for; a search that is not valid answers an empty set.
   */
  [[nodiscard]] VNumberSet chatSearchSenderIds( VNumber chat_id, const ChatTextSearch& search ) const;

  /**
   * @brief Starts a search of chat_id's stored history older than before_message_id, answered by chatSearchFound() and chatSearchFinished().
   *
   * The senders are computed here (chatSearchSenderIds()), where the
   * users live; the history is read off the main thread and the database
   * thread alike, in batches. **One search at a time**: a new request
   * cancels the one running, whose later answers never arrive.
   * @param chat_id The chat: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   * @param search What is looked for.
   * @param before_message_id The oldest row the caller already searched itself; ID_INVALID to read from the newest.
   * @param request_id As requestChatHistory()'s.
   * @return The correlation id; a null QUuid for a search that is not valid or chat_id == ID_LOCAL_USER (nothing emitted, takesChatSearchRequest()).
   */
  QUuid requestChatSearch( VNumber chat_id, const ChatTextSearch& search, VNumber before_message_id, const QUuid& request_id = QUuid() );

  /** @brief Whether requestChatSearch() takes chat_id and search: a chat with a stored history, and a valid search. */
  [[nodiscard]] static bool takesChatSearchRequest( VNumber chat_id, const ChatTextSearch& search );

  /**
   * @brief Cancels a search requestChatSearch() started: none of its answers arrives after this call, chatSearchFinished() included.
   * @param request_id What requestChatSearch() returned; a null or unknown id is ignored.
   */
  void cancelChatSearch( const QUuid& request_id );

  /**
   * @brief Marks every received-and-not-yet-Read message in chat_id as Read, answered asynchronously via onChatMessagesMarkedRead().
   *
   * Granularity is the whole chat, not a single message -- matching how a
   * UI actually opens a chat, not a message. Like sendChatMessage()/
   * requestChatHistory(), chat_id == ID_LOCAL_USER is rejected up front (no
   * signal emitted); unlike those two, there is no synchronous return value
   * at all here -- the real effect (which messages actually flipped to
   * Read, the resulting unreadCountChanged(), and the batch ReadAck(s) sent
   * to whichever sender(s) are involved) all happen once the database
   * thread replies. Core never keeps chat messages resident (see
   * requestChatHistory()'s own comment), so this always means a genuine
   * round trip.
   * @param chat_id Target chat: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   */
  void markChatRead( VNumber chat_id );

  /**
   * @brief Marks a single received message Read, answered asynchronously via onMessageMarkedRead().
   *
   * The per-message counterpart to markChatRead() -- QML's own contract:
   * one call per message bubble actually becoming visible while scrolling,
   * no batching on that side at all. Like markChatRead(), chat_id ==
   * ID_LOCAL_USER is rejected up front (no signal emitted); a null
   * message_uuid is rejected the same way -- never a real bubble's own
   * uuid. Core never keeps chat messages resident (see
   * requestChatHistory()'s own comment), so this always means a genuine
   * database round trip via messageReadMarkRequested() ->
   * onMessageMarkedRead(), same shape as markChatRead()'s own
   * chatReadMarkRequested() -> onChatMessagesMarkedRead(); the difference
   * is entirely in what onMessageMarkedRead() does with the answer -- no
   * immediate wire traffic, just the local Read flip plus an accumulator
   * entry, see that slot's own doc comment.
   * @param chat_id Target chat: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   * @param message_uuid The specific message now visible/Read.
   */
  void markMessageRead( VNumber chat_id, const QUuid& message_uuid );

  /**
   * @brief Returns the resident per-chat unread-message count cache.
   *
   * Seeded once at startup by loadUnreadCounts(), maintained incrementally
   * from then on -- see that method's own comment. Only chats with a
   * nonzero count are ever present as keys (onChatMessagesMarkedRead()
   * removes the entry entirely rather than storing a 0).
   */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadCounts() const noexcept;

  /**
   * @brief Returns the resident per-chat count of unread messages that mention the local user (ChatMessage::mentionsMe()).
   *
   * Kept beside unreadCounts(), by the same hands: a message counted in
   * both when it arrives, taken from both when it is read. Only chats with
   * a nonzero count are present.
   */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadMentionCounts() const noexcept;

  /**
   * @brief unreadCounts() as the database gave them at the load, before the network started; never changed after.
   *
   * What a start's first notifications are measured from: a chat with
   * more unread now got messages in this run, possibly before any
   * interface listened; what was unread before it is never news again.
   */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadCountsAtLoad() const noexcept;
  /** @brief unreadMentionCounts() at the same load. */
  [[nodiscard]] inline const QHash<VNumber, int>& unreadMentionCountsAtLoad() const noexcept;

  /**
   * @brief Returns the resident set of chats that have at least one persisted ChatMessage.
   *
   * Seeded once at startup by loadChatIdsWithMessages(); a chat gains an
   * entry the first time it is ever saved (see onChatMessageSaved()), and
   * is never removed from here again (a chat's message history does not
   * currently get deleted as a whole).
   */
  [[nodiscard]] inline const QSet<VNumber>& chatIdsWithMessages() const noexcept;

  /**
   * @brief Returns the resident per-chat "most recent message" cache.
   *
   * Seeded once at startup by loadLastMessages(); maintained incrementally
   * from then on -- see that method's own comment. A chat with no message
   * at all is simply absent as a key.
   */
  [[nodiscard]] inline const QHash<VNumber, ChatMessage>& lastMessages() const noexcept;

  // The whole of what the per-chat getters read, for the interface's published state (CoreStateChats).
  /** @brief Every non-blank draft by chat, as chatDraft() reads it. */
  [[nodiscard]] inline const QHash<VNumber, ChatDraft>& chatDrafts() const noexcept;
  /** @brief Every pinned message's uuid by chat, as pinnedMessageUuid() reads it. */
  [[nodiscard]] inline const QHash<VNumber, QUuid>& pinnedMessageUuids() const noexcept;
  /** @brief Per chat with messages waiting, their count and the recipients owed, as waitingMessagesChanged() last announced them. */
  [[nodiscard]] inline const QHash<VNumber, std::pair<int, QList<VNumber>>>& waitingMessagesByChat() const noexcept;
  /** @brief Per chat, its senders' activity, as chatActivityOf() reads it. */
  [[nodiscard]] inline const QHash<VNumber, QHash<VNumber, ChatActivity>>& chatActivities() const noexcept;
  /** @brief Per chat, who is typing, oldest start first, as currentlyTypingUsersInChat() reads it. */
  [[nodiscard]] inline const QHash<VNumber, QList<VNumber>>& typingUsersByChat() const noexcept;
  /** @brief Per chat, this run's system lines, as systemLines() reads them. */
  [[nodiscard]] inline const QHash<VNumber, QList<ChatMessage>>& systemLinesByChat() const noexcept;
  /** @brief The accepted invitations waiting for their group, by group uuid, as groupAcceptance() reads them. */
  [[nodiscard]] inline const QHash<QUuid, GroupAcceptance>& groupAcceptancesByUuid() const noexcept;
  /** @brief The own messages whose copy left before this run started, with the recipients not yet acknowledged: what SmartMessageChange::mayHaveArrived() reads. */
  [[nodiscard]] inline const QHash<QUuid, VNumberSet>& copiesLeftBeforeStart() const noexcept;
  /** @brief The muted chats, as isChatMuted() reads them; mutedChatIds() is the same, sorted. */
  [[nodiscard]] inline const QSet<VNumber>& mutedChatIdSet() const noexcept;
  /** @brief The chats archived by hand, as isChatArchivedByHand() reads them; archivedChatIds() is the same, sorted. */
  [[nodiscard]] inline const QSet<VNumber>& archivedChatIdSet() const noexcept;

  /**
   * @brief Hides, or erases when nothing refers to them, every remote User offline and not seen for the configured number of active days.
   *
   * **Hidden when they left traces, erased only without** (hasTraces()):
   * a peer that appears in the history, is in a group or is a Contact
   * is hidden (User::isHidden()) -- kept in UserManager and in the
   * database, so every message keeps its name, colour and avatar -- and
   * its copies still waiting are Failed at once (failWaitingCopiesTo());
   * anyone else, a stranger seen once, is erased, or the table would grow
   * for ever. A hidden peer that comes back is shown again under the same
   * id. **Never takes a blocked person**: hidden, they would leave the
   * Blocked list, and never linking again nothing would bring them back to
   * be unblocked. **Never takes anyone out of a group**: only a group's own rule
   * removes a member for inactivity. A local, non-authoritative pass:
   * the threshold is this installation's own opinion
   * ("Cleanup/InactiveUserDays", default 30 active days), never synced;
   * 0 or less disables the sweep. Called from onTickEvent() about once an
   * hour, and safe to call at any time (the debug console command, a
   * test).
   */
  void removeInactiveUsers();

  /**
   * @brief Takes user_id off the lists by hand, today: the inactive-user sweep's own act on one person, whatever their days.
   *
   * First the relationship goes to Discovered, decided by hand
   * (setUserRelationship()): no administrator's rule makes them a Contact
   * again by itself, and a presence status shared with a contact stops at
   * once. Then the sweep's step (takeOffTheLists()): hidden while anything
   * names them -- a message, a group, being a Contact no longer counts --,
   * erased otherwise. **Deliberately nothing remembered and nothing
   * sent**: they come back by themselves, as Discovered, the next time
   * their identity links (onIdentityResolutionRequested() clears the
   * hiding), and the other person is not told. To keep someone out for
   * good there is blockUser(), its own act.
   * @return Hidden or Erased; otherwise why nothing changed: the local user,
   * the default chat, an unknown user, one hidden already, online now (linked, or
   * reached through a relay: reportedRelayHopFor()), or blocked.
   */
  RemovalFromList removeFromList( VNumber user_id );

  /**
   * @brief Erases the rows made from an identity card whose people were never met, are named by nothing and have no route, after GossipConfig::placeholderSweepActiveDays of this installation's active days.
   *
   * **Silent, and apart from removeInactiveUsers()**: those people were
   * never a contact of anybody here, so the notice that contacts were
   * removed would mislead. The list follows userRemoved().
   */
  void sweepUnmetCardRows();

  /** @brief How many people this node knows only from gossip and holds no row for (GossipConfig::hintsMax at most). */
  [[nodiscard]] int gossipHintCount() const;

  /**
   * @brief Emits fileTransferOfferSweepRequested() with today's active day and the TTL.
   *
   * Called from onTickEvent(), throttled to the same roughly-hourly
   * cadence as removeInactiveUsers() just above (see that method's own
   * doc comment and m_ticksSinceLastFileTransferOfferSweep) -- and, like
   * it, safe to call directly at any other time too (e.g. a future
   * console command, or a test). `FileTransfer/OfferTtlDays`
   * (`Settings::fileTransferOfferTtlDays`, default 7) -- a value of 0 or
   * less disables the sweep entirely, the same opt-out convention
   * removeInactiveUsers()'s own `inactiveUserDays()` already
   * established.
   *
   * **The TTL counts this installation's own active days, not
   * calendar days** (ActiveDayCalendar): an offer must not expire
   * over days its sender was switched off, or because the system
   * clock jumped -- exactly the argument removeInactiveUsers()
   * already makes for a contact.
   */
  void sweepExpiredFileTransferOffers();

  /**
   * @brief Takes the time from the user and tells everybody the clock question is settled.
   *
   * The `Core` half of the wrong-clock correction: the banner's page
   * (and the console's `set_clock_time`) hands over what the person says
   * it is. Refused
   * below this build's own commit date, the one certain floor. Accepted,
   * the corrected instant becomes what now() counts up from and is
   * written down as the next start's own floor; the system clock itself
   * is never touched -- that belongs to the operating system.
   * @param stated_now What the user says the time is.
   * @return False if it was refused, in which case nothing changed and no signal fires.
   */
  bool acceptUserClockTime( const QDateTime& stated_now );

  /**
   * @brief The person says the system clock is right: what BeeBEEP stored was stamped while it was ahead.
   *
   * The other answer to the ambiguous floor, beside acceptUserClockTime():
   * the system's own time is taken, and the floor dismissed is remembered
   * so that the messages stamped ahead do not ask the question again at
   * the next start. Refused while the system clock is below this build's
   * own commit date -- certainly wrong, nothing to confirm.
   * @return False if it was refused, in which case nothing changed and no signal fires.
   */
  bool confirmSystemClock();

  /**
   * @brief When a receipt reached this machine -- its own clock, never the peer's, and never before the message it confirms.
   *
   * **Deliberately no peer's clock**: showing the recipient's own time in
   * Message Info would let a peer whose clock says 2019 make a message sent
   * this morning "delivered in 2019". A receipt is sent the moment the thing
   * happens and never queued for long, so this machine's own arrival time
   * is the honest answer.
   *
   * Floored at the message's own timestamp so "delivered" is never before
   * "sent" -- the message may have been filed above a clock running
   * behind (SmartChatMessagePlacement).
   */
  [[nodiscard]] QDateTime receiptArrivalTime( const ChatMessage& chat_message ) const;

  /**
   * @brief Writes down the instant this installation is running at, for the next start's own stored floor.
   *
   * Called on the same hourly tick as noteActiveDay() and once more as the
   * session ends. What it writes is ClockGuard::nowUtc(), never the system
   * clock: under a clamp the clamped value is both the plausible one and
   * the one everything else written this session was stamped with.
   */
  void noteClockSeen();


  /**
   * @brief Marks or unmarks user_id as a favorite -- see User::isFavorite()'s own doc comment.
   *
   * **Only orders the user list**: a favorite gets no permission of its
   * own -- being a Contact is what grants profile, gallery, automatic
   * downloads and relaying.
   *
   * A no-op (returns false, nothing persisted or announced) if user_id is
   * unknown, the local user, or already in the requested state. Persisted
   * the same way any other User field change is -- via the emitted
   * userUpdated() signal, see ServiceHost::wireCoreAndDatabase().
   * @param user_id The remote user to favorite/unfavorite.
   * @param value True to favorite, false to unfavorite.
   * @return True if user_id existed and favorite status actually changed.
   */
  bool setUserFavorite( VNumber user_id, bool value );

  // Peer relationship.

  /**
   * @brief Sets what user_id is to the local user by hand: Discovered or Contact.
   *
   * **Always records `User::Manual`**, even when the relationship itself
   * does not change: confirming a Contact nobody remembered making, or one
   * the administrator's rule counts, makes it the user's own decision, and
   * a peer demoted by hand is never counted by that rule. Persisted through
   * userUpdated(), like setUserFavorite().
   * @return False (nothing changed or announced) for an unknown or local user, an out-of-range value, or when relationship and origin already match.
   */
  bool setUserRelationship( VNumber user_id, User::Relationship relationship );

  /**
   * @brief "Add and go on": makes each of user_uuids a contact by hand when it is not one and would count as one at once (wouldCountAsContact()).
   *
   * The one place a call, a screen share or a game to someone not a
   * contact yet adds them, just before the invitation, on Core's thread:
   * whoever would not count (a 5.x peer without a network password, a
   * link proving no key, a paused or blocked person) is left as is, and
   * the invitation then refuses them with the reason.
   * @return Who was added, in user_uuids' order.
   */
  QList<QUuid> addContactsToGoOn( const QList<QUuid>& user_uuids );

  /**
   * @brief Links new_id, an identity met now, to old_id, someone of the list the local user says is the same person: who they were moves to new_id.
   *
   * Each user's own view, **no wire**: the peer is not told. What the
   * local user decided about old_id passes to new_id -- a Contact stays a
   * Contact (decided by hand), a favourite a favourite -- and old_id's
   * private chat joins new_id's (mergeChatInto()). old_id is then hidden,
   * as the inactive sweep hides someone: its row stays, so its name stays
   * right in the groups and the quotes, and it comes back like anyone
   * hidden if it connects again -- **nothing remembers the link**. In
   * every group the local user manages, new_id is invited and old_id
   * removed; a group someone else manages is untouched.
   * @return False, changing nothing, unless both are remote users, distinct, neither blocked, and old_id is in the list (not hidden).
   */
  bool linkContact( VNumber new_id, VNumber old_id );

  /**
   * @brief The Contact BeeBEEP suggests new_id may be, under a new identity; ID_INVALID when none.
   *
   * Set when new_id, not a Contact, its identity card proven, bears the
   * name of a Contact of the list (online or not, neither hidden nor
   * blocked) the local user did not keep apart from it (keepBoth()): the
   * most recently seen of them. An old identity that comes back after a
   * link is such a new arrival too. **Once per pair per run**; gone when
   * either is linked, or with keepBoth(). Never on the wire.
   */
  [[nodiscard]] VNumber linkSuggestionFor( VNumber new_id ) const;

  /**
   * @brief "Keep both" to linkSuggestionFor( new_id ): two separate contacts, kept in new_id's row (User::keptApartFrom()), never suggested again.
   * @return False when new_id had no suggestion.
   */
  bool keepBoth( VNumber new_id );

  /**
   * @brief Moves from_id's private chat into to_id's, anyone not blocked: its messages join that chat, from_id stays with an empty one.
   *
   * The person's way to put a history where it belongs later, or after
   * keepBoth(): mergeChatInto() alone, nothing else changes.
   * @return False, changing nothing, unless both are remote users, distinct, and to_id is not blocked.
   */
  bool associateChat( VNumber from_id, VNumber to_id );

  /**
   * @brief Returns what user_id counts as right now for every permission: its stored relationship, unless the way it reaches us cannot back a Contact.
   *
   * A stored Contact counts as Contact only when it is not blocked and not
   * isContactSuspendedByKeyChange(), and:
   * - no live direct link of it is disputed (PeerLink::isDisputed: it
   *   proved another key);
   * - and every live link proves the pinned key, on any network, Bluetooth
   *   included; **or it is a 5.x peer connected directly while a network
   *   password is set** (its HELLO proved it); **or it is not directly
   *   reachable at all** -- whatever reaches us from it then comes through
   *   a relay, inside an E2E envelope only the owner of the pinned key can
   *   produce.
   *
   * **Deliberately no network decides it**: a place proves nobody. Anyone
   * else counts as Contact only by isContactByPolicy().
   */
  [[nodiscard]] User::Relationship effectiveRelationship( VNumber user_id ) const;

  /**
   * @brief Whether user_id would count as a contact once made one by hand: effectiveRelationship()'s judgement of a stored Contact.
   *
   * What "add and go on" asks before adding (a call, a screen share, a
   * game to someone not a contact yet): false for a 5.x peer without a
   * network password, a paused or blocked person, a link proving another
   * key -- adding them would change nothing the call could use.
   */
  [[nodiscard]] bool wouldCountAsContact( VNumber user_id ) const;

  /**
   * @brief True when user_id counts as a Contact only by the administrator's rule: linked under the network password, not one's own.
   *
   * The rc's `[Network] PasswordHoldersAreContacts` (setPasswordHoldersAreContactsByPolicy()),
   * a network password set, every live link of the peer proving its pinned
   * key and one of them over the network (it proved the password: the
   * wall). **Never stored**: a new password takes it away from whoever left.
   * Never for a Contact of one's own, a peer demoted by hand (`Manual`), a
   * blocked one or one paused by a key change.
   *
   * **Deliberately a Bluetooth link alone does not count**, unlike
   * isNetworkMate(), which counts it: this one is trust in a person, earned
   * over the office's network; that one is the network itself, which a
   * Hello sealed by the password joins.
   */
  [[nodiscard]] bool isContactByPolicy( VNumber user_id ) const;

  /** @brief Applies the rc's `[Network] PasswordHoldersAreContacts`, read once at start; off by default. See isContactByPolicy(). */
  void setPasswordHoldersAreContactsByPolicy( bool count_them );

  /**
   * @brief Whether a live direct link of user_id proves its pinned key right now -- the console's `proven`.
   *
   * False for a peer with no pin, one reached only through a relay or the
   * legacy bridge, or one whose every link proved another key.
   */
  [[nodiscard]] bool isIdentityProven( VNumber user_id ) const;

  /**
   * @brief Decides whether user_id may fetch this installation's own extended UserProfile fields.
   *
   * **isUserBlocked() is an absolute veto, checked first.** Otherwise true
   * while `Privacy/ShareProfileWith` is `Everyone`, and under `ContactsOnly`
   * (the default, also for a bare Core with no `mp_settings`) only while
   * effectiveRelationship() says Contact -- live, so a Contact seen on a
   * public network is refused there.
   * @param user_id The peer asking.
   */
  [[nodiscard]] bool canShareProfileWith( VNumber user_id ) const;

  /**
   * @brief Whether user_id counts as one of the local user's contacts for RelayMode::ContactsOnly: effectiveRelationship() is Contact, or a member of a custom group the local user is also in.
   *
   * A blocked user never counts. A favorite no longer counts by itself.
   * Placeholder users minted for an unknown uuid have neither property, so
   * an unknown origin or recipient is never a contact.
   *
   * **What follows a person asks this one, never isNetworkMate()**: the
   * AnnounceBinding's every id and next ones (they let a peer follow us
   * across rotations) and recognition over Bluetooth. The office's network
   * functions -- gossip, peer lists, relaying -- ask isNetworkMate().
   */
  [[nodiscard]] bool isRelayContact( VNumber user_id ) const;

  /**
   * @brief Whether user_id counts for the office's network: gossip, peer lists, relaying for contacts only.
   *
   * isRelayContact(), or -- **while a network password is set** -- a peer
   * linked to us under it: a native link, over the network or over
   * Bluetooth, none in dispute. Under a password such a link exists only
   * with a holder: the TCP handshake is the wall, and a Bluetooth Hello is
   * refused unless sealed by the same password. **Deliberately not
   * isContactByPolicy()'s rule**, which counts network links only: that
   * one is trust in a person, this one is the office's network, where a
   * Bluetooth mesh is where relaying matters most. Never a 5.x peer (it
   * neither reads peer lists nor relays our envelopes), never one reached
   * only through a hop (no link of its own proved the password), never a
   * blocked one; a person demoted by hand or paused by a key change counts:
   * the link proved the password, and gossip and relaying are not trust.
   * Read live at each decision: the password turned off, nobody counts by
   * it any more, even on a link still up. Without a password, the same as
   * isRelayContact().
   */
  [[nodiscard]] bool isNetworkMate( VNumber user_id ) const;

  /**
   * @brief Whether user_id shares this node's gossip: told who else is here, and told about to the others.
   *
   * isNetworkMate() -- a contact, a member of a shared custom group, or a
   * peer linked under our network password; never blocked. **A stranger
   * gets none of it**: a peer list gives every reachable peer's uuid,
   * address and key, so a stranger who dialed one person on a public
   * network would otherwise learn who else is here and where. Under a
   * password every holder linked to us is in it, contact or not, so an
   * office's gossip does not shrink to its few contacts. **The one exception is a
   * node of class Relay itself**: the headless relay is infrastructure its
   * operator set up to carry whatever passes, so it shares with every peer
   * that is not blocked. Never the other way: a class a peer declares is
   * its own word, and taking it would hand the list to anyone who claims
   * it.
   */
  [[nodiscard]] bool isInGossipCircle( VNumber user_id ) const;

  /**
   * @brief After user_id's relationship changed while linked: the others told at once that it arrived or left this node's gossip, and every digest due again.
   *
   * Called where a relationship changes by an event (a decision by hand, a
   * network's promotions reverted), never found by a scan: anything else
   * that moves the circle (a group joined, a block) is picked up by the
   * next periodic digest.
   */
  void refreshGossipCircleOf( VNumber user_id );

  /**
   * @brief Returns whether `Privacy/ShareProfileWith` is `ContactsOnly` (true, the default) or `Everyone` (false).
   *
   * Governs the extended profile fields only; displayName, color and the
   * avatar go to every peer that is not blocked. A bare Core with no
   * `mp_settings` reports the default -- same shape as
   * inactiveUserDays().
   */
  [[nodiscard]] bool isProfileShareContactsOnly() const;

  /**
   * @brief Sets `Privacy/ShareProfileWith` to `ContactsOnly` (true) or `Everyone` (false), persisted if mp_settings is available.
   *
   * `Everyone` exists for whoever wants every passer-by to see it (a shop,
   * say); without mp_settings (a bare Core in a unit test) nothing is kept.
   * shareModesChanged() follows a real change.
   */
  void setProfileShareContactsOnly( bool value );

  /**
   * @brief Whether `Privacy/ShareStatusWith` is `Contacts` (true, the default) or `Nobody` (false): who is told our presence status.
   *
   * **Deliberately no `Everyone`**: public networks are a goal, and "In a
   * call" told to strangers in an airport is too much. A value written by
   * hand that is neither counts as `Nobody`, the stricter reading. A bare
   * Core with no `mp_settings` reports the default.
   */
  [[nodiscard]] bool isStatusSharedWithContacts() const;

  /**
   * @brief Sets `Privacy/ShareStatusWith` to `Contacts` (true) or `Nobody` (false), persisted if mp_settings is available.
   *
   * **The change is an event**: to `Nobody`, every peer told something
   * other than Available hears one Available, as a Busy that ended, so
   * nobody keeps a stale status; back to `Contacts`, the linked contacts
   * are told as at a change of ours. shareModesChanged() follows a real
   * change.
   */
  void setStatusSharedWithContacts( bool value );

  /**
   * @brief Whether a group invitation from someone who is not our Contact is dropped -- `Privacy/DropGroupInvitationsFromNonContacts`, false unless the user turned it on.
   *
   * Off, such an invitation arrives and the bubble warns that accepting
   * introduces us to the group's members; on, it is acknowledged (so the
   * inviter's outbox lets it go), logged, counted
   * (`groupInvitationsDropped`) and never saved or shown. A resident
   * value like autoAcceptsE2EKeyChanges(), for the same reason.
   */
  [[nodiscard]] bool dropsGroupInvitationsFromNonContacts() const noexcept;

  /**
   * @brief Turns dropping group invitations from non-Contacts on or off, persisted to `Privacy/DropGroupInvitationsFromNonContacts` if mp_settings is available.
   *
   * Decides for invitations received from now on; one already shown stays.
   */
  void setDropGroupInvitationsFromNonContacts( bool enabled );

  /**
   * @brief Whether a group invitation from one of our Contacts is accepted at once -- `Privacy/AcceptGroupInvitationsFromContacts`, false unless the user turned it on.
   *
   * On, an invitation whose sender's effectiveRelationship() is Contact is
   * answered "accept" as soon as it is saved, with the same signed
   * acceptance the user's own tap sends, marked an automatic reply; one
   * from anyone else stays a question. **Off by default**: on, any
   * Contact can put the user into any group, and leaving stays one
   * action. **Never a plugin invitation** (a game, a tool): that is a
   * session to play now, not a membership, and stays a question. A
   * resident value like dropsGroupInvitationsFromNonContacts().
   */
  [[nodiscard]] bool acceptsGroupInvitationsFromContacts() const noexcept;

  /**
   * @brief Turns accepting group invitations from Contacts by itself on or off, persisted to `Privacy/AcceptGroupInvitationsFromContacts` if mp_settings is available.
   *
   * Decides for invitations received from now on; one already waiting for
   * an answer stays a question.
   */
  void setAcceptGroupInvitationsFromContacts( bool enabled );

  /**
   * @brief Whether a changed E2E key for a contact not verified in person is pinned automatically -- `Security/AutoAcceptKeyChanges`, true unless the user turned it off; false while the rc locks it off (isAutoAcceptKeyChangesLocked()).
   *
   * A resident value, loaded once by initializeLocalUser() (not re-read
   * from mp_settings on every call like isProfileShareContactsOnly()):
   * a bare Core in a unit test has no settings at all, and still needs
   * to switch it off to exercise the manual-confirmation path.
   */
  [[nodiscard]] bool autoAcceptsE2EKeyChanges() const noexcept;

  /**
   * @brief Turns automatic acceptance of changed E2E keys on or off, persisted to `Security/AutoAcceptKeyChanges` if mp_settings is available.
   *
   * Only decides what happens to key changes reported from now on; a
   * mismatch already waiting for the user stays waiting.
   * @return False (nothing changed, nothing persisted) while the rc locks it off.
   */
  bool setAutoAcceptE2EKeyChanges( bool enabled );

  /** @brief True while the rc's `[Security] AutoAcceptKeyChanges=false` makes every changed key wait for the person: shown off with the administrator's mark, not editable. */
  [[nodiscard]] inline bool isAutoAcceptKeyChangesLocked() const noexcept { return m_keyChangesWaitByPolicy; }

  /**
   * @brief The rc's rule (RcPolicy::keyChangesWaitForThePerson()); set before initializeLocalUser().
   *
   * **The person's own `Security/AutoAcceptKeyChanges` is kept**, never
   * written while locked: it is theirs again when the rc line goes.
   */
  void setKeyChangesWaitByPolicy( bool wait );

  /**
   * @brief "Always delete data securely" -- the rc's `[Security] AlwaysDeleteSecurely` while it sets it, else `Security/AlwaysDeleteSecurely`, on unless chosen (the beta's default, decided again after its field reports).
   *
   * On, what a delete or an edit frees is overwritten in beebeep.db and
   * beecache.db and their WAL emptied after it (ServiceHost hands it to the
   * database thread, secureDeleteChanged()). A resident value, loaded once
   * by initializeLocalUser(), like autoAcceptsE2EKeyChanges().
   * **Deliberately off by default** until it is tried in the field.
   */
  [[nodiscard]] bool deletesSecurely() const noexcept;

  /** @brief Sets the person's deletesSecurely(), persisted; false (nothing changed) while the rc locks it. */
  bool setDeletesSecurely( bool on );

  /** @brief True while the rc sets deletesSecurely(): shown with the administrator's mark, not editable. */
  [[nodiscard]] inline bool isSecureDeleteLocked() const noexcept { return m_secureDeletePolicy.has_value(); }

  /** @brief The rc's `[Security] AlwaysDeleteSecurely` (RcPolicy::alwaysDeleteSecurely()), nullopt when it leaves the choice to the person; set before initializeLocalUser(). */
  void setSecureDeletePolicy( std::optional<bool> policy );

  /**
   * @brief The rc's `[Chat] VoiceMessages` (RcPolicy::voiceMessages()), nullopt when it leaves the choice to the person.
   *
   * Set, it is the local user's acceptsVoiceMessages() and locks it; false
   * also refuses every voice note this installation would send
   * (mayRecordVoiceMessages()). Called once at start, before or after
   * initializeLocalUser(). **Deliberately never saved over the person's
   * own choice** (saveLocalUser()): it is theirs again the day the rc
   * drops the key.
   */
  void setVoiceMessagesPolicy( std::optional<bool> policy );

  /** @brief True while the rc sets acceptsVoiceMessages(): shown with the administrator's mark, not editable. */
  [[nodiscard]] inline bool isVoiceMessagesLocked() const noexcept { return m_voiceMessagesPolicy.has_value(); }

  /** @brief False only while the rc turns voice messages off: no recording offered, and a voice note is never sent. */
  [[nodiscard]] inline bool mayRecordVoiceMessages() const noexcept { return m_voiceMessagesPolicy.value_or( true ); }

  /**
   * @brief The rc's `[BEEP] Send` (RcPolicy::beepSend()): false lets this installation only receive in BEEP.
   *
   * **Deliberately sending only**: the room is still heard, listed and
   * read; no message, no edit of an earlier one goes out from here,
   * whoever asks -- the window, the console, a preset. Called once at start.
   */
  void setBeepSendPolicy( bool may_send );

  /** @brief False while the rc lets this installation only receive in BEEP. */
  [[nodiscard]] inline bool mayBeepSend() const noexcept { return m_beepSendAllowed; }

  /**
   * @brief The rc's `[Identity]` keys on the local user's display name (RcPolicy::displayNameRule(), the system's names filled at start).
   *
   * Its source proposes the name: shown, and followed at every profile
   * change and start, until the person chooses another (LocalDisplayName).
   * Its lock keeps the name there is, or the source's where one is named:
   * a name asked for by the window, the console or the command line is not
   * taken. **Deliberately never saved over the person's own**
   * (saveLocalUser()): theirs again the day the rc drops the lock. Called
   * once at start, before or after initializeLocalUser().
   */
  void setDisplayNameRule( const DisplayNameRule& rule );

  /**
   * @brief The domain's answer, whenever it comes (DirectoryNamesAsker): shown, saved and told to the peers where the name follows the domain.
   *
   * A name the person chose stays, as at a start; so does the name there
   * is when the domain gives none.
   */
  void takeDirectoryNames( const DirectoryNames& names );

  /** @brief True while the rc keeps the person from changing the local user's display name: shown with the administrator's mark. */
  [[nodiscard]] inline bool isDisplayNameLocked() const noexcept { return m_localDisplayName.isLocked(); }

  /** @brief The rule in force -- see setDisplayNameRule(). */
  [[nodiscard]] inline const DisplayNameRule& displayNameRule() const noexcept { return m_localDisplayName.rule(); }

  /** @brief The name a first run takes in place of the account's, for a front end with one of its own (the relay's host name). Before initializeLocalUser(). */
  void setDefaultDisplayName( const QString& name );

  /**
   * @brief The name `--display-name` asks for, put there and saved as the person's choice; under the administrator's lock it is refused with a warning.
   *
   * **Deliberately no TextRules::validateName()**: a script's name is taken
   * as it is, cleaned by the caller. The same name again changes nothing,
   * its version included. After initializeLocalUser().
   */
  void useCommandLineDisplayName( const QString& name );

  /** @brief Writes local_user to settings with the person's own choices in place of what an administrator's rule sets (LocalUserStore::save()). */
  void saveLocalUser( QSettings& settings, const User& local_user ) const;

  /**
   * @brief The largest incoming file, in MiB, that downloads without asking from a peer that counts as a Contact -- `FileTransfer/AutoAcceptMaxSizeMiB`, 0 for no limit.
   *
   * **Deliberately no on/off policy**: effectiveRelationship() already
   * decides -- a file from a Discovered peer always waits for the user, one
   * from a Contact downloads by itself up to this size. Voice notes
   * download automatically from anyone. A resident value, loaded by
   * initializeLocalUser(); a bare Core starts at defaultAutoAcceptMaxSizeMiB().
   */
  [[nodiscard]] int autoAcceptMaxSizeMiB() const noexcept;

  /**
   * @brief Sets autoAcceptMaxSizeMiB(), clamped to [0, c_maxAutoAcceptMaxSizeMiB], persisted if mp_settings is available.
   *
   * Only decides what happens to offers arriving from now on: an offer
   * already waiting for Accept/Reject keeps waiting.
   */
  void setAutoAcceptMaxSizeMiB( int size_mib );

  /**
   * @brief Sets the person's own presence by hand: Busy for duration_secs (0 = until changed), or Available.
   *
   * InCall is never set here: BeeBEEP sets it while one of its calls is
   * on, and Busy set by hand wins over it (ownPresenceStatus()). **Kept
   * across a restart**: Busy and its end, a UTC time, in the settings
   * (`Presence/Busy`, `Presence/BusyEndsAtUtc`), restored at start only if
   * that end has not passed; "until changed" is restored as is. The person
   * chose it. Told at once to every directly linked peer
   * isToldOurPresence() admits; any other status is refused and logged.
   */
  void setOwnPresence( PresenceStatus status, qint64 duration_secs = 0 );

  /** @brief What the others are told: Busy by hand, else InCall while one of our calls is on, else Available. */
  [[nodiscard]] PresenceStatus ownPresenceStatus() const noexcept;

  /** @brief When Busy by hand ends, UTC; invalid while not Busy by hand or Busy until changed. */
  [[nodiscard]] QDateTime ownBusyEndsAtUtc() const;

  /**
   * @brief This computer left alone, or in use again: Away while idle and awayAfterMinutes() is not 0.
   *
   * Core knows no platform: the interface's idle watcher decides when the
   * computer is idle (no input for awayAfterMinutes(), or the screen locked)
   * and says it here. **Deliberately never set on a phone**: backgrounding
   * is a phone's normal state. Busy by hand and In a call win over Away;
   * **never kept across a restart**.
   */
  void setOwnIdle( bool idle );

  /** @brief Minutes without input before Away, Presence/AwayAfterMinutes: 10 by default (5.8.6's), 0 never, at most 30. */
  [[nodiscard]] int awayAfterMinutes() const;

  /** @brief Sets awayAfterMinutes(), clamped to 0..30, persisted; told at once when it turns Away on or off. */
  void setAwayAfterMinutes( int minutes );

  /** @brief The rc's `[Presence] AwayAfterMinutes` (RcPolicy::awayAfterMinutesDefault()): the minutes while the person has not chosen; nullopt 10. Set before initializeLocalUser(). */
  void setAwayAfterMinutesDefault( std::optional<int> minutes );

  /**
   * @brief The platform's default for autoAcceptMaxSizeMiB(): 20 MiB on Android/iOS, 100 MiB on desktop.
   *
   * **A limit everywhere, larger on desktop**: on a phone storage and data
   * are scarcer, so a photo or a document passes and a video from a contact
   * still asks; on a computer a photo, a document or an installer passes,
   * while a video or a big archive still asks. 0 (no limit) stays settable.
   */
  [[nodiscard]] static int defaultAutoAcceptMaxSizeMiB() noexcept;

  /** @brief The largest value setAutoAcceptMaxSizeMiB() keeps: 1 TiB, far beyond any real file, so an absurd hand-edited value cannot overflow the byte comparison. */
  static constexpr int c_maxAutoAcceptMaxSizeMiB = 1024 * 1024;

  /** @brief Largest file a transfer may move over a Bluetooth link, a few KB/s: a voice note or a small document still arrives in reasonable time, a larger file waits for a network link. */
  static constexpr FileSizeType c_maxBluetoothFileTransferBytes = 1024 * 1024;

  /**
   * @brief How many of this installation's active days a remote user may go unseen before removeInactiveUsers() hides or erases them -- `Cleanup/InactiveUserDays`, 30 by default, 0 for never.
   *
   * Counted in active days (ActiveDayCalendar), never calendar days: a PC
   * used five days a week takes six weeks to count 30. A resident value,
   * loaded by initializeLocalUser(); a bare Core starts at the default.
   */
  [[nodiscard]] int inactiveUserDays() const noexcept;

  /**
   * @brief Sets inactiveUserDays(), clamped to [0, c_maxInactiveUserDays], persisted if mp_settings is available; inactiveUserDaysChanged() follows a real change.
   *
   * The next sweep uses it; nothing is swept at once.
   */
  void setInactiveUserDays( int days );

  /** @brief inactiveUserDays()' default: 30 active days. */
  static constexpr int c_defaultInactiveUserDays = 30;
  /** @brief The largest value setInactiveUserDays() keeps: ten years of daily use, so a hand-edited value stays a count of days. */
  static constexpr int c_maxInactiveUserDays = 3650;

  /**
   * @brief The file chunk size a transfer sends -- `FileTransfer/ChunkSize` (default 64 KiB), clamped to [1 KiB, FrameLimits::c_maxFileChunkBytes] so a hand-edited setting can never produce a chunk the receiving socket would discard.
   */
  [[nodiscard]] qint64 fileTransferChunkSize() const;

  /**
   * @brief Starts advertising and scanning for nearby Bluetooth peers -- fire-and-forget.
   *
   * Meant to be connected (AutoConnection) to
   * BluetoothManager::startSearching(), the same
   * request-only-in-one-direction pattern already used for
   * broadcastRequested(). This is the explicit, user-triggered action (e.g. a
   * "Search users via Bluetooth" UI button, or the start_bluetooth_search
   * console command) -- nothing starts this on its own. Peers found surface
   * the same way any other peer does, via userConnected events.
   * @param asked_by Who started it, for the log line that opens the search.
   */
  void startBluetoothSearch( SearchAskedBy asked_by );

  /**
   * @brief Stops advertising/scanning for nearby Bluetooth peers. Already-established links are unaffected.
   */
  void stopBluetoothSearch();

  /**
   * @brief Sends one Announce flagged "new here", on explicit user request -- fire-and-forget (broadcastRequested()).
   *
   * The "Search users" UI action / search_network_users console command
   * equivalent of startBluetoothSearch() for LAN discovery: every peer that
   * hears it and is not connected to us dials us. Through the cooldown of
   * `[Scaling] announceImmediateCooldownMsecs` -- unlike a resume or the
   * network back, which restart the whole start burst
   * (presenceRestartRequested()). When it leaves, the addresses around
   * ours hear it by unicast too, as far as the distance says.
   * @param distance How far that unicast run looks; nothing: searchDistance(), the user's last choice.
   */
  void searchNetworkUsers( std::optional<SearchDistance> distance = std::nullopt );

  /**
   * @brief Joins the well-known multicast group and sends one announcement -- fire-and-forget.
   *
   * Meant to be connected (AutoConnection) to
   * NetworkManager::startMulticastDiscovery(), the same
   * request-only-in-one-direction pattern already used for
   * startBluetoothSearch(). Multicast discovery is opt-in and never started
   * automatically by NetworkManager::start() -- see NetworkMulticaster's own
   * class comment for why -- so this is the only way it ever starts: a
   * "Search users via multicast" UI button, or the start_multicast_search
   * console command. Peers found surface the same way any other peer does,
   * via userConnected events.
   */
  void startMulticastSearch();

  /**
   * @brief Leaves the multicast group and closes its socket. Already-established links are unaffected.
   */
  void stopMulticastSearch();

  /**
   * @brief Starts whichever ways are requested as one search: the button of the Users list, Find users' Search, the console's `search_users`.
   *
   * A coordinator over searchNetworkUsers()/startBluetoothSearch()/
   * startMulticastSearch(), which stay independently reachable for a
   * scripted test that wants one way and no end. Each way is stopped when
   * its own time is over (SmartSearchProgress): Bluetooth after
   * announceConfig().bluetoothSearchMsecs, since a device is visible only
   * while it searches and two people press Search seconds apart. Called
   * again during a search, it joins it: no window is ever shortened.
   * @param asked_by Who started it, for the log line that opens a Bluetooth search.
   * @param by_network Fire one LAN subnet broadcast re-announcement (fire-and-forget, no stop needed -- see searchNetworkUsers()).
   * @param by_bluetooth Start advertising/scanning; stopped automatically at its window's end.
   * @param by_multicast Join the multicast group and announce; stopped automatically at its window's end.
   * @param distance How far the network search's unicast run looks; nothing: searchDistance().
   */
  void searchUsers( SearchAskedBy asked_by, bool by_network, bool by_bluetooth, bool by_multicast, std::optional<SearchDistance> distance = std::nullopt );

  /** @brief Stops the running search, whatever its ways; nothing when none is shown. What was found stays. */
  void stopSearch();

  /** @brief How far the search somebody asked for is, or how the last one ended; a blocked or hidden user is never among the found ones. */
  [[nodiscard]] SearchProgress searchProgress() const;

  /**
   * @brief The addresses the last finished own-subnet run asked when nobody answered it; 0 when someone did, or before any, or once a new network search started.
   *
   * What the first-contact panel says after a fruitless search: "asked
   * all N addresses of this network and nobody answered". Only a run that
   * really finished counts (NetworkManager::ownSubnetRunEnded()).
   */
  [[nodiscard]] int unansweredRunAddresses() const noexcept { return m_unansweredRunAddresses; }

  /**
   * @brief Whether a search somebody asked for, the person or the console, is running: until searchCompleted().
   *
   * It lasts as long as its longest way (SmartSearchProgress): the
   * addresses it asks and their answers, Bluetooth's window, and never
   * less than `NetworkDefaults::c_searchIntervalMs`, the network's own
   * cooldown. **False during one BeeBEEP started by itself**: nobody
   * waits for it, and it must not keep the search button off.
   */
  [[nodiscard]] inline bool isSearching() const noexcept;

  /**
   * @brief Makes NetworkManager permanently refuse both dialing out to and accepting from blocked_address, for the rest of this run -- fire-and-forget.
   *
   * `blocked_address.hostPort() == 0` matches the whole host, any port; a
   * real port narrows the block to that exact host:port pair (several
   * instances under test share one real host address, differing only by
   * listen port). Repeatable, in-memory only, not persisted; persistence
   * and CIDR ranges are deliberately not built for it. For blocking an
   * actual contact by identity rather than pinning a raw test address,
   * see blockUser() instead -- a deliberately separate, persisted,
   * QUuid-based mechanism.
   * @param blocked_address The host (any port) or exact host:port to refuse from now on.
   */
  void blockNetworkAddress( const NetworkAddress& blocked_address );

  /**
   * @brief Reverses a previous blockNetworkAddress() call for the same host/host:port -- fire-and-forget, same shape as blockNetworkAddress() itself.
   * @param blocked_address The same value (or a tolerant-equivalent host form) originally passed to blockNetworkAddress().
   */
  void unblockNetworkAddress( const NetworkAddress& blocked_address );

  /** @brief user_id's live links, TCP and Bluetooth, in the order they came up -- see PeerLinkTable. Empty for a peer reached only through the legacy bridge or a relay. */
  [[nodiscard]] QList<PeerLink> peerLinks( VNumber user_id ) const;

  /** @brief The id of user_id's primary link, the one every message to it is sent on; 0 when it has none. */
  [[nodiscard]] quint64 primaryLinkId( VNumber user_id ) const;

  /**
   * @brief Asks NetworkManager, or BluetoothManager for a Bluetooth link, to close one link to user_id at once -- fire-and-forget, the console's close_link.
   *
   * Meant for testing failover on a machine with a single interface; the
   * outcome arrives like any link loss, through onPeerLinkDown(). A TCP link
   * goes without a Bye, as if its path had died; a Bluetooth link says Bye,
   * since nothing else would tell the peer (BluetoothManager::closeLink()).
   */
  void closePeerLink( VNumber user_id, quint64 link_id );

  /**
   * @brief Sends one PeerCheck about suspect_id to recipient_id at once, naming group_uuid -- the console's send_peer_check, a test hook.
   *
   * No guard of the safe case applies: this is how a multi-instance
   * test delivers a hint from a peer that is not a member, to see the
   * receiver ignore it. Counted in peerChecksSent like any.
   * @return False when either user is unknown or recipient_id is not Online over a native link.
   */
  bool sendPeerCheck( VNumber recipient_id, VNumber suspect_id, const QUuid& group_uuid );

  /**
   * @brief Sets what onTickEvent() polls to learn whether the device is saving power; nullptr, the default, means it never is.
   *
   * CoreServices gives the real PowerSaveProbe; the probe must outlive this Core.
   */
  void setPowerSaveProbe( PowerSaveProbeInterface* probe ) noexcept;

  /** @brief Whether the device was saving power at the last poll -- see closeStandbyBluetoothLinks(). */
  [[nodiscard]] bool isPowerSaving() const noexcept;

  /**
   * @brief Returns whether `Network/UseNetworkPassword` is currently enabled -- see setUseNetworkPassword()'s own doc comment.
   *
   * A bare Core with no mp_settings always reports the compiled-in
   * default (false), same shape as isProfileShareContactsOnly(). Always
   * true while a network password override is set -- see
   * setNetworkPasswordOverride().
   */
  [[nodiscard]] bool useNetworkPassword() const;

  /**
   * @brief Enables/disables applying networkPassword() to this installation's own connections, persisted to `Network/UseNetworkPassword`.
   *
   * Toggling this off never discards a previously saved password -- the
   * toggle and the password itself are independent, so switching back on
   * later doesn't require retyping it (see NetworkPasswordStore's own
   * class comment). A no-op observable effect only if mp_settings was
   * never attached, same shape as setProfileShareContactsOnly().
   *
   * Only picked up by NetworkManager/BluetoothManager at their own next
   * construction (ServiceHost::startNetworkThread()/startBluetoothThread())
   * -- neither manager hot-reloads its own ConnectionSocketConfig/
   * BluetoothConnectionSocketConfig while running. That next construction
   * need not wait for the next app start, though: restartNetworkServices()
   * (called by AppController::updateNetworkPassword() itself once
   * something actually changed) live-triggers exactly that reconstruction
   * via ServiceHost::restartNetworkAndBluetooth() -- see that method's own
   * doc comment.
   */
  void setUseNetworkPassword( bool use_network_password );

  /**
   * @brief Whether Bonjour discovery is on (`[Network] UseBonjour`).
   *
   * Defaults to NetworkDefaults::c_useBonjourByDefault, also for a bare
   * Core with no mp_settings.
   */
  [[nodiscard]] bool useBonjour() const;

  /**
   * @brief Persists whether Bonjour discovery is on and applies it live through bonjourEnabledChanged() -- no network restart needed.
   * @return True if the value actually changed; a no-op otherwise, and always without mp_settings.
   */
  bool setUseBonjour( bool enabled );

  /**
   * @brief Whether IPv6 is preferred over IPv4 for a peer reachable over both (`[Network] PreferIPv6`).
   *
   * Defaults to NetworkDefaults::c_preferIPv6ByDefault, also for a bare
   * Core with no mp_settings.
   */
  [[nodiscard]] bool preferIPv6() const;

  /**
   * @brief Persists whether IPv6 is preferred and passes it on through preferIPv6Changed() -- no network restart needed.
   *
   * **Applied from the next decision on**: links already open stay; the
   * next link that comes up to a peer, the next primary choice and the
   * next announced address follow the new value. Only the automatic IPv6
   * multicast announce waits for the next start (NetworkManager::start()).
   * @return True if the value actually changed; a no-op otherwise, and always without mp_settings.
   */
  bool setPreferIPv6( bool prefer_ipv6 );

  /**
   * @brief How far "Search again" looks by unicast when nobody says otherwise (`[Network] SearchDistance`): the user's last choice.
   *
   * Near by default, also for a bare Core with no mp_settings, and for a
   * stored value out of range.
   */
  [[nodiscard]] SearchDistance searchDistance() const;

  /**
   * @brief Persists the distance the next searches look at by default, and says so through searchDistanceChanged().
   * @return True if the value actually changed; a no-op otherwise, for a value out of range, and always without mp_settings.
   */
  bool setSearchDistance( SearchDistance distance );

  /**
   * @brief Which ways the person's searches look (`[Network] SearchByNetwork`, `SearchByBluetooth`, `SearchByMulticast`): the last choice in Find users.
   *
   * SearchMechanisms' defaults while nothing is stored, also for a bare
   * Core with no mp_settings -- but for Bluetooth on a desktop: until the
   * person chose (`[Network] SearchByBluetoothChosen`), it follows the
   * adapter, on while setBluetoothAdapterPowered() last said powered.
   * **Deliberately a separate key for the choice**: before it, every switch
   * wrote all three keys, so a stored `SearchByBluetooth=false` cannot tell
   * "turned off" from "never touched", and a desktop ignores it. An
   * explicit choice, on or off, is kept forever, whatever the adapter does.
   * A phone or a tablet keeps the stored value, true by default.
   * Bluetooth is off here, whatever is stored, after turnBluetoothOff().
   */
  [[nodiscard]] SearchMechanisms searchMechanisms() const;

  /**
   * @brief Persists the ways the next searches look, and says so through searchMechanismsChanged().
   *
   * **The one place the person's choice is written**: only the ways that
   * differ from searchMechanisms() are stored, so the network switch never
   * writes Bluetooth's key, and a Bluetooth change marks it chosen
   * (`SearchByBluetoothChosen`) -- Find users' switch and the Bluetooth
   * bar's "Don't use Bluetooth" both come here.
   * @return True if the value actually changed; a no-op otherwise, and always without mp_settings.
   */
  bool setSearchMechanisms( const SearchMechanisms& asked );

  /**
   * @brief The person's search, the ways searchMechanisms() says: Find users' Search button, the Users list pulled down, "Search again".
   *
   * Nothing at all, logged, while every way is off: there is nothing to
   * search, and Find users' Search button is disabled then.
   */
  void searchUsersAgain();

  /**
   * @brief The administrator's `[Network] SearchBeyondOwnNetwork`: false keeps a search at Medium or Far inside our own prefix.
   *
   * Set once at start from the rc (CoreServices), true without one. Core
   * only keeps it for the interface, which hides the distance when no
   * step could reach further; NetworkManager applies its own copy.
   */
  inline void setSearchesBeyondOwnNetwork( bool searches_beyond ) noexcept { m_searchesBeyondOwnNetwork = searches_beyond; }

  /** @brief See setSearchesBeyondOwnNetwork(). */
  [[nodiscard]] inline bool searchesBeyondOwnNetwork() const noexcept { return m_searchesBeyondOwnNetwork; }

  /**
   * @brief The administrator's `[HostsFile]` switches and list, for what Core answers about an address before anything is dialed; NetworkManager applies its own copy.
   *
   * Set once at start, with setSearchesBeyondOwnNetwork()'s value inside.
   */
  void setListedHostsPolicy( const ListedHostsPolicy& policy );

  /**
   * @brief The lines of the beehosts.ini files, shown beside the added addresses and counted in their limit; NetworkManager has its own copy.
   * @param user_hosts The user's file's.
   * @param administrator_hosts The administrator's.
   */
  void setHostsFileLines( const QList<HostToContact>& user_hosts, const QList<HostToContact>& administrator_hosts );

  /** @brief The addresses blocked when the run starts (the hosts files', the command line's); blockNetworkAddress() adds to them. */
  void setInitialBlockedAddresses( const QList<NetworkAddress>& blocked_addresses );

  /**
   * @brief Adds what a person wrote to the added addresses, kept in `[Network] AddedAddresses`, and looks for who is there now.
   *
   * A computer is dialed as connectToHost() does, and announced to; a
   * network is searched alone (searchUsers()' banner, its distance
   * aside). **Into the list at once, not at the first answer**: it is
   * tried again at every start, change of network and search. One already
   * there is no refusal: it is tried again now.
   * @param kind A computer or a network.
   * @param text What was written.
   * @param asked_by Who asks, for the search.
   * @return Why it was not added; None when it is in the list.
   */
  AddressFieldReader::Refusal addAddress( AddressFieldReader::Kind kind, const QString& text, SearchAskedBy asked_by );

  /**
   * @brief Takes host off the added addresses, and forgets the addresses remembered for that computer.
   *
   * Without the second the next start would try it again. The person
   * stays in Users, their link too. What is remembered of the people met
   * in a removed network stays: each is a computer reached on its own.
   * @return False when the list does not hold it.
   */
  bool removeAddedAddress( const HostToContact& host );

  /** @brief The added addresses, in order, as they are contacted. */
  [[nodiscard]] inline const AddedAddresses& addedAddresses() const noexcept { return m_addedAddresses; }

  /** @brief Who is looked for and who answers: the added addresses, then the user's hosts file, then the administrator's. */
  [[nodiscard]] QList<AddedAddressRow> addedAddressRows() const;

  /** @brief The networks every search asks besides our own, as (address, prefix length): the hosts files' and the added ones that may be asked. */
  [[nodiscard]] QList<QPair<QHostAddress, int>> listedNetworks() const;

  /** @brief Whether a network may be added: not where the administrator keeps the search to our own network or to a list. */
  [[nodiscard]] inline bool asksAddedNetworks() const noexcept { return m_searchesBeyondOwnNetwork && m_listedHostsPolicy.asksAddedNetworks(); }

  /** @brief Whether a link with address on port is blocked by address: what the network thread refuses in silence. */
  [[nodiscard]] bool isNetworkAddressBlocked( const QHostAddress& address, quint16 port ) const;

  /** @brief How many more /24s can be added: the search's cap less the hosts files' lines and the networks already added. */
  [[nodiscard]] int networksLeft() const;

  /**
   * @brief The files this start read its policy from -- the administrator's beebeep.rc, the beehosts.ini files -- for the support file.
   *
   * Set once at start (CoreServices), empty where none applies. Core reads
   * neither: the file a person makes for help (SupportFile) copies them,
   * cleaned, and only from these paths.
   */
  inline void setPolicyFilePaths( const QString& rc_file_path, const QStringList& hosts_file_paths ) { m_rcFilePath = rc_file_path; m_hostsFilePaths = hosts_file_paths; }
  /**
   * @brief The administrator's `[FileTransfer] AllowedExtensions` (RcPolicy::fileTransferPolicy()): every file a person sends or receives is held to it, voice notes excepted.
   *
   * One place each way: offerFileAttachment() refuses a file of another
   * type before it is offered, processIncomingAttachment() refuses an
   * incoming one at once -- never looked up, never downloaded -- with
   * Reason::FileTypeNotAllowed. Avatars and plugin data never pass there.
   */
  void setFileTransferPolicy( const FileTransferPolicy& policy );
  /** @brief See setFileTransferPolicy(). */
  [[nodiscard]] inline const FileTransferPolicy& fileTransferPolicy() const noexcept { return m_fileTransferPolicy; }

  /** @brief See setPolicyFilePaths(). */
  [[nodiscard]] inline const QString& rcFilePath() const noexcept { return m_rcFilePath; }

  /** @brief See setPolicyFilePaths(). */
  [[nodiscard]] inline const QStringList& hostsFilePaths() const noexcept { return m_hostsFilePaths; }

  /** @brief The settings file this installation keeps, `beebeep6.ini`; empty for a bare Core with none. */
  [[nodiscard]] QString settingsFilePath() const;

  /**
   * @brief Returns the pre-shared network password in effect, independent of useNetworkPassword() -- the saved one, empty if none was ever saved, or this run's override.
   *
   * A bare Core with no mp_secretStore (e.g. a unit test that never called
   * initializeLocalUser()) always reports empty. While a network password
   * override is set, returns it instead -- see setNetworkPasswordOverride().
   */
  [[nodiscard]] QByteArray networkPassword() const;

  /**
   * @brief True when this installation's connections carry a network password: isNetworkPasswordApplied() and a non-empty networkPassword().
   *
   * **The one question for "a password is set"**: an enabled but empty
   * password is no password on either wire (the 6.x connections send none,
   * the 5.x bridge hashes the empty string as with the switch off), so
   * neither half alone answers it.
   */
  [[nodiscard]] bool hasNetworkPassword() const;

  /** @brief True when the saved network password applies: its own switch and Office's (OfficeSwitches::passwordApplies()), or this run's override. */
  [[nodiscard]] bool isNetworkPasswordApplied() const;

  /**
   * @brief True when a network password is wanted (useNetworkPassword(), no override) but the keyring did not give it: locked, or access refused.
   *
   * **Wanted but unreadable means no network**, never the open one an
   * absent password means: ServiceHost then starts neither the LAN nor
   * Bluetooth (NetworkStartProblem::PasswordUnreadable, the window's
   * banner), until a restart reads it.
   */
  [[nodiscard]] bool isNetworkPasswordUnreadable() const;

  /**
   * @brief True when a network password is wanted (useNetworkPassword(), no override) and the store answers that none is kept.
   *
   * **Wanted but missing is no network either** -- a write that failed, or
   * a store made new (its master secret lost, a data folder copied to
   * another computer), leaves the switch on with nothing behind it: the
   * open network would admit everyone on a LAN this node was told to keep
   * apart from. ServiceHost starts neither the LAN nor Bluetooth
   * (NetworkStartProblem::PasswordMissing, the window's banner) until the
   * password is typed again, which restarts them sealed.
   */
  [[nodiscard]] bool isNetworkPasswordMissing() const;

  /**
   * @brief The master of the network password kept in the secret store for that very password, for the transport threads to take their keys from with no slow step; empty when none is kept.
   *
   * Empty under this run's override (never stored, so derived once per run
   * by each transport thread) and when the store does not answer: a refused
   * store refuses the password too (isNetworkPasswordUnreadable()), and a
   * master that cannot be read while the password can is logged once --
   * each start then derives again, saying so.
   */
  [[nodiscard]] QByteArray networkMasterKey() const;

  /**
   * @brief The kept master of the saved network password while it does not apply: the network thread's listen-only key, which only tells that our own password is heard; empty otherwise.
   *
   * Empty under this run's override, with no password saved, with none
   * kept (a password never applied: no slow step for what only listens).
   */
  [[nodiscard]] QByteArray listenOnlyNetworkMasterKey() const;

  /**
   * @brief Keeps master_key, derived by a transport thread, beside the network password -- only when check is still that password's.
   *
   * A password changed while the thread derived finds a check that no
   * longer matches, and nothing is kept. A store that refuses the write is
   * logged once: each start then derives again.
   */
  void keepNetworkMasterKey( const QByteArray& master_key, const QByteArray& check );

  /**
   * @brief Makes password this run's network password, in use, without reading or writing the saved one (`--network-password-file`).
   *
   * **An override, never stored** (the rule of `--identity-seed`): while
   * set, useNetworkPassword() is true and networkPassword() returns it,
   * and NetworkPasswordStore is neither read for them nor written. Set
   * by CoreServices before ServiceHost exists, so the very first network
   * start -- and with it the first Announce -- is already sealed; every
   * later start (a live restart, a network change) asks the same two
   * accessors and keeps it for the life of the process. **An explicit
   * change wins**: updateNetworkPassword() with a different value drops
   * it and saves the new values as it always has. Its purpose is
   * multi-instance test runs: each under its own password, so two runs
   * on one LAN never meet.
   * @param password The password, already trimmed; empty clears the override.
   */
  void setNetworkPasswordOverride( const QByteArray& password );

  /** @brief Whether this run's network password came from the administrator (`--network-password-file`): no screen asks for one then. */
  [[nodiscard]] bool isNetworkPasswordOverridden() const noexcept;

  /**
   * @brief **Testing only** (the console's `send_unknown_type`): posts user_id an empty Message of a type this build does not know, as a newer 6.x would.
   *
   * What makes the unknown-type exchange testable with one binary on
   * both sides: the receiver answers with an UnknownTypeNotice, and a
   * second call after it is dropped before the wire (isRefusedByPeer()).
   * The raw type is recorded (UnknownTypeLedger::noteTypeSentForTest())
   * so that notice is honored.
   * @param user_id A known peer.
   * @param raw_type At least Message::Type::NumMessageTypes.
   * @return False, and nothing sent, for an unknown peer or a type this build knows.
   */
  bool sendUnknownTypeForTest( VNumber user_id, qint32 raw_type );

  /**
   * @brief **Testing only** (the console's `send_mesh_frame`, a debug build's): writes one mesh frame of frame_bytes over user_id's Bluetooth link -- bluetoothMeshFrameRequested().
   *
   * The frame is its hop byte, 0 so that nobody relays it, then random
   * bytes: what crosses the mesh pair and how it is cut can be measured
   * before anything routes a frame. Counted in meshStats() by whoever writes it.
   * @param user_id A peer with a Bluetooth link up.
   * @param frame_bytes The whole frame's size, 2 (the hop byte and one more) to BluetoothMeshFraming::c_maxFrameSize.
   * @return False, and nothing asked, for a peer with no Bluetooth link or a size out of range.
   */
  bool sendMeshFrameForTest( VNumber user_id, int frame_bytes );

  /**
   * @brief **Testing only** (the console's Debug `force_mesh_order`): this device's place in the Bluetooth mesh's order -- bluetoothMeshOrderForced().
   * @param order -1 below every neighbour, 1 above every one, 0 by the beacon ids again.
   */
  void forceBluetoothMeshOrderForTest( int order );

  /**
   * @brief **Testing only** (the console's `die_after_receive_checkpoint`, a debug build's): arms, once, a crash right after message_id's next receive checkpoint is saved.
   *
   * What reaches the worst moment of a receive checkpoint on every run:
   * the next chunk of message_id that makes a checkpoint (never the
   * completing one) is not acked -- so no next chunk arrives to push
   * the last one out of the process -- and
   * terminationAfterDatabaseRequestedForTest() asks ServiceHost to end
   * the process behind that checkpoint's own database task. Disarmed as
   * it fires; memory only, a restart forgets it. **From then on no
   * chunk of that transfer is written or acked**
   * (ActiveReceiveTransfer::dyingForTest): with a sender window above
   * one, chunks already in flight would otherwise land after it and, on
   * a buffered file, push its bytes out -- the moment would no longer
   * be the worst one. **Armable only through the console command,
   * absent from a release build**: there nothing can arm it, and what
   * it guards costs one QUuid comparison per checkpointing chunk and
   * one bool per chunk.
   * @param message_id The receive transfer's own id (the console always names one; a null uuid, from a test, disarms).
   */
  void dieAfterReceiveCheckpointForTest( const QUuid& message_id ) noexcept;

  /**
   * @brief Saves (or, if empty after trimming, clears) the pre-shared network password bootstrap-encrypting this installation's own Hello exchange (`ConnectionSocketConfig::networkPassword`).
   *
   * @param password Raw user input, `trimmed()` before saving -- unlike an
   * ordinary display text field, this value feeds SecurityManager's KDF
   * directly, so internal whitespace must survive exactly as typed; only
   * accidental leading/trailing whitespace (paste, mobile autocomplete) is
   * stripped, never `simplified()`. Must be the same value on every peer
   * on the network that should be able to talk to each other -- this
   * installation has no way to verify that. A no-op observable effect
   * only if mp_secretStore was never attached.
   * @return False when no store is attached or it refused the write (logged).
   */
  bool setNetworkPassword( const QString& password );

  /**
   * @brief Asks CoreServices to live-restart the network+Bluetooth threads, so a just-changed useNetworkPassword()/networkPassword() actually takes effect without closing and reopening the app.
   *
   * `ServiceHost::restartNetworkAndBluetooth()` is what actually runs:
   * every currently-connected peer sees this installation drop offline and
   * (once the restart completes, typically well under a second)
   * reconnect -- expected and harmless, the exact same shape a real
   * network drop or OS suspend already produces
   * (onSystemSuspending()/onNetworkOnlineStateChanged()), which every
   * piece of state a live disconnect touches (`RelayRoutingTable`, paused
   * file transfers, reconnect-triggered auto-resume) already knows how to
   * recover from. A peer that hasn't also picked up the same password
   * change couldn't usefully stay connected through this anyway. The
   * database, Core's own in-memory state, and the tick heartbeat are
   * never touched. Called by updateNetworkPassword() itself once it has
   * already persisted whatever actually changed -- never a no-op guard
   * here, since ServiceHost::restartNetworkAndBluetooth() is its own no-op
   * while inactive (e.g. before the first-run review).
   */
  void restartNetworkServices();

  /**
   * @brief Applies useNetworkPassword()/networkPassword() together, persisting only what actually changed and live-restarting the network if either did -- the one orchestration point AppController::updateNetworkPassword() and ConsoleServer's own `set_network_password` command both call, rather than each re-implementing the same compare-then-call-restartNetworkServices() sequence.
   *
   * **Drops a network password override** once either value changed
   * (setNetworkPasswordOverride()): the comparison is against the values
   * in effect, what is persisted is whatever differs from the saved ones.
   * @param use_network_password New useNetworkPassword() value.
   * @param password New networkPassword() value, raw (setNetworkPassword() itself applies `trimmed()`) -- compared against the already-trimmed stored value, so re-submitting the same password with different surrounding whitespace is correctly seen as unchanged.
   * @param out_not_saved Set when the secret store refused the new password: then nothing changed, the switch included.
   * @return True if either value actually changed from what was in effect.
   */
  bool updateNetworkPassword( bool use_network_password, const QString& password, bool* out_not_saved = nullptr );

  /**
   * @brief The administrator's minimum for a network password (`[Network] MinimumPasswordProtection`); empty for none, the default.
   *
   * Below it, updateNetworkPassword() changes nothing -- the one place the
   * interface and the console both reach. Turning the password off is
   * never refused: no password is the administrator's other choice, not a
   * weak one.
   */
  void setMinimumPasswordProtection( std::optional<SmartPasswordProtection::Level> minimum );
  [[nodiscard]] inline std::optional<SmartPasswordProtection::Level> minimumPasswordProtection() const noexcept;

  /** @brief True when updateNetworkPassword() would refuse this choice: a password in use below the administrator's minimum. */
  [[nodiscard]] bool isNetworkPasswordBelowMinimum( bool use_network_password, const QString& password ) const;

  /**
   * @brief Returns whether panic mode is currently persisted as enabled -- see setPanicModeEnabled()'s own doc comment.
   *
   * A bare Core with no mp_settings always reports the compiled-in default
   * (false), same shape as useNetworkPassword().
   */
  [[nodiscard]] bool panicModeEnabled() const;

  /**
   * @brief Persists whether panic mode (BeeBEEP's logging categories and a named few of Qt's, verbose) should be on, via Log::setPanicModeEnabled().
   *
   * @warning Only ever fully applied at this process's own next start
   * (`CoreBootstrap::start()`) -- unlike
   * setUseNetworkPassword(), there is no live half-effect either: turning
   * it on here does *not* itself call `Log::enablePanicMode()`, since
   * `QLoggingCategory::setFilterRules()` has no matching "restore whatever
   * was in effect before" call to undo it with if the user flips the
   * toggle back off in the same session -- see Log::setPanicModeEnabled()'s
   * own doc comment. A no-op observable effect only if mp_settings was
   * never attached, same shape as setUseNetworkPassword().
   */
  void setPanicModeEnabled( bool enabled );

  /**
   * @brief Permanently refuses this peer's identity from now on, and closes its current connection if it has one.
   *
   * Unlike blockNetworkAddress()'s raw host:port blocking (in-memory only,
   * built for pinning test instances apart), this is identity-based
   * (QUuid) and persisted (`blocked_users` table via
   * blockedUserPersistRequested()) -- exactly the "block this contact"
   * action a real user takes from their contacts list. A no-op if user_id
   * doesn't resolve to a valid, non-local user, or is already blocked.
   * Snapshots the peer's current display/first/last name into the
   * persisted row purely so a future blocked-users list can identify them
   * without needing their User row to still exist (see BlockedUser's own
   * class comment) -- never refreshed afterward.
   *
   * The actual future-proofing -- refusing this peer's *next* connection
   * attempt, from either direction -- happens in
   * resolveIncomingPeerIdentity(), the single choke point both
   * onIdentityResolutionRequested() and onBluetoothIdentityResolutionRequested()
   * already funnel through; this method (a) remembers the block, (b) ends
   * the contact and the favourite by hand -- unblockUser() gives neither
   * back, the keys stay pinned -- and (c) closes whatever connection exists
   * *right now*, via disconnectPeerRequested(). Someone hidden, blocked from
   * their archived chat, is shown again: under Blocked, to be unblocked.
   *
   * **With an option, one step in this order**: their groups first, while the
   * link is still there to carry the change; then the block; then what is
   * kept of them, when nothing of theirs can arrive any more.
   * @param user_id The contact to block, as currently listed.
   * @param options What goes with them; nothing by default, a block can be undone and a deletion cannot.
   */
  void blockUser( VNumber user_id, BlockOptions options = {} );

  /**
   * @brief Reverses a previous blockUser() -- this peer may connect again from now on.
   *
   * A no-op if user_uuid names no currently blocked peer. Takes the peer's
   * own QUuid, not a VNumber: a block is expected to outlive the blocked
   * peer's User row, so unblocking must work independently of whether that
   * row still exists -- blockedUsers() is exactly what a "manage blocked
   * contacts" UI would list to get this uuid from in that case.
   *
   * Their inactive days start again today: they went on counting while
   * blocked, and the next removeInactiveUsers() would hide them.
   * @param user_uuid The peer's own persistent identity, as recorded by blockUser().
   */
  void unblockUser( const QUuid& user_uuid );

  /**
   * @brief Reports whether user_uuid is currently blocked.
   *
   * The single check resolveIncomingPeerIdentity() applies to every
   * incoming and outgoing identity announcement, network or Bluetooth
   * alike -- see that method's own comment.
   */
  [[nodiscard]] bool isUserBlocked( const QUuid& user_uuid ) const;

  /**
   * @brief Returns every currently blocked peer, most recently blocked first.
   *
   * Backs a future "manage blocked contacts" console command/UI screen --
   * see BlockedUser's own class comment for why each entry carries a name
   * snapshot rather than requiring a live User row.
   */
  [[nodiscard]] QList<BlockedUser> blockedUsers() const;

  /**
   * @brief Requests an outbound connection to network_address -- the manual "+" flow's own action.
   *
   * A thin, semantically distinct wrapper around the exact same
   * directConnectRequested() signal onGossipMessageReceived() already
   * emits for a gossip-reported peer -- NetworkManager::connectToAddress()
   * neither knows nor cares which UI action or internal trigger asked for
   * this, so no new NetworkManager-side plumbing is needed, only a
   * clearer name at the Core boundary for this specific caller. Otherwise
   * fire-and-forget: the real feedback is userConnected() once identity
   * actually resolves, same as every other connect path. Once that
   * resolves, onPeerConnected()'s own `!via_discovery` persistence covers
   * "remember this for next launch"; this method itself needs no separate
   * save step.
   *
   * **Deliberately refused, never held, before the network is started**
   * (isNetworkStarted()): before ServiceHost has wired
   * directConnectRequested() to a NetworkManager the signal has no
   * receiver, and holding the request until then would be network
   * activity nobody can see coming. The caller tells its user why (the
   * console's `networkNotStarted` code, the "+" screen's own line).
   * @param network_address The host:port a user typed into SearchUsersScreen.qml.
   * @return False if refused because the network is not started (nothing was emitted); true if the dial was asked for.
   */
  [[nodiscard]] bool connectToKnownAddress( const NetworkAddress& network_address );

  /**
   * @brief connectToKnownAddress() for a host given by address or by name -- what the "+" screen and the console's `connect_to_address` actually take.
   *
   * A name is looked up on the network thread (NetworkManager::connectToHost());
   * once connected, the name is saved with the address it resolved to and
   * looked up again at the next start. A name that resolves to nothing
   * usable comes back as onHostNotFound(). Refused, never held, before the
   * network is started, exactly like connectToKnownAddress().
   * @param endpoint The host as typed (HostEndpoint::fromString()); a port of 0 means the default listening port.
   * @return False if refused because the network is not started (nothing was emitted); true if the dial was asked for.
   */
  [[nodiscard]] bool connectToHost( const HostEndpoint& endpoint );

  /**
   * @brief Starts a connection test of endpoint: the "+" screen's **Test connection** and the console's `test_connection`.
   *
   * The test dials the host once (NetworkManager::startConnectionTestDial()),
   * asks the BeeBEEP it reaches how it sees us and whether it can dial us
   * back, and closes its link when it is over; connectionTestStepsChanged()
   * says every step as it completes, connectionTestFinished() the end.
   * The steps and the cause are read from connectionTestRunner().
   * **One at a time**: the screen has one result list.
   * @param endpoint The host as typed; a port of 0 means the default listening port.
   * @param refusal Optional; set when nothing was started: "invalidAddress", "networkNotStarted" or "connectionTestRunning".
   * @return The test's id; a null uuid when refused.
   */
  [[nodiscard]] QUuid startConnectionTest( const HostEndpoint& endpoint, QString* refusal = nullptr );

  /** @brief The connection test's state: the running (or last) test's steps and cause, and the answers this node owes. */
  [[nodiscard]] inline const ConnectionTestRunner& connectionTestRunner() const noexcept;
  /** @brief The same, for ServiceHost to hand it what the network thread reports. */
  [[nodiscard]] inline ConnectionTestRunner& connectionTestRunner() noexcept;

  /**
   * @brief Records whether directConnectRequested() is wired to a live NetworkManager right now -- see connectToKnownAddress().
   *
   * Set by ServiceHost::startNetworkThread() right after its wiring, and
   * cleared by ServiceHost::stopNetworkThread() before the teardown; a
   * restart does both synchronously, so no request ever sees the gap.
   * @param started True once the wiring exists, false once it is going away.
   */
  void setNetworkStarted( bool started ) noexcept;

  /** @brief True while directConnectRequested() has a NetworkManager to reach -- see setNetworkStarted(). */
  [[nodiscard]] bool isNetworkStarted() const noexcept;

  /**
   * @brief Raises a Notification::Type::System event carrying text, on behalf of a subsystem Core itself doesn't own and so cannot detect anything about directly (e.g. ServiceHost noticing disk space recovered).
   *
   * Core stays the sole place that actually constructs a Notification,
   * so an external caller with something worth surfacing to a human goes
   * through this rather than being handed the means to build one itself.
   * @param text The event in words: English in the log and on the console, translated where the interface shows it (TranslatableText).
   */
  void raiseSystemNotification( const TranslatableText& text );

public slots:
  /**
   * @brief Recognizes or creates the peer behind peer_uuid, then answers via identityResolved().
   *
   * A peer_uuid matching the local user's own uuid is rejected (ID_INVALID)
   * as a self-connection (e.g. a loopback/NAT reflection), never turned
   * into a "user". Otherwise the static key the link proved is judged
   * against the pinned one (judgeProvenKey()) before the answer; the
   * connection stays open whatever the verdict.
   *
   * @param peer_uuid The peer's own persistent identity, as its Identity proof carried it.
   * @param peer_static_key The static key the link's handshake proved; empty only where a manager proves none (a test fixture), which judges nothing.
   * @param connection Opaque token, passed back unchanged to identityResolved().
   * @param peer_run_id The run id the peer's Hello carried (empty from a build before it): our uuid and key under another run id is a copy of this installation (identityInUseKindOf()).
   * @param peer_address Where the link comes from: an identity this node has not met spends from that host's pace (SmartNewIdentityPace), refused past it; null spends nothing (a fixture).
   */
  void onIdentityResolutionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, Connection* connection,
                                      const QByteArray& peer_run_id = QByteArray(), const QHostAddress& peer_address = QHostAddress() );

  /**
   * @brief Bluetooth-transport counterpart of onIdentityResolutionRequested(), answering via bluetoothIdentityResolved() instead.
   *
   * Same recognize-or-create logic either way (both funnel through the
   * same private helper) -- the two stay separate slots only because the
   * opaque connection token's real type differs per transport
   * (BluetoothConnection* here, Connection* there), not because the
   * identity logic itself does.
   * @param peer_uuid The peer's own persistent identity, as its Identity proof carried it.
   * @param peer_static_key The static key the BLE link's handshake proved -- judged as an in-person exchange.
   * @param connection Opaque token, passed back unchanged to bluetoothIdentityResolved().
   * @param peer_run_id The run id the peer's Hello carried -- see onIdentityResolutionRequested().
   */
  void onBluetoothIdentityResolutionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, BluetoothConnection* connection,
                                               const QByteArray& peer_run_id = QByteArray() );

  /**
   * @brief BluetoothManager::recognitionRequested(): a link no search opened, this side its acceptor -- disclosed only to someone allowed to recognise this device.
   *
   * Allowed: a user row whose pinned E2E key is the static key the link
   * proved, not blocked, and in the set allowed to recognise this device.
   * Then it goes on as onBluetoothIdentityResolutionRequested(); anyone
   * else is answered ID_INVALID, which closes the link with this side
   * unnamed -- no row is made for them.
   *
   * **A stranger's** (BluetoothLinkStart::Stranger, the peer's own XX, a
   * search's): with BluetoothRecognisedBy::Everyone anybody not blocked goes
   * on the ordinary way, as when this side searches.
   *
   * **Our own dial's** (BluetoothLinkStart::Us): the pinned key and the
   * block decide, never who may recognise this device -- whoever writes to
   * a person has chosen to reach them, and the dial has said who we are.
   */
  void onBluetoothRecognitionRequested( const QUuid& peer_uuid, const QByteArray& peer_static_key, BluetoothConnection* connection,
                                        const QByteArray& peer_run_id = QByteArray(), BluetoothLinkStart started_by = BluetoothLinkStart::Peer );

  /**
   * @brief Another installation presents this one's identity: a link refused for it (with the key it proved), or a peer's Bye saying so (no key).
   *
   * Told at most once per token, and per place for a Bye, in a session:
   * identityInUseElsewhere(). **Deliberately both sides**: the side that
   * refuses says why in its Bye, so the other one hears it even when it
   * closes first.
   * @param token What tells one other installation from another: the key it proved, and for a copy of this one that key with its run id (identityInUseTokenOf()); empty when its Bye told.
   * @param where Where it is: an address, or "Bluetooth".
   * @param kind Another key, or a copy of this installation under another run id.
   */
  void onIdentityInUseSeen( const QByteArray& token, const QString& where, IdentityInUseKind kind = IdentityInUseKind::OtherKey );

  /** @brief Our ids now, per scope (NetworkManager::ownAnnounceIdsChanged()): every linked peer is told them again (postAnnounceBinding()). */
  void onOwnAnnounceIdsChanged( const QList<OwnAnnounceScope>& scopes );

  /**
   * @brief Sets this process's run id, compared with a peer's to tell a copy of this installation from a self-connection.
   *
   * ServiceHost gives it ProcessRunId::value() before the network starts;
   * empty (a test that sets none) never calls anyone a copy.
   */
  void setLocalRunId( const QByteArray& run_id );

  /**
   * @brief BluetoothManager::meshEnvelopeReceived(): an envelope the mesh carried here, whoever it is for.
   *
   * Only a contact's opens: one pinned, not blocked, as on the LAN. Their
   * text becomes a row of their private chat by the LAN's own path
   * (acceptReceivedChatMessage()), marked isOverMesh() and acknowledged
   * over the mesh as well as over the LAN; their ack marks our messages
   * Delivered. A stranger's, a beep and a presence are dropped here.
   */
  void onMeshEnvelopeReceived( const QByteArray& envelope, int hops_left );

  /**
   * @brief BluetoothManager::presenceRead(): whose presence it is, answered with bluetoothBeaconOwnerResolved().
   *
   * **Every user with a pinned key is tried, blocked ones excluded**:
   * recognising is passive, so a contact's beacon id is recognised however
   * the relationship stands; who may recognise this device is the other
   * side's choice.
   */
  void onBluetoothPresenceRead( const QByteArray& key, const QByteArray& presence, int rssi );

  /** @brief BluetoothManager::nearbyHeard(): owner's Nearby claim added or renewed for bluetoothNearbyLeaseSecs; nearbyHeard() when it is new. */
  void onBluetoothNearbyHeard( const QUuid& owner, const QByteArray& key, int rssi );
  /** @brief BluetoothManager::linkPersonNearby(): as onBluetoothNearbyHeard() with no beacon, only while static_key is owner's pinned key. */
  void onBluetoothLinkPersonNearby( const QUuid& owner, const QByteArray& static_key );

  /** @brief BluetoothManager::contactDialFailed(): logged; a contact with messages waiting is dialed again the next time they are heard. */
  void onBluetoothContactDialFailed( const QUuid& owner );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Legacy-bridge counterpart of onIdentityResolutionRequested(), answering via legacyIdentityResolved().
   *
   * A legacy peer otherwise reaches Core through NetworkManager's ordinary
   * signals, as a network peer with no dialable address.
   * **Refused (ID_INVALID) when isLegacyIdentityRefused()**: whichever road
   * the directory took to the uuid -- a uuid written as the hash, the
   * account and domain, or the hash itself -- the answer is about the
   * resolved uuid.
   * **Our own uuid is a 5.x open with our profile**: the old client of this
   * person, here or on another computer of the network with the same account
   * and domain. Refused as a self-connection, and said once per run
   * (legacyOwnProfileSeen()): with both open, colleagues see one person with
   * two links and may reach the wrong one.
   * @param peer_uuid The uuid the bridge derived for the old peer.
   * @param connection Opaque token, passed back unchanged to legacyIdentityResolved().
   * @param peer_address Where the old peer is, for the log only.
   */
  void onLegacyIdentityResolutionRequested( const QUuid& peer_uuid, LegacyConnection* connection, const NetworkAddress& peer_address = NetworkAddress() );

  /**
   * @brief Marks user_id as a legacy peer once the bridge made it ready: User::isLegacy() and isLegacyPeer().
   *
   * Emitted by the bridge right before the ordinary onPeerConnected() for
   * the same peer, which carries no address; its dialable legacy address
   * is the bridge's to save (`beelegacy.db`), never a native known
   * address. Also drops every relay route through the peer: an old client
   * cannot carry a Relay envelope. A peer reached on a private network is
   * promoted to Contact here (promoteToContactOnPrivateNetwork()), since
   * the onPeerConnected() that follows has no address to judge by.
   * @param user_id The legacy peer, its identity already resolved.
   * @param network_address The address the bridge reached the peer at; only read for the private-network promotion.
   * @param sends_receipts False for a 5.x that never acknowledges a message (5.8.4, 5.8.5: old protocol below 93).
   */
  void onLegacyPeerConnected( VNumber user_id, const NetworkAddress& network_address = NetworkAddress(), bool sends_receipts = true );

  /**
   * @brief The bridge's link to user_id went down: its BeeBEEP 5.x is no longer online from where it was.
   *
   * Only the review of first keys reads it (firstKeysToConfirm()); the
   * user's own state follows onPeerDisconnected(), which comes too.
   */
  void onLegacyPeerDisconnected( VNumber user_id );

  /**
   * @brief Knows the users the bridge last met as old-generation peers as legacy peers while they are offline (isLegacyPeer()).
   *
   * **Not under the dial's filters**: a blocked 5.x contact is still a 5.x
   * contact, and marking dials nothing (isAddableToGroup() refuses it on its
   * own). Skipped: a uuid this installation holds no user for. **The
   * directory is the one judge**: it already left out a user proven native
   * since its last HELLO; a pinned E2E key is not asked, since a contact
   * who tried 6.x and went back to 5.x keeps it. Emits legacyPeersChanged()
   * once, at the end, when at least one user was not known as legacy yet.
   * @param user_uuids LegacyDirectory::oldGenerationPeerUuids(), forwarded by NetworkManager::legacyKnownPeersLoaded().
   */
  void onLegacyKnownPeersLoaded( const QList<QUuid>& user_uuids );

  /**
   * @brief Marks not sent whatever still waits for users no 5.x installation can be named for (LegacyDirectory::leftToNobody()).
   *
   * An earlier version knew a 5.x user by the account, so several people of
   * one account name were one user here: what was written to the name shown
   * could reach another of them. Said once, at the first start after it.
   */
  void onLegacyUsersLeftToNobody( const QList<QUuid>& user_uuids );

  /** @brief The account uuids that name more than one 5.x person, all of them (a null one among them: any account may): from now on see isLegacyMemberInDoubt(), and the group copies that waited for such a member are withdrawn. */
  void onLegacySharedAccountsKnown( const QList<QUuid>& account_uuids );

  /** @brief native_uuid is the 5.x person of legacy_uuid, upgraded: the Contact considerLinkSuggestion() names, whatever either is called. */
  void onLegacyUpgradedInstallationMet( const QUuid& native_uuid, const QUuid& legacy_uuid );

  /**
   * @brief Dials, with the old protocol, the addresses the bridge saved in earlier runs, under loadSavedKnownAddresses()'s filters.
   *
   * The filters (a user this installation knows, not blocked) stay here, in
   * one place for native and legacy rows; the rows themselves live in
   * `beelegacy.db`. legacyConnectRequested() is emitted for each dialed
   * row's address. **Marks nothing**: a saved address is already one of
   * the facts behind onLegacyKnownPeersLoaded(), emitted before it, and a
   * row whose user upgraded since is still dialed (the old port may answer
   * natively, NetworkManager then forgets it) without making it a 5.x
   * peer.
   * @param addresses The rows LegacyManager loaded, forwarded by NetworkManager::legacyKnownAddressesLoaded().
   */
  void onLegacyKnownAddressesLoaded( const QList<KnownAddress>& addresses );

  /**
   * @brief The legacy file transfer engine's report of a state change: Requesting, Transferring, Paused, Failed or Canceled.
   *
   * For a Receive row the active transfer was created by
   * activateReceiveTransfer() on accept, flagged legacy; for a Send row it
   * is created here from the offer kept resident by finishSendingFile(),
   * or, after a restart, from a database lookup -- a report that arrives
   * meanwhile is kept and applied once the row is resident.
   */
  void onLegacyFileTransferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state );

  /** @brief The engine's report of bytes on disk (Receive) or confirmed by the old peer (Send): progress and, at the usual interval, the checkpoint. */
  void onLegacyFileTransferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, qint64 bytes_transferred );

  /**
   * @brief The engine moved every byte: local_path is the complete partial (Receive) or the source (Send).
   *
   * A received file goes through finishReceivedFile() -- the voice
   * vault or the move to Downloads -- with no content-hash
   * verification: the row's hash is the old metadata hash, never the
   * bytes'. A sent file goes through finishSentFile() as a fully
   * acknowledged native one would.
   */
  void onLegacyFileTransferCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QString& local_path );

  /**
   * @brief The WAV a 5.x will be given for message_id's voice note is known: its offer goes to every 5.x whose queue waited for it, and those queues drain.
   *
   * Answers legacyVoiceFactsRequested(). An empty wav_sha256 is a note
   * that does not decode: it is offered as recorded. An answer for a wait
   * already given up (c_legacyVoiceFactsTimeoutMs) is ignored.
   * @param wav_size The WAV's size in bytes; c_legacyVoiceTooLong for a note longer than a 5.x shows, offered as an ordinary file.
   * @param wav_sha256 The WAV's SHA-256; empty when none could be made.
   */
  void onLegacyVoiceFactsReady( const QUuid& message_id, qint64 wav_size, const QByteArray& wav_sha256 );

  /**
   * @brief A 5.x's voice note, downloaded into memory, is whole: converted to Opus when a converter is there (legacyVoiceConversionRequested()), then vaulted.
   *
   * **The 5.x's last chunk waits for the vault** (legacyVoiceReceiveSettled()
   * once onVoiceMessageCachePersistCompleted() answers): a crash in between
   * leaves the 5.x offering it again, never a note confirmed that nobody
   * holds. The vault key stays the row's identity (the old offer's metadata
   * hash, which the receive dedup matches a 5.x's re-offer by), whatever
   * bytes it holds. **The conversion is waited for at most
   * c_legacyVoiceConversionTimeoutMs**: past it the bytes are vaulted as
   * they came, one warning, and a late answer is ignored -- a converter that
   * never answers never leaves the 5.x unconfirmed.
   */
  void onLegacyVoiceReceivedInMemory( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& bytes );

  /**
   * @brief Answers legacyVoiceConversionRequested(): bytes are the Opus note when converted, else the 5.x's bytes as they came, which are kept as they are.
   *
   * An answer to no conversion still waited for (given up at
   * c_legacyVoiceConversionTimeoutMs) is ignored.
   * @param waveform The converted note's bars; empty when not converted.
   * @param duration_ms The converted note's length; 0 when not converted.
   */
  void onLegacyVoiceConverted( const QUuid& message_id, const QByteArray& bytes, bool converted, const QByteArray& waveform, qint64 duration_ms );

  /**
   * @brief Marks the announcing ChatMessage of an attachment delivered to a legacy peer, on the engine's Send completion.
   *
   * A legacy peer sends no BEE-RECV for a BEE-FILE: the old protocol
   * treats a transfer as done when the receiver's byte count reaches the
   * file size, so that completion is the only delivery signal an
   * attachment-only message ever gets. Without this it would stay Sent
   * and retryUnacknowledgedChatMessages() would re-enqueue it forever
   * (the translator then drops it, so nothing reaches the wire, but the
   * message never shows Delivered). A message that also carried text was
   * already delivered by its BEE-CHAT's DeliveryAck, so its entry is
   * usually gone by here and this is a no-op.
   */
  void markLegacyAttachmentDelivered( const QUuid& message_id, VNumber peer_id );

  /**
   * @brief Whether this installation talks to old BeeBEEP 5.x peers (`[Network] LegacyBridgeEnabled`).
   *
   * A bare Core with no mp_settings reports the setting's own default (on),
   * same shape as panicModeEnabled().
   */
  [[nodiscard]] bool legacyBridgeEnabled() const;

  /**
   * @brief Persists whether the bridge is on and applies it live: legacyBridgeEnabledChanged(), then a network restart.
   *
   * ServiceHost::startNetworkThread() creates the bridge from its own flag,
   * so CoreServices forwards legacyBridgeEnabledChanged() to
   * ServiceHost::setLegacyBridgeEnabled() and the restart this call then
   * requests (restartNetworkServices()) rebuilds NetworkManager with or
   * without the bridge. Every peer drops with the restart, as for a
   * network password change.
   * @return True if the value actually changed; a no-op otherwise, and always without mp_settings.
   */
  bool setLegacyBridgeEnabled( bool enabled );

  /**
   * @brief Adds the users an old installation's import brings, leaving every user this installation already knows as it is.
   *
   * Each new user gets a fresh VNumber, stays offline and is persisted
   * through userUpdated(). Its profile carries no lastModified, so the
   * user's own identity replaces it the first time they connect.
   * @param users Users with a uuid and no VNumber; the local user, a null uuid and anyone blocked (whose row may be gone) are skipped.
   * @return How many were added.
   */
  int importLegacyUsers( const QList<User>& users );

  /**
   * @brief Adds the groups an old installation's import brings, leaving every group this installation already knows as it is.
   *
   * Applied like a group snapshot seen for the first time (GroupManager
   * trusts first contact), then persisted through groupUpdated(). Members
   * not known yet become placeholder users, as for any snapshot; call
   * importLegacyUsers() first so they have their names.
   * @return How many were added.
   */
  int importLegacyGroups( const QList<GroupPayload>& groups );

  /**
   * @brief Fills the local profile from an old installation, only where the new one is still empty, and sets the avatar only when there is none.
   * @return True if anything changed.
   */
  bool importLegacyLocalProfile( const UserProfile& profile, const QByteArray& avatar_png );

  /**
   * @brief Sets an old installation's circles, only while this one has none and the administrator's rc does not set them.
   * @return True if they were set.
   */
  bool importLegacyCircles( const CircleList& circles );
#endif

  /**
   * @brief Marks user_id reachable over the network transport, running the real "peer just connected" logic only on the first transport to do so.
   *
   * Enqueues this tick's proactive post-authentication announcements
   * (UserPreferences, UserIdentityRequest,
   * UserProfileRequest/UserAvatarRequest, a Group snapshot per shared
   * CustomGroup) and persists network_address for a future restart when
   * persistKnownAddress() says it is worth it. A peer reachable over
   * *both* network and Bluetooth at once only ever runs this once, on
   * whichever transport connects first (see
   * onBluetoothPeerConnected()).
   *
   * **A peer held until judged** (setHoldsPeersUntilJudged()) only has its
   * arrival kept here, and our preferences sent on the link: all of the
   * above runs when its circles say it is in sight (admitPeer()).
   * @param user_id Numeric id of the now-connected peer.
   * @param network_address The peer's own dialable NetworkAddress.
   * @param was_outbound_dial True if this side dialed out to reach the peer; false if this side merely accepted an inbound connection from it.
   * @param via_discovery True if this installation's own broadcast/multicast discovery is what found this peer. Defaulted to false for every pre-existing caller.
   * @param dialed_for_queued_messages True when the connection is our own dial asked for messages queued toward the peer (NetworkManager::peerConnected()): SmartOutbox then lets the queue leave at once.
   * @param dialed_host_name The host name our dial looked network_address up from; saved with it, so the next start dials the name.
   * @param dialed_by_hand True when the person asked for our dial (DialReason::Manual): the address is saved as typed by hand, never to expire by age.
   * @param dialed_for_unicast_announce True when our discovery dial answered an Announce sent to one of our own addresses: saved although via_discovery.
   */
  void onPeerConnected( VNumber user_id, const NetworkAddress& network_address, bool was_outbound_dial, bool via_discovery = false,
                        bool dialed_for_queued_messages = false, const QString& dialed_host_name = QString(), bool dialed_by_hand = false,
                        bool dialed_for_unicast_announce = false );

  /**
   * @brief A later link to a peer already online (NetworkManager::peerLinkJoined()): its address saved when persistKnownAddress() says it is worth it.
   *
   * **The race of two dials**: the person dials a peer while the peer dials
   * back for the Announce that went with it; whichever link is first, the
   * other may be the one worth remembering (typed by hand, or inbound).
   * @param user_id The peer.
   * @param network_address The peer's own address on this link.
   * @param via_discovery As onPeerConnected()'s.
   * @param dialed_for_unicast_announce As onPeerConnected()'s.
   * @param dialed_host_name As onPeerConnected()'s.
   * @param dialed_by_hand As onPeerConnected()'s.
   */
  void onPeerLinkJoined( VNumber user_id, const NetworkAddress& network_address, bool via_discovery, bool dialed_for_unicast_announce,
                         const QString& dialed_host_name, bool dialed_by_hand );

  /** @brief Persists a Bluetooth IK message 1's stamp beside the pinned key it opened from (BluetoothManager::helloStampAdmitted()): a replay is refused after a restart too. */
  void onBluetoothHelloStampAdmitted( const QByteArray& static_key, quint64 stamp );

  /**
   * @brief Marks user_id reachable over Bluetooth, running the same "peer just connected" logic as onPeerConnected() only on the first transport to do so.
   *
   * Held until judged as onPeerConnected() says.
   * @param user_id Numeric id of the now Bluetooth-reachable peer.
   */
  void onBluetoothPeerConnected( VNumber user_id );

  /**
   * @brief Marks user_id no longer reachable over the network transport, running the real "peer went offline" logic only once *no* transport can reach it anymore.
   *
   * A peer whose network connection drops while still reachable over
   * Bluetooth (or vice versa, see onBluetoothPeerDisconnected()) is not
   * offline -- marking it so here regardless would be wrong the same way
   * double-announcing a connect would be. See onPeerConnected()'s own
   * comment on the shared reachability bookkeeping this funnels through.
   */
  void onPeerDisconnected( VNumber user_id );

  /** @brief Records a link to user_id reported by NetworkManager::linkUp() or BluetoothManager::linkUp(), which may become its primary (PeerLinkTable). */
  void onPeerLinkUp( VNumber user_id, const PeerLink& link );

  /** @brief Forgets a link reported down by NetworkManager::linkDown() or BluetoothManager::linkDown(); the best remaining link, if any, becomes the primary. */
  void onPeerLinkDown( VNumber user_id, quint64 link_id );

  /**
   * @brief user_id closed a link on our declaration (its Bye OutOfSight): remembered with its own, to be dialed when our circles change.
   *
   * Each side judges only whether it accepts the other, so a peer we accept
   * may refuse us; its link going is then kept as one we refused would be.
   */
  void onPeerRefusedOutOfSight( VNumber user_id );

  /**
   * @brief uuid's key old_key was replaced: what it declared out of sight under it cannot be judged again -- dialed once, its new link judging afresh.
   */
  void redialOutOfSightAfterKeyChange( const QUuid& uuid, const QByteArray& old_key );

  /** @brief A manual dial kept failing until its backoff reached the cap (NetworkManager::manualDialGaveUp()): says so, as manualDialGaveUp(). */
  void onManualDialGaveUp( const NetworkAddress& network_address );

  /**
   * @brief A host name resolved to no address worth dialing (NetworkManager::hostNotFound()).
   *
   * **Said only when the user asked** (DialReason::Manual): hostNotFound(),
   * which the "+" screen shows under its field and the console as an event
   * -- the answer to what the person just did, where they did it, never a
   * notification; a saved name or a beehosts.ini line that does not resolve
   * at start is only logged -- the computer it names may simply be off its
   * network today.
   */
  void onHostNotFound( const QString& host_name, DialReason reason );

  /** @brief NetworkManager::hostLookedUp(): passed on as manualHostLookedUp() for a dial the user asked for, the only one somebody waits on. */
  void onHostLookedUp( const QString& host_name, const NetworkAddress& network_address, DialReason reason );

  /** @brief The database removed a cleared chat's messages (clearChat()): what only a message's uuid names is forgotten, a transfer still running for one of them cancelled. */
  void onChatMessagesRemoved( VNumber chat_id, const QList<QUuid>& message_uuids );

  /**
   * @brief The database removed these transfers' rows with their messages: an offer is forgotten, a download left half done loses its part.
   *
   * Nothing is sent: this copy alone goes. **The rows as they were read before
   * going**, since the part's path is in them alone; whatever its state but
   * Completed, whose file is the person's: a link that closes while the
   * database answers leaves a row not yet marked paused.
   */
  void onTransfersRemoved( const QList<FileTransferRecord>& transfers );

  /**
   * @brief A batch of a sweep is deleted: memory is put right, chatMessagesExpired() said, the next batch asked for.
   * @param sweep_id As dueMessagesSweepRequested(): a sweep replaced by a newer one asks for nothing more.
   * @param batch What went.
   */
  void onDueMessagesSwept( quint64 sweep_id, const MessageRetentionBatch& batch );

  /** @brief NetworkManager::connectionTestLookedUp(): where the address lies among our own networks is added here, then ConnectionTestRunner::noteLookedUp(). */
  void onConnectionTestLookedUp( const QUuid& test_id, const QList<QHostAddress>& addresses, const NetworkAddress& chosen, bool is_this_device );
  /** @brief NetworkManager::connectionTestAlreadyConnected(), with the peer's version as its preferences said it. */
  void onConnectionTestAlreadyConnected( const QUuid& test_id, VNumber user_id, quint64 link_id );
  /** @brief NetworkManager::connectionTestDialed(), with the peer's version as its preferences said it. */
  void onConnectionTestDialed( const QUuid& test_id, VNumber user_id, quint64 link_id, qint64 connect_msecs );

  /**
   * @brief Saved rows no unicast Announce will reach (NetworkManager::savedAddressesNotAnnounced()): dialed now, out of loadSavedKnownAddresses()'s wait.
   *
   * **The wait buys nothing without an Announce**: it exists for an answer
   * to cancel a dial, and with discovery off, no discovery socket of the
   * row's family or the row past the run's cap nothing can answer. A row
   * the wait no longer holds (already dialed, another start) is ignored.
   * @param rows The rows, as loadSavedKnownAddresses() passed them.
   */
  void onSavedAddressesNotAnnounced( const QList<KnownAddress>& rows );

  /**
   * @brief The saved-addresses run sent its last Announce (NetworkManager::savedAddressesAnnounced()): loadSavedKnownAddresses()'s wait for the answers starts.
   *
   * **Counted from the last Announce, not from the request**: the run is
   * paced and a start's opens after a random delay, so a wait counted from
   * the request could dial a peer before its Announce left -- the SYN a
   * healthy network must never pay. Every row has had at least
   * `knownAddressDialWaitMsecs` to answer; the first ones a little more.
   * Only the first after a start counts; a restart's or a search's run
   * changes nothing.
   */
  void onSavedAddressesAnnounced();

  /**
   * @brief A search's own-subnet run finished (NetworkManager::ownSubnetRunEnded()): kept as unansweredRunAddresses().
   * @param addresses The addresses it asked.
   * @param answered Those that answered meanwhile.
   */
  void onOwnSubnetRunEnded( int addresses, int answered );

  /**
   * @brief The network thread says how far the search's addresses are (NetworkManager::searchRunProgressed()).
   *
   * When our own network changed meanwhile, the new one is asked instead,
   * **at searchDistance()**, never at the farther one a single search was
   * given: that was asked for the network left behind.
   */
  void onSearchRunProgressed( const SearchRunProgress& run );

  /**
   * @brief An Announce the network thread accepted (NetworkManager::announceHeard()): a Broadcast claim in the lease table, for whoever its id is bound to.
   *
   * **Whose it is, only a link says** (onAnnounceBindingReceived()): an
   * Announce names nobody. An id no link bound earned its dial on the
   * network thread and nothing more here; it is kept a claim's time
   * (c_unboundAnnouncesMax at most), so the link that binds it has its
   * claim at once. **No user row is created**, and nothing here touches
   * User::Status. While another installation of our identity is shown,
   * an Announce from its host keeps that alive (keepIdentityInUseHeardFrom()).
   *
   * **Sight before the claim**: an Announce out of sight of our circles
   * (CircleSight on its tokens) earns no claim, and the claim its id
   * held ends as at its Bye (announcesOutOfSight); either way what it
   * declared is kept in m_circlesHeard.
   */
  void onAnnounceHeard( const HeardAnnounce& heard );

  /**
   * @brief A Bye the network thread verified under its own id (NetworkManager::byeHeard()): a departure only when a link bound that id.
   *
   * Bound, its id's Broadcast claim ends now and byeReceived() follows
   * (then leaseExpired() if no claim is left). Unbound, it withdrew a
   * claim nobody named.
   */
  void onByeHeard( const QByteArray& id, quint64 counter );

  /** @brief Nobody is at network_address any more (NetworkManager::addressClaimVoided()): its Broadcast claims are void until the next accepted Announce. */
  void onAddressClaimVoided( const NetworkAddress& network_address );

  /** @brief Our dialer's attempt toward network_address ended without a handshake (NetworkManager::dialEndedWithoutHandshake()): every uuid heard there and still unreached is due one request for a route -- SmartHeardUnreached. */
  void onDialEndedWithoutHandshake( const NetworkAddress& network_address );
  /** @brief NetworkManager::dialFailedOnTheWire(): a peer heard at network_address and not reached is said once per run as a warning, naming a firewall on its side or a network keeping devices apart. **One nobody ever linked** has no lease, so no name: "somebody", once per host, unless a link with that host stands. */
  void onDialFailedOnTheWire( const NetworkAddress& network_address, const QString& outcome );
  /** @brief NetworkManager::inboundLinkUp(): a peer of a joined network came in -- FirewallWatcher::noteInboundLink() with how many networks this machine is on. */
  void onInboundLinkUp( const QHostAddress& peer_host, const QHostAddress& local_host );

  /** @brief Folds a round-trip sample from NetworkManager::linkRttMeasured() into the link's smoothed RTT; onTickEvent() then lets a clearly faster link of the same class take over as primary (PeerLinkTable::onTick()). */
  void onPeerLinkRttMeasured( VNumber user_id, quint64 link_id, int rtt_msecs );

  /**
   * @brief One link to user_id has stopped answering (NetworkManager::linkNotResponding(), BluetoothManager's own).
   *
   * **A link failing is not a user failing**: c_maxLinksPerPeer allows
   * several links to one peer, and the probe fails on whichever link a
   * message went out over while another may be reading perfectly well.
   * The user is reported only when every one of its links has stopped.
   * **Which links answer is PeerLinkTable's own state**, not Core's:
   * that is the class that elects the primary, and all three of its
   * elections have to honour it -- see
   * PeerLinkTable::setLinkAnswering().
   */
  void onPeerLinkNotResponding( VNumber user_id, quint64 link_id );

  /** @brief One link to user_id has said something again; the user stops being "not responding" as soon as any link does. */
  void onPeerLinkRespondingAgain( VNumber user_id, quint64 link_id );

  /**
   * @brief NetworkManager::connectionProblemsChanged(): our own side of interface_name went into, or out of, "connection problems".
   *
   * SmartSilenceJudge's "me": nobody is reported as not responding
   * meanwhile -- the network thread holds those reports -- and while any
   * interface is in it, **no relay path is tried and no dial is requested
   * for queued messages**: both go out over the interface that failed.
   * Queued messages stay queued; nothing goes on the wire and no
   * connection is closed because of it.
   */
  void onLocalConnectionProblemsChanged( const QString& interface_name, bool has_problems );

  /**
   * @brief NetworkManager::peerSuspected(): we are sure user_id stopped answering us, and that our side works -- tell its groups' other members ("please check X").
   *
   * Adds the group half of question 8's safe case to the network's:
   * user_id is not responding on every link, and a ChatMessage of ours in
   * a group went to it over a direct link and is still unacknowledged. The
   * members of those groups online over a native direct link right now
   * get one PeerCheck each -- SmartPeerCheck picks them, at most
   * hintMaxRecipients, once per episode. **Deliberately not through
   * SmartOutbox**: sent on the link at once (sendMessageRequested()) or
   * not at all, since a hint that waits is worthless; counted in
   * NetworkStats::notePeerChecksSent(). A private chat has no other member.
   */
  void onPeerSuspected( VNumber user_id );

  /**
   * @brief Caches NetworkManager's newly (re)bound TCP listen port and persists it as next run's preferred one.
   *
   * Wired (AutoConnection) to NetworkManager::listeningStarted() in
   * ServiceHost::wireCoreAndNetworkManager() -- unlike the rest of that
   * wiring this is not peer-facing, it fires once per successful start(),
   * today exactly once per process lifetime but not assumed to stay that
   * way (see NetworkManager::start()'s own three-step port fallback: a
   * future in-session rebind would fire this again, and should, since
   * whichever port actually ends up bound is what a restart should prefer
   * next). A no-op on the persistence side in a bare-Core unit test that
   * never called initializeLocalUser() (mp_settings still null) -- the
   * in-memory cache (setLocalListenPort()) still updates regardless.
   * @param listen_port The TCP port NetworkManager::start() actually bound.
   */
  void onNetworkListeningStarted( quint16 listen_port );

  /**
   * @brief Reads this installation's own LAN addresses again: changed, they go to every peer proven over Bluetooth, and every isolation remembered is forgotten.
   *
   * Called where our addresses may have moved -- the networks joined
   * changed, the network came back, the listener's port -- and by a test.
   */
  void refreshLocalLanEndpoints();

  /**
   * @brief Marks user_id no longer reachable over Bluetooth, running the same "peer went offline" logic as onPeerDisconnected() only once no transport can reach it anymore.
   * @param user_id Numeric id of the peer whose Bluetooth link just closed.
   */
  void onBluetoothPeerDisconnected( VNumber user_id );

  /**
   * @brief Dispatches an incoming application Message from an already-identified peer to its type-specific handler.
   *
   * One dedicated Message::Type and one dedicated on...Received() handler
   * per kind -- the same pattern ConnectionSocket already uses for
   * Hello/Bye/Ping/Pong -- rather than a generic catch-all type guessed
   * at by parsing its payload. Any unrecognized type is ignored here.
   *
   * **Single choke point for blocking, ahead of the dispatch itself**:
   * anything from an isUserBlocked() peer is discarded here, before any
   * type-specific handler runs, except Message::Type::Relay -- user_id
   * there is only the immediate forwarding hop, never the origin, so a
   * Relay envelope is exempted from this check and left to
   * onRelayMessageReceived(), which re-enters this same dispatch via its
   * own onMessageReceived( origin_id, inner_message ) call once the
   * envelope is unwrapped, applying this check again against the true
   * origin.
   * @param user_id Numeric id of the sending peer.
   * @param message Decoded Message, as delivered by NetworkManager::newMessage().
   * @param link_key The E2E key proved by the link it came on: what decides whether that link is in sight. Empty for a relayed message (the pinned key opened it) and for a link that proved none, a 5.x peer's (the person's own, personKeyOf()).
   */
  void onMessageReceived( VNumber user_id, const Message& message, const QByteArray& link_key = QByteArray() );

  /**
   * @brief Reacts to a well-formed post-handshake frame whose Message::Type value this build doesn't recognize, from an already-identified peer -- wired to NetworkManager::newUnsupportedMessageType() and BluetoothManager::newUnsupportedMessageType() alike, so it never knows or needs to know which transport it came over.
   *
   * A type this build does not know comes from a newer 6.x. **Counted
   * every time** (`unknownTypesReceived`), **logged and answered once**
   * per (peer, type) per run with an UnknownTypeNotice carrying our
   * appVersion, so the sender stops sending it to us.
   * onRelayMessageReceived() hands a relayed one here too, with the
   * envelope's origin as user_id.
   * @param user_id Numeric id of the sending peer.
   * @param raw_type_value The unrecognized type value actually read from the wire.
   */
  void onUnsupportedMessageTypeReceived( VNumber user_id, qint32 raw_type_value );

  /**
   * @brief Reacts to a Message::Type::PluginData from an identified peer, direct or relayed (the envelope's origin as user_id).
   *
   * Handed to PluginHost::onPluginDataReceived(), which unpacks the kind,
   * decodes the payload and applies the session rules; a drop of any kind
   * is counted (`pluginDataDropped`) and **never closes the connection**,
   * like any other decode failure.
   * @param user_id Numeric id of the sending peer.
   * @param message The PluginData message as received.
   */
  void onPluginDataReceived( VNumber user_id, const Message& message );

  /**
   * @brief Reacts to a Message::Type::LiveChannelFrame: a live session's sealed frame on the TCP fallback.
   *
   * Handed to PluginHost::onLiveChannelFrameReceived(), which gives it to
   * the session's channel: the same checks as a datagram (the token bound
   * to user_id, the seal, the replay window); a drop is counted and never
   * closes the connection.
   * @param user_id Numeric id of the sending peer.
   * @param message The frame as received.
   */
  void onLiveChannelFrameReceived( VNumber user_id, const Message& message );

  /**
   * @brief Asks user_id for its extended UserProfile fields and avatar, if it is currently online; a no-op otherwise.
   *
   * The on-demand (console/UI) entry point: sent immediately, never
   * through the tick-drained outbox, a direct response to an explicit
   * action at a specific moment. Also sent
   * automatically at connect time (see handleTransportUp()), so this
   * method exists for a UI action (e.g. re-opening
   * ContactDetailScreen.qml) to force a fresh answer sooner. **The profile
   * request carries no known timestamp**, so the peer always answers with
   * its full profile: a UserIdentity (displayName/color, sent to every
   * peer) moves the same UserProfile::lastModified() forward, and a peer
   * that became our Contact after that would otherwise see nothing newer
   * to send. This method always sends the requests; whether an answer
   * comes back depends entirely on the peer's own authorization
   * (`Privacy/ShareProfileWith`). Responses are applied by
   * onUserProfileMessageReceived()/onUserAvatarMessageReceived().
   * @param user_id Numeric id of the peer whose extended profile/avatar is being requested.
   */
  void requestUserProfileDetails( VNumber user_id );

  /**
   * @brief Drains a bounded number of recipients' outbox queues, for whichever are currently online.
   *
   * Meant to be connected to the shared tick heartbeat. Bounded per tick
   * (OutboxConfig::maxUsersDrainedPerTick) so several peers reconnecting at
   * once (e.g. this machine waking from sleep) aren't handled as one
   * burst; a recipient still offline stays queued. Sending is
   * optimistic -- `sendMessageRequested()` doesn't wait for or learn
   * actual delivery (real delivery guarantees are `ChatMessage`'s own
   * receipt-state job).
   *
   * After draining, promotes every peer connected since the last call
   * into a queued read-cursor check, deliberately one tick behind (see
   * onPeerConnected()'s own comment) so its traffic doesn't land in the
   * same tick as the connect-time announcements. Every drained message
   * is also handed to markChatMessageSentIfTracked() -- the one place
   * Core knows a queued `Message::Type::ChatMessage` is being dispatched.
   */
  void onTickEvent();

  /**
   * @brief Reacts to a real OS suspend (desktop only -- see CoreServices::onSystemSuspending()) by going offline until the resume.
   *
   * The Bye (departureRequested()), then the path NetworkMonitor's own
   * "network just disappeared" takes (disconnectAllRequested()). **Unlike a
   * lost network, dark until onSystemResumed()**: a sleeping system may
   * wake in the dark with the network up and no resume (macOS's DarkWake),
   * so the network listens to and dials nobody, Bluetooth leaves the air,
   * closes every link (bluetoothLinksCloseRequested()) and dials nobody, and
   * a returning network announces nothing. A locked
   * screen is never a suspend and never comes here.
   * @param bye_written Handed to the network with the Bye (departureRequested()); empty when nobody waits for it.
   */
  void onSystemSuspending( const std::function<void()>& bye_written = {} );

  /**
   * @brief Reacts to a real OS resume (desktop only -- see CoreServices::onSystemResumed()).
   *
   * Not purely symmetric with onSystemSuspending(): NetworkMonitor only
   * reports broadcastRequested() on a genuine offline->online *transition*,
   * which never happens if reachability stayed online throughout a brief
   * suspend (some machines keep their WiFi associated) -- yet
   * onSystemSuspending() still disconnected every peer proactively. This
   * checks NetworkMonitor's current state directly and requests a
   * broadcast immediately if it is already online, rather than waiting
   * for a transition that may never come.
   */
  void onSystemResumed();

  /** @brief Between onSystemSuspending() and onSystemResumed(): the Bye said this installation is gone, and nothing goes on the network until the resume. */
  [[nodiscard]] inline bool isSystemSuspended() const noexcept;

  /**
   * @brief Reacts to a phone or tablet app back in front after the background (CoreServices::onBroughtBackToFront()): opens our listening sockets again, then searches the LAN.
   *
   * **Deliberately both, every time**: while the app was suspended the
   * system may have reclaimed its listening sockets and broken its link to
   * the Bonjour daemon, and the peers saw it go offline; nothing would
   * bring it back but a restart (listenersReopenRequested(), then a
   * network search like the person's, whose "new here" Announce makes
   * every peer that hears it dial us, and the searching line with it).
   * **The LAN only**: a Bluetooth scan at every return to the front would
   * cost battery for a link the search does not lose. Nothing while the
   * network is down: its return does the same through
   * onNetworkOnlineStateChanged().
   */
  void onBroughtBackToFront();

  /**
   * @brief A phone's periodic wake in the background (CoreServices::onBackgroundWake()): every link asked, the silent closed, then one Announce and the saved addresses of whoever has no link.
   *
   * **Why it reaches out**: a sleeping phone sends nothing, so a desktop
   * alone never finds it again, and the keepalive's clocks stop with the
   * CPU -- after a sleep a link that died meanwhile looks as fresh as
   * before it. So the wake asks every open link at once
   * (backgroundWakeProbeRequested()); a link with no answer after
   * WakeConfig::backgroundWakeProbeMsecs is closed as dead, **with no
   * witnesses** (after a sleep the question is ours, not the network's).
   * Then, in onBackgroundWakeProbesSettled(), one Announce and the start's
   * own saved-address round for every known peer with no link -- **the
   * peers whose link the probe just closed among them**, so a link that
   * died while the phone slept is dialed again in the same wake.
   *
   * **The CPU is let go as soon as the work settles**
   * (backgroundWakeSettled()): the probes answered or timed out, the
   * saved-address round dialed, and no dial left in flight
   * (backgroundWakeDialsSettleRequested(), onBackgroundWakeDialsSettled()).
   * Holding it for WakeConfig::backgroundWakeHoldMsecs every time cost most
   * of the wake's battery; the hold stays the platform's cap.
   */
  void onBackgroundWake();

  /**
   * @brief The wake's probes are settled (NetworkManager::backgroundWakeProbesSettled()): one Announce, then the saved-address round of the peers with no link.
   * @param asked The links asked.
   * @param closed Those closed for not answering.
   */
  void onBackgroundWakeProbesSettled( int asked, int closed );

  /** @brief No dial of ours is in flight any more (NetworkManager::dialsSettled()): the open wake, its round dialed, is settled. */
  void onBackgroundWakeDialsSettled();

  /**
   * @brief Reports the outcome of persisting an incoming ChatMessage tracked via m_inbox, gating its DeliveryAck on the result.
   *
   * Looks up message_uuid in m_inbox (untracked -> logged and dropped,
   * same tolerance onChatMessageReceiptReceived() gives). Three outcomes
   * (see ChatMessageSaveOutcome): a genuine failure drops tracking
   * without acknowledging; deferred-for-low-disk-space re-tracks the
   * message as `isTemporary(true)` and still emits chatMessageAdded(),
   * just with no id/ack yet (only onDeferredChatMessageFlushed() later
   * provides those); success stamps the real id, marks
   * `isTemporary(false)`, emits chatMessageAdded(), and only then
   * enqueues the DeliveryAck. A copy of one already here, or deleted here,
   * is only acknowledged again (acknowledgeRedelivery()).
   * @param message_uuid The persisted (deferred, or genuinely failed) ChatMessage's own uuid.
   * @param outcome The database's own report -- see ChatMessageSaveOutcome's doc comment.
   */
  void onChatMessageSaved( const QUuid& message_uuid, ChatMessageSaveOutcome outcome );

  /**
   * @brief Finalizes a chat message DatabaseMain's own periodic sweep just flushed, using its own reported state as authoritative -- never m_inbox's.
   *
   * **Deliberately not** a re-invocation of onChatMessageSaved(): a
   * deferred message may have picked up further state (e.g. marked Read
   * locally) that never touched m_inbox, so trusting that map here would
   * silently regress it. A locally-sent message (ID_LOCAL_USER) reaching
   * this same path needs no DeliveryAck at all. Never bumps the unread
   * count -- already counted once, in onChatMessageSaved()'s own
   * deferred branch.
   * @param flushed_message The now-durable message, exactly as DatabaseMain reported it.
   */
  void onDeferredChatMessageFlushed( const ChatMessage& flushed_message );

  /**
   * @brief Marks a message temporary right after its fire-and-forget save was deferred, and re-emits it so the local UI can show "not saved".
   *
   * The feedback path for every chatMessageAdded() emitter *other* than
   * received-message persistence (which already has one via
   * onChatMessageSaved()) -- e.g. sendChatMessage(),
   * onChatMessagesMarkedRead(). **Guarded against its own re-entrant
   * echo**: re-emitting chatMessageAdded() re-triggers the same
   * fire-and-forget save, so a message already `isTemporary()` is
   * assumed to be that echo and dropped without re-emitting again. Also
   * syncs m_pendingDeliveryAcks' own resident copy to
   * `isTemporary(true)` so a later ack-driven re-emission doesn't
   * silently revert the "not saved" badge -- mirror sync back lives in
   * onDeferredChatMessageFlushed().
   * @param message The chat message whose fire-and-forget save just deferred, exactly as passed to chatMessageAdded().
   */
  void onChatMessagePersistenceDeferred( const ChatMessage& message );

  /**
   * @brief Applies markChatRead()'s outcome: announces what was read, acknowledges the sender(s), updates the unread count.
   *
   * Reached from ServiceHost's database-thread lambda the same
   * QMetaObject::invokeMethod( &core, &Core::onChatMessagesMarkedRead, Qt::QueuedConnection, ... )
   * shape onChatMessageSaved() already uses. **The database has already
   * marked them**: marks is what DatabaseInterface::markChatRead() answered,
   * the received messages of the chat that were unread and are now Read --
   * no message is loaded or rewritten for it. Emits
   * chatMessagesMarkedRead() once for the lot, then the per-sender
   * ChatMessageRead acknowledgment(s). An empty list (nothing was actually
   * unread) is a silent no-op, avoiding a spurious
   * unreadCountChanged(chat_id, 0). **The room of whoever is online now
   * sends no ChatMessageRead**: what is read there is this installation's
   * own business -- its unread count only.
   * @param chat_id The chat markChatRead() was called for.
   * @param marks The messages just marked Read.
   * @param at When they were read, as handed to the database.
   */
  void onChatMessagesMarkedRead( VNumber chat_id, const QList<ChatMessageReadMark>& marks, const QDateTime& at );

  /**
   * @brief Applies markMessageRead()'s outcome: announces the read and queues a batched acknowledgment for its sender.
   *
   * Reached from ServiceHost's database-thread lambda the same
   * QMetaObject::invokeMethod( &core, &Core::onMessageMarkedRead, Qt::QueuedConnection, ... )
   * shape as onChatMessagesMarkedRead(), via the round trip
   * markMessageRead() started -- marks is what
   * DatabaseInterface::markMessagesRead( { message_uuid } ) answered: the
   * message when it was a received one, unread, and is now Read (0 or 1
   * entries). Silently a no-op if empty (not found, our own message,
   * already Read -- a bubble scrolling back into view, per
   * markMessageRead()'s own doc comment) or if the message belongs to
   * another chat than chat_id.
   *
   * Otherwise: emits chatMessagesMarkedRead() for it, decrements
   * m_unreadCounts for chat_id (removing the entry entirely rather than
   * storing a 0, mirroring onChatMessagesMarkedRead()'s own convention),
   * and appends message_uuid to m_pendingReadAcks[ senderId ][ chat_id ]
   * plus resets m_pendingReadAckTicksSinceLastEvent[ senderId ] to 0 --
   * **no wire traffic sent from here**, the batching lives entirely in
   * flushPendingReadAcks(), called from onTickEvent() once that sender's
   * own counter reaches the flush threshold with no further activity in
   * between. Nothing is queued for the room of whoever is online now,
   * which sends no read receipt.
   * @param chat_id The chat markMessageRead() was called for.
   * @param message_uuid The specific message markMessageRead() was called for.
   * @param marks What the database marked Read.
   * @param at When it was read, as handed to the database.
   */
  void onMessageMarkedRead( VNumber chat_id, const QUuid& message_uuid, const QList<ChatMessageReadMark>& marks, const QDateTime& at );

  /**
   * @brief Completes sendChatMessageReaction() once ServiceHost has loaded the message.
   *
   * Applies the toggle rule (see sendChatMessageReaction()) to the loaded
   * copy, resolves the chat's participants via resolveChatParticipants()
   * -- in the room of whoever is online now, **the message's author
   * alone**, and only while the author is in it (never queued for its
   * return; nobody for our own message) -- minus every isLegacyPeer(), purges any still-queued reaction for the
   * same message from those recipients' outbox queues (a replace must
   * never be overtaken by a stale, earlier-queued set), enqueues one
   * Message::Type::ChatMessageReaction per recipient, records them as
   * ChatMessageReaction::pendingRecipientIds (or
   * ChatMessage::pendingReactionRemovalRecipientIds() for a removal) on the
   * copy kept in m_pendingReactionDeliveries, then emits
   * chatMessageReactionChanged() and chatMessageReactionPendingChanged(),
   * which ServiceHost writes as the reaction's row and its outbox rows.
   * **Deliberately never re-emits chatMessageAdded()** for a reaction --
   * see onReactionApplyLookupCompleted()'s own doc comment.
   * @param message_uuid The message, as passed to sendChatMessageReaction().
   * @param emoji The requested reaction, as passed to sendChatMessageReaction().
   * @param messages The lookup result, as loaded by DatabaseInterface::loadChatMessagesByUuids(); empty means "no such message", a silent no-op.
   */
  void onReactionSendLookupCompleted( const QUuid& message_uuid, const QString& emoji, const QList<ChatMessage>& messages );

  /**
   * @brief Completes an incoming reaction once ServiceHost has loaded the message it refers to.
   *
   * Drops it if the message is unknown (deleted for me, or never received)
   * or belongs to a different chat than the payload claimed (a peer must
   * not react into a chat they aren't in by naming another group's uuid --
   * onChatMessageReactionReceived() already checked membership of chat_id
   * itself). Otherwise applies it under ChatMessage::setReaction()/
   * removeReaction()'s own last-write-wins rule, updates lastReactions(),
   * and emits chatMessageReactionChanged(), which ServiceHost writes as
   * the reaction's row. **Deliberately never re-emits
   * chatMessageAdded()**: NotificationController treats that signal as "a
   * new message arrived", and re-surfacing a third party's old message
   * because someone reacted to it would raise a bogus new-message
   * notification; the UI models listen to chatMessageReactionChanged()
   * instead.
   * @param sender_user_id The reacting peer, as resolved by onMessageReceived().
   * @param chat_id The chat the payload named, already resolved and membership-checked.
   * @param message_uuid The message the reaction refers to.
   * @param emoji The reaction, empty for a removal.
   * @param timestamp When the peer made it; a null timestamp is replaced by now.
   * @param messages The lookup result, as loaded by DatabaseInterface::loadChatMessagesByUuids().
   */
  void onReactionApplyLookupCompleted( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const QString& emoji, const QDateTime& timestamp, const QList<ChatMessage>& messages );

  /**
   * @brief Completes editChatMessage() once ServiceHost has loaded the message.
   * @param message_uuid The message, as passed to editChatMessage().
   * @param text The new text, as passed; its ends trimmed as a new text's (TextRules::outgoingChatText()), a code's kept whole.
   * @param mention_hints The composer's picks, as passed.
   * @param messages The lookup result, as loaded by DatabaseInterface::loadChatMessagesByUuids().
   */
  void onOwnEditLookupCompleted( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints, const QList<ChatMessage>& messages );

  /**
   * @brief Completes deleteChatMessageForEveryone() once ServiceHost has loaded the message.
   * @param message_uuid The message, as passed.
   * @param messages The lookup result.
   */
  void onOwnDeleteLookupCompleted( const QUuid& message_uuid, const QList<ChatMessage>& messages );

  /**
   * @brief Completes sendChatMessageAgain() once ServiceHost has loaded the message.
   * @param message_uuid The message, as passed.
   * @param messages The lookup result, as loaded by DatabaseInterface::loadChatMessagesByUuids().
   */
  void onOwnResendLookupCompleted( const QUuid& message_uuid, const QList<ChatMessage>& messages );

  /**
   * @brief Completes a received edit or deletion once ServiceHost has loaded the message it names.
   *
   * **Who may**: the authenticated sender of the change must be the stored
   * message's own sender, and the change's chat the message's chat;
   * anything else is dropped and logged, the connection kept. **The window
   * is never checked here**: it is the sender's policy, a newer build may
   * widen it, and a modified client could fake the stamps anyway. **Order**:
   * a deletion beats any edit, two edits are last-writer-wins on their
   * stamps, a repeated change is acknowledged again and never applied
   * again. A change for a message this installation does not hold (deleted
   * here by its user) is acknowledged and dropped: the sender never sends
   * one before its message is acknowledged, so nothing is still on its way.
   * An edit raises no notification; a deletion takes the message out of
   * the unread counts, unpins it, clears its last reaction and cancels an
   * unfinished transfer of its attachment.
   * @param sender_user_id The peer the change came from.
   * @param chat_id The chat its payload named, already resolved and membership-checked by onChatMessageChangeReceived().
   * @param message The change itself, a Message::Type::ChatMessageEdit or ChatMessageDelete.
   * @param messages The lookup result.
   */
  void onReceivedChangeLookupCompleted( VNumber sender_user_id, VNumber chat_id, const Message& message, const QList<ChatMessage>& messages );

  /**
   * @brief Completes votePoll() once ServiceHost has loaded the poll.
   * @param message_uuid The poll's message, as passed.
   * @param answers The answers, as passed.
   * @param messages The lookup result.
   */
  void onPollVoteLookupCompleted( const QUuid& message_uuid, const QList<quint8>& answers, const QList<ChatMessage>& messages );

  /**
   * @brief Completes closePoll() once ServiceHost has loaded the poll.
   * @param message_uuid The poll's message, as passed.
   * @param messages The lookup result.
   */
  void onOwnPollCloseLookupCompleted( const QUuid& message_uuid, const QList<ChatMessage>& messages );

  /**
   * @brief Completes a received vote once ServiceHost has loaded the poll it names.
   *
   * **Acknowledged only once the poll is here**: a vote for a message not
   * held is dropped unanswered, and its voter sends it again -- it may have
   * overtaken its poll (a relay, an author offline to us). Rejected:
   * holding orphan votes until their poll arrives, a store of things for
   * messages nobody may ever send. A vote on a closed poll, one naming an
   * answer out of range or more than one on a single-answer poll is
   * acknowledged and never applied: nothing is left to wait for. Applied
   * last writer wins; **never a notification**. A vote on a poll deleted
   * here is acknowledged too: it will never be here again.
   * @param sender_user_id The voter.
   * @param chat_id The chat its payload named, already resolved and membership-checked.
   * @param message The vote, a Message::Type::ChatPollVote.
   * @param messages The lookup result.
   * @param poll_deleted_here True when the poll is not among them because it was deleted here.
   */
  void onReceivedPollVoteLookupCompleted( VNumber sender_user_id, VNumber chat_id, const Message& message, const QList<ChatMessage>& messages, bool poll_deleted_here = false );

  /**
   * @brief Completes a reply received in the room of whoever is online now once ServiceHost has looked up the message it quotes, then tracks and saves it.
   *
   * A reply in the room carries the quoted message's uuid alone. Found
   * here **and itself a message of the room**, its author, its whole text
   * and its attachment snapshot are written into the reply, so the bubble
   * shows the quotation and keeps it after the original is deleted. Not
   * found (we arrived after it), or a message of another chat (a uuid
   * must never pull a private text into a public room): the reply keeps
   * the uuid alone, and the screen says the message is not available.
   * @param reply The decoded reply, not yet tracked or acknowledged.
   * @param messages The lookup result, as loaded by DatabaseInterface::loadChatMessagesByUuids(); empty when we do not hold the original.
   */
  void onQuotedMessageLookupCompleted( const ChatMessage& reply, const QList<ChatMessage>& messages );

  /**
   * @brief Completes a reconnect-triggered read-cursor check: asks peer_id about our own messages in chat_id whose read it is still expected to acknowledge.
   *
   * Reached the same QMetaObject::invokeMethod( ..., Qt::QueuedConnection )
   * shape as onChatMessagesMarkedRead(), from the round trip
   * readCursorCheckRequested() started. awaiting_uuids is what
   * DatabaseInterface::loadOwnMessageUuidsAwaitingReadBy() answered: the
   * newest of our messages in that chat still waiting for peer_id's read
   * (a bounded page -- reads are applied monotonically per chat, via the
   * whole-chat markChatRead(), so the newest are a good-enough proxy for
   * "what might peer_id still owe us a receipt for"), found from the
   * recipients' rows alone. Sends the request only if that list isn't
   * empty (`ChatMessageReadRequestPayload` names exactly what it asks).
   * @param peer_id The peer that just (re)connected.
   * @param chat_id One chat shared with peer_id -- their own private chat, or a CustomGroup both belong to.
   * @param awaiting_uuids The messages to ask about, the newest first.
   */
  void onReadCursorCheckCompleted( VNumber peer_id, VNumber chat_id, const QList<QUuid>& awaiting_uuids );

  /**
   * @brief Completes onChatMessageReadRequestReceived()'s database check, answering with whichever asked-about messages are actually Read on our side.
   *
   * Reached the same QMetaObject::invokeMethod( ..., Qt::QueuedConnection )
   * shape as its siblings, from the round trip readStateCheckRequested()
   * started. read_uuids is what DatabaseInterface::loadReadMessageUuids()
   * answered: of the asked-about messages, the received ones the local
   * user has read (a message never received, or unknown here, is simply
   * absent). Replies with a ChatMessageReadPayload naming just those --
   * **deliberately never replies with an empty list**: unlike the
   * spontaneous "mark all" send, an empty answer here would ambiguously
   * look like "everything in the chat is Read" to the asker
   * (`ChatMessageReadPayload`'s own "empty means all" convention), when it
   * actually means "none of what you asked about is Read yet" -- silence
   * is unambiguous, an empty list would not be. Public for the same reason
   * onFileTransferDedupCheckCompleted()'s own doc comment gives --
   * ServiceHost invokes it directly by function pointer once the
   * database-thread lookup returns.
   * @param sender_user_id Numeric id of the peer who asked -- also who the reply, if any, goes to.
   * @param chat_id The chat the request was for.
   * @param asked_count How many messages the peer asked about, for the log.
   * @param read_uuids The asked-about messages the local user has read.
   */
  void onReadStateCheckCompleted( VNumber sender_user_id, VNumber chat_id, int asked_count, const QList<QUuid>& read_uuids );

  /**
   * @brief Completes processIncomingAttachment()'s own async dedup round trip.
   *
   * For an ordinary file, by content hash: **already here** (a Completed
   * Receive record of the same sender whose file is still the file saved --
   * its size, last change and id, SavedFileIdentity -- and, hashed again off
   * this thread before the answer, still holds the same bytes;
   * settleIncomingAttachment() ends it), the new record is created
   * Completed, pointing at that file, and
   * the sender gets a Reject with Reason::AlreadyReceived, which it reads as
   * arrived. Another transfer of the content under way or undecided changes
   * nothing: every offer stands alone.
   * - otherwise, the saved file included if it was moved or deleted, a
   *   fresh Offered record is tracked in m_pendingIncomingFileOffers pending
   *   acceptFileTransfer()/rejectFileTransfer() (or accepted automatically).
   * A voice note keeps the plain reuse: a Completed record with that hash
   * makes the new one Completed with no reply, since it lives in the
   * encrypted vault, not in the download folder. fileTransferOfferReceived()
   * fires for an offer and for a reuse -- see that signal's own doc comment
   * for why -- never for one already here. Public (like
   * onReadCursorCheckCompleted() just above), not private, since
   * ServiceHost invokes it directly by function pointer once the
   * database-thread dedup query returns.
   * @param message_id The announcing ChatMessage's own messageUuid() -- also processIncomingAttachment()'s own correlation key into m_pendingIncomingAttachmentChecks.
   * @param existing_completed_record A default-constructed (state() == None) record if no matching Completed Receive row exists.
   */
  void onFileTransferDedupCheckCompleted( const QUuid& message_id, const FileTransferRecord& existing_completed_record );

  /**
   * @brief Completes finishSendingFile()'s check: offers the prepared file, replacing an undecided earlier offer of it, or refuses it when the same content is still being transferred to one of its recipients.
   *
   * **Refused, not offered twice**: a Send row with this content hash
   * still Requesting, Transferring or Paused for any recipient of the new
   * offer blocks the whole offer with fileTransferError(), naming the file
   * and those recipients; the user cancels the earlier transfer first. The
   * receiver refuses a duplicate anyway
   * (onFileTransferDedupCheckCompleted()), so this only spares a pointless
   * round trip and tells the sender why straight away. **An undecided one
   * is replaced**: a row still Offered -- the peer never accepted nor
   * declined it -- is withdrawn on both sides
   * (finalizeCancelFileTransfer(), its Cancel posted before the new offer)
   * and the new offer goes out, so the peer judges it afresh. Never for a
   * legacy peer, which cannot receive the Cancel. Public since ServiceHost
   * invokes it by function pointer.
   * @param message_id The id sendFile() returned.
   * @param unfinished_send_records Every open Send row with the offer's content hash, whatever its peer.
   */
  void onFileTransferSendDuplicateCheckCompleted( const QUuid& message_id, const QList<FileTransferRecord>& unfinished_send_records );

  /**
   * @brief Completes onFileTransferRequestMessageReceived()'s own fileTransferLookupRequested() round trip, actually starting to stream if the row is usable.
   *
   * Opens `record.localPath` for reading, seeks to `requested_offset`, and
   * registers a new resident `ActiveSendTransfer` so
   * streamActiveSendTransfers() picks it up on the next tick. Public for
   * the same reason onFileTransferSendLookupCompleted()'s siblings are --
   * ServiceHost invokes it directly by function pointer.
   * @param record The persisted Send-side row; state() == None if it no longer exists (e.g. never existed, or a later cleanup already removed it).
   * @param requester_id Who asked, threaded through from fileTransferLookupRequested().
   * @param requested_offset Threaded through from fileTransferLookupRequested().
   */
  void onFileTransferSendLookupCompleted( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @brief Completes resumeFileTransfer()'s or onFileTransferActiveRowsForPeerLoaded()'s fileTransferResumeRequested() round trip, actually restarting the transfer.
   *
   * On the Send side this only sends FileTransferControl{Resume} and
   * advances local state to Requesting -- see this method's own inline
   * comment on why nothing more is needed there. On the Receive side, a
   * genuine resume (record.state() Paused/Transferring) reopens
   * `record.localPath`, truncates it to `record.bytesCheckpoint` (the tail
   * beyond the last persisted checkpoint was never confirmed durable),
   * registers a fresh ActiveReceiveTransfer, and re-issues a
   * FileTransferRequest from that offset -- **except when record.state()
   * is Accepted** (a restart-survived accept that never got its own
   * destination file/ActiveReceiveTransfer in the first place), which
   * instead takes the same fresh-activation path acceptFileTransfer()
   * itself uses, `activateReceiveTransfer()`, never the
   * truncate-and-reopen one. Public for the same reason its
   * onFileTransferSendLookupCompleted() sibling is -- ServiceHost invokes
   * it directly by function pointer.
   * @param record The persisted row; state() == None if it no longer exists.
   */
  void onFileTransferResumeLookupCompleted( const FileTransferRecord& record );

  /**
   * @brief Completes retryFileTransfer()'s fileTransferRetryLookupRequested() round trip: resumes the message's Receive row if it Failed and may be asked again.
   * @param message_id As passed to retryFileTransfer().
   * @param records Every row of the message (loadFileTransfersByMessageId()); only its Receive row is read.
   */
  void onFileTransferRetryLookupCompleted( const QUuid& message_id, const QList<FileTransferRecord>& records );

  /**
   * @brief Completes a retry request's fileTransferRetryRequestLookupRequested() round trip, on the sender: serves the requester's own row, finds its bytes again, or says Unavailable.
   *
   * **Only the requester's own row** (keyed by message and peer): no row
   * while the message is still here means the peer was never a recipient,
   * and it gets nothing, not even Unavailable -- no answer tells a stranger
   * which files exist. A row whose message is gone or was deleted for
   * everyone, a row Canceled or Rejected, and bytes that cannot be found
   * again answer Unavailable; a missing message with no row too (whoever
   * names its id received it). Otherwise the row is served whatever it says
   * (Completed, Failed), from the cached copy, else recovered
   * (recoverSendBytes()).
   * @param message_id The message the request named.
   * @param requester_id Who asked.
   * @param requested_offset Threaded through from the request.
   * @param record The requester's Send row; state() == None if there is none.
   * @param message_known True while the message is in the chat, a deleted one's tombstone included.
   * @param message_deleted True when the message was deleted for everyone.
   */
  void onFileTransferRetryRequestLookupCompleted( const QUuid& message_id, VNumber requester_id, FileSizeType requested_offset, const FileTransferRecord& record,
                                                  bool message_known, bool message_deleted );

  /**
   * @brief Completes fileTransferUnavailable()'s row lookup on the receiver: removes a kept partial file no retry will finish.
   * @param record The Receive row; state() == None if there is none.
   */
  void onFileTransferUnavailableRowLoaded( const FileTransferRecord& record );

  /**
   * @brief Completes vaultFetchRequested(): a file BeeBEEP made, its vaulted bytes, to serve the rows waiting for them, the forwards and the in-app reads.
   *
   * Checked against content_hash first: bytes that do not hash to it are
   * no bytes. Held only while a send of them is open
   * (onSendBytesReleased()); a row queued for a free slot asks again.
   * @param content_hash The content hash, as fetched.
   * @param plaintext_bytes The decrypted bytes; empty unless ok.
   * @param ok False when the vault has no such row.
   */
  void onVaultFetchCompleted( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok );

  /**
   * @brief Completes createdFileVaultStoreRequested(): the bytes of a file BeeBEEP made are in the vault, and its offer goes on; else the person is told the vault declined it.
   * @param message_id The offer's message id, as sendCreatedFile() returned it.
   * @param ok False when the vault declined (most often a full disk).
   */
  void onCreatedFileVaultStoreCompleted( const QUuid& message_id, bool ok );

  /**
   * @brief Completes attachmentLookupRequested(): the forwards and the in-app reads waiting for that message.
   * @param source_message_uuid The message forwarded.
   * @param messages That message, empty when it is gone.
   * @param records Every transfer row of the message.
   */
  void onAttachmentLookupCompleted( const QUuid& source_message_uuid, const QList<ChatMessage>& messages, const QList<FileTransferRecord>& records );

  /**
   * @brief Completes cancelFileTransfer()'s paused-transfer branch's fileTransferCancelRequested() round trip.
   *
   * Deletes the Receive-side partial file (if any) and ends the
   * file_transfers row as Canceled via finalizeCancelFileTransfer() -- see cancelFileTransfer()'s
   * own doc comment. Public for the same reason its siblings are.
   * @param record The persisted row; state() == None if it no longer exists (nothing left to clean up).
   */
  void onFileTransferCancelLookupCompleted( const FileTransferRecord& record );

  /**
   * @brief Completes fileTransferSendOfferCancelRequested(): every Send row still unfinished (and peer_uuid's only, when given) is removed and its peer sent FileTransferControl{Cancel}, as a cancel of a tracked transfer does.
   *
   * A row a map holds by now (the peer's request crossed the lookup) is
   * left to the map's own cancel path: cancelFileTransfer() is called for
   * it again. Terminal rows are left alone. Public since ServiceHost
   * invokes it by function pointer.
   * @param message_id As passed to fileTransferSendOfferCancelRequested().
   * @param peer_uuid As passed to fileTransferSendOfferCancelRequested().
   * @param records Every row of message_id, either direction.
   */
  void onFileTransferSendOfferCancelLookupCompleted( const QUuid& message_id, const QUuid& peer_uuid, const QList<FileTransferRecord>& records );

  /**
   * @brief Completes fileTransferActiveRowsForPeerRequested()'s round trip at a connection, network or Bluetooth -- the reconnect-triggered auto-resume itself.
   *
   * Filters to Receive-direction rows only (a Send-side row just waits for
   * the peer's own fresh FileTransferRequest, indistinguishable from a
   * first-time one) and, for each, forwards straight into
   * onFileTransferResumeLookupCompleted() -- the exact same
   * truncate/reopen/re-request mechanics an explicit resumeFileTransfer()
   * call uses. A download too large for the peer's Bluetooth link waits
   * for a network one (fileTransferCanRunNow()). Then asks for the final
   * acks of the peer's completed downloads again
   * (resendFinalFileChunkAcksTo()). Public for the same reason its
   * siblings are.
   * @param peer_id The peer that just connected, threaded through from fileTransferActiveRowsForPeerRequested().
   * @param records Every Requesting/Transferring/Paused row shared with that peer.
   */
  void onFileTransferActiveRowsForPeerLoaded( VNumber peer_id, const QList<FileTransferRecord>& records );

  /**
   * @brief Completes fileTransferRowsLookupRequested(): acts on the rows a peer's final acks (Send) or stray chunks (Receive) were about.
   *
   * **Send**: a row still Requesting, Transferring or Paused whose
   * receiver acknowledged every byte, and not active again meanwhile,
   * completes as the normal path would (finishSentFile()) -- paused by a
   * lost link, by either user, or left by a restart. A Completed row is
   * remembered, so its next ack costs no read. **Receive**: a Completed
   * download is acknowledged in full again, the answer a sender streaming
   * a transfer this side already finished needs. Public for the same
   * reason its siblings are.
   * @param peer_id The peer the acks or chunks came from.
   * @param direction Which rows were read: this side's sends or downloads.
   * @param message_ids Every id the read was for, answered even when its row is missing.
   * @param records The rows found, in no particular order.
   */
  void onFileTransferRowsLookupCompleted( VNumber peer_id, FileTransferRecord::Direction direction, const QList<QUuid>& message_ids,
                                          const QList<FileTransferRecord>& records );

  /**
   * @brief Completes fileTransferCompletedDownloadsRequested(): sends peer_id again the final acknowledgement of each download from it completed lately.
   *
   * The sender's row of such a download may still wait for it, Paused,
   * after the link that carried it died. Sent only while the peer is
   * Online; a sender that already completed the row ignores it at no
   * cost (m_endedSendKeys).
   * @param peer_id The peer that connected, or lost a link with others left.
   * @param records Its Completed downloads within FileTransfer/FinalAckResendDays, the newest first.
   */
  void onFileTransferCompletedDownloadsLoaded( VNumber peer_id, const QList<FileTransferRecord>& records );

  /**
   * @brief Completes sweepExpiredFileTransferOffers()'s own fileTransferOfferSweepRequested() round trip: the offer-expiry sweep itself.
   *
   * For each expired row: marks it Failed (fileTransferStateChanged()),
   * sends a one-time auto-response chat message to the recipient
   * (Core::sendAutoResponseChatMessage(), the same mechanism CoreUser.cpp
   * already uses for e.g. "you need authorization to view my profile" --
   * no new message type). **Deliberately
   * addresses the auto-response to the recipient's own private chat**
   * (`chat_id = resolveOrMintUserId(record.peerUuid)`, no group_uuid) even
   * when the original offer went out through a group send -- FileTransferRecord
   * carries no groupId/chatId of its own (only messageId/peerUuid), and
   * telling the affected recipient directly, in the chat they'll actually
   * see it in, is a reasonable simplification rather than a schema change
   * for this one notice. Public for the same reason its siblings are.
   * @param expired_records Every Send-side row loadExpiredOfferedFileTransfers() found past the TTL.
   */
  void onFileTransferOfferSweepLoaded( const QList<FileTransferRecord>& expired_records );

  /**
   * @brief Completes a voiceMessageCachePersistRequested() round trip.
   *
   * `ok` false (encryption/write failure, or saveVaultEntry()'s
   * own disk-space decline) marks the transfer Failed and leaves
   * `temp_path_to_remove_on_success` untouched -- same "don't delete
   * possibly-good bytes over an unrelated write problem" reasoning
   * onFileTransferReceiveVerificationCompleted()'s own destination-move
   * failure branch already follows. `ok` true removes that temp file (a
   * no-op, harmlessly, on the Send side, which passes an empty string --
   * the sender's original send-cache copy is left for
   * requestFileTransferCacheReferenceCheck()'s own, unrelated eviction
   * check to decide) and persists a Completed record with `localPath`
   * left empty -- see FileTransferRecord::vaultKind's own doc comment
   * on why a vaulted voice message has no real file left to point to.
   * Public for the same reason its file-transfer siblings are -- ServiceHost
   * invokes it directly by function pointer once beecache.db's own
   * encrypt-and-store round trip returns.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation was on.
   * @param content_hash The digest just (attempted to be) vaulted -- becomes the Completed record's own contentHash.
   * @param file_name The attachment's own original file name, threaded straight through from the request.
   * @param file_size Threaded straight through from the request.
   * @param temp_path_to_remove_on_success The Receive-side `.partial` file to delete once vaulted; empty on the Send side (nothing of this method's own concern to delete there).
   * @param ok Whether beecache.db actually accepted the write.
   */
  void onVoiceMessageCachePersistCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction,
    const QByteArray& content_hash, const QString& file_name, FileSizeType file_size, const QString& temp_path_to_remove_on_success, bool ok );

  /**
   * @brief Completes a voiceMessagePlaybackFetchRequested() round trip by re-surfacing the result as the public voiceMessagePlaybackBytesReady() signal.
   *
   * A pure relay, deliberately: unlike this file's other completion
   * handlers, there is no resident Core state left to update here --
   * VoicePlaybackController (the sole caller of requestVoiceMessagePlaybackBytes())
   * already holds everything else it needs (which bubble, which
   * QMediaPlayer). Public for the same reason its file-transfer siblings
   * are -- ServiceHost invokes it directly by function pointer once
   * beecache.db's own decrypt-and-read round trip returns.
   * @param content_hash The digest that was asked for.
   * @param plaintext_bytes The decrypted audio bytes; empty/null if ok is false.
   * @param ok False if content_hash was never vaulted, or on decryption failure.
   */
  void onVoiceMessagePlaybackFetchCompleted( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok );

  /**
   * @brief Completes an attachmentThumbnailFetchRequested() round trip as the public attachmentThumbnailReady() signal -- a pure relay, like onVoiceMessagePlaybackFetchCompleted().
   * @param content_hash The attachment's hash that was asked for.
   * @param thumbnail_bytes The decrypted thumbnail; null if ok is false.
   * @param ok False if no thumbnail is stored for content_hash, or on decryption failure.
   */
  void onAttachmentThumbnailFetchCompleted( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok );

  /**
   * @brief Announces the Reads the database applied for a peer's read acknowledgment: one chatMessageReceiptChanged() per message it changed.
   *
   * Reached the same QMetaObject::invokeMethod( ..., Qt::QueuedConnection )
   * shape as its siblings, from the round trip readAcknowledgmentReceived()
   * started; updates is what DatabaseInterface::markReadBy() answered --
   * each changed message with its summary, read from its recipients' rows.
   * **The one place a Read is announced**: it is already written, so
   * ServiceHost writes nothing more for it.
   * @param chat_id The chat the acknowledgment named.
   * @param recipient_id Who read.
   * @param updates The messages whose copy became Read.
   * @param at When the acknowledgment arrived.
   */
  void onMessagesReadBy( VNumber chat_id, VNumber recipient_id, const QList<ChatMessageReceiptUpdate>& updates, const QDateTime& at );

  /**
   * @brief Gives up in memory the copies the database failed for waiting too long, and announces each: Failed, ChatMessageReceiptReason::WaitedTooLong.
   *
   * Reached from the round trip waitingCopiesExpiryRequested() started,
   * and once at startup from the sweep ServiceHost runs before the
   * undelivered messages are read back (so a copy it failed is never
   * queued again). expired is what DatabaseInterface::expireWaitingCopies()
   * answered. A copy still owed in memory leaves the outbox and the
   * acknowledgment wait (failUndeliveredCopy()), and the message stops
   * being tracked once nothing of it is in flight. **Already written**:
   * the database failed the copy itself, so ServiceHost writes nothing
   * for these announcements. A copy delivered in memory meanwhile (its
   * acknowledgment written after the sweep, which a Delivered may do: it
   * raises a Failed) is not announced -- it stays Delivered.
   * @param expired The copies failed, each with its message's summary.
   */
  void onWaitingCopiesExpired( const QList<ChatMessageReceiptUpdate>& expired );

  /**
   * @brief Drops from memory and from the queues the acts the database gave up: a reaction (or its removal), an edit or a deletion owed too long.
   *
   * Reached from the same round trip as onWaitingCopiesExpired(), with
   * what DatabaseInterface::expireOwedActs() answered; at startup the
   * sweep runs before anything is read back, so nothing given up there is
   * in memory. A recipient given up leaves the tracked copy's owed set and
   * the outbox, and the shrunk set is announced as any other
   * (chatMessageReactionPendingChanged(), chatMessageChangePendingChanged(),
   * starts_waiting false): the rows are gone already, the write finds
   * nothing more to delete. Nothing is shown: an owed act is not a receipt.
   * @param given_up The acts given up.
   */
  void onOwedActsGivenUp( const QList<GivenUpOwedAct>& given_up );

signals:
  /**
   * @brief Emitted at every confirmLocalProfile(), after the profile is recorded as confirmed.
   *
   * CoreServices's own hook for deferring ServiceHost::start() (opening
   * the database, starting the network) until this point on a genuine
   * first run, instead of immediately at process launch, so that the
   * network password typed on that screen is in force before anything
   * is heard or sent, and this installation never announces itself
   * under a not-yet-reviewed identity. A returning
   * installation (isLocalProfileConfigured() already true at the start)
   * has its services started at once by CoreServices.
   *
   * **Deliberately at every confirmation, not only when the flag was
   * false**: something else may have set the flag meanwhile (another
   * writer of the settings file), and a start that waited on the flag's
   * old value then never came -- the network off until a restart. The
   * start it triggers is idempotent (ServiceHost::start() does nothing
   * while active).
   */
  void localProfileConfirmed();

  /**
   * @brief CoreServices's own hook to stop()/start() ServiceHost again: retryDatabaseOpen()'s "Try again".
   */
  void databaseRetryRequested();

  /** @brief useSeparateIdentity() made a new identity for the next start (ready), or changed nothing (the secret store refused). */
  void separateIdentityReady( bool ready );

  /**
   * @brief CoreServices's own hook to stop() ServiceHost, rename the existing (unopenable) database file aside, and start() a fresh one -- see startFreshDatabase()'s own doc comment.
   */
  void databaseStartFreshRequested();

  /** @brief startWithNewKeys() asked for the set-aside -- CoreServices's hook. */
  void databaseNewKeysRequested();

  /** @brief Where the running backup is: its step, and a percentage or -1. */
  void backupExportProgress( BackupExport::Step step, int percent );

  /** @brief The running backup ended; needed_bytes is the whole amount needed on the volume that lacks it, for NotEnoughSpace. */
  void backupExportFinished( BackupExportResult result, qint64 needed_bytes );

  /** @brief The set-aside of "Start with new keys" is done (or failed: done false, nothing renamed past the failure); the window closes. */
  void databaseNewKeysSetAside( bool done );

  /** @brief Emitted whenever reportDatabaseAvailability() changes isDatabaseUnavailable() or databaseOpenFailure(). */
  void databaseAvailabilityChanged();

  /**
   * @brief Emitted when the open retryDatabaseOpen() asked for does not open again.
   *
   * **Deliberately its own signal**: databaseOpenFailure() was already set and stays as it was, so
   * databaseAvailabilityChanged() does not fire -- without this a refused attempt looks exactly like a press that
   * did nothing.
   */
  void databaseRetryRefused();

  /** @brief Emitted whenever reportIdentityAvailability() changes isIdentityUnavailable(). */
  void identityAvailabilityChanged();

  /** @brief Emitted whenever reportDataFolderWritable() changes isDataFolderUnwritable(), or finds another folder unwritable. */
  void dataFolderAccessChanged();

  /** @brief Emitted whenever checkSettingsFileWritable() changes isSettingsFileUnwritable(). */
  void settingsFileAccessChanged();

  /** @brief Emitted whenever setAsideEntries() changes: a refresh found another list, or a delete the person asked ended. */
  void setAsideEntriesChanged();
  /** @brief Emitted when reportDataFolderPrivate() changes isDataFolderNotPrivate(), reportMasterKeptWithData() isMasterKeptWithData(), or reportMasterWithoutKeyring() isMasterWithoutKeyring(). */
  void dataFolderPrivacyChanged();
  /** @brief Emitted when reportOtherPasswordHosts() changes otherPasswordHosts(). */
  void otherPasswordHostsChanged();

  /** @brief Emitted when reportOwnPasswordHosts() changes ownPasswordHosts(). */
  void ownPasswordHostsChanged();
  /** @brief Emitted when reportLocalNetworkUnreachable() changes isLocalNetworkUnreachable(). */
  void localNetworkUnreachableChanged();
  /** @brief Emitted once per run, when isLegacyOwnProfileSeen() turns true. */
  void legacyOwnProfileSeen();
  /** @brief recheckLocalNetwork() while the local network is refused: the network thread asks the system again (NetworkManager::recheckLocalNetwork()). */
  void localNetworkRecheckRequested();

  /** @brief Emitted whenever reportNetworkStartProblem() changes networkStartProblem(). */
  void networkStartProblemChanged();

  /** @brief Emitted whenever reportBluetoothSearchProblem() changes bluetoothSearchProblem(). */
  void bluetoothSearchProblemChanged();

  /** @brief Emitted whenever reportLowDiskSpace() changes isLowDiskSpace(). */
  void lowDiskSpaceChanged();

  /** @brief Emitted whenever reportCacheUnavailable() changes isCacheUnavailable(). */
  void cacheAvailabilityChanged();

  /** @brief Emitted whenever noteNewerVersion() or dismissNewerVersion() changes newerVersion(), newerVersionPage() or showsNewerVersionBanner(); `ConsoleServer` relays a newly known version as `newerVersionAvailable`. */
  void newerVersionChanged();

  /**
   * @brief Emitted once ServiceHost::onDatabaseOpened() has applied every startup-seeding load*() call that a UI model reads from at construction time (loadSavedUsers()/loadSavedGroups()/loadUnreadCounts()/loadChatIdsWithMessages()/loadLastMessages()).
   *
   * **The problem it solves**: `UserListModel`/`ChatListModel` used to
   * populate themselves once, at construction, straight from whatever
   * `userManager()`/`groupManager()`/etc. already held -- correct only
   * if that data is already there by the time Main.cpp constructs them.
   * It never is: database loading happens on a background thread, and
   * `ServiceHost::onDatabaseOpened()` is invoked back on the main
   * thread via `Qt::QueuedConnection`, which cannot run until the event
   * loop starts (`QCoreApplication::exec()`, the very last thing
   * `main()` does) -- strictly *after* every UI model has already been
   * constructed and done its own one-time initial read. Every one of
   * `loadSavedUsers()`/`loadUnreadCounts()`/etc.'s own doc comments
   * says "maintained incrementally from here on", which is true for
   * anything that changes *after* startup (a live connect, a new
   * message) but was never true for this one-time bulk seed itself --
   * nothing else ever re-announces data that was simply sitting in the
   * database unchanged. This signal is that missing announcement,
   * purely for whichever UI model needs to fully (re)populate itself
   * once the real data has actually landed.
   *
   * **And the other order**: Core runs on its own thread, so the load
   * can land before the UI's client attaches -- a Release build, a warm
   * disk cache, a small database -- and no relay hears the signal. What
   * waits for the data reads isSavedDataLoaded() from the state the
   * attach brings as well as the signal; a model built at the attach
   * reads the loaded data there anyway.
   */
  void savedDataLoaded();

  /**
   * @brief CoreServices's own hook to live-restart just ServiceHost's network+Bluetooth threads -- see restartNetworkServices()'s own doc comment.
   *
   * Deliberately never touches the database/file-transfer threads or the
   * tick heartbeat -- unlike databaseRetryRequested()/databaseStartFreshRequested(),
   * this is ServiceHost::restartNetworkAndBluetooth(), never stop()+start().
   */
  void networkRestartRequested();

  /** @brief The `[Network] UseBonjour` setting changed (setUseBonjour()). Meant to be connected (AutoConnection) to NetworkManager::setBonjourEnabled(). */
  void bonjourEnabledChanged( bool enabled );

  /** @brief The `[Network] PreferIPv6` setting changed (setPreferIPv6()). Meant to be connected (AutoConnection) to NetworkManager::setPreferIPv6(). */
  void preferIPv6Changed( bool prefer_ipv6 );

  /** @brief The administrator's minimum for the network password changed (setMinimumPasswordProtection()). */
  void minimumPasswordProtectionChanged();

  /** @brief setSearchDistance() changed the distance the next searches look at. */
  void searchDistanceChanged( SearchDistance distance );

  /** @brief setSearchMechanisms() changed the ways the next searches look. */
  void searchMechanismsChanged();

  /**
   * @brief Answers a pending identityResolutionRequested().
   * @param connection The exact Connection* previously carried by onIdentityResolutionRequested().
   * @param user_id The resolved numeric identity for that connection's peer, or ID_INVALID to reject it.
   * @param proves_pinned_key Whether the link proves the key pinned for user_id before it: never counted against its user's ceiling of other keys' links.
   * @param always_admitted Whether it also is a Contact's or a Verified person's (isAlwaysAdmitted()): never refused by the total of identified links.
   */
  void identityResolved( Connection* connection, VNumber user_id, bool proves_pinned_key = true, bool always_admitted = true );

  /**
   * @brief Bluetooth-transport counterpart of identityResolved(), answering a pending onBluetoothIdentityResolutionRequested().
   * @param connection The exact BluetoothConnection* previously carried by onBluetoothIdentityResolutionRequested().
   * @param user_id The resolved numeric identity for that connection's peer, or ID_INVALID to reject it.
   */
  void bluetoothIdentityResolved( BluetoothConnection* connection, VNumber user_id );

  /** @brief Answers onBluetoothPresenceRead(): key's presence is owner's, with owner's pinned key; a null owner for a stranger. Meant for BluetoothManager::setBeaconOwner(). */
  void bluetoothBeaconOwnerResolved( const QByteArray& key, const QUuid& owner, const QByteArray& owner_static_key );

  /** @brief owner was removed, blocked or re-keyed: their beacon ids are read again when heard. Meant for BluetoothManager::forgetBeaconOwner(). */
  void bluetoothBeaconOwnerForgotten( const QUuid& owner );

  /** @brief isPowerSaving() changed at a poll. Meant for BluetoothManager::setPowerSaving(). */
  void powerSavingChanged( bool is_power_saving );

  /** @brief isBluetoothAlwaysOn() changed. Meant for BluetoothManager::setAlwaysOn(). */
  void bluetoothAlwaysOnRequested( bool always_on );

  /** @brief A new beacon id and presence -- a rotation, or who may recognise this device changed; both empty for nobody. Meant for BluetoothManager::setOwnPresence(), emitted before bluetoothAlwaysOnRequested( true ). */
  void bluetoothOwnPresenceChanged( const QByteArray& beacon_id, const QByteArray& presence );

  /** @brief What this device gives to be read while a search runs and nothing of its own is served: before each bluetoothSearchRequested(), fresh for each. Meant for BluetoothManager::setSearchPresence(). */
  void bluetoothSearchPresenceChanged( const QByteArray& presence );

  /** @brief A contact heard near has messages waiting: dial them over Bluetooth, with their pinned static key for an IK handshake. Meant for BluetoothManager::dialContact(). */
  void bluetoothContactDialRequested( const QUuid& owner, const QByteArray& static_key );

  /** @brief The static keys whose Bluetooth IK handshake this device answers -- whoever may recognise it, pinned, not blocked -- each with the greatest stamp its message 1 carried (User::bluetoothHelloStamp()). Meant for BluetoothManager::setAnswerableKeys(). */
  void bluetoothAnswerableKeysChanged( const QHash<QByteArray, quint64>& stamp_records );

  /** @brief Whether a stranger's handshake is answered with no search running: BluetoothRecognisedBy::Everyone, at each change of the choice. Meant for BluetoothManager::setAnswersStrangers(). */
  void bluetoothAnswersStrangersChanged( bool answers_strangers );

  /** @brief At every tick: the wall clock in epoch milliseconds while ClockGuard trusts it (neither clamped nor looking wrong), -1 while it does not. Meant for BluetoothManager::setTrustedWallClock(). */
  void bluetoothWallClockSynced( qint64 trusted_epoch_msecs );

  /** @brief Whether this phone relays venues' announcements, at each change of showsBusinessesAnnouncements(): only who hears them carries them. Meant for BluetoothManager::setRelaysVenues(). */
  void meshRelaysVenuesChanged( bool relays_venues );

  /** @brief An envelope of this device's own for the Bluetooth mesh, with the hops it may make. Meant for BluetoothManager::sendMeshEnvelope(). */
  void meshEnvelopeSendRequested( const QByteArray& envelope, int hop_limit );

  /** @brief setBluetoothUsed() changed the person's choice while BeeBEEP runs. Meant for ServiceHost, which ends the Bluetooth thread or makes it. */
  void bluetoothUseChanged( bool used );

  /** @brief isBluetoothAlwaysOnEnabled() or bluetoothRecognisedBy() changed, whoever changed it. */
  void bluetoothAlwaysOnSettingsChanged();

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief Legacy-bridge counterpart of identityResolved(), answering a pending onLegacyIdentityResolutionRequested(). */
  void legacyIdentityResolved( LegacyConnection* connection, VNumber user_id );

  /** @brief The `[Network] LegacyBridgeEnabled` setting changed (setLegacyBridgeEnabled()); a networkRestartRequested() follows at once. */
  void legacyBridgeEnabledChanged( bool enabled );

  /**
   * @brief A file was offered to a legacy peer as message_id: the engine registers the old-protocol offer.
   *
   * Emitted by finishSendingFile() **before** it posts the announcing
   * ChatMessage, which as a Fresh post leaves at once: both reach the
   * network thread through queued connections, so in emission order, and
   * the translator finds the offer when it builds the old `BEE-FILE`.
   * Meant for NetworkManager::registerLegacyFileOffer().
   */
  void legacyFileOffered( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, const ChatMessageAttachment& attachment );

  /**
   * @brief A voice note is offered to a 5.x as message_id: as its WAV when wav_sha256 is given, else as recorded.
   *
   * Emitted by drainOutboxFor() before the ChatMessage that announces it
   * leaves for that peer, both queued to the network thread in emission
   * order, as legacyFileOffered(). Meant for
   * NetworkManager::registerLegacyVoiceOffer().
   */
  void legacyVoiceOffered( const QUuid& message_id, const QUuid& peer_uuid, const ChatMessageAttachment& attachment, qint64 wav_size, const QByteArray& wav_sha256 );

  /** @brief The size and SHA-256 of the WAV a 5.x would get for the voice note content_hash names in the vault are wanted; answered by onLegacyVoiceFactsReady(). */
  void legacyVoiceFactsRequested( const QUuid& message_id, const QByteArray& content_hash );

  /** @brief A 5.x's voice note is wanted as Opus, off this thread; answered by onLegacyVoiceConverted(). */
  void legacyVoiceConversionRequested( const QUuid& message_id, const QByteArray& wav );

  /** @brief A 5.x's voice note received into memory is settled: kept (the vault has it) or not; meant for NetworkManager::settleLegacyFileReceivedInMemory(). */
  void legacyVoiceReceiveSettled( const QUuid& message_id, const QUuid& peer_uuid, bool kept );

  /**
   * @brief A native peer announced the OS account its uuid is derived from (UserPreferencesPayload format 6), for the bridge's directory.
   *
   * **Only for the bridge, never stored on the User**: it lets this
   * installation's bridge describe peer_uuid to an old client by
   * account in a group member record. Emitted only with this
   * installation's own bridge on, and only for an account peer_uuid is
   * really derived from (checked on receipt, not trusted); never for an
   * empty one -- a peer announcing none leaves whatever the directory
   * holds. Meant for NetworkManager::noteNativeAccount().
   */
  void legacyAccountAnnounced( const QUuid& peer_uuid, const QString& account_name, const QString& domain_name );

  /** @brief A user told us the name it goes by, for the bridge's directory: by it another 5.x's group list, or a 5.x that says hello, is matched to the user's row. Meant for NetworkManager::noteLegacyUserName(). */
  void legacyUserNamed( const QUuid& user_uuid, const QString& name );

  /**
   * @brief A peer proved a native identity (noteNativeProofOfLegacyPeer()), for the bridge's directory: its row is that peer's alone from now on.
   *
   * **Also for one not known here as a 5.x peer**: a row brought by an old
   * installation's import may be a 5.x installation's, and that 5.x, left on
   * a proven identity's row, would be refused for good. For anybody else the
   * directory only notes a native peer, as at any direct link. A direct handshake is not announced here: NetworkManager
   * tells the directory itself. Meant for NetworkManager::noteNativePeer().
   */
  void legacyPeerProvenNative( const QUuid& peer_uuid );

  /** @brief closeLegacyLinkOf(): every bridge connection presenting peer_uuid is to close, its offers forgotten. Meant for NetworkManager::closeLegacyLinksOf(). */
  void legacyLinkCloseRequested( const QUuid& peer_uuid );
#endif

  /**
   * @brief Emitted once a peer is confirmed online.
   *
   * Carries only the id, not the full User: cheap to emit regardless of
   * how large User grows, and more natural for a QML-facing consumer to
   * receive than a raw domain value type -- a listener calls
   * userManager().findUser(user_id) for the current data, the same lookup
   * every other id-carrying signal here already expects. See
   * userUpdated() for the equivalent on an already-online peer whose data
   * changed rather than whose presence changed.
   */
  void userConnected( VNumber user_id );

  /**
   * @brief A peer stopped answering, or started again.
   *
   * **Not a disconnection and not a User field**: the peer is still
   * Online and its links are still open; this is the earlier statement,
   * 4-5 s instead of the dead timeout's 21. The console turns it into
   * userNotResponding / userRespondingAgain; UserListModel repaints the
   * peer's row (its grey dot and "Not responding").
   */
  void userNotRespondingChanged( VNumber user_id, bool is_not_responding );

  /** @brief "Connection problems" on one of our interfaces started or ended -- the console's `connectionProblems` / `connectionProblemsCleared`, the user list's status line. */
  void connectionProblemsChanged( const QString& interface_name, bool has_problems );

  /** @brief "Please check user_id" went to recipients members of group_id -- the console's `peerCheckSent`. */
  void peerCheckSent( VNumber user_id, VNumber group_id, int recipients );

  /** @brief A PeerCheck about user_id arrived from from_user_id; acted says whether our own check was scheduled, reason why not -- the console's `peerCheckReceived`. */
  void peerCheckReceived( VNumber from_user_id, VNumber user_id, VNumber group_id, bool acted, const QString& reason );

  /** @brief Probe user_id now because a group's member asked us to -- NetworkManager::checkPeer(). */
  void peerCheckRequested( VNumber user_id );

  /** @brief setDefaultChatConfig() took new numbers: the room's pause between sends among them. */
  void defaultChatConfigChanged( const DefaultChatConfig& default_chat_config );

  /**
   * @brief The keepalive numbers changed: whoever builds connections should apply them to what it builds next.
   *
   * **Not applied to the connections already up**, by design: a socket
   * keeps the snapshot it was born with, so this reaches the next ones
   * (ConnectionSocketConfigStore). Fine for a measurement, which sets
   * its numbers with `--param` at launch.
   */
  void keepaliveConfigChanged( const KeepaliveConfig& keepalive_config );

  /**
   * @brief The dial numbers changed: the network thread's dialer should take them.
   *
   * Unlike keepaliveConfigChanged() these reach every dial decided after
   * the signal arrives, since the dialer holds no per-socket snapshot.
   */
  void dialConfigChanged( const DialConfig& dial_config );

  /** @brief The link limits changed (setNetworkLimitsConfig()), for the network thread, where NetworkManager applies them to the links resolved after it. */
  void networkLimitsConfigChanged( const NetworkLimitsConfig& limits_config );

  /** @brief setMeshConfig() took new numbers -- carried by value to BluetoothManager::setMeshConfig() on its thread. */
  void meshConfigChanged( const MeshConfig& mesh_config );

  /**
   * @brief The message database's numbers changed: the database thread's write lane should take them.
   *
   * The lane reads its batching at its next drain; the synchronous switch
   * is set by a task. The waiting copies' term needs nothing: each sweep
   * is asked with it.
   */
  void databaseConfigChanged( const DatabaseConfig& database_config );

  /** @brief deletesSecurely() changed: by the person, the console or the rc's policy. */
  void secureDeleteChanged( bool on );

  /** @brief The lease's numbers changed: the network thread's PresenceAnnouncer should take them. */
  void announceConfigChanged( const AnnounceConfig& announce_config );

  /** @brief The circles or the node's class changed: the next Announce says so, sent at once. */
  void localAnnounceChanged( const LocalAnnounce& local_announce );

  /** @brief Who is behind each Announce id our linked peers proved theirs (AnnounceBindingTable): the network thread aims its dials by it. */
  void announceBindingsChanged( const QHash<QByteArray, QUuid>& bindings );

  /** @brief The local circles or their lock changed. */
  void circlesChanged();

  /** @brief Office's master switch, the circles' pause or the lock changed. */
  void officeChanged();

  /**
   * @brief Sending to the chat with all contacts was just refused or allowed again (isDefaultChatSendingAllowed()).
   *
   * Emitted once per flip, never per tick: SmartDefaultChatCap's
   * hysteresis is what keeps it from flickering around the cap. The
   * console carries it as the `defaultChatSendingChanged` event, the cue
   * for a UI to grey the composer with reason.
   * @param allowed Whether a message may be sent now.
   * @param online_users_peak The recent peak of the people online in the room it was judged on.
   * @param reason The sentence to show while refused; empty when allowed.
   */
  void defaultChatSendingChanged( bool allowed, int online_users_peak, const QString& reason );

  /** @brief maxDefaultChatTextBytes() changed: the person's Bluetooth choice, or a Bluetooth search beginning or ending. */
  void maxDefaultChatTextBytesChanged( int max_bytes );

  /**
   * @brief defaultChatReachableUsers() changed: somebody arrived in the room or left it, or the local user joined or left it.
   *
   * Also when the count stays: one leaving as another arrives changes who
   * the room's header lists.
   * @param reach How many people a message to the room would reach now (defaultChatReach()).
   */
  void defaultChatReachChanged( int reach );

  /** @brief reportedRelayHopFor( user_id ) changed: a relay began or stopped reporting user_id, or the hop changed. Told at the tick after the change. */
  void userRelayHopChanged( VNumber user_id );

  /**
   * @brief isUserKnownOutOfSight( user_id ) flipped: what user_id last declared -- an Announce, its Bye, its expiry -- now puts it out of our sight, or back in.
   *
   * **Deliberately on a flip only**: Announce datagrams arrive every few
   * seconds from every peer, and most repeat what was declared before.
   * Not for a change of our own circles, which circlesChanged() tells for
   * every user at once, nor for what a link declared, which userUpdated()
   * and userDisconnected() already carry.
   */
  void userSightChanged( VNumber user_id );

  /**
   * @brief The networks this machine is on changed (LocalNetworks::joinedNetworksChanged()), with the list itself.
   *
   * **Carries the value** so that the network thread's dialer takes it
   * through a queued connection, as dialConfigChanged() does: nothing on
   * the network thread ever reads the classifier, which lives here.
   */
  void joinedNetworksChanged( const QList<JoinedNetwork>& joined_networks );

  /**
   * @brief uuid has no claim left in the lease table: not heard, not connected.
   *
   * **Never a status change** (a connection still means online):
   * nothing connected to this signal may touch User::Status. user_id is
   * 0 for a uuid with no user row.
   */
  void leaseExpired( const QUuid& uuid, VNumber user_id );

  /** @brief A contact recognised over Bluetooth became nearby (a new Nearby claim, not a renewal) -- a hint, never a status change. */
  void nearbyHeard( const QUuid& uuid, VNumber user_id );

  /** @brief What became of one LAN endpoint user_id sent over Bluetooth -- dialed, linked, unreachable, or why not dialed. The console's `lanFromBluetooth` event. */
  void lanFromBluetoothReported( VNumber user_id, const NetworkAddress& address, LanFromBluetoothOutcome outcome );

  /** @brief isOverBluetooth( user_id ) flipped: its primary link became Bluetooth, or stopped being it. Emitted once per flip, never for a link of the same transport. */
  void userTransportChanged( VNumber user_id );

  /** @brief A contact's Nearby claim ended: its expiry passed, or they were blocked or re-keyed. leaseExpired() follows when it was their last claim. */
  void nearbyLost( const QUuid& uuid, VNumber user_id );

  /** @brief A contact's presence came over the Bluetooth mesh (a new Mesh claim, not a renewal) -- a hint, never a status change. */
  void meshHeard( const QUuid& uuid, VNumber user_id );

  /** @brief A contact's Mesh claim ended: its validity passed, or they were blocked, removed or re-keyed. leaseExpired() follows when it was their last claim. */
  void meshLost( const QUuid& uuid, VNumber user_id );

  /** @brief A text sent in the compact form was acknowledged over the mesh: its recipient's receipt is Delivered. */
  void meshDelivered( const QUuid& message_uuid, VNumber recipient_id );

  /** @brief A Bye from uuid was accepted (onByeHeard()): its Broadcast claims ended. user_id is 0 for a uuid with no user row. */
  void byeReceived( const QUuid& uuid, VNumber user_id );

  /**
   * @brief user_id is now heard in broadcast (a live Broadcast claim), or no longer is -- NetworkManager::setHeardInBroadcast().
   *
   * A transition only, once per change, and only for a user row whose
   * signing key is pinned, heard under that key: an unknown uuid's claims
   * pace no link (it has none), and the row the dial creates says so once
   * its link is up and its signing key pinned (syncLeaseLinks(),
   * applySigningKey()).
   */
  void heardInBroadcastChanged( VNumber user_id, bool is_heard );

  /**
   * @brief The probe on silence: user_id's Broadcast claim expired on the tick while it has a link -- NetworkManager::probeOnSilence().
   *
   * **Only an expiry**: a Bye says it is leaving (its TCP close follows),
   * a voided address has no live link to probe, and our interface going
   * away is our side, whose links die on their own.
   */
  void probeOnSilenceRequested( VNumber user_id );

  /**
   * @brief A dial the user asked for stopped being retried: the address is on-demand only now.
   *
   * **Said, not silent**: the console reports it as the `dialGaveUp` event.
   */
  void manualDialGaveUp( const NetworkAddress& network_address );

  /** @brief A host name the user asked to connect to resolved to no address worth dialing; the console reports it as the `hostNotFound` event. */
  void hostNotFound( const QString& host_name );

  /** @brief A host name the user asked to connect to resolved to network_address, which is being dialed (NetworkManager::hostLookedUp()). */
  void manualHostLookedUp( const QString& host_name, const NetworkAddress& network_address );

  /** @brief An attempt of a dial the user asked for ended without an answer; it is retried on its own (NetworkManager::manualDialUnanswered()). */
  void manualDialUnanswered( const NetworkAddress& network_address );

  /** @brief A dial the user asked for was not made: the administrator allows links only with a list of addresses, and network_address is not on it (NetworkManager::manualDialRefused()); the console reports it as the `dialRefused` event. */
  void manualDialRefused( const NetworkAddress& network_address );

  /** @brief Emitted once a previously online peer goes offline. Same VNumber-only shape as userConnected(); see its own comment. */
  void userDisconnected( VNumber user_id );

  /**
   * @brief Requests NetworkManager to send message to user_id, on link_id.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::sendMessage(),
   * the same request-only-in-one-direction pattern already used for
   * identityResolved()/resolveIdentity() -- Core never calls into
   * NetworkManager directly, only ever through a signal Qt can queue
   * across the thread boundary. link_id is the peer's primary link
   * (primaryLinkId()), or 0 when none is known; NetworkManager falls
   * back to any usable link when it is gone by the time this arrives.
   * send_class_hint is the sender's in-process class wish for the link's
   * send scheduler (SmartSendClass::classFor()), never on the wire; none
   * for almost everything. only_key, when not empty, names the key a link
   * must have proved to carry it: our SightDeclaration is bound to one.
   */
  void sendMessageRequested( VNumber user_id, const Message& message, quint64 link_id, std::optional<SmartSendClass::Class> send_class_hint,
                             const QByteArray& only_key = QByteArray() );

  /** @brief Requests NetworkManager to close one link -- see closePeerLink(). Meant to be connected (AutoConnection) to NetworkManager::closeLink(). */
  void closeNetworkLinkRequested( VNumber user_id, quint64 link_id );

  /** @brief Requests BluetoothManager to close one link -- see closePeerLink(). Meant to be connected (AutoConnection) to BluetoothManager::closeLink(). */
  void closeBluetoothLinkRequested( VNumber user_id, quint64 link_id );

  /** @brief Requests BluetoothManager to write one mesh frame -- see sendMeshFrameForTest(). Meant to be connected to BluetoothManager::sendMeshFrame(). */
  void bluetoothMeshFrameRequested( VNumber user_id, const QByteArray& frame, quint64 link_id );
  /** @brief Requests BluetoothManager to force the mesh's order -- see forceBluetoothMeshOrderForTest(). Meant to be connected to BluetoothManager::forceMeshOrder(). */
  void bluetoothMeshOrderForced( int order );

  /**
   * @brief Requests FileTransferIOWorker to open local_path read-only for a Send-side chunk stream -- see FileTransferIOWorker::openSendFile()'s own doc comment.
   *
   * Connected (AutoConnection) to m_fileTransferIOWorker directly in
   * Core's own constructor -- unlike sendMessageRequested()/NetworkManager,
   * Core owns this collaborator itself (see m_fileTransferIOWorker's own
   * doc comment), so no external wiring in ServiceHost is needed beyond
   * moving it to its own thread.
   */
  void openSendFileRequested( const QUuid& message_id, const QUuid& peer_uuid, const QString& local_path, FileSizeType size, qint64 modified_msecs );

  /**
   * @brief Requests FileTransferIOWorker to stream a file BeeBEEP made from bytes in memory -- see FileTransferIOWorker::openSendBytes()'s own doc comment. Connected in Core's own constructor, as openSendFileRequested().
   */
  void openSendBytesRequested( const QUuid& message_id, const QUuid& peer_uuid, const QByteArray& content_hash, const QByteArray& bytes );

  /** @brief Requests FileTransferIOWorker to close/forget the (message_id, peer_uuid) Send-side handle, if any -- pause/cancel/reject/completion/re-request. Never reentrant (FileTransferIOWorker::closeSendFile() emits nothing back), safe to emit from anywhere. */
  void closeSendFileRequested( const QUuid& message_id, const QUuid& peer_uuid );

  /** @brief Requests FileTransferIOWorker to read size bytes at offset for the (message_id, peer_uuid) Send-side handle -- see pumpSendTransfer()'s own doc comment for the reentrancy care its call site takes around this. */
  void readChunkRequested( const QUuid& message_id, const QUuid& peer_uuid, FileSizeType offset, qint64 size );

  /** @brief Asks the I/O worker to receive message_id's size bytes in memory (FileTransferIOWorker::openReceiveBuffer()). */
  void openReceiveBufferRequested( const QUuid& message_id, FileSizeType size );

  /** @brief Asks the I/O worker for message_id's bytes received in memory: onReceiveBufferTaken(). */
  void takeReceiveBufferRequested( const QUuid& message_id );

  /** @brief Requests FileTransferIOWorker to open local_path for a fresh Receive-side chunk stream, truncated to empty -- see FileTransferIOWorker::openReceiveFile()'s own doc comment. */
  void openReceiveFileRequested( const QUuid& message_id, const QString& local_path );

  /** @brief Requests FileTransferIOWorker to reopen an existing partial file for a paused/restart-survived Receive-side transfer at the smaller of truncate_to_offset and its size, reported back by receiveFileOpenedForResume() -- the resume's request waits for that report; see FileTransferIOWorker::openReceiveFileForResume()'s own doc comment. */
  void openReceiveFileForResumeRequested( const QUuid& message_id, const QString& local_path, FileSizeType truncate_to_offset );

  /** @brief Requests FileTransferIOWorker to close/forget the message_id Receive-side handle, if any -- pause/cancel/fail/completion. Never reentrant, same reasoning as closeSendFileRequested(). */
  void closeReceiveFileRequested( const QUuid& message_id );

  /** @brief Requests FileTransferIOWorker to close the message_id Receive-side handle and remove local_path -- a download failed whose bytes are worth nothing. */
  void discardReceiveFileRequested( const QUuid& message_id, const QString& local_path );

  /** @brief Requests FileTransferIOWorker to write data at offset into the message_id Receive-side handle. */
  void writeChunkRequested( const QUuid& message_id, FileSizeType offset, const QByteArray& data, bool is_last );

  /**
   * @brief Requests BluetoothManager to send message to user_id.
   *
   * Meant to be connected (AutoConnection) to BluetoothManager::sendMessage(),
   * same request-only-in-one-direction pattern as sendMessageRequested().
   * onTickEvent()'s outbox drain emits this one instead of
   * sendMessageRequested() only when user_id has no live network
   * connection but does have a live Bluetooth one -- never both, and
   * never neither, for a single queued message. link_id is the primary
   * link, as for sendMessageRequested(): two Bluetooth links of one user
   * id prove different keys, and the primary proves the pin. only_key as
   * for sendMessageRequested().
   */
  void sendBluetoothMessageRequested( VNumber user_id, const Message& message, quint64 link_id, const QByteArray& only_key = QByteArray() );

  /**
   * @brief Requests NetworkManager to close every live connection.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::disconnectAllPeers().
   * Fired either by a real OS suspend (onSystemSuspending()) or by
   * NetworkMonitor detecting a confirmed loss of usable network -- both mean
   * the same thing from here: nothing left to stay connected to.
   */
  void disconnectAllRequested();

  /**
   * @brief Requests NetworkManager to close user_id's connection, leaving every other one untouched.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::disconnectPeer().
   * Emitted by blockUser() -- see that method's own comment; the only
   * emitter today, but generic (targets a single peer, not "blocking"
   * specifically) should a future caller need the same one-peer-only
   * disconnect for an unrelated reason.
   * @param user_id Numeric id of the peer to disconnect.
   */
  void disconnectPeerRequested( VNumber user_id );

  /**
   * @brief Requests NetworkManager and BluetoothManager to close every link to user_id with a Bye carrying reason.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::closePeerLinks()
   * and BluetoothManager::closePeerLinks(). Emitted when user_id turns out
   * to be out of sight of our circles, or did not declare them in time: the
   * peer then knows why, and neither side takes the end for a failure.
   * @param user_id The peer.
   * Also when the person says a key is not user_id's (refuseE2EKeyChange()).
   * @param reason LinkByeReason::OutOfSight, LinkByeReason::SightNotDeclared, or LinkByeReason::IdentityNotProven for a refused key.
   * @param only_key Only the links that proved this key; empty: every one.
   */
  void closePeerLinksRequested( VNumber user_id, LinkByeReason reason, const QByteArray& only_key = QByteArray() );

  /**
   * @brief Requests NetworkManager to send one immediate Announce -- the "search users" action (searchNetworkUsers()).
   *
   * Meant to be connected (AutoConnection) to NetworkManager::requestBroadcast().
   * @param distance How far its unicast run around our address looks.
   * @param ask The search it is for: what the network thread's reports name (onSearchRunProgressed()).
   */
  void broadcastRequested( SearchDistance distance, quint32 ask );

  /** @brief One added network is to be asked, and nothing else: meant to be connected to NetworkManager::searchOneNetwork(). */
  void oneNetworkSearchRequested( const HostToContact& network, quint32 ask );

  /** @brief What addedAddressRows() says may have changed, whoever is online aside: the list, a name looked up, an address blocked. */
  void addedAddressesChanged();

  /** @brief The added addresses are now hosts: meant to be connected to NetworkManager::setAddedHosts(). */
  void addedHostsChanged( const QList<HostToContact>& hosts );

  /** @brief These saved addresses are no longer wanted: meant to be connected to a deletion in the database. */
  void knownAddressesDeleteRequested( const QList<KnownAddress>& rows );

  /** @brief stopSearch(): meant to be connected to NetworkManager::stopSearch(). */
  void searchStopRequested();

  /**
   * @brief Requests NetworkManager to announce from the start burst again.
   *
   * Meant to be connected to NetworkManager::restartPresence(). Fired once
   * NetworkMonitor confirms a usable network is available again, or on a
   * resume with the network already there -- never speculatively right after
   * a resume, specifically to avoid announcing before the network is back.
   */
  void presenceRestartRequested();

  /**
   * @brief Requests NetworkManager to leave the dark the suspend's Bye left it in (onSystemResumed()). Meant to be connected to NetworkManager::returnPresence().
   *
   * Fired at the resume whatever the network: the listener and Bonjour come
   * back at once, the Announce only with presenceRestartRequested().
   */
  void presenceReturnRequested();

  /** @brief Requests NetworkManager to open its listening sockets again (onBroughtBackToFront()). Meant to be connected to NetworkManager::reopenListeners(). */
  void listenersReopenRequested();

  /** @brief Asks NetworkManager to Ping every open link now and close the ones silent after probe_msecs (onBackgroundWake()); NetworkManager::probeLinksAtWake(). */
  void backgroundWakeProbeRequested( int probe_msecs );

  /** @brief The wake's own dials are asked for: NetworkManager answers dialsSettled() once none is in flight; NetworkManager::reportWhenDialsSettle(). */
  void backgroundWakeDialsSettleRequested();

  /**
   * @brief The wake's work is done (onBackgroundWake()): the platform may let the CPU sleep now.
   * @param elapsed_msecs How long the wake ran, from its start to now.
   */
  void backgroundWakeSettled( qint64 elapsed_msecs );

  /** @brief The wake's numbers changed: the platform's alarm arms the next wake with them. */
  void wakeConfigChanged( const WakeConfig& wake_config );

  /** @brief The health checks' numbers changed: GuiStallWatchdog probes with them from its next check. */
  void diagnosticsConfigChanged( const DiagnosticsConfig& diagnostics_config );

  /**
   * @brief Requests NetworkManager to send the Bye pair: the OS is about to suspend (onSystemSuspending()).
   *
   * Meant to be connected to NetworkManager::departPresence(); fired before
   * disconnectAllRequested(), so the Bye leaves while the network is there.
   * @param bye_written Called by the network once its first Bye is written; may be empty.
   */
  void departureRequested( const std::function<void()>& bye_written );

  /**
   * @brief Requests NetworkManager to attempt an outbound connection to network_address.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::connectToAddress().
   * Emitted by onGossipMessageReceived() for a peer a PeerListGossip
   * reported that isn't already known online -- see that method's own
   * comment -- and by every other path that wants a dial, each saying
   * what kind of dial it has.
   * @param network_address The address to dial.
   * @param reason What kind of dial this is; what follows from it is the network thread's dialer's decision, never the emitter's.
   * @param peer_uuid The peer the dial is for, when the emitter knows it (null otherwise): another peer's link from the same address does not make it "already connected".
   */
  void directConnectRequested( const NetworkAddress& network_address, DialReason reason, const QUuid& peer_uuid = QUuid() );

  /**
   * @brief directConnectRequested() for a host given by address or by name: connectToHost(), and a saved row that carries a name.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::connectToHost().
   * @param endpoint The host; a port of 0 means the default listening port.
   * @param reason What kind of dial this is.
   */
  void hostConnectRequested( const HostEndpoint& endpoint, DialReason reason );

  /** @brief Dial endpoint for the connection test test_id -- meant to be connected to NetworkManager::startConnectionTestDial(). */
  void connectionTestDialRequested( const QUuid& test_id, const HostEndpoint& endpoint );
  /** @brief Close the link the connection test test_id dialed -- meant to be connected to NetworkManager::endConnectionTestLink(). */
  void connectionTestLinkEndRequested( const QUuid& test_id );
  /** @brief Dial another node's test back at network_address -- meant to be connected to NetworkManager::probeWayBack(). */
  void connectionTestWayBackRequested( const QUuid& test_id, const NetworkAddress& network_address, int timeout_msecs );
  /** @brief The running connection test learned something: connectionTestRunner().steps() changed. */
  void connectionTestStepsChanged( const QUuid& test_id );
  /** @brief The connection test is over: its steps and cause are final. */
  void connectionTestFinished( const QUuid& test_id );

  /** @brief Remove every message of chat_id from the database, with their file transfer records and the vault's copies -- meant for ServiceHost; see clearChat(). */
  void chatClearRequested( VNumber chat_id );
  /** @brief chat_id was emptied here (clearChat()): a model showing it, or its preview, empties now. */
  void chatCleared( VNumber chat_id );
  /** @brief Messages past their time were deleted here: the rows of a model go, the chat stays as it is. */
  void chatMessagesExpired( VNumber chat_id, const QList<QUuid>& message_uuids );
  /** @brief keepMessagesRule(), or some chat's own rule, changed. */
  void keepMessagesRulesChanged();
  /** @brief Delete the next batch of messages due -- meant for ServiceHost, which answers onDueMessagesSwept(). */
  void dueMessagesSweepRequested( quint64 sweep_id, const MessageRetentionSweep& sweep, const MessageRetentionCursor& from, int max_messages );
  /** @brief A sweep has come to its end, or was replaced: what it freed is given back -- meant for ServiceHost. */
  void dueMessagesSweepEnded();
  /** @brief Count the messages due, max_messages at a time -- meant for ServiceHost, which answers dueMessagesCounted(). */
  void dueMessagesCountRequested( const QUuid& request_id, const MessageRetentionSweep& sweep, int max_messages );
  /** @brief The answer to requestDueMessagesCount(); -1 when the database could not say. */
  void dueMessagesCounted( const QUuid& request_id, qint64 count );
  /** @brief Move every message of from_chat_id into to_chat_id in the database, with their reactions -- meant for ServiceHost; see linkContact(). */
  void chatMergeRequested( VNumber from_chat_id, VNumber to_chat_id );
  /** @brief from_chat_id's messages now live in to_chat_id (linkContact()): a model showing either reads to_chat_id again, a preview follows. */
  void chatMerged( VNumber from_chat_id, VNumber to_chat_id );
  /** @brief linkSuggestionFor( new_id ) changed: shown, answered, or gone. */
  void linkSuggestionChanged( VNumber new_id );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief directConnectRequested()'s counterpart for an address the bridge saved: dial it with the old protocol (see onLegacyKnownAddressesLoaded()).
   * @param last_declared The circles its user's last HELLO declared, saved with its row: never a reason to withhold the dial, only to tell an abort out of its sight from an address gone native.
   */
  void legacyConnectRequested( const NetworkAddress& network_address, const CircleList& last_declared );
#endif

  /**
   * @brief The set isLegacyPeer() answers from grew with no userConnected() to say so: a 5.x contact known while offline.
   *
   * Emitted once per load, after every addition (onLegacyKnownPeersLoaded()),
   * so a view that caches the flag reads it again, and when a native
   * proof removes one (noteNativeProofOfLegacyPeer()). A peer marked as it connects is
   * followed by userConnected(), which the views already follow, and so is
   * one a direct native connection removes.
   * **Declared in every build, emitted only with the bridge**: the models
   * that follow it connect without an `#ifdef` of their own.
   */
  void legacyPeersChanged();

  /** @brief What firstKeysToConfirm() returns changed: a key came to wait, was answered, or a 5.x client came or went for one. Emitted with the bridge only. */
  void firstKeysToConfirmChanged();

  /**
   * @brief Requests NetworkManager to refuse both dialing out to and accepting from blocked_address from now on.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::blockAddress().
   * Emitted by blockNetworkAddress() -- see that method's own comment.
   */
  void blockAddressRequested( const NetworkAddress& blocked_address );

  /**
   * @brief Requests NetworkManager to reverse a previous blockAddressRequested() for the same host/host:port.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::unblockAddress().
   * Emitted by unblockNetworkAddress() -- see that method's own comment.
   */
  void unblockAddressRequested( const NetworkAddress& blocked_address );

  /**
   * @brief Requests BluetoothManager to start advertising and scanning.
   *
   * Meant to be connected (AutoConnection) to BluetoothManager::startSearching(),
   * fired by startBluetoothSearch().
   * @param asked_by Who started the search, for the line that opens it.
   */
  void bluetoothSearchRequested( SearchAskedBy asked_by );

  /**
   * @brief Requests BluetoothManager to stop advertising and scanning.
   *
   * Meant to be connected (AutoConnection) to BluetoothManager::stopSearching(),
   * fired by stopBluetoothSearch().
   */
  void bluetoothSearchStopRequested();

  /**
   * @brief Requests BluetoothManager to close every link it holds, each connection with a Bye -- a suspend (onSystemSuspending()).
   *
   * **Deliberately every link, the mesh's too**: the adapter may go away
   * while the system sleeps, and a link kept across it is written to at
   * the resume on what the platform already let go. Meant to be connected
   * to BluetoothManager::closeAllLinks(); the resume builds them again.
   */
  void bluetoothLinksCloseRequested();

  /**
   * @brief Requests NetworkManager to join the multicast group and send a fresh announcement.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::startMulticastDiscovery(),
   * fired by startMulticastSearch().
   */
  void multicastSearchRequested();

  /**
   * @brief Requests NetworkManager to leave the multicast group.
   *
   * Meant to be connected (AutoConnection) to NetworkManager::stopMulticastDiscovery(),
   * fired by stopMulticastSearch().
   */
  void multicastSearchStopRequested();

  /**
   * @brief The search somebody asked for (isSearching()) is over -- whether or not anybody was found.
   *
   * Never for one BeeBEEP started by itself. Bluetooth and multicast are
   * already stopped by then.
   * @param stopped True when whoever asked stopped it, false when it ran to its end.
   */
  void searchCompleted( bool stopped );

  /** @brief searchProgress() changed: at most once a second, only while a search is shown. */
  void searchProgressChanged();

  /** @brief unansweredRunAddresses() changed: a run finished, or a new search cleared it. */
  void unansweredRunAddressesChanged();

  /** @brief searchUsers() started a search, whoever asked; isSearching() is true only when somebody did. */
  void searchStarted();

  /**
   * @brief Raises a local, ephemeral event for whoever is watching Core (CoreServices today, a future UI layer).
   *
   * Never sent over the network and never persisted -- see Notification's
   * own class comment for why this is a distinct concept from Message.
   */
  void notificationRaised( const Notification& notification );

  /**
   * @brief A line BeeBEEP itself wrote into a chat (ChatMessage::isSystemLine()) -- the upgrade nudge in the default chat, "a message ... was not delivered" in the private chat with that peer.
   *
   * **Deliberately not chatMessageAdded()**: nothing saves it, nothing
   * counts it unread, no desktop notification and no chat-list preview
   * follow. Kept for the run in systemLines(), so a chat opened later
   * still shows it. The console's `chatSystemLine` event.
   * @param line The system line; groupId() is its chat.
   */
  void chatSystemLineAdded( const ChatMessage& line );

  /** @brief setDownloadFolder() changed where received files go. */
  void downloadFolderChanged();

  /**
   * @brief `Privacy/ShareProfileWith` changed (setProfileShareContactsOnly()), whoever changed it.
   *
   * **Why a signal**: the profile screen marks the fields only Contacts
   * see while the profile goes to Contacts only, and the console can change
   * the setting while that screen is open -- a mark left behind would lie.
   */
  void shareModesChanged();

  /**
   * @brief Emitted once something about an already-known user_id changed: preferences, profile or avatar.
   *
   * **Deliberately one generic signal**, not one per aggregate: *which*
   * field changed, and whether that means "redraw the row" or "just
   * refresh the avatar", is a presentation-layer question a UI-side model
   * answers by diffing against a fresh userManager().findUser(user_id) --
   * so Core's own signal surface never has to grow just because User
   * gains another aggregate later.
   */
  void userUpdated( VNumber user_id );

  /** @brief ownPresenceStatus() changed, or Busy's end did: by hand, by its end, or by a call starting or ending. */
  void ownPresenceStatusChanged();

  /**
   * @brief A peer's presence status as held here (User::peerPresence()) changed: received, run out, or cleared with its last link.
   *
   * Beside userUpdated(), which says any change: this one only the status, for the console's event.
   */
  void peerPresenceStatusChanged( VNumber user_id );

  /** @brief awayAfterMinutes() changed: the idle watcher's deadline follows. */
  void awayAfterMinutesChanged();

  /**
   * @brief Emitted when applyE2EIdentityUpdate() finds a genuinely different E2E public key than the one already pinned for user_id, and the incoming source's trust is equal or higher than whatever established the current anchor.
   *
   * The governing rule is explicit that a key *change* is never a
   * silent overwrite, whatever the trust comparison says -- so nothing
   * about user_id's pinned User::e2ePublicKey()/trustLevel() has
   * changed yet when this fires. A future UI surfaces this (the exact
   * wording depends on source: an in-person Bluetooth mismatch is a
   * stronger warning than a second disagreeing network report) and,
   * only on explicit user confirmation, calls
   * acknowledgeE2EIdentityMismatch() with the same new_key/source to
   * actually apply it. Core keeps the last one too, while the user stays
   * pending (pendingE2eKey()), so an interface made after the signal
   * still finds the decision; the caller carries new_key/source
   * forward, the same way any other confirmation dialog would.
   *
   * Never emitted for the *lower*-trust case (already Verified, a
   * network report disagrees) -- see e2eIdentityUpdateRejected() for
   * that one instead, which is never offered a path to acknowledgment
   * at all.
   * @param user_id The peer whose pinned E2E identity a new report disagrees with.
   * @param new_key The raw, not-yet-pinned X25519 public key reported.
   * @param source Where this report came from.
   */
  void e2eIdentityMismatchDetected( VNumber user_id, const QByteArray& new_key, Core::TrustSource source );

  /**
   * @brief Emitted when a network-sourced key -- a report, or a direct link's handshake -- disagrees with an already-Verified anchor and is rejected.
   *
   * The one case that must never even reach a user prompt ("since
   * prompting still lets an attacker win on a distracted tap") --
   * User::e2ePublicKey()/trustLevel() for user_id are left exactly as
   * they were; there is no acknowledgment path for this one, unlike
   * e2eIdentityMismatchDetected().
   * @param user_id The peer whose already-Verified E2E identity a network-sourced report disagreed with.
   * @param source `Handshake` when a direct link proved the other key -- someone presented this identity (the UI says so) -- `NetworkGossip` for a report.
   */
  void e2eIdentityUpdateRejected( VNumber user_id, Core::TrustSource source );

  /**
   * @brief Emitted whenever the E2E key pinned for user_id is replaced by a different one -- automatically (autoAcceptsE2EKeyChanges()) or through acknowledgeE2EIdentityMismatch().
   *
   * Never for a first-ever pin (TOFU) and never for a promotion that keeps
   * the same key. Meant for the neutral "security key changed" note in that
   * contact's chat (E2EIdentityController): informational only, the new
   * key is already in use when this fires.
   * @param user_id The contact whose pinned E2E key just changed.
   */
  void e2eIdentityKeyChanged( VNumber user_id );

  /** @brief Another installation presents this one's uuid, at where (an address, or "Bluetooth"): under another key (the same person on another PC, someone pretending to be them) or under our own key from another run (a copy of this installation: a restored backup, a copied folder, a cloned machine). Once per token per session. */
  void identityInUseElsewhere( const QString& where, IdentityInUseKind kind );

  /** @brief identityInUsePlace() or isIdentityInUseCopy() was set again: each time an installation is told and the rule lets it in, even with the same values; and when it ends, identityInUsePlace() then empty (expireIdentityInUse()). */
  void identityInUseChanged();

  /** @brief connection presents this installation's uuid under another key, or under our key from another run: NetworkManager closes it with a Bye saying so, and reports the place back (onIdentityInUseSeen()). */
  void identityInUseRefused( Connection* connection, const QByteArray& token, IdentityInUseKind kind );

  /**
   * @brief Emitted once a remote User has actually been removed from the repository -- today only by removeInactiveUsers(), for a peer that left no traces.
   *
   * Distinct from userUpdated(): a listener diffing against a fresh
   * userManager().findUser(user_id) on userUpdated() would just find an
   * already-gone user and have nothing to diff against, so removal needs
   * its own explicit signal. Never emitted for the local user, nor for a
   * peer the sweep only hides (that is userUpdated(), with
   * User::isHidden() set).
   * @param user_id The remote user that was just removed.
   */
  void userRemoved( VNumber user_id );

  /**
   * @brief Emitted when a remote User's row must be saved with nothing to show for it -- User::appearsInHistory() marked, a user minted from a uuid.
   *
   * **Deliberately not userUpdated()**: no list, screen or console client
   * has anything to redraw for it, and it comes with the first message of
   * every peer.
   */
  void userSaveRequested( VNumber user_id );

  /**
   * @brief Emitted once something about group_id actually changed -- locally (createCustomGroup()/addUserToGroup()) or via an incoming Group snapshot.
   *
   * Mirrors userUpdated()'s shape exactly: one generic "go re-fetch
   * groupManager().findGroup(group_id)" signal. Not emitted for an
   * incoming snapshot that decoded fine but changed nothing (e.g.
   * rejected by the admin gate).
   */
  void groupUpdated( VNumber group_id );

  /**
   * @brief Emitted once a ChatMessage is added, locally sent (sendChatMessage()) or received (onChatMessageReceived()) -- a new message, and nothing else.
   *
   * One unified, source-agnostic signal -- matching userUpdated()/
   * groupUpdated()'s own precedent: a listener wanting "a message was
   * added, go save it" shouldn't care whether it was local or
   * incoming; a UI listener can already tell the two apart via
   * message.senderId() == ID_LOCAL_USER.
   *
   * **A new message only**: what changes afterwards has its own signal,
   * carrying what changed and never the message -- a receipt
   * (chatMessageReceiptChanged()), the local read
   * (chatMessagesMarkedRead()), a withdrawal
   * (chatMessageRecipientsWithdrawn()), a reaction
   * (chatMessageReactionChanged(), chatMessageReactionPendingChanged()),
   * the star and the voice played. The one exception is the same message
   * shown again under low disk space -- first marked temporary, then once
   * it is saved (onChatMessagePersistenceDeferred(),
   * onDeferredChatMessageFlushed()).
   *
   * **Not emitted for onChatMessageReceived() until persistence confirms**
   * (see onChatMessageSaved()): a received message's very first
   * appearance on this signal is deliberately delayed until Core knows the
   * database round-trip actually succeeded, so a listener saving off this
   * signal (see ServiceHost::wireCoreAndDatabase()) never has to reconcile
   * "the sender was already told this was Delivered" with "our own copy
   * never made it to disk".
   */
  void chatMessageAdded( const ChatMessage& message );

  /**
   * @brief Emitted when one recipient's copy of an own message changed state -- dispatched, delivered, read, or given up.
   *
   * **What changed, never the message**: ServiceHost writes it as one
   * `UPDATE` of that recipient's row, the views patch the row they hold.
   * summary says where the whole message stands, from the copy Core holds,
   * so a listener needs no earlier signal to know whether everybody has
   * read it.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param recipient_id Whose copy moved.
   * @param state Its new state: Sent, Delivered, Read or Failed.
   * @param at When: the receipt's arrival, or now for Sent and Failed.
   * @param reason Why, for a Failed copy; None otherwise.
   * @param summary The message's overall state and counts after the change.
   */
  void chatMessageReceiptChanged( VNumber chat_id, const QUuid& message_uuid, VNumber recipient_id, ChatMessage::ReceiptState state,
                                  const QDateTime& at, ChatMessageReceiptReason reason, const ChatMessageReceiptSummary& summary );

  /**
   * @brief Emitted when the local user read received messages of chat_id -- once per marking, never once per message.
   *
   * Already written by the database (the marking is its answer); the
   * views patch their rows. The other direction -- a peer reading our
   * message -- is chatMessageReceiptChanged().
   * @param chat_id The chat.
   * @param message_uuids The messages now Read.
   * @param at When they were read.
   */
  void chatMessagesMarkedRead( VNumber chat_id, const QList<QUuid>& message_uuids, const QDateTime& at );

  /**
   * @brief Emitted when the own messages waiting in chat_id changed -- their count or their recipients (refreshWaitingMessages()).
   *
   * waitingMessagesIn() says what waits now; chatsWithWaitingMessages()
   * which chats have anything.
   * @param chat_id The chat.
   */
  void waitingMessagesChanged( VNumber chat_id );

  /**
   * @brief Emitted when copies of an own message were withdrawn: they will not be sent and no longer count among its recipients.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param recipient_ids The recipients whose copies were withdrawn.
   * @param reason Why.
   */
  void chatMessageRecipientsWithdrawn( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, ChatMessageWithdrawalReason reason );

  /**
   * @brief Emitted once when a group invitation from someone else is first shown.
   * @param message The invitation, in the private chat with its inviter (ChatMessage::invitation()).
   */
  void groupInvitationReceived( const ChatMessage& message );

  /**
   * @brief Emitted once when an answer to a group invitation, from someone else, has been acted on.
   *
   * On the inviter's side for an acceptance or a decline (completed,
   * refused, or answered "no longer valid"), on the invitee's for the
   * inviter's "no longer valid".
   * @param message The answer, in the private chat with its sender (ChatMessage::invitationAnswer()).
   * @param outcome What it came to here.
   */
  void groupInvitationAnswered( const ChatMessage& message, Core::InvitationAnswerOutcome outcome );

  /**
   * @brief Emitted when a group was adopted, or re-added to, on the strength of our acceptance -- the moment membership starts.
   * @param group_id The group, now in the chat list; Group::joinedByInvitationAt() is set.
   */
  void groupJoined( VNumber group_id );

  /** @brief Emitted when a GroupAcceptance must be written (upserted by its group uuid) -- see loadSavedGroupAcceptances(). */
  void groupAcceptancePersistRequested( const GroupAcceptance& acceptance );

  /** @brief Emitted when the GroupAcceptance of group_uuid must be deleted: adopted, answered "no longer valid", or expired. */
  void groupAcceptanceRemovalRequested( const QUuid& group_uuid );

  /**
   * @brief Emitted once per recipient whenever a file_transfers row needs to be created or updated.
   *
   * Fire-and-forget, exactly like chatMessageAdded()'s own DB persistence
   * connection (see ServiceHost::wireCoreAndDatabase()) -- there is no
   * in-memory FileTransferRecord repository in Core to look up, so (like
   * chatMessageAdded()) the full value is carried directly rather than
   * just an id. Today only ever emitted by finishSendingFile() (one call
   * per recipient of a successfully-prepared sendFile()); later phases
   * (receiving, chunk streaming, pause/resume) will reuse it for every
   * other state transition a FileTransferRecord goes through.
   */
  void fileTransferRecordChanged( const FileTransferRecord& record );

  /**
   * @brief Emitted once about a successfully-offered file: a warning for its chat (the person's own file is read from where it is, so moving it before a recipient offline has it loses the send).
   *
   * Purely transient, never persisted anywhere (not a ChatMessage, not
   * a Notification row) -- deliberately so: a banner is enough for a
   * warning that only matters while the transfer runs. A UI listener
   * (or a console client, via its own already-existing auto-subscribed
   * event stream) shows this as a transient banner/toast in that
   * conversation; missing it changes nothing about the transfer itself,
   * which behaves identically whether or not anyone saw the warning.
   * @param chat_id The chat the file was offered in.
   * @param text The warning: english() for the console, translated() where the interface shows it.
   */
  void fileTransferWarning( VNumber chat_id, const TranslatableText& text );

  /**
   * @brief Emitted when an accepted sendFile() request could not actually be completed -- see finishSendingFile().
   *
   * sendFile() itself already rejects an invalid chat_id synchronously (no
   * id minted, nothing queued, this signal never fires for that case); a
   * file it finds missing or unreadable at once (permissions, gone, a cloud
   * placeholder that fails) fires it with a null message_id -- nothing was
   * minted. Otherwise it covers a failure discovered only once the
   * off-thread hashing/caching pass actually ran (e.g. the file vanished or
   * became unreadable between sendFile() being called and the worker
   * actually opening it, or the cache write itself failed).
   * @param message_id The id sendFile() returned for this attempt; null when sendFile() refused the file at once.
   * @param chat_id The chat the file was being offered in.
   * @param reason The failure: FileTransferPreparationResult::errorMessage as it is, or a text of the
   * translations -- english() for the console, translated() where the interface shows it.
   */
  void fileTransferError( const QUuid& message_id, VNumber chat_id, const TranslatableText& reason );

  /** @brief findAttachmentForwardSource()'s answer, one for each call. */
  void attachmentForwardSourceAnswered( VNumber chat_id, const AttachmentForwardSource& source );

  /**
   * @brief Emitted once a new incoming attachment has cleared the acceptsFileTransfers()/dedup gates and is ready for a UI/console decision -- or already resolved by dedup, needing none.
   *
   * Fired from onFileTransferDedupCheckCompleted() in both outcomes (a
   * genuinely new offer awaiting acceptFileTransfer()/rejectFileTransfer(),
   * or one already marked Completed via dedup) -- a listener that cares
   * about the difference reads it off the record's own state via the
   * fileTransferRecordChanged() this always fires alongside, rather than
   * this signal growing a second boolean parameter for it.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param sender_id Who offered it.
   * @param attachment The offered file's own metadata.
   */
  void fileTransferOfferReceived( const QUuid& message_id, VNumber sender_id, const ChatMessageAttachment& attachment );

  /**
   * @brief Requests ServiceHost to look up a Completed file_transfers row sharing content_hash, reporting back via onFileTransferDedupCheckCompleted().
   *
   * The read half of the receive-side dedup check -- see
   * processIncomingAttachment(). Correlated by message_id alone (an
   * incoming attachment is only ever checked once), the same "reuse an
   * existing domain id instead of inventing a transaction id" precedent
   * ChatMessageReceiptPayload's own class comment already established.
   * @param sender_uuid The offering peer's privateUuid(): only its own rows are looked at; null for a voice note (the vault's reuse, from anyone).
   */
  void fileTransferDedupCheckRequested( const QUuid& message_id, const QByteArray& content_hash, const QUuid& sender_uuid );

  /**
   * @brief Requests ServiceHost to look up every Send row still open for content_hash, reporting back via onFileTransferSendDuplicateCheckCompleted() -- the check between hashing a file and offering it.
   */
  void fileTransferSendDuplicateCheckRequested( const QUuid& message_id, const QByteArray& content_hash, VNumber chat_id );

  /**
   * @brief The same content is still on its way in this chat: the person chooses which send to cancel; again when more files of the action are held.
   * @param action_id With chat_id, what answerSameFileQuestion() names.
   * @param chat_id The chat.
   * @param chat_name The person or the group.
   * @param file_names The files held so far.
   */
  void fileTransferSameFileAsked( const QUuid& action_id, VNumber chat_id, const QString& chat_name, const QStringList& file_names );

  /** @brief message_id is waiting for the person's answer: not in the chat yet, and what follows it need not wait. */
  void fileTransferOfferHeld( const QUuid& message_id );

  /**
   * @brief Requests ServiceHost to update only a file_transfers row's state column -- see DatabaseInterface::updateFileTransferState()'s own doc comment for why this is deliberately not a full saveFileTransfer() upsert.
   *
   * Used specifically by the two reactive handlers that learn of a state
   * change (onFileTransferRequestMessageReceived()/
   * onFileTransferControlMessageReceived()) without ever having held the
   * rest of that row's fields resident -- acceptFileTransfer()/
   * rejectFileTransfer(), which do hold the full record (from their own
   * short-lived pending-offers map), still emit fileTransferRecordChanged()
   * instead.
   */
  void fileTransferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by = FileTransferHold::None );

  /**
   * @brief A peer rejected a transfer this installation was sending it, naming why.
   *
   * Emitted alongside fileTransferStateChanged()'s own Rejected
   * transition, never instead of it -- a narrower companion signal, same
   * precedent fileTransferCheckpointChanged() set for Completed. Fires
   * only when *this* installation learns its own outgoing offer was
   * refused, never for its own local reject/accept decisions on an
   * incoming one (those already know their own reason).
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The peer who rejected it.
   * @param reason Why, as FileTransferControlPayload::Reason.
   */
  void fileTransferRejected( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason );

  /**
   * @brief The sender of a received file or voice note said it can no longer send it (FileTransferControl{Unavailable}).
   *
   * Beside fileTransferStateChanged()'s Receive -> Failed, never instead
   * of it: the row keeps FileTransferControlPayload::Reason::NoLongerAvailable
   * (persisted as its reject reason), the bubble says "File no longer
   * available", and retryFileTransfer() refuses it from then on.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The sender.
   */
  void fileTransferUnavailable( const QUuid& message_id, const QUuid& peer_uuid );

  /**
   * @brief A Send row ended Failed because the person's original is not the file offered: edited since (SourceChanged) or gone (NoLongerAvailable).
   *
   * Beside fileTransferStateChanged()'s Send -> Failed, and persisted as
   * the row's reject reason; the recipient was told Unavailable. On
   * SourceChanged the bubble offers "Send the changed file". **Deliberately
   * not fileTransferRejected()**: nobody refused anything.
   * @param message_id The message.
   * @param peer_uuid The recipient whose row ended.
   * @param reason SourceChanged or NoLongerAvailable.
   */
  void fileTransferSourceEnded( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason );

  /**
   * @brief A received file arrived whole and verified, but could not be put in the download folder (not writable, full).
   *
   * Beside fileTransferStateChanged()'s Receive -> Failed, just before it:
   * the bubble names the folder and asks for another. The received bytes
   * stay where they were, for a retry. **Deliberately not persisted**: a
   * later start shows the row's plain Failed.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The sender.
   * @param folder The download folder that refused it.
   */
  void fileTransferSaveFailed( const QUuid& message_id, const QUuid& peer_uuid, const QString& folder );

  /**
   * @brief Requests every row of message_id, for retryFileTransfer(), answered by onFileTransferRetryLookupCompleted().
   * @param message_id The message whose Receive row is retried.
   */
  void fileTransferRetryLookupRequested( const QUuid& message_id );

  /**
   * @brief Requests the requester's Send row and the message's own state, for a retry request, answered by onFileTransferRetryRequestLookupCompleted().
   * @param message_id The message the request named.
   * @param peer_uuid The requester's private uuid: its own row only.
   * @param requester_id Threaded through.
   * @param requested_offset Threaded through.
   */
  void fileTransferRetryRequestLookupRequested( const QUuid& message_id, const QUuid& peer_uuid, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @brief Requests a file BeeBEEP made from the vault, to serve it or forward it, answered by onVaultFetchCompleted() -- never the playback's own answer.
   * @param content_hash The file's content hash.
   */
  void vaultFetchRequested( const QByteArray& content_hash );

  /**
   * @brief Requests the bytes of a file BeeBEEP made be put in the vault before it is offered, answered by onCreatedFileVaultStoreCompleted().
   *
   * The same hash is the same bytes: a row already there is kept as it is,
   * with its first kind.
   * @param message_id The offer it is for.
   * @param content_hash The bytes' SHA-256, the vault's key.
   * @param plaintext_bytes The whole file.
   * @param kind What BeeBEEP made it as.
   */
  void createdFileVaultStoreRequested( const QUuid& message_id, const QByteArray& content_hash, const QByteArray& plaintext_bytes, VaultKind kind );

  /**
   * @brief A Send row of message_id settled (Completed, Rejected, its offer expired): if it is a picture BeeBEEP reduced or converted and every row of that content is settled, its copy leaves the vault (DatabaseInterface::settledCreatedCopyHash()).
   *
   * **The original stays the person's**: the bubble opens it, a forward
   * makes the copy again. Never on a Failed row, which a retry reopens.
   * @param message_id The message whose row moved.
   * @param settled_peer_uuids Its rows the TTL just expired (stored Failed), counted as settled; empty otherwise.
   */
  void createdCopyReleaseCheckRequested( const QUuid& message_id, const QList<QUuid>& settled_peer_uuids );

  /**
   * @brief The answer to requestVaultAttachment(), once for every request of message_uuid in flight.
   * @param message_uuid The message asked about.
   * @param kind What BeeBEEP made it as; meaningful only when ok.
   * @param bytes The whole file, checked against its hash; empty unless ok.
   * @param ok False when the message has no such row, its kind is not served, or the vault lost it.
   */
  void vaultAttachmentReady( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok );

  /** @brief Asks the database for an attachment's message and its transfer rows (a forward, an in-app read): onAttachmentLookupCompleted(). */
  void attachmentLookupRequested( const QUuid& source_message_uuid );

  /**
   * @brief Requests ServiceHost to look up a Send-side file_transfers row so streaming can actually begin, reporting back via onFileTransferSendLookupCompleted().
   *
   * Emitted by onFileTransferRequestMessageReceived() -- Core keeps no
   * resident copy of a Send-side row's localPath/fileSize/contentHash
   * once finishSendingFile() first persists it, so the file to actually
   * stream from can only be resolved via this round trip.
   * requester_id/requested_offset are threaded straight through to the
   * reply (same shape as
   * readCursorCheckRequested()/onReadCursorCheckCompleted()) rather
   * than stashed in a correlation map, since nothing else could race a
   * second lookup for the same key before this one's own reply arrives.
   */
  void fileTransferLookupRequested( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @brief Requests ServiceHost encrypt-and-store plaintext_bytes into beecache.db's voice_message_vault, reporting back via onVoiceMessageCachePersistCompleted().
   *
   * Emitted only for a voice-message attachment, from both
   * onFileTransferReceiveVerificationCompleted() (Receive side, replacing
   * the ordinary Downloads move) and onFileChunkAckMessageReceived()'s own
   * fully-acked branch (Send side) -- Core itself never touches
   * beecache.db's password/connection; this is the one round trip that
   * lets it ask for the encryption to actually happen without breaking
   * that separation.
   * @param message_id The announcing ChatMessage's own messageUuid().
   * @param peer_uuid The other party in this specific transfer.
   * @param direction Which side of the transfer this installation is on -- threaded straight through to the reply.
   * @param content_hash The complete file's own SHA-256 -- this vault's own primary key.
   * @param file_name Threaded straight through to the reply, for the Completed record it builds.
   * @param file_size Threaded straight through to the reply.
   * @param temp_path_to_remove_on_success The Receive-side `.partial` file to delete once vaulted; empty on the Send side.
   * @param plaintext_bytes The complete, unencrypted audio file content.
   */
  void voiceMessageCachePersistRequested( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction,
    const QByteArray& content_hash, const QString& file_name, FileSizeType file_size, const QString& temp_path_to_remove_on_success,
    const QByteArray& plaintext_bytes );

  /**
   * @brief Requests ServiceHost decrypt and return a previously vaulted voice note's bytes, reporting back via onVoiceMessagePlaybackFetchCompleted().
   *
   * The read half of requestVoiceMessagePlaybackBytes()'s own round trip.
   * @param content_hash The digest to look up.
   */
  void voiceMessagePlaybackFetchRequested( const QByteArray& content_hash );

  /**
   * @brief A previously requested voice note's decrypted bytes are ready -- the public answer to requestVoiceMessagePlaybackBytes().
   *
   * VoicePlaybackController's own sole subscriber: on ok, feeds
   * plaintext_bytes into a QBuffer and QMediaPlayer::setSourceDevice()
   * (never written to disk, not even transiently); on failure, leaves
   * whatever was already loaded/playing untouched.
   * @param content_hash The digest that was asked for -- lets a listener match this reply to its own request.
   * @param plaintext_bytes The decrypted audio bytes; empty/null if ok is false.
   * @param ok False if content_hash was never vaulted, or on decryption failure.
   */
  void voiceMessagePlaybackBytesReady( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok );

  /**
   * @brief Requests ServiceHost store a picture attachment's thumbnail in beecache.db -- storeAttachmentThumbnail()'s write, no reply.
   * @param content_hash The attachment's own contentHash -- the table's primary key.
   * @param thumbnail_bytes The encoded thumbnail.
   */
  void attachmentThumbnailStoreRequested( const QByteArray& content_hash, const QByteArray& thumbnail_bytes );

  /**
   * @brief Requests ServiceHost read and decrypt a stored thumbnail, reporting back via onAttachmentThumbnailFetchCompleted().
   * @param content_hash The attachment's hash to look up.
   */
  void attachmentThumbnailFetchRequested( const QByteArray& content_hash );

  /**
   * @brief A thumbnail asked for by requestAttachmentThumbnail() -- its answer.
   * @param content_hash The attachment's hash that was asked for.
   * @param thumbnail_bytes The decrypted thumbnail; null if ok is false.
   * @param ok False if none is stored for content_hash (the interface may make one from the file, when it is still there), or on decryption failure.
   */
  void attachmentThumbnailReady( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok );

  /**
   * @brief Requests ServiceHost to update only a file_transfers row's bytes_checkpoint column -- see DatabaseInterface::updateFileTransferCheckpoint()'s own doc comment.
   *
   * Fired periodically by the active chunk-streaming loop
   * (streamActiveSendTransfers()/onFileChunkMessageReceived()), never on
   * every single chunk -- the persisted checkpoint deliberately lags the
   * true in-memory offset.
   */
  void fileTransferCheckpointChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_checkpoint );

  /**
   * @brief **Testing only**: the checkpoint dieAfterReceiveCheckpointForTest() armed for was just requested; ServiceHost ends the process right after the database saves it.
   *
   * Emitted right after that checkpoint's fileTransferCheckpointChanged(),
   * so the task it queues runs behind the checkpoint's own on the database
   * thread. **Declared in every build** (a signal under a preprocessor
   * condition in a Q_OBJECT is moc-fragile); only a debug build connects
   * it, and only there can it be armed.
   */
  void terminationAfterDatabaseRequestedForTest( FileSizeType bytes_checkpoint );

  /**
   * @brief Emitted after every chunk sent or received, for a UI/console progress indicator.
   *
   * Purely a notification -- carries no state of its own, nothing here
   * is persisted (fileTransferCheckpointChanged() already covers that,
   * throttled). Fires once per chunk by design: a smooth progress bar is
   * exactly the point, and chunk cadence on a LAN is not fast enough for
   * this to be a real concern -- revisit only if it ever measurably is.
   */
  void fileTransferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_transferred, FileSizeType total_bytes );

  /**
   * @brief Requests ServiceHost to look up a paused/in-flight file_transfers row so it can actually be resumed, reporting back via onFileTransferResumeLookupCompleted().
   *
   * Emitted by resumeFileTransfer() (explicit) and
   * onFileTransferActiveRowsForPeerLoaded() (automatic, on reconnect) --
   * both need the same full row (localPath/contentHash/fileSize/
   * bytesCheckpoint) that pausing discarded from residency.
   */
  void fileTransferResumeRequested( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );

  /**
   * @brief Requests ServiceHost to look up a paused file_transfers row so it can be cleanly abandoned, reporting back via onFileTransferCancelLookupCompleted().
   *
   * Emitted only by cancelFileTransfer()'s paused-transfer branch -- the
   * active-transfer branches already hold everything needed (including,
   * on the Receive side, localPath to delete) without a database round
   * trip.
   */
  void fileTransferCancelRequested( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );

  /**
   * @brief Requests ServiceHost to load every file_transfers row of message_id, reporting back via onFileTransferSendOfferCancelLookupCompleted() -- cancelFileTransfer()'s branch for an offer of ours no map holds.
   * @param message_id The message whose Send rows to cancel.
   * @param peer_uuid Only this recipient's row, or null for every recipient's.
   */
  void fileTransferSendOfferCancelRequested( const QUuid& message_id, const QUuid& peer_uuid );

  /**
   * @brief The terminal half of a cancel: the transfer leaves every live list, and ServiceHost marks its file_transfers row Canceled.
   *
   * Emitted by finalizeCancelFileTransfer() for the side(s) actually
   * affected, and by the Cancel branch of
   * onFileTransferControlMessageReceived() for a peer-initiated cancel.
   * **The row is kept, not deleted**, so a history loaded after a
   * restart reads the transfer as canceled; the name is the live lists'
   * view (and the console event's).
   */
  void fileTransferRecordRemoved( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );

  /**
   * @brief Emitted by requestFileTransfers() -- see that method's own doc comment. Answered later via fileTransferListLoaded().
   * @param request_id Correlation id from requestFileTransfers().
   * @param message_id_filter As passed to requestFileTransfers() -- null means "every active row", non-null narrows to one message id.
   */
  void fileTransferListRequested( const QUuid& request_id, const QUuid& message_id_filter );

  /**
   * @brief Answers a requestFileTransfers() call once the database thread has replied.
   *
   * Invoked directly (not via a slot -- same reasoning as chatHistoryLoaded()'s
   * own doc comment: a pure read, nothing for Core itself to decide) via
   * `QMetaObject::invokeMethod( &core, &Core::fileTransferListLoaded, Qt::QueuedConnection, ... )`.
   * A listener must check request_id against whatever requestFileTransfers()
   * returned -- multiple requests can be in flight at once.
   * @param request_id Correlation id from requestFileTransfers().
   * @param records Every matching row, in no particular order.
   */
  void fileTransferListLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );

  /**
   * @brief Requests ServiceHost to look up every in-flight file_transfers row shared with one specific peer, reporting back via onFileTransferActiveRowsForPeerLoaded() -- the reconnect-triggered auto-resume trigger.
   *
   * Emitted from onPeerConnected() for every peer that connects, whether
   * a first-ever connection (harmlessly finds nothing) or a reconnect
   * after a disconnect-triggered auto-pause or an app restart
   * (loadPersistedActiveFileTransfers()), and from
   * onBluetoothPeerConnected() for a peer with no network link.
   * @param peer_id The peer that just connected, to route the FileTransferRequest reply to.
   * @param peer_uuid The same peer's persistent uuid, the row-matching key.
   */
  void fileTransferActiveRowsForPeerRequested( VNumber peer_id, const QUuid& peer_uuid );

  /**
   * @brief Requests ServiceHost to read one peer's file_transfers rows of one direction for several message ids in one database task, reporting back via onFileTransferRowsLookupCompleted().
   *
   * Collected by FileTransferLookupBatcher: the final acks of a
   * reconnect or the chunks of a window cost one task, not one each: a
   * burst of reads would otherwise queue ahead of the chat saves.
   * @param peer_id The peer the acks or chunks came from.
   * @param peer_uuid The same peer's persistent uuid, the row-matching key.
   * @param direction Send for final acks, Receive for stray chunks.
   * @param message_ids The rows to read.
   */
  void fileTransferRowsLookupRequested( VNumber peer_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, const QList<QUuid>& message_ids );

  /**
   * @brief Requests ServiceHost to read the downloads from one peer Completed at most max_age_days ago, reporting back via onFileTransferCompletedDownloadsLoaded().
   *
   * **Deliberately a number of days, not an instant**: the database counts
   * it on the clock that stamped updated_at (DatabaseInterface::loadCompletedDownloadsFrom()).
   * @param peer_id The peer to acknowledge them to.
   * @param peer_uuid The same peer's persistent uuid, the row-matching key.
   * @param max_age_days FileTransfer/FinalAckResendDays.
   */
  void fileTransferCompletedDownloadsRequested( VNumber peer_id, const QUuid& peer_uuid, int max_age_days );

  /**
   * @brief Requests ServiceHost to persist known_address to the known_addresses table -- fire-and-forget.
   *
   * Emitted from persistKnownAddress() whenever a link's address is
   * worth remembering for a future restart (onPeerConnected(),
   * onPeerLinkJoined()). Meant to be connected (a plain
   * direct connection, both on the main thread: same shape
   * userUpdated()/groupUpdated() already use in ServiceHost::wireCoreAndDatabase())
   * to a lambda marshaling the actual DatabaseInterface::saveKnownAddress()
   * call onto the database thread.
   * @param known_address The row to upsert.
   */
  void knownAddressPersistRequested( const KnownAddress& known_address );

  /**
   * @brief The saved addresses to announce to by unicast at every round (loadSavedKnownAddresses()); meant for NetworkManager::announceToSavedAddresses().
   * @param rows The rows of known, unblocked peers.
   */
  void savedAddressesAnnounceRequested( const QList<KnownAddress>& rows );

  /**
   * @brief Requests ServiceHost to persist blocked_user to the blocked_users table -- fire-and-forget.
   *
   * Emitted from blockUser() once the peer is already blocked in memory --
   * same shape/meaning as knownAddressPersistRequested(): meant to be
   * connected (a plain direct connection, both on the main thread, see
   * ServiceHost::wireCoreAndDatabase()) to a lambda marshaling the actual
   * DatabaseInterface::saveBlockedUser() call onto the database thread.
   * @param blocked_user The row to upsert.
   */
  void blockedUserPersistRequested( const BlockedUser& blocked_user );

  /**
   * @brief Requests ServiceHost to delete user_uuid's row from the blocked_users table -- fire-and-forget.
   *
   * Emitted from unblockUser() once the peer is already unblocked in
   * memory. Same wiring shape as blockedUserPersistRequested().
   * @param user_uuid The peer to remove from persisted storage.
   */
  void blockedUserRemovalRequested( const QUuid& user_uuid );

  /**
   * @brief Emitted whenever setLocalListenPort() actually changes localListenPort()'s value.
   *
   * AppController relays this 1:1 to QML the same way it already does for
   * networkMonitor()'s own onlineStateChanged() -- see AppController::localListenPort's
   * own Q_PROPERTY.
   */
  void localListenPortChanged();

  /**
   * @brief The system clock's plausibility changed: it fell below one of ClockGuard's floors, or stopped being below one.
   *
   * Emitted once at startup when there is something to say, and again
   * whenever a jump (or the user's own answer) changes the verdict --
   * never on every tick. The banner entry 73 point 5 describes is what
   * consumes it; `ConsoleServer` relays it as `clockStateChanged`.
   * @param looks_wrong True while a floor is broken by more than `Cleanup/ClockToleranceHours`.
   * @param violated_floor "Build" (certain), "Stored" (ambiguous) or "None" -- ClockGuard::floorToString().
   * @param system_clock_now What the machine's own clock says right now.
   * @param floor_value What the broken floor says, invalid when nothing is broken.
   */
  void clockStateChanged( bool looks_wrong, const QString& violated_floor, const QDateTime& system_clock_now, const QDateTime& floor_value );

  /**
   * @brief Requests ServiceHost to look up every Send-side file_transfers row still Offered past its own TTL, reporting back via onFileTransferOfferSweepLoaded().
   *
   * Emitted from sweepExpiredFileTransferOffers(), tick-throttled the
   * same way removeInactiveUsers() already is (see onTickEvent()'s own
   * comment) -- unlike that sweep, this one needs a genuine database
   * round trip, since Offered rows are not kept resident (there is no
   * in-memory FileTransferRecord repository).
   *
   * The round trip carries an active day, never an absolute cutoff: see
   * sweepExpiredFileTransferOffers()'s own doc comment.
   * @param today_active_day ActiveDayCalendar::today() -- rows still carrying no day of their own are stamped with it on the way.
   * @param ttl_active_days How many of this installation's own active days an untouched offer survives.
   */
  void fileTransferOfferSweepRequested( int today_active_day, int ttl_active_days );

  /**
   * @brief Requests ServiceHost to save a message received from the wire, if absent, and report the outcome back via onChatMessageSaved().
   *
   * Emitted by onChatMessageReceived() right after tracking message in
   * m_inbox, before anything is acknowledged to the sender -- mirrors the
   * existing "Core never calls into the other side directly, only ever
   * through a signal" rule already used for sendMessageRequested()/
   * disconnectAllRequested(). **Its one use**: every change to a stored
   * message is its own operation (chatMessageReceiptChanged(),
   * chatMessageReactionChanged(), ...), so the only outcome
   * onChatMessageSaved() ever matches to m_inbox is a received message's
   * own -- never a re-save of the same message racing it.
   * @param message The ChatMessage to persist; its id() is not yet known.
   * @param keep_existing_row True: ServiceHost uses DatabaseInterface::saveChatMessageIfAbsent(), so a sender's retry of a message this installation already holds never overwrites the local Read state, star, or reactions with the bare wire copy. False is the plain upsert, which nothing in Core asks for any more.
   */
  void chatMessageSaveRequested( const ChatMessage& message, bool keep_existing_row = true );

  /**
   * @brief Requests ServiceHost to delete one message outright -- see deleteMessageForMe().
   * @param message_uuid The message to remove from this installation's own beebeep.db.
   */
  void messageDeleteRequested( const QUuid& message_uuid );

  /**
   * @brief Emitted whenever pinMessage()/unpinMessage() actually changes chat_id's own pinned message.
   * @param chat_id The chat whose own pin state changed.
   * @param message_uuid The newly-pinned message, or a null QUuid if chat_id now has nothing pinned.
   */
  void pinnedMessageChanged( VNumber chat_id, const QUuid& message_uuid );

  /**
   * @brief Emitted whenever setChatMuted() actually changes chat_id's mute.
   * @param chat_id The chat.
   * @param muted Its new state.
   */
  void chatMutedChanged( VNumber chat_id, bool muted );

  /**
   * @brief Emitted whenever isChatArchived( chat_id ) may have changed: setChatArchived(), or the peer of a private chat hidden or back.
   * @param chat_id The chat.
   * @param archived isChatArchived( chat_id ) now.
   */
  void chatArchivedChanged( VNumber chat_id, bool archived );

  /** @brief Emitted whenever setChatDraft() (or a chat going away) actually changed chat_id's draft, set or cleared -- read it back with chatDraft(). */
  void chatDraftChanged( VNumber chat_id );

  /** @brief Emitted when a draft must be written (upserted by its chat id) -- debounced, see setChatDraft(). */
  void chatDraftPersistRequested( const ChatDraft& draft );

  /** @brief Emitted when the draft row of chat_id must be deleted: cleared, or its chat gone. */
  void chatDraftRemovalRequested( VNumber chat_id );

  /**
   * @brief Emitted at the end of blockUser()/unblockUser() when the block actually changed.
   * @param user_uuid The peer's persistent identity (a block outlives its User row, see unblockUser()).
   * @param blocked Its new state.
   */
  void userBlockedChanged( const QUuid& user_uuid, bool blocked );

  /**
   * @brief Emitted whenever setNotificationsEnabled() actually changes the global switch.
   * @param enabled Its new value.
   */
  void notificationsEnabledChanged( bool enabled );

  /**
   * @brief Emitted whenever setNotificationSoundEnabled() actually changes the beep's switch.
   * @param enabled Its new value.
   */
  void notificationSoundEnabledChanged( bool enabled );

  /**
   * @brief Emitted whenever the sound of a new message changes: setBeepSound(), setOwnBeepFile() (a new own file, the value perhaps the same).
   * @param value Its new value, one of BeepSoundNames.
   */
  void beepSoundChanged( const QString& value );

  /**
   * @brief Emitted whenever setWindowAlertEnabled() actually changes the flash's switch.
   * @param enabled Its new value.
   */
  void windowAlertEnabledChanged( bool enabled );

  /**
   * @brief Emitted whenever setWindowShownOnMessage() actually changes its switch.
   * @param shown Its new value.
   */
  void windowShownOnMessageChanged( bool shown );

  /**
   * @brief Emitted whenever setNewMessagesBarEnabled() actually changes its switch.
   * @param enabled Its new value.
   */
  void newMessagesBarEnabledChanged( bool enabled );

  /**
   * @brief Emitted whenever setInactiveUserDays() actually changes the threshold.
   * @param days Its new value, 0 for never.
   */
  void inactiveUserDaysChanged( int days );

  /**
   * @brief Emitted whenever setGroupMemberDays() actually changes the default for new groups.
   * @param days Its new value, 0 for off.
   */
  void groupMemberDaysChanged( int days );

  /**
   * @brief Emitted when a group's rules invited or removed somebody -- once per group per pass, never for a pass that did nothing.
   * @param group_id The group.
   * @param invited_ids The users the add rule invited (or added, a 5.x peer).
   * @param removed_ids The members the remove rule removed.
   */
  void groupRulesApplied( VNumber group_id, const QList<VNumber>& invited_ids, const QList<VNumber>& removed_ids );

  /**
   * @brief Emitted once at the end of a sweep that hid or erased somebody -- never for a sweep that found nobody.
   *
   * **One signal per sweep, not one per user**: what the interface shows
   * as one notice ("3 contacts not seen for 30 days were removed") and the
   * console as one event; userUpdated()/userRemoved() still come per user
   * for the lists.
   * @param hidden_ids The users hidden, kept for their messages.
   * @param erased_ids The users erased, who left no traces.
   * @param days The threshold the sweep used, in active days.
   */
  void inactiveUsersSwept( const QList<VNumber>& hidden_ids, const QList<VNumber>& erased_ids, int days );

  /**
   * @brief Emitted whenever what a sender is doing in chat_id changes -- they started, switched between typing and recording, or stopped/expired/disconnected.
   * @param chat_id The chat whose own typing state changed.
   * @param sender_id Whichever sender's own state just changed.
   * @param activity What sender_id is now doing there; Idle if they stopped.
   */
  void typingStateChanged( VNumber chat_id, VNumber sender_id, ChatActivity activity );

  /**
   * @brief Emitted whenever a reaction on a message actually changed -- set, replaced, or removed -- by the local user or a peer.
   *
   * The one signal for a reaction, never carrying the message:
   * ServiceHost writes the reaction's row, ChatMessageListModel patches
   * its resident row, ChatListModel re-reads lastReactions() for the
   * preview line, NotificationController decides whether to notify
   * (message_sender_id says whether the message was ours). Never
   * accompanied by chatMessageAdded() -- see
   * onReactionApplyLookupCompleted()'s own doc comment. The local
   * reaction's outbox is chatMessageReactionPendingChanged().
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param message_sender_id Who wrote the message; ID_LOCAL_USER for our own.
   * @param reactor_id Whose reaction changed; ID_LOCAL_USER for the local user's own.
   * @param emoji The reaction now in place for reactor_id; empty when it was removed.
   * @param is_removal True when reactor_id's reaction was removed.
   * @param at The reaction's own timestamp (last writer wins on it).
   */
  void chatMessageReactionChanged( VNumber chat_id, const QUuid& message_uuid, VNumber message_sender_id, VNumber reactor_id,
                                   const QString& emoji, bool is_removal, const QDateTime& at );

  /**
   * @brief Emitted when the set of recipients the local user's reaction (or its removal) still has to reach changed.
   *
   * **The whole current set, never a delta**: ServiceHost replaces the
   * message's outbox rows with it, so a restart re-sends the reaction to
   * exactly these (loadUndeliveredOutgoingChatMessages()). A set and a
   * removal never wait together -- a new reaction supersedes a removal
   * still on its way, a removal drops the reaction it removes. Emitted on
   * every local reaction and on every recipient reached or given up.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param recipient_ids Who is still owed it; empty once everybody was reached.
   * @param is_removal True when what is owed is the removal.
   * @param starts_waiting True for a local reaction, changed or removed -- a new act, whose recipients all start waiting today for the owed term (DatabaseInterface::expireOwedActs()); false when the set only shrank.
   */
  void chatMessageReactionPendingChanged( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, bool starts_waiting );

  /**
   * @brief Emitted when a message's text was edited by its sender -- the local user or a peer -- on this copy.
   *
   * The one signal of an edit: ServiceHost writes it (DatabaseInterface::editMessageText()),
   * the models patch their resident row, the console reports it. **Never
   * chatMessageAdded()**: an edit is not a new message and raises no notification.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param text The new text.
   * @param mentions The new text's mentions.
   * @param mentions_me Whether the new text calls the local user (a received message only).
   * @param edited_at The edit's stamp; invalid for an own edit made before any copy left (no "edited" mark).
   * @param change_shown_at When the edit is shown to have happened on this installation's clock -- information only (ChatMessage::changeShownAt()); invalid with edited_at.
   */
  void chatMessageEdited( VNumber chat_id, const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at, const QDateTime& change_shown_at );

  /**
   * @brief Emitted when a message was deleted for everyone by its sender -- the local user or a peer -- on this copy.
   *
   * ServiceHost writes it (DatabaseInterface::markDeletedForEveryone());
   * the models turn the row into the placeholder and blank the quotes of
   * the replies to it, the notification shown for it is withdrawn.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param sender_id Its sender; ID_LOCAL_USER for our own.
   * @param deleted_at The deletion's stamp.
   * @param change_shown_at When the deletion is shown to have happened on this installation's clock -- information only (ChatMessage::changeShownAt()).
   */
  void chatMessageDeleted( VNumber chat_id, const QUuid& message_uuid, VNumber sender_id, const QDateTime& deleted_at, const QDateTime& change_shown_at );

  /**
   * @brief Emitted when the recipients an own message's latest edit or deletion still has to reach changed: ServiceHost writes the set as the message's change outbox.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param recipient_ids Who is still owed it; empty once everybody acknowledged it.
   * @param starts_waiting True for a new edit or deletion, whose recipients all start waiting today for the owed term (DatabaseInterface::expireOwedActs()); false when the set only shrank.
   */
  void chatMessageChangePendingChanged( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool starts_waiting );

  /**
   * @brief Emitted when editChatMessage() or deleteChatMessageForEveryone() refused the change, after the lookup.
   * @param message_uuid The message.
   * @param is_delete True for a deletion.
   * @param refusal Why.
   */
  void chatMessageChangeRefused( const QUuid& message_uuid, bool is_delete, SmartMessageChange::Refusal refusal );

  /**
   * @brief Emitted when a vote on a poll changed on this copy -- the local user's or a peer's, cast, changed or taken back.
   *
   * ServiceHost writes it (DatabaseInterface::setPollVote()), the models
   * patch their row, the console reports it. **Never chatMessageAdded()**:
   * a vote changes a count, it is not a message, and notifies nobody.
   * @param chat_id The poll's chat.
   * @param message_uuid The poll's message.
   * @param voter_id Who voted; ID_LOCAL_USER for the local user.
   * @param answers The indexes chosen now; empty when the vote was taken back.
   * @param at The vote's stamp.
   */
  void chatPollVoteChanged( VNumber chat_id, const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at );

  /**
   * @brief Emitted when the recipients the local user's vote on a poll still has to reach changed: ServiceHost writes the set as the vote's outbox.
   * @param chat_id The poll's chat.
   * @param message_uuid The poll's message.
   * @param recipient_ids Who still has to acknowledge it; empty once nobody does.
   * @param starts_waiting True for a new vote, whose recipients all start waiting today for the owed term; false when the set only shrank.
   */
  void chatPollVotePendingChanged( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool starts_waiting );

  /**
   * @brief Emitted when a poll was closed on this copy -- by the local user, or its author's closing arrived: final_votes is the result.
   * @param chat_id The poll's chat.
   * @param message_uuid The poll's message.
   * @param closed_at The closing's stamp, on the author's clock.
   * @param final_votes The author's count, voter by voter, each with its name at the closing when the record is known.
   * @param absentees The record's people who could vote and did not.
   * @param record_known False only for a closing written before the record: its names are read live.
   */
  void chatPollClosed( VNumber chat_id, const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
                       const QList<ChatPollElector>& absentees, bool record_known );

  /**
   * @brief Emitted when votePoll() or closePoll() was refused, after the lookup.
   * @param message_uuid The poll's message.
   * @param is_close True for a closing.
   * @param refusal Why.
   */
  void chatPollActRefused( const QUuid& message_uuid, bool is_close, SmartPollRules::Refusal refusal );

  /**
   * @brief Emitted after an own edit or deletion whose recipients include BeeBEEP 5 peers: on their side the message stays as it was.
   *
   * Nothing at all is sent to a 5.x peer -- the old protocol has no such
   * change and no plain-text stand-in is sent through the bridge -- so the
   * sender is told whom the change did not reach.
   * @param chat_id The message's chat.
   * @param message_uuid The message.
   * @param legacy_peer_ids The 5.x recipients.
   * @param is_delete True for a deletion.
   */
  void chatMessageChangeMissedLegacyPeers( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& legacy_peer_ids, bool is_delete );

  /** @brief Emitted by setMessageStarred(): the local user's star on one message, now starred or not. */
  void chatMessageStarredChanged( VNumber chat_id, const QUuid& message_uuid, bool starred );

  /** @brief Emitted by markVoicePlayed(): the local user started playing that voice note. */
  void chatMessageVoicePlayed( VNumber chat_id, const QUuid& message_uuid );

  /** @brief A 5.x's voice note was vaulted on this installation, as Opus or as it came: the row and an open conversation take converted's audio and the length measured here (ChatMessageAttachment::takeConvertedVoice()). */
  void chatMessageVoiceConverted( const QUuid& message_uuid, const ChatMessageAttachment& converted );

  /** @brief Emitted by writeCallLength(): the call that invitation started is msecs here (ChatMessage::c_callInterrupted while it runs). */
  void chatMessageCallLengthWritten( VNumber chat_id, const QUuid& message_uuid, qint64 msecs );

  /** @brief Emitted by setMessageChangeConfig() when the edit or delete window changed: what the interface judges its menus by. */
  void messageChangeConfigChanged();

  /**
   * @brief Requests ServiceHost to query the database thread for a page of chat history.
   *
   * Emitted by requestChatHistory(). Unlike chatMessageSaveRequested()'s
   * two-hop shape (a private slot that decides what to do with the result,
   * then re-emits a signal), ServiceHost's own database-thread lambda
   * invokes chatHistoryLoaded() directly once it has an answer -- Core has
   * nothing to decide here, it's a pure passthrough, so the extra hop
   * would be dead weight.
   * @param request_id Correlation id from requestChatHistory().
   * @param chat_id Target chat, as passed to requestChatHistory().
   * @param oldest_message_id Pagination boundary, as passed to requestChatHistory().
   * @param limit Page size, as passed to requestChatHistory().
   */
  void chatHistoryRequested( const QUuid& request_id, VNumber chat_id, VNumber oldest_message_id, int limit );

  /**
   * @brief Answers a requestChatHistory() call once the database thread has replied.
   *
   * Invoked directly (not via a slot -- see chatHistoryRequested()'s own
   * comment) from ServiceHost's database-thread lambda via
   * QMetaObject::invokeMethod( &core, &Core::chatHistoryLoaded, Qt::QueuedConnection, ... ).
   * A listener must check request_id against whatever requestChatHistory()
   * returned to it -- multiple requests may be in flight at once.
   * @param request_id Correlation id from requestChatHistory().
   * @param messages The requested page, ordered chronologically; empty if the chat had nothing in range or the query failed.
   */
  void chatHistoryLoaded( const QUuid& request_id, const QList<ChatMessage>& messages );

  /**
   * @brief The file_transfers rows of a requestChatHistory() page's attachment messages -- delivered just before that page's own chatHistoryLoaded().
   *
   * **Read in the same database task as the page itself**: a model
   * showing the history only ever hears about a transfer live, through
   * fileTransferRecordChanged()/fileTransferStateChanged(), so without
   * this every attachment loaded after a restart looked like a fresh,
   * untouched offer. Invoked the same way as chatHistoryLoaded() and
   * sent first, so a listener has the states before the rows arrive.
   * @param request_id Correlation id from requestChatHistory().
   * @param records Every row (any peer, direction, state) of every attachment message in the page; empty if none has one or the query failed.
   */
  void chatHistoryFileTransfersLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );

  /**
   * @brief Requests ServiceHost to load the page that reaches message_uuid, answered by chatHistoryLoaded() -- emitted by requestChatHistoryUntil().
   * @param request_id Correlation id from requestChatHistoryUntil().
   * @param chat_id Target chat.
   * @param oldest_message_id The page starts just older than this; ID_INVALID for the newest.
   * @param message_uuid The message the page must reach.
   */
  void chatHistoryUntilRequested( const QUuid& request_id, VNumber chat_id, VNumber oldest_message_id, const QUuid& message_uuid );

  /**
   * @brief Requests ServiceHost to search chat_id's stored history -- emitted by requestChatSearch().
   * @param request_id Correlation id from requestChatSearch().
   * @param chat_id The chat.
   * @param search What is looked for, valid.
   * @param sender_ids The senders whose name matches (chatSearchSenderIds()).
   * @param before_message_id The read starts just older than this; ID_INVALID for the newest.
   */
  void chatSearchRequested( const QUuid& request_id, VNumber chat_id, const ChatTextSearch& search, const VNumberSet& sender_ids, VNumber before_message_id );

  /** @brief Requests ServiceHost to cancel a search -- emitted by cancelChatSearch(). */
  void chatSearchCancelRequested( const QUuid& request_id );

  /**
   * @brief A batch of messages a requestChatSearch() found, newest first, every batch older than the one before.
   *
   * Emitted by ServiceHost (a signal is an ordinary method once compiled,
   * as chatHistoryLoaded()). Never after a cancel of the same request.
   * @param request_id Correlation id from requestChatSearch().
   * @param message_uuids The messages found in this batch, never empty.
   */
  void chatSearchFound( const QUuid& request_id, const QList<QUuid>& message_uuids );

  /**
   * @brief A requestChatSearch() has read the whole history it was asked for -- also after a failure to open or read the file, logged: nothing more will be found.
   * @param request_id Correlation id from requestChatSearch().
   */
  void chatSearchFinished( const QUuid& request_id );

  /**
   * @brief Requests ServiceHost to mark chat_id's unread messages Read in the database, answered via onChatMessagesMarkedRead().
   *
   * Emitted by markChatRead(). No correlation id needed -- chat_id itself
   * is enough, and unlike requestChatHistory() there is only ever one
   * meaningful outstanding "mark this chat read" per chat at a time from
   * this process's own point of view.
   * @param chat_id Target chat, as passed to markChatRead().
   * @param at When the local user read them: this machine's clock now (never stored earlier than a message's own time).
   */
  void chatReadMarkRequested( VNumber chat_id, const QDateTime& at );

  /**
   * @brief Requests ServiceHost to mark one specific message Read in the database, answered via onMessageMarkedRead().
   *
   * Emitted by markMessageRead(). Deliberately one message per emission,
   * not a batch -- QML's own contract is one call per bubble becoming
   * visible.
   * @param chat_id Target chat, as passed to markMessageRead().
   * @param message_uuid The specific message, as passed to markMessageRead().
   * @param at When the local user read it.
   */
  void messageReadMarkRequested( VNumber chat_id, const QUuid& message_uuid, const QDateTime& at );

  /**
   * @brief Requests ServiceHost to query the database thread for one message, answered via onReactionSendLookupCompleted() -- the sendChatMessageReaction() half.
   *
   * Same one-message-per-emission shape and the same
   * DatabaseInterface::loadChatMessagesByUuids() reuse as
   * messageReadMarkRequested().
   * @param message_uuid The message, as passed to sendChatMessageReaction().
   * @param emoji The requested reaction, as passed to sendChatMessageReaction().
   */
  void reactionSendLookupRequested( const QUuid& message_uuid, const QString& emoji );

  /**
   * @brief Requests ServiceHost to query the database thread for the message an incoming reaction refers to, answered via onReactionApplyLookupCompleted().
   *
   * Plain Qt types only (no ChatMessageReactionPayload crossing the
   * thread boundary), so no metatype registration is needed for the
   * queued hop.
   * @param sender_user_id The reacting peer.
   * @param chat_id The chat the payload named, already resolved and membership-checked by onChatMessageReactionReceived().
   * @param message_uuid The message the reaction refers to.
   * @param emoji The reaction, empty for a removal.
   * @param timestamp When the peer made it.
   */
  void reactionApplyLookupRequested( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const QString& emoji, const QDateTime& timestamp );

  /** @brief Requests ServiceHost to load one own message for editChatMessage(), answered via onOwnEditLookupCompleted(). */
  void ownEditLookupRequested( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints );

  /** @brief Requests ServiceHost to load one own message for deleteChatMessageForEveryone(), answered via onOwnDeleteLookupCompleted(). */
  void ownDeleteLookupRequested( const QUuid& message_uuid );

  /** @brief Requests ServiceHost to load one own message for sendChatMessageAgain(), answered via onOwnResendLookupCompleted(). */
  void ownResendLookupRequested( const QUuid& message_uuid );

  /** @brief Requests ServiceHost to load the message a received edit or deletion names, answered via onReceivedChangeLookupCompleted(). */
  void receivedChangeLookupRequested( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const Message& message );

  /** @brief Requests ServiceHost to load the poll votePoll() names, answered via onPollVoteLookupCompleted(). */
  void pollVoteLookupRequested( const QUuid& message_uuid, const QList<quint8>& answers );

  /** @brief Requests ServiceHost to load one own poll for closePoll(), answered via onOwnPollCloseLookupCompleted(). */
  void ownPollCloseLookupRequested( const QUuid& message_uuid );

  /** @brief Requests ServiceHost to load the poll a received vote names, answered via onReceivedPollVoteLookupCompleted(). */
  void receivedPollVoteLookupRequested( VNumber sender_user_id, VNumber chat_id, const QUuid& message_uuid, const Message& message );

  /**
   * @brief Requests ServiceHost to load the message a reply in the room quotes (reply.replyToMessageUuid()), answered via onQuotedMessageLookupCompleted() -- always, an empty list included, or the reply is never saved.
   * @param reply The decoded reply, carried through the database thread unchanged.
   */
  void quotedMessageLookupRequested( const ChatMessage& reply );

  /**
   * @brief Emitted whenever a chat's own unread-message count changes.
   *
   * Carries the new count directly, deliberately unlike the id-only
   * userUpdated()/groupUpdated(): Core already has the exact int in hand at
   * every emission site, so re-deriving it via a second lookup would be
   * pure overhead for no benefit.
   * @param chat_id The chat whose count changed.
   * @param unread_count The new count.
   */
  void unreadCountChanged( VNumber chat_id, int unread_count );

  /**
   * @brief Emitted whenever a chat's own count of unread mentions of the local user changes -- always right before the unreadCountChanged() of the same change.
   * @param chat_id The chat whose count changed.
   * @param unread_mention_count The new count.
   */
  void unreadMentionCountChanged( VNumber chat_id, int unread_mention_count );

  /**
   * @brief Requests ServiceHost to find the messages this local user sent in chat_id whose read peer_id is still expected to acknowledge, answered via onReadCursorCheckCompleted().
   *
   * Emitted from onTickEvent(), one tick after onPeerConnected() records
   * peer_id in m_pendingReadCursorChecks -- same staggering shape as the
   * existing UserAvatarRequest promotion, applied here because (unlike an
   * avatar decision) answering needs a genuine database round trip: chat
   * messages are never resident in Core. One emission per (peer, shared
   * chat) pair -- the peer's own private chat and every CustomGroup both
   * belong to. **Never the room of whoever is online now**: it asks for
   * no read receipt, so it has no read cursor to reconcile.
   * @param peer_id The peer that just (re)connected.
   * @param chat_id One chat shared with peer_id.
   */
  void readCursorCheckRequested( VNumber peer_id, VNumber chat_id );

  /**
   * @brief Asks ServiceHost to apply a peer's read acknowledgment in the database, answered via onMessagesReadBy().
   *
   * Emitted by onChatMessageReadReceived() for every acknowledgment of a
   * chat other than the room: the database finds which of our messages
   * it applies to (DatabaseInterface::markReadBy()), memory or not.
   * @param chat_id The chat the acknowledgment was for.
   * @param recipient_id Whoever sent the acknowledgment -- the original messages' own recipient.
   * @param message_uuids The messages it names; empty means every one of them.
   * @param at When it arrived.
   */
  void readAcknowledgmentReceived( VNumber chat_id, VNumber recipient_id, const QList<QUuid>& message_uuids, const QDateTime& at );

  /**
   * @brief Asks ServiceHost to give up the own copies undelivered for too long, answered via onWaitingCopiesExpired().
   *
   * Emitted by noteActiveDay() when a new active day begins and the term
   * (DatabaseConfig::queuedCopyMaxActiveDays) is not 0; the start's own
   * sweep is ServiceHost's, before it reads the undelivered messages back.
   * @param today_active_day Today's number in the active-day calendar.
   * @param term_active_days How many active days a copy may wait.
   */
  void waitingCopiesExpiryRequested( int today_active_day, int term_active_days );

  /**
   * @brief Asks ServiceHost to forget the marks of the messages deleted here too long ago; nothing is answered.
   *
   * Emitted by noteActiveDay() when a new active day begins, a term of 0
   * included (the marks are then only stamped); the start's own is
   * ServiceHost's, with the waiting copies'.
   * @param today_active_day Today's number in the active-day calendar.
   * @param term_active_days How many active days a mark is kept (DatabaseConfig::deletedMessageMarkActiveDays).
   */
  void deletedMessageMarksExpiryRequested( int today_active_day, int term_active_days );

  /**
   * @brief Requests ServiceHost to look up, on the database thread, our own current read state for specific messages, answered via onReadStateCheckCompleted().
   *
   * Emitted by onChatMessageReadRequestReceived() -- the database-backed
   * answer to an incoming ChatMessageReadRequest, since there is no cheap
   * in-memory cursor to answer from.
   * @param sender_user_id Whoever asked -- also who onReadStateCheckCompleted()'s eventual reply goes to.
   * @param chat_id The chat the request was for.
   * @param message_uuids The specific messages being asked about.
   */
  void readStateCheckRequested( VNumber sender_user_id, VNumber chat_id, const QList<QUuid>& message_uuids );

private slots:
  void onNetworkOnlineStateChanged( bool is_online );

private:
  /**
   * @brief Saves the address a link reached user at, when it is worth a dial at a later start: the one decision of which links are remembered.
   *
   * **A discovery dial is not saved, unless the Announce came to us alone**:
   * discovery finds the peer again at the next start, and saving every
   * peer met by broadcast would make every start dial each colleague
   * whose computer is off. An Announce addressed to one of our own
   * addresses is how a network that filters broadcast lets the peer be
   * found, and nothing would find it there again. Every other link -- our
   * dial by address or name, an inbound one -- is saved.
   * @param user The peer, already known.
   * @param network_address The peer's own address on the link.
   * @param via_discovery The link is our dial answering an Announce.
   * @param dialed_for_unicast_announce That Announce was sent to one of our own addresses.
   * @param dialed_host_name The host name our dial looked the address up from; empty otherwise.
   * @param dialed_by_hand The person asked for our dial.
   */
  void persistKnownAddress( const User& user, const NetworkAddress& network_address, bool via_discovery, bool dialed_for_unicast_announce,
                            const QString& dialed_host_name, bool dialed_by_hand );

  /**
   * @brief Dials the saved rows: the address, or the host name once whatever addresses it once resolved to.
   * @param rows The rows to dial, already filtered.
   */
  void dialKnownAddresses( const QList<KnownAddress>& rows );

  /**
   * @brief The saved-address round on rows: a unicast Announce to each, then a dial of the rows whose peer has not linked -- loadSavedKnownAddresses()'s at a start, onBackgroundWakeProbesSettled()'s at a wake.
   * @param rows The rows, already filtered; none does nothing.
   */
  void announceThenDialSavedAddresses( const QList<KnownAddress>& rows );

  /**
   * @brief The end of loadSavedKnownAddresses()'s wait: dials the rows it still holds whose peer has not linked.
   * @param generation m_knownAddressWaitGeneration when the wait began; another one dials nothing.
   */
  void dialUnansweredKnownAddresses( quint64 generation );

  /** @brief The open wake's round has dialed (or had nothing to dial): asks NetworkManager when its dials settle. */
  void closeBackgroundWakeRound();

  /**
   * @brief The open wake is done: one line with how long it ran, then backgroundWakeSettled().
   * @param why What settled it, for the log.
   */
  void settleBackgroundWake( const char* why );

  /**
   * @brief Decodes a Message::Type::UserPreferences payload and applies it, called from onMessageReceived().
   *
   * A malformed payload or a sender not currently in the user repository is
   * logged and dropped, never treated as an error worth acting on further
   * -- the same tolerant handling every other decode-from-the-network path
   * in this codebase already applies (see e.g. ConnectionSocket's own
   * malformed-frame handling).
   * @param user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::UserPreferences.
   */
  void onUserPreferencesMessageReceived( VNumber user_id, const Message& message );

  /**
   * @brief A peer's SightDeclaration: kept, read against our circles, and judged -- the one place a link's sight is decided.
   *
   * The circles of ours it shares become its row's circles, its class the
   * row's class: what the rest of Core and the UI read. Held, a peer in
   * sight is admitted and our preferences follow; held or linked, one out
   * of sight is closed with a Bye OutOfSight. **Only our acceptance is
   * judged**: whether it accepts us is its own call, made on ours.
   */
  void onSightDeclarationReceived( const SightPeer& peer, const Message& message );

  /**
   * @brief The E2E key we talk to user under: the one a live link of it proves, the person's (personKeyOf()) when one of them proves it or none proves any.
   *
   * The key of the link our messages take (PeerLinkTable never elects a disputed link beside an undisputed one).
   */
  [[nodiscard]] QByteArray sightKeyOf( const User& user ) const;

  /**
   * @brief The E2E key that speaks for the person: the pinned one, or none while it waits to be confirmed (User::isE2eKeyChangeUnconfirmed()).
   *
   * **Pinned is not confirmed**: by default a new key is accepted by itself,
   * and whoever links alone under an away contact's uuid has theirs pinned.
   * Until the person confirms, that key is judged as any other -- its own
   * links, on its own word -- and the row's circles, the word kept, what
   * waits for the contact and their Announce ids stay as they were.
   *
   * **Empty has two meanings**: "no key is confirmed theirs" here, "every
   * link" in closePeerLinksRequested() and in the sends' only_key. The two
   * never meet on a native link, which always proves a key and is named by
   * it: an empty name is left to a BeeBEEP 5.x contact's link, which those
   * signals do not reach, and an Announce id is bound only under a confirmed
   * key. Whoever closes or sends under this key must keep it so.
   */
  [[nodiscard]] static QByteArray personKeyOf( const User& user );

  /** @brief user_id's key became the person's, accepted or confirmed: what it declared and the Announce ids it bound while it waited are theirs now. Nothing while it waits. */
  void takeKeyAsPerson( VNumber user_id );

  /** @brief Forgets what peer's key declared and the Announce ids it named: its last link is gone, or the person refused it. */
  void forgetWordsOf( const SightPeer& peer );

  /** @brief True while user_id's BeeBEEP 5.x is linked through the bridge: no PeerLink stands for that link, so a native one's end under the same uuid takes nobody offline. */
  [[nodiscard]] bool hasLegacyLink( VNumber user_id ) const;

  /** @brief The key link speaks for: the one its handshake proved, the person's (personKeyOf()) when it proved none. */
  [[nodiscard]] static QByteArray linkKeyOf( const User& user, const PeerLink& link );

  /** @brief The keys user_id is linked under and that are judged -- held and refused ones left out; its pin alone when it is linked with no link recorded. */
  [[nodiscard]] QList<QByteArray> judgedKeysOf( VNumber user_id ) const;

  /** @brief What key declared on a live link of user_id; nullptr when nothing. */
  [[nodiscard]] const LiveLinkWord* liveLinkWord( const SightPeer& peer ) const;

  /** @brief What word declared, as facts for CircleSight. */
  [[nodiscard]] static CircleSight::Facts factsOf( const LiveLinkWord& word );

  /** @brief Whether what arrives on peer's own links is dropped for sight: by the person's word for their key, by that key's own declaration for another. */
  [[nodiscard]] bool isLinkOutOfSight( const SightPeer& peer ) const;

  /** @brief A pin made or changed while a link that proved no key is up (a test fixture's): what was kept under the old pin follows it. */
  void moveKeylessSight( VNumber user_id, const QByteArray& old_key, const QByteArray& new_key );

  /**
   * @brief Our SightDeclaration for user, bound to its uuid and key, the E2E key of the link it goes on.
   *
   * **The one place what a peer is told of our circles is decided**: no
   * tokens when either key is unknown (it then shares none of its circles
   * with us), and the place a class-dependent declaration would go.
   */
  [[nodiscard]] SightDeclarationPayload sightDeclarationFor( const User& user, const QByteArray& key ) const;

  /** @brief Sends our SightDeclaration to peer at once, only on a link that proves its key: on a link held for judgement the outbox would wait for Online. */
  void sendSightDeclaration( const SightPeer& peer );

  /** @brief Those of our circles declaration says user shares, read with key, the one it was declared under. */
  [[nodiscard]] CircleList circlesSharedBy( const User& user, const LinkDeclaration& declaration, const QByteArray& key ) const;

  /** @brief user_id's row given what the declaration of the person's key says: its circles, its class. **Never another key's**, its only link included: the row is the person's. */
  void applyLinkDeclaration( VNumber user_id );

  /** @brief Keeps what the last link of the person's key declared as its KeptLinkWord, judged against our circles now: at its last link down. The far lists seen stay while the verdict does. */
  void keepLinkWord( VNumber user_id );

  /** @brief A far list of user_id's, as a hop carried it, and its verdict: news for its KeptLinkWord only if not seen since. */
  void noteFarListAfterLinkWord( VNumber user_id, const QList<QByteArray>& tokens, bool in_sight );

  /** @brief Every KeptLinkWord judged again against our circles, from the declaration it keeps: our circles changed. */
  void judgeKeptLinkWordsAgain();

  /** @brief The arrival number of user's latest link word, the link up or kept; none when neither. */
  [[nodiscard]] std::optional<qint64> linkWordArrival( const User& user ) const;
  /** @brief Applies the preferences m_preferencesPace held whose window ended: at each tick. */
  void applyDuePreferences();

  /**
   * @brief Offers user_id our preferences' digest and the one we hold of its, in place of our whole UserPreferences, the moment a link comes up.
   *
   * A 5.x peer through the bridge gets the whole preferences as before:
   * the bridge reads them, the exchange means nothing to it.
   */
  void offerPreferences( VNumber user_id );

  /**
   * @brief Reads user_id's PreferencesExchange: our whole preferences when the digest it holds of them is not our current one, and the copy we keep of its preferences applied as if it had just arrived when its own digest is that copy's.
   *
   * A malformed exchange counts as "holds nothing": the whole preferences
   * go, never a refusal. Taken only over a direct link: a relayed one is
   * dropped, as a link's preferences are never relayed.
   */
  void onPreferencesExchangeReceived( VNumber user_id, const Message& message );

  /**
   * @brief Whether user_id is told our presence status: **the one place that decides who is told**.
   *
   * **A contact only** (effectiveRelationship()): a
   * shared group gives nothing; never a blocked peer, never while its new
   * key is not confirmed (User::isE2eKeyChangeUnconfirmed(): told at the
   * confirmation, releaseKeyChangeHold()), and nobody at all while
   * `Privacy/ShareStatusWith` is `Nobody` (isStatusSharedWithContacts()).
   * "In a call" tells what the person is doing, and on a public network a
   * direct link may be a stranger's. **What it gives away, deliberately**:
   * a contact shown our Busy learns it is our contact -- the trade of
   * WhatsApp's "last seen: my contacts"; a stranger learns nothing, since
   * Available sends nothing.
   */
  [[nodiscard]] bool isToldOurPresence( VNumber user_id ) const;

  /** @brief Sends user_id our presence status now, over its direct links: what ownPresenceStatus() says, Busy's remaining time with it. */
  void tellPresence( VNumber user_id );

  /** @brief Sends user_id one Available, as a Busy that ended, and forgets it was told otherwise; never to a blocked peer. */
  void untellPresence( VNumber user_id );

  /** @brief `Privacy/ShareStatusWith` changed: to Nobody, untellPresence() to everyone told; back to Contacts, the linked contacts told as at a link-up. */
  void presenceSharingChanged();

  /**
   * @brief At a link-up, or when user_id becomes our contact: tells it our presence when it is not Available (silence means Available) and isToldOurPresence() admits it.
   *
   * Nothing for a peer that holds our current status already
   * (m_toldPresenceOtherwise), so a second moment of the same link-up --
   * the direct network judged after handleTransportUp() -- never tells twice.
   */
  void tellPresenceAtLinkUp( VNumber user_id );

  /**
   * @brief The one place a remote user's relationship is stored: sets it, its origin and its network on user, saves the row.
   *
   * Every other change of the row is the caller's, made on user before
   * this call. **Becoming our contact is an event here**: a user that was
   * not a Contact and now is hears our presence at once if it is on a
   * direct link (tellPresenceAtLinkUp(): only when we are not Available,
   * as isToldOurPresence() admits), unless it already holds our current
   * status.
   */
  void storeRelationship( User& user, User::Relationship relationship, User::RelationshipOrigin origin );

  /**
   * @brief Tells every directly linked peer isToldOurPresence() admits that ownPresenceStatus() changed, when it did or when forced.
   *
   * Available goes only to those told otherwise before. Emits
   * ownPresenceStatusChanged().
   * @param force Tells even when the status is the same: a Busy whose end changed.
   */
  void ownPresenceMaybeChanged( bool force );

  /** @brief Reads `Presence/Busy` and `Presence/BusyEndsAtUtc` at start: Busy back only if its end has not passed. */
  void restoreOwnPresence( QSettings& settings );

  /** @brief Reads `Notifications/BeepSound` at load: an unknown value as the default, "own" with no copy rewritten to it. */
  void loadBeepSound( QSettings& settings );

  /** @brief Whether one of our calls is on: an Active session of the call plugin; recomputed at each session start, end or suspension. */
  void onPluginSessionsChanged();

  /**
   * @brief Reads user_id's PresenceStatus: paced per peer, then applied (applyPresenceStatus()).
   *
   * Taken only over a direct link: a relayed one is dropped, as our own
   * is never relayed. A malformed one is logged and dropped.
   */
  void onPresenceStatusReceived( VNumber user_id, const Message& message );

  /**
   * @brief Applies one PresenceStatus of user_id: shown as PresenceStatusPayload::shown(), ended after its remaining time (at most 24 h).
   *
   * A status older than the one shown, by the sender's own clock, is
   * ignored; an unknown sender's is dropped. **Kept, never dropped, while
   * it cannot be shown yet** (m_presenceWaiting): a sender not Online yet
   * -- the frames a link carries before its identity resolves reach Core
   * ahead of the link-up -- or one whose new key is not confirmed; applied
   * at the link-up and at the confirmation (applyWaitingPresence()).
   */
  void applyPresenceStatus( VNumber user_id, const QByteArray& bytes );

  /** @brief Applies the status kept for user_id while it could not be shown (m_presenceWaiting), if any. */
  void applyWaitingPresence( VNumber user_id );

  /** @brief At each tick: the statuses the pace held whose window ended, the peers' statuses whose time ran out, and our own Busy at its end. */
  void applyDuePresence();

  /**
   * @brief Decodes a Message::Type::UserIdentityRequest payload and answers with the local displayName/color if actually newer.
   *
   * The "identity essentials" conditional-fetch pair, sent automatically
   * at connect time -- **never gated by authorization**, unlike the
   * extended UserProfile fields/avatar: displayName/color are
   * needed to render a contact row at all, with no reasonable "unknown"
   * fallback the way a missing avatar already has one (see
   * UserIdentityPayload's own class comment for why it's split out of
   * UserProfile for exactly this reason).
   * @param user_id Numeric id of the peer asking.
   * @param message A Message already confirmed to be of Message::Type::UserIdentityRequest.
   */
  void onUserIdentityRequestReceived( VNumber user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::UserIdentity payload and applies displayName/color onto the sender's User.
   *
   * A **partial** update, unlike onUserProfileMessageReceived()'s
   * wholesale replacement: only displayName()/color()/lastModified()
   * are overwritten, leaving every extended field untouched. Applied
   * unconditionally (the sender already decided it was newer).
   *
   * A non-empty e2ePublicKey() is handed to applyE2EIdentityUpdate()
   * with `TrustSource::Bluetooth` when user_id is Bluetooth-reachable
   * and not also network-reachable, `NetworkGossip` otherwise -- since
   * a successful exchange over a real `BluetoothConnection` *is* the
   * out-of-band proximity event.
   * @param user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::UserIdentity.
   */
  void onUserIdentityMessageReceived( VNumber user_id, const Message& message );

  /**
   * @brief Whether user is known here only as peer-list gossip made it: a uuid, an address, a key and the uuid-derived stand-in name.
   *
   * No profile of its own ever came (no version) and no identity card
   * either: what a peer that met it directly can hand over, the subject of
   * requestIdentityCardsFrom(). The local user never is.
   * @param user Any user.
   */
  [[nodiscard]] bool isKnownOnlyByGossip( const User& user ) const;

  /**
   * @brief Asks peer_id, whose gossip has just named them, for the identity cards of user_uuids -- one request for all of them.
   *
   * **The name as early as possible**: someone reached only through a
   * relay never opens a link here, so no identity exchange ever gives it a
   * name; the reporter met it, and holds the card it signed. **Never twice
   * at once**: a uuid already asked, of this peer or another, is left out
   * until its card arrives or GossipConfig::identityCardRequestMsecs
   * passes -- a digest round, a reconnect or a second reporter costs
   * nothing. Only over a direct link (the answerer's choice depends on what
   * it gossips to us): nothing is asked while a relayed message is being
   * delivered, or of a peer not Online.
   * @param peer_id The reporter.
   * @param user_uuids The people its gossip named that isKnownOnlyByGossip() says are known only so.
   * @param for_group Asked as members of a group (askForMissingMemberCards()): only a card with the keys the group's admin signed is taken.
   */
  void requestIdentityCardsFrom( VNumber peer_id, const QList<QUuid>& user_uuids, bool for_group = false );

  /**
   * @brief Asks, for each member of our groups whose card never came, an admin who is online, then the other members, one at a time (SmartMemberCardRequests).
   *
   * **Only for a member whose keys an admin signed** (Group::signedMemberKeys()):
   * those keys are what a card is judged by, and a 5.x member, who has no
   * card, has none. On the tick, never inside a snapshot: the cards it
   * carries are in by then, and what came through a relay is no moment to
   * ask. At once after a snapshot changed a group, then every
   * GossipConfig::identityCardRequestMsecs: an ask nobody answered goes to
   * the next person, and who has come online is asked.
   */
  void askForMissingMemberCards();

  /** @brief Whether group's members are an admin's signed word: the local user's, or another admin's of the group. */
  [[nodiscard]] bool areMembersSignedByAnAdmin( const Group& group ) const;

  /** @brief Who is in a group of ours together with user_id, its members signed by an admin: whom user_id may ask us the card of. Empty for one blocked. */
  [[nodiscard]] QSet<QUuid> membersOfGroupsSharedWith( VNumber user_id ) const;

  /**
   * @brief Answers a Message::Type::IdentityCardRequest with the cards held for the uuids asked.
   *
   * **Only a card of someone this node gossips to the asker**
   * (peerListEntriesFor(), with its circles rule), **or of who is in a group
   * with both of them** (membersOfGroupsSharedWith()): a card is no more than
   * the asker could already learn here, the group's list being in its hands
   * already, and asking for a uuid it was never told about returns nothing. Each card goes as its owner signed it.
   * **Always answered, even with no card**: the answer is what ends the
   * asker's wait. A relayed request is dropped -- a direct-link question.
   * @param sender_user_id The asker.
   * @param message A Message already confirmed to be of Message::Type::IdentityCardRequest.
   */
  void onIdentityCardRequestReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Hands user's newly kept card to every peer that asked for it before it was here and is still waiting.
   *
   * **Two peers reaching us together ask for each other** while each one's
   * identity exchange -- what hands its card over -- is still on its way:
   * the answer to such an ask is empty, and the asker, its ask still due,
   * would not ask again until its wait passed and a later gossip named her.
   * onIdentityCardRequestReceived() remembers those asks for
   * GossipConfig::identityCardRequestMsecs, and keepOwnIdentityCard() calls
   * this the moment the card arrives: each asker still waiting, Online and
   * in sight of her gets it at once -- an answer it accepts, its ask still
   * due and made of us.
   * @param user The peer whose card was just kept.
   * @param card_bytes That card, as she signed it.
   */
  void sendOwedIdentityCard( const User& user, const QByteArray& card_bytes );

  /**
   * @brief Applies the cards of a Message::Type::IdentityCards answer, each only if we asked sender_user_id for it.
   *
   * **At gossip level** (applyIdentityCard() with TrustSource::NetworkGossip):
   * the card reports its E2E key the way gossip does and gives a newer name
   * and color when that key is the one held; its signing key is never
   * pinned and nobody is introduced -- the peer handing it over can choose
   * which cards to give, never what one says. A card nobody asked that peer
   * for is dropped and counted, so a peer cannot name strangers into our
   * list. A relayed answer is dropped. **One asked for as a group's member**
   * is taken as the snapshot's own cards are (applyGroupMemberCards()), or
   * not at all: with other keys than the admin signed it is counted as
   * rejected, whatever it says.
   * @param sender_user_id The peer answering.
   * @param message A Message already confirmed to be of Message::Type::IdentityCards.
   */
  void onIdentityCardsReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Asks user_id itself, through a relay, for its identity when a sealed envelope of its carried a profile version newer than the one held.
   *
   * **The far peer's rename**: someone reached only through a relay never
   * opens a link here, so no identity exchange tells us that its name or
   * color moved; its envelopes carry its profile version
   * (RelayEnvelopePayload::originProfileVersion()), and a newer one asks it
   * -- **the peer, never a relay's copy**, which may be older, and only the
   * peer decides what our relationship entitles us to. The answer is the
   * relayed UserIdentity onUserIdentityMessageReceived() already applies
   * (name, color and version; never a signing key). **One in flight per
   * peer**: none again until its answer arrives or
   * OutboxConfig::relayIdentityRequestMsecs passes, so a burst of its
   * messages costs one request -- and a stamp no newer than the held
   * version asks nothing, so the exchange cannot loop. Nothing for a peer
   * Online here (a direct link has its own exchange), blocked, or out of
   * sight of our circles: what it sent was dropped, so nothing goes back.
   * @param user_id The envelope's origin.
   * @param profile_version The version its envelope carried; null asks nothing.
   */
  void requestIdentityThroughRelay( VNumber user_id, const QDateTime& profile_version );

  /**
   * @brief Sends user_id our own signed identity card through the relay, in clear, at most once per `relayIdentityRequestMsecs`.
   *
   * The one message a relay carries in clear, both ways of the key
   * exchange: **the request**, from drainOutboxFor() when what waits for
   * user_id cannot be sealed (no key of it here), and **the answer**, from
   * deliverRelayEnvelopeHere() to an origin's own card in clear (it lacks
   * our key, or it could have sealed). **Deliberately in clear**: sealed, it
   * would wait at the other end until our key is pinned, the very key it
   * carries. The card is public and signed by its own key; what the other
   * end may take from it is onIdentityCardsReceived()'s. The interval also
   * ends the exchange: a card answered by a card is not answered again.
   */
  void sendOwnCardThroughRelay( VNumber user_id );

  /**
   * @brief Shared "actually write the pin" step behind applyE2EIdentityUpdate()'s own silent-apply cases and acknowledgeE2EIdentityMismatch().
   *
   * No governing-rule decision left to make by the time this is called --
   * both callers have already established it is safe to write. A no-op
   * (not even userUpdated()) if user_id does not resolve to a known User.
   * @param user_id The peer to pin new_key against.
   * @param new_key Raw X25519 public key to pin.
   * @param trust_level The resulting User::trustLevel() -- Unverified from every caller in this build: a Bluetooth link proves a radio near, not who; Verified waits for a check two people make together.
   * @param to_confirm True for a first key the person must confirm (a 5.x user's): held and suspended as a replaced key is.
   */
  void pinE2EIdentity( VNumber user_id, const QByteArray& new_key, User::TrustLevel trust_level, bool to_confirm = false );

  /**
   * @brief Sets User::nativeProofAt() the first time user_id's identity proves itself natively, then closeLegacyLinkOf() it.
   *
   * Called by judgeProvenKey() when a direct link's handshake proves the
   * key that is (or becomes) pinned, by pinE2EIdentity() for a key pinned
   * as Verified (in person) and by deliverRelayEnvelopeHere() for a sealed
   * envelope that opens. **Deliberately never for gossip or an identity
   * card**: they prove nothing about who speaks. A no-op once set.
   */
  void noteNativeProof( VNumber user_id );
  /** @brief Whether peer_uuid is this installation's and peer_static_key another key: another installation using this identity, never a self-connection. */
  [[nodiscard]] bool isOwnIdentityElsewhere( const QUuid& peer_uuid, const QByteArray& peer_static_key ) const;

  /**
   * @brief Whether a peer presents this installation's identity from elsewhere, and how: another key, or our key under another run id.
   *
   * Our uuid and key with the same run id is a self-connection, and so is
   * an empty run id (a build before it, or no run id set here): both stay
   * today's silent discard. nullopt for anyone else.
   */
  [[nodiscard]] std::optional<IdentityInUseKind> identityInUseKindOf( const QUuid& peer_uuid, const QByteArray& peer_static_key, const QByteArray& peer_run_id ) const;

  /** @brief What onIdentityInUseSeen() tells one other installation by: the key, and for a copy of this one the key with its run id. */
  [[nodiscard]] static QByteArray identityInUseTokenOf( const QByteArray& peer_static_key, const QByteArray& peer_run_id, IdentityInUseKind kind );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief True when a BeeBEEP 5 HELLO presenting peer_uuid must be refused: that identity has proven itself natively (User::nativeProofAt()), or its row holds a key and was never known as 5.x (isLegacyPeer()).
   *
   * A 5.x HELLO carries no key, so taking it would let anyone who types the
   * uuid, or the account and domain it is derived from, speak as a
   * new-generation identity -- one met directly, or one known only by a key
   * a report carried (gossip, an identity card, a relay). **A key on a row
   * known as 5.x does not refuse**: such a report cannot lock a 5.x
   * colleague out of the bridge. **Deliberately refused, not mapped
   * to a separate unverified contact**: one person, one row. The cost is
   * accepted: someone who moved to 6.x and runs a 5.x client again with
   * the same account is refused there.
   */
  [[nodiscard]] bool isLegacyIdentityRefused( const QUuid& peer_uuid ) const;
#endif

  /**
   * @brief Judges the static key a direct link's handshake proved against user_id's pin and carries the verdict out.
   *
   * States the facts to SmartIdentityJudge and acts at the existing call
   * sites: pinE2EIdentity() for a first pin, a promotion or an accepted
   * change, markE2EKeyChangePending() for a mismatch,
   * e2eIdentityUpdateRejected() for a rejection. Every different key is
   * counted (NetworkStats::noteLinkKeyMismatch()) and logged with both
   * keys, whatever the verdict. **Never closes anything**: what a
   * different key withholds is authority -- the pin, Contact status --
   * never the connection. A no-op for an empty key.
   * @param user_id The peer the link resolved to.
   * @param proven_key The static key the link's handshake proved.
   * @param over_bluetooth True for a BLE link, an in-person exchange.
   */
  void judgeProvenKey( VNumber user_id, const QByteArray& proven_key, bool over_bluetooth );

  /** @brief Persists that user_id's key change waits for the user and emits e2eIdentityMismatchDetected() -- the mismatch step shared by applyE2EIdentityUpdate() and judgeProvenKey(). */
  void markE2EKeyChangePending( VNumber user_id, const QByteArray& new_key, Core::TrustSource source );

  /** @brief True while a live direct link of user_id carries a proven static key at all -- the handshake then speaks for its key, and a report about it (payload or gossip) is not applied. */
  [[nodiscard]] bool hasKeyedLiveLink( VNumber user_id ) const;

  /** @brief True while user_id has a disputed live link and either a live link proving its pin (Core cannot tell which link carried a payload) or a pin verified in person (a refused key never rewrites it): what it sends about itself is then not applied. */
  [[nodiscard]] bool isIdentityContested( VNumber user_id ) const;

  /**
   * @brief Logs a payload of type from user_id that did not decode: a warning the first time per (peer, type) in this run, debug after.
   *
   * **The one place for a malformed payload's line**: a peer chooses how
   * often it sends one, and a warning each time would let it fill the log.
   */
  void warnMalformed( VNumber user_id, Message::Type type );

  /** @brief True, with one warning logged, when an identity payload (payload_name, for the log) from user_id must not be stored because its identity is contested -- see isIdentityContested(). */
  [[nodiscard]] bool refusesIdentityPayload( VNumber user_id, const char* payload_name ) const;

  /** @brief Recomputes PeerLink::isDisputed for each of user_id's live links from its staticKey and the current pin, moving the primary off a disputed link. */
  void refreshLinkDisputes( VNumber user_id );

  /** @brief The local user's UserIdentityPayload as every send site sends it: with the signing key and its binding (IdentityBinding) when this installation has a signing identity. */
  [[nodiscard]] UserIdentityPayload localIdentityPayload() const;

  /**
   * @brief Keeps user_id's own identity card from its UserIdentity (format 4).
   *
   * Under applySigningKey()'s conditions (never relayed, a live link
   * proving the pinned E2E key) and only a card that verifies with both
   * pinned keys: it is then forwarded in the snapshots of the groups the
   * user is a member of, the admin vouching for its keys there.
   */
  void keepOwnIdentityCard( VNumber user_id, const QByteArray& card_bytes );

  /**
   * @brief Pins the signing key an incoming UserIdentity carries.
   *
   * Accepted only while a live link proves user_id's pinned E2E key
   * (isIdentityProven()), and only with a binding that verifies over the
   * user's uuid and that pinned key (a failing one is logged and counted,
   * NetworkStats::noteSigningKeyRejected()). A verified key different
   * from the pinned one replaces it: the signing key follows the E2E key's
   * owner.
   */
  void applySigningKey( VNumber user_id, const UserIdentityPayload& identity_data );

  /** @brief user_id's Connection claims set to its live links in m_peerLinks, on every link change and disconnection; leaseExpired() when that was its last claim. */
  void syncLeaseLinks( VNumber user_id );

  /** @brief Drops the Broadcast and Nearby claims past their expiry -- on the tick, no timer per peer. */
  void expireLeases();
  /**
   * @brief Ends the identity in use once nothing has shown it for its T (m_identityInUseUntilMsecs): the other installation is gone.
   *
   * Everything told is forgotten -- the place, the kind, the tokens and
   * places already said -- so the same installation back later is told
   * again, and identityInUseChanged() says it with an empty place.
   */
  void expireIdentityInUse();

  /** @brief Drops the Broadcast claims learned through an interface no joined network uses any more. */
  void keepLeaseInterfaces( const QList<JoinedNetwork>& joined_networks );

  /** @brief Counts, logs and signals leaseExpired() for each uuid that lost its last claim; never touches User::Status. */
  void noteLeasesGone( const QList<QUuid>& uuids );

  /** @brief Logs and signals nearbyLost() for each uuid whose Nearby claim ended. */
  void noteNearbyLost( const QList<QUuid>& uuids );

  /** @brief Logs and signals meshLost() for each uuid whose Mesh claim ended. */
  void noteMeshLost( const QList<QUuid>& uuids );

  /** @brief A contact's presence from the mesh: their Mesh claim added or renewed until its validity ends, at most meshPresenceValidityMaxSecs; meshHeard() when new. */
  void receiveMeshPresence( const CompactInbox::Fact& fact );

  /** @brief Floods this device's presence over the mesh, its slots those of the beacon presence, with meshPresenceHopLimit -- at each rotation. */
  void floodOwnMeshPresence();

  /** @brief floodOwnMeshPresence() once meshPresenceSecs have passed since the last, while on the air -- on the tick. */
  void floodOwnMeshPresenceWhenDue( qint64 now_msecs );

  /** @brief Whether user may recognise this device over Bluetooth: a slot in its presence, and its Identity on a link it dials. */
  [[nodiscard]] bool isAllowedToRecogniseMe( const User& user ) const;
  /** @brief Whether user is neither a contact nor in a group of ours: somebody met, whom only BluetoothRecognisedBy::Everyone lets recognise this device. */
  [[nodiscard]] bool isOnlyMet( const User& user ) const;
  /** @brief Who may have a slot in the beacon's presence, as SmartPresenceSlots takes them. */
  [[nodiscard]] QList<SmartPresenceSlots::Candidate> bluetoothPresenceCandidates() const;
  /** @brief A Bluetooth link to user under their pin came up: with no slot for them yet, a rotation bluetoothMetRotateSecs from the first so met gives one. */
  void noteMetOverBluetooth( const User& user );
  /** @brief Whether static_key is the key pinned for somebody blocked, whichever uuid it comes under. */
  [[nodiscard]] bool isBlockedKey( const QByteArray& static_key ) const;

  /** @brief Every user whose presence slot onBluetoothPresenceRead() tries: a pinned E2E key, not blocked, not local. */
  [[nodiscard]] QList<BluetoothRecognition::Contact> bluetoothRecognisable() const;

  /** @brief Turns the air on or off to match the facts and the switch: bluetoothAlwaysOnRequested() on a change, with a fresh presence first when it turns on. */
  void reconsiderBluetoothAlwaysOn();

  /** @brief A new beacon id and the presence behind it, slots chosen by SmartPresenceSlots among whoever may recognise this device, and a new session key for public beeps; bluetoothOwnPresenceChanged(). */
  void rotateOwnBluetoothPresence();

  /** @brief No beacon id and no presence from now on, on the links open too; bluetoothOwnPresenceChanged() with both empty. */
  void clearOwnBluetoothPresence();

  /**
   * @brief Gives the presence a search serves where the always-on air has none; bluetoothSearchPresenceChanged().
   *
   * **Always of the same form**: with nobody who may recognise this device
   * every slot is random, so a stranger who reads it learns nothing of who
   * is allowed. A beacon id of its own, fresh each time and never advertised.
   */
  void renewBluetoothSearchPresence();

  /** @brief Who may recognise this device changed: rotateOwnBluetoothPresence() while on the air, renewBluetoothSearchPresence() for a search under way. */
  void renewWhoRecognisesMe();

  /** @brief Whom a slot is made for in the presence of m_ownBluetoothPresenceRotation, among candidates. */
  [[nodiscard]] QList<BluetoothRecognition::Contact> bluetoothPresenceRecipients( const QList<SmartPresenceSlots::Candidate>& candidates ) const;

  /** @brief The presence behind beacon_id for recipients, valid for one rotation. */
  [[nodiscard]] QByteArray bluetoothPresenceFor( const QByteArray& beacon_id, const QList<BluetoothRecognition::Contact>& recipients );

  /** @brief What the compact inbox takes from Public envelopes, from the switches and the rc now. */
  void applyPublicListening();

  /** @brief rotateOwnBluetoothPresence() once bluetoothBeaconRotateSecs have passed since the last one, or early for whoever was just met (noteMetOverBluetooth()), while on the air -- on the tick. */
  void rotateOwnBluetoothPresenceWhenDue( qint64 now_msecs );

  /** @brief bluetoothContactDialRequested() for user when they are heard near, not online and something awaits delivery to them (hasDeliveriesAwaitingFor()) or a transfer waits for its lost link (hasTransferAwaitingBluetooth()). */
  void dialNearbyForQueuedMessages( const User& user );

  /** @brief user was removed, blocked or re-keyed: their pair keys, beacon ids and waiting mesh acks forgotten, the mesh inbox resynced, their Nearby claim ended (nearbyLost(), leaseExpired() when it was the last). */
  void forgetNearby( const User& user );

  /** @brief Ends uuid's Nearby and Mesh claims now: nearbyLost(), meshLost(), and leaseExpired() when one was the last. */
  void endBluetoothClaims( const QUuid& uuid );

  /**
   * @brief BlockOption::EmptyKeptData: the private chat emptied as clearChat() does, the photo and the profile's details gone.
   *
   * What waits to be sent to them in that chat goes with its messages, and a
   * transfer of one of them ends as a cancel ends it. **The versions held go
   * back to "none" with the bytes**: a peer is asked naming them, and would
   * answer nothing to a version it has -- unblocked and linked again, the
   * photo and the details come back. The names, the colour and the keys stay:
   * they are what recognises the one blocked.
   */
  void emptyKeptDataOf( VNumber user_id );

  /** @brief The pair's compact keys toward user, derived once and shared with the Bluetooth recognition; nullptr with no E2E identity here or no pinned key of theirs. */
  [[nodiscard]] const CompactPairKeys* compactPairKeysFor( const User& user );

  /**
   * @brief Gives a message being composed its uuid.
   *
   * A private message to a user with a pinned key takes the next id of
   * that user's own counter and the pair's derived uuid
   * (CompactMessageUuid::fromLocal()), whichever link carries it later;
   * any other message, or one whose id could not be kept, a random uuid.
   */
  void stampOutgoingMessageUuid( ChatMessage& message, const QUuid& group_uuid, const VNumberSet& recipients );

  /** @brief The next compact id of a private message to user_uuid: one already reserved, or reserveCompactMessageIds() of one first; none with no settings, or once such a write failed in this run. */
  [[nodiscard]] std::optional<quint32> takeCompactMessageId( const QUuid& user_uuid );

  /**
   * @brief Reserves counts[ uuid ] compact ids for each recipient beyond what each holds reserved: every ceiling written, one sync.
   * @return False, nothing reserved, with no settings or once a write failed in this run.
   */
  bool reserveCompactMessageIds( const QHash<QUuid, int>& counts );

  /** @brief The user a private message with group_uuid and recipients would take a compact id toward: the one recipient with a pinned key; an invalid user otherwise. */
  [[nodiscard]] User compactRecipientOf( const QUuid& group_uuid, const VNumberSet& recipients );

  /** @brief Forgets user_uuid's compact message counter: the user row was erased. */
  void forgetCompactMessageId( const QUuid& user_uuid );

  /** @brief Emits bluetoothAnswerableKeysChanged() when a user, a key, a block or the recognition setting changed since the last time. */
  void publishBluetoothAnswerableKeys();
  /** @brief Makes the mesh inbox's contacts every pinned, unblocked user again, and its blocked list the others, when a user, a key or a block changed since the last envelope. */
  void syncCompactInboxContacts();

  /** @brief A contact's text from the mesh: a row of their private chat, by the LAN's own path. */
  void receiveMeshText( const CompactInbox::Fact& fact );

  /**
   * @brief A beep from the mesh, a contact's or a stranger's: a row of the room by the LAN's own path, within its bytes and its pace, while the local user takes part; never acknowledged.
   *
   * A stranger's row has senderId() ID_PUBLIC_SENDER and its publicSender()
   * (the name cleaned, the key whole), its text cleaned as plain text,
   * unless hidePublicSender() hides that key. A call for help is marked
   * isCallForHelp(), a contact's as a stranger's.
   */
  void receiveMeshBeep( const CompactInbox::Fact& fact );

  /**
   * @brief A venue's authorised announcement from the mesh: a row of the room under ID_PUBLIC_SENDER, its publicSender() a Venue with its authorisation.
   *
   * Dropped for a blocked venue, out of the room, or -- on a trusted clock
   * only -- an authorisation past its end or standing over 90 days; on an
   * untrusted one its time is marked unchecked. Its text plain, under the
   * strangers' pace. No notification: only the room's unread count.
   */
  void receiveMeshAnnouncement( const CompactInbox::Fact& fact );

  /** @brief Writes the blocked venues' list, removing the key when it is empty. */
  /** @brief The person's `[Privacy] BeepDistanceOverBluetooth` put into meshPublicBeepHopLimit, as beebeep6.ini is read: before a --param or the rc. */
  void applyBeepDistanceOverBluetooth();
  /** @brief The person's `[Privacy] EarlierBeepsOverBluetooth` put into meshSquareHistoryBeeps, as beebeep6.ini is read: before a --param or the rc. */
  void applyEarlierBeepsOverBluetooth();

  /** @brief `[Privacy] BlockedVenues` as stored: each entry the key in base64, a space, the name it was blocked under. */
  [[nodiscard]] QList<QPair<QByteArray, QString>> blockedVenueEntries() const;
  void saveBlockedVenues( const QList<QPair<QByteArray, QString>>& entries );

  /**
   * @brief Whether chat_message is a beep that came over the mesh: no ack of either kind leaves for it.
   *
   * **Deliberately unacknowledged**: the room has no read receipt and its
   * sender's row lists only its LAN recipients, a pair-sealed ack cannot
   * name a public uuid, and a Message link's ack would wait, and ask for a
   * dial, for nothing.
   */
  [[nodiscard]] static bool isMeshBeep( const ChatMessage& chat_message ) noexcept { return chat_message.isOverMesh() && chat_message.groupId() == ID_DEFAULT_CHAT; }

  /** @brief A contact's ack from the mesh: each id's message, derived by the pair, Delivered to them. */
  void receiveMeshAck( const CompactInbox::Fact& fact );

  /** @brief Seals and sends the acks CompactAckQueue holds due at now_msecs -- on the tick. */
  void sendDueMeshAcks( qint64 now_msecs );

  /** @brief The way SmartMeshRoute chooses for user's waiting texts now; nearby_dial_failed when a Bluetooth dial to them just ended without a link. */
  [[nodiscard]] SmartMeshRoute::Way meshWayFor( const User& user, bool nearby_dial_failed ) const;

  /** @brief Whether message is a text the compact form carries to recipient_id (SmartMeshRoute::carries()). */
  [[nodiscard]] bool isCarriedByMesh( const ChatMessage& message, VNumber recipient_id ) const;

  /**
   * @brief A text just written, in the compact form to its one recipient when meshWayFor() says so, or always when forced: into the mesh outbox and sent alone, an attempt.
   * @return False when the mesh does not carry it, or it was not sent.
   */
  bool sendNewTextOverMesh( const ChatMessage& message, bool forced );

  /**
   * @brief A beep just written to the room, flooded over the mesh too when SmartMeshBeep admits it: Public, signed by the session key, written whole.
   *
   * A plain text within the room's bytes, the local display name (its
   * first CompactBeepPayload::c_maxNameBytes) and a slot for each contact
   * SmartPresenceSlots chooses among whoever may recognise this device, the
   * rest random. At meshPublicBeepHopLimit: the square is local. A beep
   * held back by the bucket goes to the LAN only, never queued.
   *
   * **Deliberately whole, never cut**: a piece would hide the kind, the
   * time and the content kind every relay judges a public packet by. The
   * mesh's limit and the longest name fit in one envelope a relay carries.
   */
  void floodBeepOverMesh( const ChatMessage& message );

  /** @brief A person's beep for the square, Public (PublicUrgent for a call for help), signed by the session key made here when none is: the name, the slots, written whole; empty, said, when it does not fit. */
  [[nodiscard]] QByteArray publicBeepEnvelope( const QUuid& message_uuid, quint32 written_at_secs, const QString& text, bool urgent );

  /** @brief The slots of a public beep signed by session_public_key: one for each contact SmartPresenceSlots chooses, then random ones. */
  void addMeshBeepSlots( CompactBeepPayload& beep, const QByteArray& session_public_key );

  /** @brief SmartMeshBeep's facts now: the room taken part in, the air on, someone only over the mesh, a mesh link with no Message connection. */
  [[nodiscard]] SmartMeshBeep::Facts meshBeepFacts() const;

  /** @brief Whether some user is reachable only over the mesh now (isReachableOnlyOverMesh()), among those the lease holds a claim for. */
  [[nodiscard]] bool hasAnyoneOnlyOverMesh() const;

  /** @brief message's compact content: its id, its time, its text. */
  [[nodiscard]] static QByteArray compactTextContent( const ChatMessage& message );

  /**
   * @brief Sends user's waiting texts over the mesh when meshWayFor() says so: each one the mesh carries into the mesh outbox, then what it holds due.
   *
   * Called where the way may have changed: the contact's presence heard
   * over the mesh, a Bluetooth dial to them failed. A text
   * the outbox gives up (meshOutboxAttempts, meshOutboxSecs) is not sent
   * over the mesh again in this run; **deliberately its row stays waiting**
   * for a link -- the ordinary outbox is the only truth about delivery.
   */
  void wakeMeshOutbox( const User& user, bool nearby_dial_failed );

  /** @brief Seals content of content_kind to keys' peer, padded to whole mesh packets, and asks for it on the mesh, cut in pieces when longer than a packet: the one way a sealed content leaves for the mesh. @return False when it cannot be sealed or cut. */
  bool sendSealedOverMesh( const CompactPairKeys& keys, quint8 content_kind, const QByteArray& content );

  /**
   * @brief recipient_id received message_uuid: their receipt Delivered, the message let go once no copy is owed, chatMessageReceiptChanged().
   * @param over_message_link True for a Message link's ack: a relay hop the copy went through is credited. False for the mesh's: the copy still queued for a link is withdrawn (stopOwingCopy()), no hop credited.
   * @return False, nothing changed, for a message not tracked or already Delivered or Read to recipient_id.
   */
  bool applyDeliveryAck( VNumber recipient_id, const QUuid& message_uuid, bool over_message_link );

  /**
   * @brief The one way a ChatMessageReceipt leaves: message_uuid joins recipient_id's receipts due, sent at the end of this turn of the event loop.
   *
   * **Batched, never delayed**: every receipt for one recipient falling due
   * in the same turn shares a frame (a peer back to 50 waiting messages
   * gets one, not fifty), and none waits for the outbox's tick. A receipt
   * lost with the process is not lost: its sender still owes the copy and
   * delivers it again, and a re-delivery is acknowledged again.
   */
  void postDeliveryReceipt( VNumber recipient_id, const QUuid& message_uuid );

  /** @brief Sends the receipts due, one frame per recipient in the order they fell due, split at ChatMessageReceiptPayload::c_maxMessageUuids. */
  void flushDeliveryReceipts();

  /** @brief refreshHeardInBroadcast() for each touched uuid -- probeOnSilenceRequested() for one that stopped being heard while linked when is_expiry -- then noteNearbyLost() and noteLeasesGone(). */
  void noteLeasesDropped( const ReachabilityLeaseTable::Dropped& dropped, bool is_expiry );

  /**
   * @brief Compares user's claim under its pinned signing key with m_heardInBroadcast and signals heardInBroadcastChanged() on a change.
   * @return True when user has just stopped being heard.
   */
  bool refreshHeardInBroadcast( const User& user );

  /** @brief user_id's row is going: heardInBroadcastChanged( false ) if it was heard, so NetworkManager's set stays bounded by the rows. */
  void forgetHeardInBroadcast( VNumber user_id );

  /**
   * @brief Queues the UserIdentityRequest, UserProfileRequest and UserAvatarRequest a peer is asked on connecting (handleTransportUp()), and again when a disputed link that kept its answers out goes away (onPeerLinkDown()).
   *
   * **An unchanged peer is not asked**: a request is skipped when the
   * peer's own Announce says its version equals our cached one and its
   * signing key is pinned (the identity request also needs no E2E change
   * pending) -- the answer could only be empty.
   *
   * @param bound_now True when called at the arrival of the link's own
   *        AnnounceBinding (postIdentityRequestsWhenBound()): its stamps are
   *        fresh, so they count without the peer heard in broadcast.
   */
  void postIdentityRequests( const User& user, bool bound_now = false );

  /**
   * @brief At a link-up: a known peer's connect-time requests wait for the link's AnnounceBinding, anybody else's go now.
   *
   * **Only where there is something to spare**: a peer we hold no profile
   * or avatar version for (never met, or nothing kept) is asked at once --
   * a new person's name and picture never come later than before. A known
   * one waits up to AnnounceConfig::identityWaitMsecs: since an Announce
   * is anonymous and its id new at every start, the binding is the first
   * word that tells us a restarted peer's versions (onAnnounceBindingReceived()
   * ends the wait). At the bound the requests go exactly as without a wait
   * (askIdentityRequestsPastTheirWait()); a link closed first posts nothing.
   */
  void postIdentityRequestsWhenBound( const User& user );

  /** @brief On the tick: the requests whose wait for a binding ran out go now, as at a link-up without one; a user no longer linked is dropped. */
  void askIdentityRequestsPastTheirWait();


  /** @brief Queues a UserProfileRequest naming the version we hold the extended fields at (UserProfile::detailsLastModified()). */
  void postProfileRequest( const User& user );

  /** @brief Queues a UserAvatarRequest naming the avatar version we hold. */
  void postAvatarRequest( const User& user );

  /**
   * @brief A linked peer's binding told a version newer than ours: noted for askAnnouncedChanges() on the next tick.
   *
   * **Once per told version**, compared with the one its previous binding
   * told: a responder that refuses (we are not its Contact, or it blocked
   * us) is not asked again every binding. This is how a push lost in
   * flight reaches us at the next binding; the push itself stays as well.
   */
  void noteAnnouncedChanges( const User& user, const QDateTime& previous_profile_version, const QDateTime& previous_avatar_version );

  /** @brief onAnnounceHeard() for an id a link bound to uuid: sight, the claim, the heard pace. */
  void onBoundAnnounceHeard( const QUuid& uuid, const HeardAnnounce& heard, qint64 now_msecs );

  /** @brief An AnnounceBinding from user_id: its ids bound to it when every one is proved, its stamps kept, an Announce of them heard before taken now. */
  void onAnnounceBindingReceived( const SightPeer& peer, const Message& message );

  /** @brief Tells user_id our Announce ids -- all of them to a person of our circle (isRelayContact()), only its link's network's current one to anybody else -- and our stamps; nothing to a peer waiting for our verdict or closing out of our sight. */
  void postAnnounceBinding( VNumber user_id );

  /** @brief postAnnounceBinding() to every linked peer: our ids or stamps changed. */
  void postAnnounceBindingsToLinkedPeers();

  /** @brief The scope of our ids user_id's network link runs over: its interface's, or the unicast runs' across a router; empty with no network link. */
  [[nodiscard]] QString announceScopeOfLink( VNumber user_id ) const;

  /** @brief user_id is no longer linked: its ids stay bound for a claim's time, then go (AnnounceBindingTable::release()). */
  void releaseAnnounceBinding( VNumber user_id );

  /** @brief An Announce from a host where another installation of our identity was refused keeps that warning alive for its T; never starts it. */
  void keepIdentityInUseHeardFrom( const HeardAnnounce& heard, qint64 now_msecs );

  /** @brief Drops from the noted and due announced changes of user_id what the connect-time requests just asked for. */
  void dropAnnouncedChangesAskedAtConnect( VNumber user_id );
  /** @brief On the tick: the requests requestAnnouncedChanges() noted during the previous tick, for each peer still linked whose announced version is still newer than ours -- **deliberately at least a whole tick later**, so the peer's own push, which usually lands first, costs no second request and answer. */
  void askAnnouncedChanges();

  /** @brief Queues the one UserIdentityRequest of postIdentityRequests() -- also sent alone by pinE2EIdentity() when a replaced key is proven by a live link, so the new signing key is not left for the next connect. */
  void postIdentityRequest( const User& user );

  /**
   * @brief Records user_id's direct network connection from host_address: effectiveRelationship() judges a link that proves no key by it.
   *
   * **Deliberately grants nothing**: no network, private or not, makes a
   * peer a contact or lifts a key-change suspension -- only the person does.
   */
  void onDirectNetworkConnection( VNumber user_id, const QHostAddress& host_address );

  /** @brief True while the administrator's rule of password holders applies: setPasswordHoldersAreContactsByPolicy() and a network password set. */
  [[nodiscard]] bool isPasswordHoldersRuleInForce() const;

  /** @brief True when user has at least one live link and every one proves its pinned key, none disputed. */
  [[nodiscard]] bool provesPinnedKeyOnEveryLink( const User& user ) const;

  /** @brief effectiveRelationship()'s rules for a stored Contact, the stored relationship aside: whether user counts as one now. */
  [[nodiscard]] bool storedContactCounts( const User& user ) const;

  /**
   * @brief Decodes a Message::Type::UserProfileRequest payload and answers with the local profile if authorized and actually newer.
   *
   * Sent by every peer at connect time (handleTransportUp()) and again by
   * requestUserProfileDetails() on demand. **Authorization gate, checked
   * first**: if canShareProfileWith(user_id) is false
   * (Privacy/ShareProfileWith is ContactsOnly and this peer does not count
   * as a Contact right now), the request is refused **silently** -- a chat
   * reply here would land in every non-contact's chat on every connection,
   * both ways -- and no conditional-fetch comparison is even attempted.
   * Otherwise, the conditional-fetch decision itself: sends a
   * Message::Type::UserProfile back (via the same tick-drained outbox
   * everything else destined for a peer already goes through) only if the
   * local user's own UserProfile::lastModified() is strictly newer than
   * the timestamp the peer claims to already have -- see
   * UserProfileRequestPayload's own class comment for why a
   * null/never-received timestamp from the peer needs no special-casing
   * here. A malformed payload is logged and dropped, same tolerance as
   * onUserPreferencesMessageReceived().
   * @param user_id Numeric id of the peer asking.
   * @param message A Message already confirmed to be of Message::Type::UserProfileRequest.
   */
  void onUserProfileRequestReceived( VNumber user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::UserProfile payload and stores it on the sender's User.
   *
   * Applied unconditionally: the sender already made the "is this actually
   * newer" decision before sending it (see onUserProfileRequestReceived()),
   * so there is nothing left to compare here. A malformed payload or a
   * sender not currently in the user repository is logged and dropped.
   * @param user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::UserProfile.
   */
  void onUserProfileMessageReceived( VNumber user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::UserAvatarRequest payload and answers with the local avatar if authorized and actually newer.
   *
   * Only ever arrives from requestUserProfileDetails() too, same as
   * onUserProfileRequestReceived() -- avatar shares that method's own
   * on-demand trigger. **Not gated by the sharing mode**: the avatar
   * goes to every peer that is not blocked, Discovered ones included; a
   * blocked peer is refused silently.
   * @param user_id Numeric id of the peer asking.
   * @param message A Message already confirmed to be of Message::Type::UserAvatarRequest.
   */
  void onUserAvatarRequestReceived( VNumber user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::UserAvatar payload and stores it on the sender's User.
   *
   * Applied unconditionally, same reasoning as onUserProfileMessageReceived().
   * @param user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::UserAvatar.
   */
  void onUserAvatarMessageReceived( VNumber user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::Group snapshot, translates it to local VNumbers, and applies it via GroupManager::applyIncomingGroupUpdate().
   *
   * Unlike the User handlers, no "!user.isValid()" guard is needed here:
   * sender_user_id is always already identity-resolved by construction --
   * onMessageReceived() is never invoked otherwise. A malformed payload is
   * logged and dropped, same tolerance as every sibling handler. Emits
   * groupUpdated() only if applyIncomingGroupUpdate() reports something
   * actually changed.
   * @param sender_user_id Numeric id of whoever sent this snapshot -- not necessarily the group's original editor, see Group::avatarLastModifiedBy()'s own comment.
   * @param message A Message already confirmed to be of Message::Type::Group.
   */
  void onGroupMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::ChatMessage payload, resolves it to a local chat id, and tracks it in m_inbox pending persistence.
   *
   * **Deliberately a plain lookup-or-drop, never resolveOrMintGroupId()**:
   * a chat message for a group whose gossip snapshot hasn't arrived yet
   * shouldn't happen in practice (onPeerConnected() already gossips every
   * shared CustomGroup on reconnect), so minting an orphaned VNumber here
   * would only paper over a real gap rather than handle an expected case.
   *
   * **A resolved CustomGroup no longer including sender_user_id in its
   * membership is a stray message from a removed member** (stale client,
   * a removeUserFromGroup() race, or a hostile peer) -- handed to
   * rejectStrayGroupMessage() instead of tracked/persisted/acked. 1-to-1
   * chats are exempt (no admin-gated membership to check against). **The
   * Default group has its own, differently-shaped check**: silently
   * dropped, no reply/correction sent, whenever the local user's own
   * `UserPreferences::participatesInDefaultChat()` is off --
   * `GroupManager` always keeps `ID_LOCAL_USER` in the Default group's
   * own `usersId()` regardless of this preference, so the CustomGroup
   * check above (`!group.hasUser(...)`) can never fire for it; a stale or
   * non-compliant peer that kept routing here after this installation's
   * own preference update is the only thing this guards against.
   *
   * **The room's own two steps**: a sender over the pace
   * (SmartDefaultChatPace) is dropped, never acknowledged, and counted
   * -- a writer reached through the bridge right now by the gentler
   * numbers of BeeBEEP 5, whose composer cannot be asked to wait; a
   * reply is first sent to the database for the message it quotes
   * (quotedMessageLookupRequested(), then
   * onQuotedMessageLookupCompleted()), since only its uuid travels. The
   * limit of maxDefaultChatTextBytes() is the writer's; what the room does
   * not take here goes by SmartDefaultChatPlacement.
   *
   * **Does not itself emit chatMessageAdded() or enqueue a
   * DeliveryAck** -- tracks the message in m_inbox and emits
   * chatMessageSaveRequested() instead, so onChatMessageSaved() is the
   * only place that acks, only once persistence is actually confirmed
   * (persist-then-acknowledge).
   * @param sender_user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::ChatMessage.
   */
  void onChatMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Handles a ChatMessage from a user no longer a member of the CustomGroup it targets: replies with an auto-response and re-sends the group's current snapshot so the sender's own copy self-corrects.
   *
   * If the *local* user is still a member of group: sends sender_user_id
   * an auto-response (via the shared sendAutoResponseChatMessage()
   * helper, never the public sendChatMessage() path, since this must
   * target exactly sender_user_id regardless of group's real membership)
   * plus group's current snapshot -- whether that snapshot actually
   * corrects anything depends on sender_user_id's own admin-gate, same
   * check an ordinary membership update already goes through. If the
   * local user is *also* no longer a member, both are skipped.
   * @param sender_user_id Numeric id of the user who is no longer a member of group but still sent into it.
   * @param group The CustomGroup the stray message targeted, as this local user currently knows it.
   */
  void rejectStrayGroupMessage( VNumber sender_user_id, const Group& group );

  /**
   * @brief Whether what sender_id sent in chat_id is over the pace of a non-contact's private chat, spending one of kind if not.
   *
   * Asked by each handler of a private chat's traffic once its chat is
   * resolved: false at once for any other chat (a group keeps its own
   * rules, the room its own pace) and for a sender whose
   * effectiveRelationship() is Contact -- a contact suspended by a key
   * change is paced, as is a 5.x peer. True means dropped: counted in
   * network_stats, never acknowledged, nothing shown.
   */
  [[nodiscard]] bool isOverStrangerPace( VNumber sender_id, VNumber chat_id, SmartStrangerChatPace::Kind kind );

  /**
   * @brief Builds and sends one auto-generated (isAutoResponse() true) ChatMessage to recipient_id, tracking it exactly like a real locally-sent message.
   *
   * Factored out of rejectStrayGroupMessage() for every case of "Core
   * itself needs to say something back to one specific peer, outside the
   * ordinary sendChatMessage() path". Tracked in m_pendingDeliveryAcks and
   * announced via chatMessageAdded() (persisted into this installation's
   * own chat history with recipient_id, same as any other sent message),
   * via the ordinary outbox -- not sent immediately, since this is a
   * background explanation, not a direct response to a request that must
   * arrive at once (contrast
   * requestUserProfileDetails()'s own immediate send).
   * @param chat_id The chat this reply appears in locally -- group.id() for a group-scoped reply, or recipient_id itself for a private-chat one.
   * @param group_uuid The wire chat identifier -- group.privateUuid() for a group-scoped reply, or a null QUuid for a private chat (same convention as ChatMessagePayload::groupUuid()).
   * @param recipient_id The single peer this reply is addressed to.
   * @param text The reply's own text (already translated via tr() by the caller).
   */
  void sendAutoResponseChatMessage( VNumber chat_id, const QUuid& group_uuid, VNumber recipient_id, const QString& text );

  /**
   * @brief Resolves a local chat_id to the QUuid it should carry on the wire, for an outgoing chat-scoped payload.
   *
   * Same null-for-private-chat / real-Group-uuid-for-a-CustomGroup
   * convention sendChatMessage() already establishes for
   * ChatMessagePayload's own groupUuid() field -- factored out here for
   * onChatMessagesMarkedRead()/onReadCursorCheckCompleted()/
   * onChatMessageReadRequestReceived(), which all need exactly this
   * resolution and nothing else. `sendChatMessage()`/`sendFile()`, which
   * also need the chat's current recipient list in the same pass, use the
   * wider `resolveChatParticipants()` below instead.
   * @param chat_id A local chat id: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId.
   * @return The Group's own privateUuid() for ID_DEFAULT_CHAT/a CustomGroup; a null QUuid for a private 1-to-1 chat.
   */
  [[nodiscard]] QUuid resolveOutgoingChatUuid( VNumber chat_id ) const;

  /**
   * @brief Rebuilds the wire payload of an already-created, locally-sent ChatMessage.
   *
   * Shared by retryUnacknowledgedChatMessages() and
   * loadUndeliveredOutgoingChatMessages(), which both re-send a message
   * long after sendChatMessage()/forwardChatMessage()/finishSendingFile()
   * built its original payload. **Carries every field those builders
   * set** -- reply-to and forwarded-from included, translated back to
   * uuids: a retry that rebuilt only the text, chat, timestamp,
   * auto-response and attachment would lose the reply and forward
   * context for a recipient who first receives the message through it.
   * @param chat_message A message this installation sent (senderId() == ID_LOCAL_USER).
   * @return The payload to wrap in a Message::Type::ChatMessage.
   */
  [[nodiscard]] ChatMessagePayload outgoingChatMessagePayload( const ChatMessage& chat_message ) const;

  /**
   * @brief Resolves chat_id into the group uuid/current recipient set shared by sendChatMessage() and sendFile().
   *
   * Factored out of sendChatMessage()'s own original inline block once
   * sendFile() needed the identical resolution -- unlike
   * resolveOutgoingChatUuid() above, this also lazily materializes a
   * private 1-to-1 chat's PrivateGroup entry
   * (GroupManager::privateGroupForUser()) and returns its recipient
   * set, with ID_LOCAL_USER always excluded.
   * @param chat_id A local chat id: ID_DEFAULT_CHAT, a CustomGroup id, or a peer's userId. Caller is responsible for rejecting ID_LOCAL_USER first, same as sendChatMessage()/sendFile() both already do.
   * @param out_group_uuid Set to the Group's own privateUuid() for ID_DEFAULT_CHAT/a CustomGroup, or a null QUuid for a private 1-to-1 chat. Untouched on failure.
   * @param out_recipients Set to the resolved recipient set, ID_LOCAL_USER excluded. Untouched on failure.
   * @return False if chat_id names nothing sendable (not the Default Chat, not a known CustomGroup, not a known peer) -- neither output parameter is touched in that case.
   */
  bool resolveChatParticipants( VNumber chat_id, QUuid* out_group_uuid, VNumberSet* out_recipients );

  /**
   * @brief Whether user_id may be told of, or tell us of, a silent peer in the room of whoever is online now: a member of the default group that counts as a Contact right now.
   *
   * **Narrower than the room on purpose**: the room is public
   * (resolveChatParticipants() takes everyone online), but a "please
   * check X" hint steers our probes, so in the room it is sent only to
   * Contacts about a Contact and accepted only from and about Contacts.
   * A stranger on the same Wi-Fi never decides whom we probe.
   */
  [[nodiscard]] bool isDefaultChatHintMember( VNumber user_id ) const;

  /**
   * @brief Shared outgoing-send tail for sendChatMessage()/forwardChatMessage(): enqueues the wire payload, updates every resident bookkeeping cache, emits chatMessageAdded(), and returns message.
   *
   * Factored out once forwardChatMessage() needed the identical tail
   * sendChatMessage() already had -- both callers finish building their
   * own ChatMessage/ChatMessagePayload (setting reply-to or forwarded-from
   * fields as appropriate) before handing them here; everything from that
   * point on (outbox enqueue, m_pendingDeliveryAcks, m_chatIdsWithMessages,
   * m_lastMessageByChatId, chatMessageAdded()) is identical either way.
   * @param message The fully-built outgoing ChatMessage (message.groupId() is used as the chat id throughout).
   * @param payload The matching wire payload to serialize and enqueue.
   * @param recipients The resolved recipient set (see resolveChatParticipants()) to enqueue payload to.
   * @return message, unchanged -- passed through so callers can return it directly.
   */
  ChatMessage finishOutgoingChatMessage( ChatMessage message, const ChatMessagePayload& payload, const VNumberSet& recipients );

  /**
   * @brief What every message of ours does before it is announced and posted: tracked for its receipts, its chat among those with messages and its preview, its recipients in the history.
   *
   * **Shared by text and attachments**: finishOutgoingChatMessage() and
   * offerPreparedFile() both call it, so a chat whose first message is a
   * file or a voice note gets its row in the chat list like one opened by
   * text. **Before the posts, not after**: post() with
   * SmartOutbox::Kind::Fresh writes to a reachable recipient inside the
   * call, and the write marks the copy Sent through m_pendingDeliveryAcks.
   * @param message The fully-built outgoing ChatMessage; message.groupId() is its chat.
   * @param recipients The resolved recipient set it will be posted to.
   */
  void trackOutgoingChatMessage( const ChatMessage& message, const VNumberSet& recipients );

  /**
   * @brief Whether a message of ours may go to the room of whoever is online now: within its bytes, somebody there to receive it, under its cap, within our pace -- in that order.
   *
   * On a refusal records lastDefaultChatRefusal() and its words. **The
   * pace is charged last**, so a message refused for another reason
   * costs no token. **Nobody there is a refusal**, not a message stored
   * with no recipient: it would wait for nobody, and the writer keeps
   * the text to send again once somebody arrives.
   * @param text The message's text.
   * @return True if it may go; the pace's token is spent then.
   */
  bool admitDefaultChatSend( const QString& text );

  /** @brief Copies chat_message's reply-to fields into payload, translated to uuids -- the quoted uuid alone for the room. */
  void setPayloadReplyTo( ChatMessagePayload& payload, const ChatMessage& chat_message ) const;

  /** @brief The end of every received chat message's decoding: tracked until its save is confirmed (InboxMessageManager), and saved insert-if-absent. */
  void acceptReceivedChatMessage( const ChatMessage& chat_message );

  /**
   * @brief Keeps chat_message, received for the room, where SmartDefaultChatPlacement says when the room does not take it: whole in the private chat with its sender, a preview in the room.
   *
   * **The whole message** keeps its uuid, so its sender's acknowledgment
   * and a retry find it; it is marked sent to everyone and **stored read**:
   * the room's preview is the message its sender meant for the room, so it
   * alone counts and notifies, under the room's own mute -- the same
   * message never rings twice. **The preview** is written here
   * (DefaultChatPreview, a uuid derived from the whole one's): never sent,
   * never acknowledged.
   * @param chat_message The message as decoded for ID_DEFAULT_CHAT.
   * @param kind What of it the room does not take (SmartDefaultChatPlacement::kindNotTaken()).
   */
  void keepOutsideTheRoom( const ChatMessage& chat_message, DefaultChatPreview::Kind kind );

  /**
   * @brief The mentions text makes in chat_id: ChatMentionScanner over its members, for a group only.
   * @param chat_id The chat written to: the room and a private chat get none.
   * @param text The message's final text.
   * @param hints The people picked in the composer's list.
   */
  [[nodiscard]] QList<ChatMention> scanMentions( VNumber chat_id, const QString& text, const QList<QUuid>& hints ) const;

  /**
   * @brief Takes a received message's mentions, as far as they hold here, and decides whether it calls the local user.
   *
   * In a group only: the message keeps the mentions of a known user or of
   * everyone, and mentionsMe() is set for one naming the local user, an
   * "@all", or a reply to one of the local user's messages. **Elsewhere
   * nothing is kept**, whatever the sender put in it: the room must stay
   * light, and in a private chat every message is already for its one
   * reader.
   * @param chat_message The message being received, its group and reply already resolved.
   * @param mentions What its payload carried.
   */
  void takeReceivedMentions( ChatMessage& chat_message, const QList<ChatMention>& mentions );

  /** @brief Counts a just-surfaced received message as unread, and as an unread mention of the local user when it is one, announcing each change. */
  void countUnread( const ChatMessage& chat_message );

  /** @brief Announces maxDefaultChatTextBytes() when it is another one: called wherever one of its facts changes. */
  void noteDefaultChatTextLimit();

  /**
   * @brief Counts the room's recipients now and tells SmartDefaultChatCap, announcing a flip (defaultChatSendingChanged()) and a new reach (defaultChatReachChanged()).
   *
   * The count is the size of resolveChatParticipants( ID_DEFAULT_CHAT )'s
   * set -- online, participating, in sight -- so the cap measures exactly
   * the fan-out it bounds. Called on every tick, right before a send to
   * the room, when a peer joins or leaves it and when the local user does.
   */
  void refreshDefaultChatCap();

  /** @brief Compares reportedRelayHopFor() for every routed user with m_reportedRelayHops and announces each change (userRelayHopChanged()). Called on every tick. */
  void refreshReportedRelayHops();

  /**
   * @brief Takes one recipient's copy of an outgoing chat message out of everything that still owes it: the outbox, the ack retry, the message's own recipients.
   *
   * The message is re-persisted by the caller (chatMessageAdded()), so
   * loadUndeliveredOutgoingChatMessages() never queues the copy again.
   * @param chat_message A tracked copy in m_pendingDeliveryAcks, changed in place.
   * @param recipient_id The recipient that is no longer owed it.
   * @return True if that recipient was still owed the message (Pending or Sent).
   */
  bool dropUndeliveredCopy( ChatMessage& chat_message, VNumber recipient_id );

  /**
   * @brief Takes one recipient's copy of an outgoing chat message out of the outbox and the ack retry, and marks that recipient "not delivered" (ReceiptState::Failed).
   *
   * The room's counterpart of dropUndeliveredCopy(): the recipient was
   * meant to get it and did not, so it stays among the recipients.
   * @param chat_message A tracked copy in m_pendingDeliveryAcks, changed in place.
   * @param recipient_id The recipient whose copy failed.
   * @return True if that recipient was still owed the message (Pending or Sent).
   */
  bool failUndeliveredCopy( ChatMessage& chat_message, VNumber recipient_id );

  /** @brief The half dropUndeliveredCopy() and failUndeliveredCopy() share: true if recipient_id was still owed chat_message, now out of the outbox and the ack retry. */
  bool stopOwingCopy( const ChatMessage& chat_message, VNumber recipient_id );

  /**
   * @brief Whether a tracked own message still has a copy in flight: a recipient Pending or Sent.
   *
   * **The one rule of m_pendingDeliveryAcks**: a message stays there only
   * while this is true. A Delivered copy waits for its read on disk, not in
   * memory (the read is applied by the database, onMessagesReadBy()), and
   * a Failed one waits for nothing.
   */
  [[nodiscard]] static bool isCopyStillOwed( const ChatMessage& chat_message );

  /** @brief For each chat with own messages waiting: how many, and the recipients still owed any of them, ordered -- what refreshWaitingMessages() compares. */
  [[nodiscard]] QHash<VNumber, std::pair<int, QList<VNumber>>> currentWaitingMessages() const;

  /**
   * @brief Announces that recipient_id's copy of chat_message moved to the state it now holds: chatMessageReceiptChanged(), with the message's summary.
   *
   * The one place every receipt transition goes through: it also keeps
   * Core's copy of the chat's last message (m_lastMessageByChatId) in step
   * when chat_message is that message, so the chat list's preview and its
   * next rebuild agree.
   * @param chat_message The copy just changed (in m_pendingDeliveryAcks, or a candidate loaded from the database).
   * @param recipient_id Whose copy moved.
   * @param reason Why, for a Failed copy.
   */
  void announceReceipt( const ChatMessage& chat_message, VNumber recipient_id, ChatMessageReceiptReason reason = ChatMessageReceiptReason::None );

  /** @brief Marks Core's copy of chat_id's last message Read by the local user, when message_uuid is that message -- the chat list's preview and its next rebuild agree with the database. */
  void markLastMessageRead( VNumber chat_id, const QUuid& message_uuid, const QDateTime& at );

public:
  /**
   * @brief Withdraws the copy of one outgoing chat message still owed to recipient_id: out of the outbox, out of the recipients, the message re-persisted without it.
   *
   * For a message whose delivery has become pointless -- a plugin
   * invitation that expired while its invitee was offline: landing
   * later it would only be refused by the receiver's clock. Nothing on
   * the wire.
   * @return True when that recipient was still owed the message (Pending or Sent) and the copy is now withdrawn.
   */
  bool withdrawUndeliveredChatMessage( VNumber recipient_id, const QUuid& message_uuid );

private:

  /**
   * @brief Turns every copy of a room message still unacknowledged at its deadline into "not delivered" (ReceiptState::Failed), on the tick.
   *
   * **Only the room's copies**: a private chat's or a group's queue waits
   * for its recipient. A copy past DefaultChatConfig::copyDeadlineMsecs
   * -- it could not leave, or its ack never came -- leaves the outbox and
   * the ack retry, the message stops being tracked (every copy is
   * Delivered or Failed now), and is re-persisted and re-announced
   * (chatMessageAdded()). Runs before retryUnacknowledgedChatMessages(),
   * so a late copy fails instead of being sent again.
   */
  void failLateDefaultChatCopies();

  /**
   * @brief Withdraws every still-undelivered copy of our group messages whose member is now out of sight by its own word.
   *
   * **A member out of sight is no recipient** (resolveChatParticipants()),
   * but a member we knew nothing fresh of was one when the message was
   * written: once its Announce or preferences, or our own new circles,
   * say otherwise, what it was owed leaves the outbox and the message's
   * recipients, and is re-persisted without it. Private chats keep theirs:
   * a message written to one person waits until the two see each other
   * again. Called where sight is judged anew, never on every Announce.
   * **Never on a far list** (isOutOfSightByOwnWord()): a hop's unsigned
   * word only holds a copy, it never takes it away.
   */
  void withdrawGroupCopiesOutOfSight();

  /**
   * @brief A native peer with a first key still to confirm on a 5.x user's row is another person, or may be: the row, its chat and the uuid are the native one's.
   *
   * The 5.x link closes, that installation gets a user of its own when it
   * is back, and what waited, written to the 5.x user, is marked not sent:
   * confirming the key never sends it to somebody else. The key still
   * waits for the person.
   * @param why For the log.
   */
  void partFromLegacyInstallation( VNumber user_id, const char* why );

  /**
   * @brief Whether nobody here can say which 5.x person a group's member is, so that nothing of the group goes to them from this machine.
   *
   * A list names a member by uuid alone. A 5.x person's can be the uuid of
   * an account several have, and each 6.x gave it to the first of them it
   * met: the member another administrator chose may be a different person
   * than the one we know by that uuid. **Deliberately closed**: a group
   * administered by us alone names the person we chose; in any other the
   * member stays in the list and is sent nothing, rather than somebody
   * never invited reading it. **Nor does a 5.x's list clear anybody**: it
   * names an installation, but an earlier version told 5.x peers lists with
   * the wrong one in, and they say them again as their own.
   * @param group The group.
   * @param user_id The member.
   */
  [[nodiscard]] bool isLegacyMemberInDoubt( const Group& group, VNumber user_id ) const;

  /** @brief Whether account_uuid may name several 5.x people (onLegacySharedAccountsKnown()). */
  [[nodiscard]] bool isLegacyAccountShared( const QUuid& account_uuid ) const;

  /**
   * @brief Whether group, its list of members, is not told to peer_id by this machine: they are a member in doubt, or a 5.x while another member is.
   *
   * A 5.x is told each member by account and hash, ours here: it would take
   * the wrong person into the group for the one meant, write to them, and
   * tell us so as if it knew. **Nor is it told the list without them**: a
   * 5.x puts out of the group whoever a newer list leaves out, and hands
   * that on.
   */
  [[nodiscard]] bool isGroupListWithheldFrom( const Group& group, VNumber peer_id ) const;

  /**
   * @brief Continues an accepted sendFile() request once its off-thread hashing/caching pass finishes: records it as a PreparedFileOffer and asks for the duplicate check (fileTransferSendDuplicateCheckRequested()).
   *
   * Emits fileTransferError() instead, and sends/persists nothing, if
   * `result.ok` is false.
   * @param message_id The id sendFile() already returned to its caller.
   * @param chat_id The chat the file is being offered in.
   * @param group_uuid Resolved by sendFile() via resolveChatParticipants(); null for a private 1-to-1 chat.
   * @param recipients Resolved by sendFile() via resolveChatParticipants().
   * @param original_file_name The source file's own base name (QFileInfo::fileName()), captured before the async pass -- result.resolvedLocalPath may point at a cache file named by hash instead.
   * @param mime_type Best-effort MIME type, detected from local_path before the async pass.
   * @param result The FileTransferPreparer::prepare() outcome.
   * @param is_voice_message True if this attachment was recorded in-app as a voice note; false for an ordinary sendFile() attachment.
   * @param duration_ms The recording's own measured duration; meaningless (and ignored) unless is_voice_message is true.
   * @param waveform The recording's own bar amplitudes; ignored unless is_voice_message is true.
   * @param reduced_for_bluetooth The file is a photo reduced to fit Bluetooth (sendFile()).
   * @param forwarded_from Set when the offer is a forward (sendFile()).
   */
  /**
   * @struct PreparedFileOffer
   * @brief A hashed file waiting for the send-side duplicate check -- everything offerPreparedFile() needs, kept in m_preparedFileOffers meanwhile.
   */
  struct PreparedFileOffer
  {
    QUuid messageId;
    VNumber chatId{ ID_INVALID };
    QUuid groupUuid;
    VNumberSet recipients;
    QString fileName;
    QString mimeType;
    FileTransferPreparationResult preparation;
    bool isVoiceMessage{ false };
    qint64 durationMs{ 0 };
    QByteArray waveform;
    bool reducedForBluetooth{ false };
    std::optional<ForwardedAttachmentOrigin> forwardedFrom;
    QUuid actionId; /**< One same-file question for all of what the person did as one action. */
  };

  /** @brief What a same-file question is about: the action, in one chat. */
  using SameFileActionKey = QPair<QUuid, VNumber>;

  /** @brief An offer waiting for the person, with the earlier sends "cancel the previous one" would end. */
  struct HeldSameFile
  {
    PreparedFileOffer offer;
    QList<FileTransferRecord> previous;
  };

  /** @brief One open same-file question and the files of its action held for it. */
  struct SameFileQuestion
  {
    SameFileActionKey key;
    QList<HeldSameFile> held;
  };

  /**
   * @struct QueuedFileOffer
   * @brief One accepted sendFile()/sendVoiceMessage() in its chat's queue: still hashing (no offer yet), or hashed and waiting for the ones made before it.
   */
  struct QueuedFileOffer
  {
    QUuid messageId;
    std::optional<PreparedFileOffer> offer;
  };

  /**
   * @brief Hands a chat's queued offers to the duplicate check from the head, as long as the head is hashed: the files of one chat are offered in the order they were made.
   *
   * **Deliberately one queue per chat**: a big file still hashing in one
   * chat never holds back a photo in another, as WhatsApp does.
   * @param chat_id The chat whose queue to drain; its entry goes once empty.
   */
  void drainQueuedFileOffers( VNumber chat_id );

  /**
   * @brief Offers a prepared file: builds and enqueues the announcing ChatMessage (with its attachment block) exactly like sendChatMessage() does for a text message, then emits one fileTransferRecordChanged() per recipient.
   */
  void offerPreparedFile( const PreparedFileOffer& offer );

  void finishSendingFile( const QUuid& message_id, VNumber chat_id, const QUuid& group_uuid, const VNumberSet& recipients,
                           const QString& original_file_name, const QString& mime_type, const FileTransferPreparationResult& result,
                           bool is_voice_message = false, qint64 duration_ms = 0, const QByteArray& waveform = QByteArray(), bool reduced_for_bluetooth = false ,
                          const std::optional<ForwardedAttachmentOrigin>& forwarded_from = std::nullopt, const QUuid& action_id = QUuid() );

  /** @brief A request for a row this side's person paused: answers Pause and returns true; false for any other row. */
  bool toldPausedByThisPerson( const FileTransferRecord& record, VNumber requester_id );

  /** @brief Says the first open same-file question, with the files held so far. */
  void askFirstSameFileQuestion();

  /** @brief Carries out the answer for one held offer: offered and the earlier sends cancelled, or dropped. */
  void settleHeldSameFile( const HeldSameFile& held, bool cancel_previous );

  /** @brief The person's name, or the group's, as chat_id is shown to the local user. */
  [[nodiscard]] QString chatNameOf( VNumber chat_id ) const;

  /**
   * @brief Shared body behind sendFile()/sendVoiceMessage() -- see either's own doc comment for what actually differs between the two.
   *
   * Factored out once sendVoiceMessage() needed everything sendFile()
   * already did (chat_id/local_path validation, resolveChatParticipants(),
   * the recipient-preference courtesy pre-filter, mime detection, the
   * cache-or-not decision, and the FileTransferPreparer::prepare() kickoff)
   * with exactly one branch point (which UserPreferences getter gates the
   * pre-filter) and two extra values threaded through to finishSendingFile().
   * @param chat_id See sendFile()'s own doc comment.
   * @param local_path See sendFile()'s own doc comment.
   * @param is_voice_message See sendVoiceMessage()'s own doc comment.
   * @param duration_ms See sendVoiceMessage()'s own doc comment; ignored when is_voice_message is false.
   * @param waveform See sendVoiceMessage()'s own doc comment; ignored when is_voice_message is false.
   * @return See sendFile()'s own doc comment.
   */
  QUuid offerFileAttachment( VNumber chat_id, const QString& local_path, bool is_voice_message, qint64 duration_ms, const QByteArray& waveform, bool reduced_for_bluetooth = false,
                             const std::optional<ForwardedAttachmentOrigin>& forwarded_from = std::nullopt, const QUuid& action_id = QUuid() );

  /**
   * @brief The chat's recipients who take this kind of attachment: the one check of a send and of a forward.
   * @param chat_id Target chat.
   * @param is_voice_message A voice note, or a file.
   * @param group_uuid Filled with the chat's group; null for a private chat.
   * @param recipients Filled with those who take it.
   * @return False, with nothing to offer, for a chat that cannot hold one or where nobody takes it.
   */
  [[nodiscard]] bool resolveAttachmentRecipients( VNumber chat_id, bool is_voice_message, QUuid* group_uuid, VNumberSet* recipients );

  /** @brief Every recipient of chat_id refuses this kind of attachment: one fileTransferWarning() naming the person or the group, for a send and a forward alike. */
  void reportAttachmentRefused( VNumber chat_id, bool is_voice_message );

  /**
   * @brief Shared body of sendCreatedFile() and sendVoiceMessage(): checks, takes the chat's queue place, then reads (local_path set) or takes bytes, hashes them off this thread and asks the vault to take them.
   * @param local_path A file to read the bytes from, or empty: bytes are given.
   * @return See sendCreatedFile().
   */
  QUuid offerCreatedAttachment( VNumber chat_id, const QString& file_name, const QByteArray& bytes, const QString& local_path, VaultKind kind, qint64 duration_ms,
                                const QByteArray& waveform, bool reduced_for_bluetooth, const std::optional<ForwardedAttachmentOrigin>& forwarded_from, const QUuid& action_id,
                                const QString& original_path );

  /** @brief The worker's last buffer over content_hash's bytes closed (FileTransferIOWorker::sendBytesReleased()): Core lets its copy go too. */
  void onSendBytesReleased( const QByteArray& content_hash );

  /** @brief Offers the forwards from the vault waiting for content_hash, from the vault's answer: each a new message of the same content and kind, served from the vault. */
  void finishVaultForwards( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok );

  /**
   * @brief requestVaultAttachment()'s rows of message_uuid arrived: the row it may show, then its one vault fetch -- or the answer that there is none.
   * @param message_uuid The message asked about; nothing when no read waits for it.
   * @param records Every transfer row of the message.
   */
  void finishVaultReadLookup( const QUuid& message_uuid, const QList<FileTransferRecord>& records );

  /**
   * @brief The vault answered content_hash: every in-app read waiting for it gets its answer.
   * @param content_hash The content fetched.
   * @param plaintext_bytes Its bytes, checked.
   * @param found False when the vault has no such row or its bytes do not hash to it.
   */
  void finishVaultReads( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool found );

  /** @brief A forward that will not be offered: out of its chat's queue, the ones behind it go on, the person told it is gone. */
  void abandonForwardOffer( const QUuid& message_id, VNumber chat_id, const QString& file_name );

  /**
   * @brief The uuid a reply's or a forward's sender goes out under: the row's when sender_id is one, else the uuid kept for nobody known.
   * @param sender_id The quoted or original sender's local id, or ID_INVALID.
   * @param sender_uuid The uuid kept beside an ID_INVALID id (ChatMessage::replyToSenderUuid(), forwardedFromSenderUuid()).
   */
  [[nodiscard]] QUuid quotedSenderUuid( VNumber sender_id, const QUuid& sender_uuid ) const;

  /**
   * @brief Resolves an incoming payload's chat-identifying uuid to a local chat_id, treating null as "sender_user_id's own private chat".
   *
   * The inverse of resolveOutgoingChatUuid(), shared by every handler of
   * an incoming chat-addressed payload (onChatMessageReceived(),
   * onChatMessageReadReceived(), onChatMessageReadRequestReceived() among
   * them), which all need the identical resolution. A non-null uuid that
   * resolves to nothing is left for each caller to log and handle in its
   * own words (a "malformed ChatMessage" and a "malformed
   * ChatMessageRead" warrant different log text), rather than this
   * helper picking one.
   * @param sender_user_id Numeric id of the sending peer -- used as the chat id when group_uuid is null.
   * @param group_uuid The payload's own chat-identifying uuid; null means sender_user_id's own private chat.
   * A CustomGroup the local user is no longer a member of (left, or
   * removed by an admin) resolves to ID_INVALID as well: every message
   * scoped to it -- chat message, reaction, typing, read receipt, read
   * request -- is dropped the way an unknown group's is. Only a Group
   * snapshot re-adding the local user gets through, and that one never
   * comes here.
   * @return The local chat id, or ID_INVALID if group_uuid is non-null but unrecognized or names a group the local user is not a member of.
   */
  [[nodiscard]] VNumber resolveIncomingChatId( VNumber sender_user_id, const QUuid& group_uuid );

  /**
   * @brief Decodes a Message::Type::ChatMessageReceipt payload and applies it, called from onMessageReceived().
   *
   * Today the only recognized Kind is DeliveryAck: looks up
   * m_pendingDeliveryAcks by uuid, updates the recipient's state, and
   * re-emits chatMessageAdded() (reusing the existing upsert-by-uuid
   * persistence path). A receipt for an untracked uuid is logged at
   * debug level, not a warning -- expected after a restart
   * (m_pendingDeliveryAcks doesn't survive one) or a late duplicate, and
   * for the room of whoever is online now after a copy's deadline: its
   * message stops being tracked once every copy is Delivered or Failed
   * (isCopyStillOwed()), and a late ack leaves it "not delivered".
   * @param sender_user_id Numeric id of whoever sent this receipt -- the original ChatMessage's recipient acknowledging it.
   * @param message A Message already confirmed to be of Message::Type::ChatMessageReceipt.
   */
  void onChatMessageReceiptReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::ChatMessageRead payload and applies it, in memory if tracked, via the database otherwise.
   *
   * Sent either spontaneously (onChatMessagesMarkedRead()) or in answer to
   * a ChatMessageReadRequest -- both produce the identical wire message.
   * Scans m_pendingDeliveryAcks for a match against payload.messageUuids()
   * (every entry, if that list is empty -- the "mark all" case,
   * `ChatMessageReadPayload`'s own doc comment): a copy still Pending or
   * Sent there is settled Read, so the ack retry stops resending it.
   * **One for the room of whoever is online now is ignored** -- from an
   * older build, or a 5.x `BEE-READ` the bridge turned into one: the room
   * asks for no read receipt.
   *
   * **The Read itself always goes through the database**
   * (readAcknowledgmentReceived(), then onMessagesReadBy()): a Delivered
   * copy is no longer in memory at all, and the database is what knows
   * which copies of the chat still wait for this reader -- after a
   * restart too. Nothing is announced from memory.
   * @param sender_user_id Numeric id of whoever sent this acknowledgment -- the original messages' own recipient.
   * @param message A Message already confirmed to be of Message::Type::ChatMessageRead.
   */
  void onChatMessageReadReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::ChatMessageReadRequest payload and, if it names anything, checks our own read state for those messages on the database thread.
   *
   * Unlike the timestamp-cutoff design this superseded, there is no
   * cheap in-memory cursor left to answer from -- a specific message's
   * local ReceiptState isn't cached anywhere Core can reach
   * synchronously, so this always goes through a genuine database round
   * trip (readStateCheckRequested() -> onReadStateCheckCompleted())
   * rather than answering inline. A request naming no messages at all
   * (shouldn't happen given how onReadCursorCheckCompleted() builds
   * one, but a malformed/adversarial peer could still send one) is a
   * silent no-op -- nothing to check, nothing to answer. So is one for
   * the room of whoever is online now, which answers no read request.
   * @param sender_user_id Numeric id of the peer asking.
   * @param message A Message already confirmed to be of Message::Type::ChatMessageReadRequest.
   */
  void onChatMessageReadRequestReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief If message is a still-tracked outgoing Message::Type::ChatMessage, marks recipient_id Sent and re-emits chatMessageAdded().
   *
   * Called from onTickEvent() right as each queued message is actually
   * handed to sendMessageRequested() -- the "dispatched to transport
   * socket" moment ChatMessage::ReceiptState::Sent's own doc comment
   * describes. Optimistic the same way the send path already is elsewhere
   * (see onTickEvent()'s own comment): this does not wait for, or even
   * learn, whether NetworkManager actually got the bytes onto the wire.
   *
   * A no-op for anything other than Message::Type::ChatMessage, for a
   * malformed payload, for a messageUuid() no longer tracked in
   * m_pendingDeliveryAcks (already fully delivered, or a restart lost
   * the tracking entirely), or for a recipient whose state has already
   * moved past Pending -- guards against ever regressing a more advanced
   * state back to Sent, e.g. an ack that (implausibly, on Core's own
   * single thread) got processed first.
   *
   * Also records which relay hop (if any) this dispatch went through, in
   * m_pendingDeliveryAckRelayHops -- before the Pending check, since a retry
   * re-dispatches a recipient that is already Sent and may use another hop.
   * @param recipient_id The user this particular queued message was drained for.
   * @param message The Message just handed to sendMessageRequested().
   * @param relay_hop_id The hop the message was wrapped and handed to, or ID_INVALID for a direct send.
   */
  void markChatMessageSentIfTracked( VNumber recipient_id, const Message& message, VNumber relay_hop_id );

  /**
   * @brief Sender-side counterpart of markChatMessageSentIfTracked() for a Message::Type::ChatMessageReaction just handed to a transport socket.
   *
   * Drops recipient_id from the tracked copy's own pending set (the
   * reaction's ChatMessageReaction::pendingRecipientIds, or the message's
   * pendingReactionRemovalRecipientIds() for a removal), emits the set left
   * through chatMessageReactionPendingChanged() (the outbox rows written
   * again; nothing visible changed), and forgets the copy once nobody is
   * pending any more. **"Reached a socket" is the whole delivery contract
   * for a reaction** -- no DeliveryAck round-trip, unlike a ChatMessage
   * whose loss would be user-visible content; an authenticated, encrypted
   * stream is enough here, and a restart still re-queues whatever hadn't
   * reached one yet (loadUndeliveredOutgoingChatMessages()).
   * @param recipient_id The user this particular queued message was drained for.
   * @param message The Message just handed to sendMessageRequested().
   */
  void markReactionDispatchedIfTracked( VNumber recipient_id, const Message& message );

  /**
   * @brief Removes every still-queued Message::Type::ChatMessageReaction for message_uuid from each of recipient_ids' outbox queues.
   *
   * A replace or removal must never be overtaken by an earlier-queued
   * reaction for the same message that only reaches a socket afterwards
   * -- the recipient would apply the stale one last. The outbox has no
   * targeted removal, so this is a take-filter-requeue pass per recipient,
   * cheap because reactions are rare and queues short.
   * @param message_uuid The message whose queued reactions are stale.
   * @param recipient_ids Whose queues to purge.
   */
  void purgeQueuedReactions( const QUuid& message_uuid, const VNumberSet& recipient_ids );

  /**
   * @brief Copies message's reaction state into every other resident copy Core still tracks for it (m_pendingDeliveryAcks, m_pendingReactionDeliveries).
   *
   * Those copies are re-persisted whole whenever their own bookkeeping
   * changes (a delivery ack, a drained pending recipient), so one left
   * behind without the reaction just applied elsewhere would write a
   * reaction-free payload over the reaction-carrying one -- see
   * ChatMessage::copyReactionStateFrom(). A lookup completing after such
   * a copy's receipt state moved on can still re-persist slightly stale
   * receipts; that window is a single queued database round-trip and the
   * next ack rewrites them, an accepted edge.
   * @param message The copy whose reaction state is authoritative.
   */
  void syncTrackedReactionCopies( const ChatMessage& message );

  /**
   * @brief Maintains lastReactions() for message's chat after reactor_id's reaction changed.
   *
   * A set/replace newer than (or equal to) the stored one replaces it; a
   * removal clears the entry only if it is exactly the stored reaction
   * (same message, same reactor), so the chat list falls back to the last
   * message rather than showing a reaction that no longer exists.
   * **Memory only**: the reactions themselves are written by their own
   * operations, and the next start reads the newest one still there
   * (loadLastReactions()) -- an older reaction after a removal included.
   * @param message The message reacted to.
   * @param reactor_id Whose reaction changed.
   * @param emoji The reaction now in place, empty for a removal.
   * @param timestamp When it was made.
   */
  void updateLastReaction( const ChatMessage& message, VNumber reactor_id, const QString& emoji, const QDateTime& timestamp );

  /**
   * @brief The stored message with the receipts Core holds in memory laid over its own -- the freshest copy states a change is judged by.
   * @param stored The message as the database answered.
   */
  [[nodiscard]] ChatMessage withResidentReceipts( const ChatMessage& stored ) const;

  /**
   * @brief Carries out an own edit or deletion already judged and applied to message: each copy as SmartMessageChange::treatmentOf() says, the resident copies, the signals, then the sends.
   *
   * **The room of whoever is online now is best effort**: its copies live
   * seconds, so the change goes to the recipients that have the message
   * and are online now, never persisted and never acknowledged.
   * @param message The message as it is now (edited, or emptied by ChatMessage::markDeletedForEveryone()), its receipts fresh.
   * @param is_delete True for a deletion.
   */
  void carryOutOwnChange( ChatMessage message, bool is_delete );

  /** @brief The wire form of message's latest change: a ChatMessageDelete when it is deleted, else a ChatMessageEdit. */
  [[nodiscard]] Message changeWireMessage( const ChatMessage& message ) const;

  /** @brief Replaces the ChatMessage queued for recipient_id under message_uuid by wire_message, in place: an edit of a copy that has not left. */
  void rewriteQueuedChatMessage( VNumber recipient_id, const QUuid& message_uuid, const Message& wire_message );

  /** @brief Removes every still-queued ChatMessageEdit/ChatMessageDelete of message_uuid from recipient_ids' queues -- a stale change must never overtake a newer one. */
  void purgeQueuedChanges( const QUuid& message_uuid, const VNumberSet& recipient_ids );

  /** @brief Posts the current change of a tracked message to recipient_id and starts its acknowledgment countdown. */
  void postOwedChange( const ChatMessage& message, VNumber recipient_id, SmartOutbox::Kind kind );

  /** @brief A copy just acknowledged (Delivered or Read): the change held for it leaves now. */
  void releaseHeldChange( const QUuid& message_uuid, VNumber recipient_id );

  /** @brief A copy failed: nothing is owed to recipient_id any more for message_uuid's change. */
  void dropOwedChange( const QUuid& message_uuid, VNumber recipient_id );

  /**
   * @brief Restart half of a change's delivery: chat_message's still-owed recipients, each sent the change now when its copy is acknowledged, held otherwise; a recipient UserManager no longer knows pruned.
   * @return True if anything was re-tracked.
   */
  bool requeuePendingChange( const ChatMessage& chat_message );

  /** @brief Re-sends a change still unacknowledged after the chat message's own retry interval, to a recipient reachable now. */
  void retryUnacknowledgedChanges();

  /** @brief Restarts the countdown of a change just handed to a socket for recipient_id. */
  void markChangeDispatchedIfTracked( VNumber recipient_id, const Message& message );

  /**
   * @brief What a deletion takes away around the message on this installation: its last reaction, its reaction deliveries, its pin, an unfinished transfer of its attachment.
   * @param message The message, before it was emptied (its attachment still named).
   * @param transfer_peer_uuids The peers whose transfer of the attachment is cancelled: the recipients of an own message, the sender of a received one.
   */
  void forgetAroundDeletedMessage( const ChatMessage& message, const QList<QUuid>& transfer_peer_uuids );

  /** @brief Acknowledges one change to its sender: Fresh, as a delivery receipt (the sender's promise waits on it). */
  void acknowledgeChange( VNumber sender_id, const QUuid& message_uuid, bool is_delete, const QDateTime& stamp );

  /** @brief Acknowledges one act of any kind -- an edit, a deletion, a vote, a closing -- to whoever sent it, as acknowledgeChange(). */
  void acknowledgeAct( VNumber sender_id, const QUuid& message_uuid, ChatMessageChangeAckPayload::Kind kind, const QDateTime& stamp );

  /** @brief True when user_id takes part in chat_id: a member of its group (the local user included), or a private chat's peer. Never the room. */
  [[nodiscard]] bool isPollParticipant( VNumber chat_id, VNumber user_id ) const;

  /** @brief The poll's wire block: its answers and switch, and once closed the closing with every vote as a ballot by uuid. */
  [[nodiscard]] ChatPollBlock outgoingPollBlock( const ChatPoll& poll ) const;

  /** @brief A received poll block as this installation keeps it: a closed one's ballots become its votes (voters resolved or minted). */
  [[nodiscard]] ChatPoll receivedPoll( const ChatPollBlock& block );

  /**
   * @brief A closing's ballots as votes of poll: each voter resolved or minted, a ballot that names an answer out of range, or several on a single-answer poll, left out.
   * @param ballots The author's count.
   * @param poll The poll they count.
   * @param stamp The closing's stamp, given to every vote.
   */
  [[nodiscard]] QHash<VNumber, ChatPollVote> votesFromBallots( const QList<ChatPollBallot>& ballots, const ChatPoll& poll, const QDateTime& stamp, const QList<ChatPollElector>& electors );

  /** @brief A closed poll as the author's record gives it on this copy: its count (the voters minted, as always) with their names, and who did not vote, never minted. */
  [[nodiscard]] ChatPoll closedFromRecord( const ChatPoll& poll, const QDateTime& closed_at, const QList<ChatPollBallot>& ballots, const QList<ChatPollElector>& electors, bool record_known );

  /** @brief The local user's current vote on a tracked poll, as a ChatPollVote wire message. */
  [[nodiscard]] Message voteWireMessage( const ChatMessage& message ) const;

  /** @brief Posts the local user's vote on a tracked poll to recipient_id and starts its acknowledgment countdown. */
  void postOwedVote( const ChatMessage& message, VNumber recipient_id, SmartOutbox::Kind kind );

  /** @brief Removes every still-queued ChatPollVote of message_uuid from recipient_ids' queues: a newer vote, or the closing, supersedes it. */
  void purgeQueuedVotes( const QUuid& message_uuid, const VNumberSet& recipient_ids );

  /** @brief recipient_id acknowledged the local vote on message_uuid, or was given up: owed no more. */
  void dropOwedVote( const QUuid& message_uuid, VNumber recipient_id );

  /** @brief The local vote on message_uuid is owed to nobody any more -- the poll was closed or deleted: its queued copies withdrawn, its outbox emptied. */
  void forgetOwedVote( const QUuid& message_uuid );

  /**
   * @brief Restart half of a vote's delivery: chat_message's local vote, sent again to every recipient still owed it; a recipient UserManager no longer knows pruned.
   * @return True if anything was re-tracked.
   */
  bool requeuePendingVote( const ChatMessage& chat_message );

  /** @brief Re-sends a vote still unacknowledged after the change's retry interval, to a recipient reachable now. */
  void retryUnacknowledgedVotes();

  /** @brief Restarts the countdown of a vote just handed to a socket for recipient_id. */
  void markVoteDispatchedIfTracked( VNumber recipient_id, const Message& message );

  /**
   * @brief Applies the author's closing of a poll to this copy, once ServiceHost has loaded it: only from the poll's sender, in its own chat; acknowledged, applied once.
   * @param sender_user_id The peer the closing came from.
   * @param chat_id The chat its payload named.
   * @param message The closing, a Message::Type::ChatPollClose.
   * @param messages The lookup result.
   */
  void applyReceivedPollClose( VNumber sender_user_id, VNumber chat_id, const Message& message, const QList<ChatMessage>& messages );

  /**
   * @brief Applies a peer's deletion of its message to this copy: the unread counts, what forgetAroundDeletedMessage() takes away, the resident last message, then chatMessageDeleted().
   * @param stored The message as stored, before the deletion.
   * @param deleted_at The deletion's stamp.
   * @param change_shown_at Its time on this installation's clock, already placed.
   */
  void applyReceivedDeletion( const ChatMessage& stored, const QDateTime& deleted_at, const QDateTime& change_shown_at );

  /**
   * @brief Restart half of a reaction's delivery: re-enqueues chat_message's own still-pending local reaction (and/or its removal) to every recipient still known to UserManager.
   *
   * Called by loadUndeliveredOutgoingChatMessages() for every row the
   * widened DatabaseInterface::loadUndeliveredOutgoingChatMessages() scan
   * returns; a no-op for a message with nothing pending or one already
   * tracked in m_pendingReactionDeliveries.
   * @param chat_message The persisted copy, pending sets included.
   * @return True if anything was re-queued (and the copy is now tracked).
   */
  bool requeuePendingReaction( const ChatMessage& chat_message );

  /**
   * @brief Re-enqueues a still-Sent ChatMessage to any reachable recipient (directly online, or through usableRelayHopFor()) it has been sitting unacknowledged for too long.
   *
   * Closes the "optimistic/fire-and-forget send, no ack-driven retry"
   * gap: ReceiptState::Sent means the bytes were handed to the transport
   * once, nothing more -- if the DeliveryAck
   * (Message::Type::ChatMessageReceipt) never comes back, nothing today
   * would ever try again. Deliberately scoped to recipients currently
   * ReceiptState::Sent -- a recipient still Pending is already correctly
   * sitting in the outbox waiting for them to come online (re-enqueuing
   * it here too would just duplicate it there); a recipient already
   * Delivered/Read has nothing left to retry.
   *
   * Called every onTickEvent(), before the outbox drain, so a message
   * reactivated this tick is picked up the same tick rather than one
   * tick later. Never for a recipient that neverAcknowledges(). Retries indefinitely -- no attempt cap, no
   * failure surfaced to the UI: as long as the recipient
   * keeps coming back online, delivery keeps being retried. Gated by a
   * tick count, not wall-clock time -- see
   * m_pendingDeliveryAckTicksSinceAttempt's own comment.
   */
  void retryUnacknowledgedChatMessages();

  /**
   * @brief Makes the next retryUnacknowledgedChatMessages() pass resend every ChatMessage still Sent to user_id, instead of waiting out the rest of the interval.
   *
   * Used when a link to user_id died while others remain
   * (failOverToRemainingLinks()): whatever went out on it may be
   * lost, and the receiver deduplicates a copy by message uuid.
   * @return How many messages were scheduled.
   */
  int scheduleChatMessageRetriesAtNextTick( VNumber user_id );

  /**
   * @brief True for a recipient that never acknowledges a message: a 5.x before the delivery receipt (5.8.4, 5.8.5).
   *
   * **Deliberately its copy is never sent again**, neither at the retry's
   * interval nor at its return: such a peer shows every copy as a new
   * line, with no id it could recognize, and no answer of its own would
   * ever stop the retries. The bridge's receipt, given when the peer is
   * proven to have read it, makes it Delivered; without one it stays Sent.
   */
  [[nodiscard]] bool neverAcknowledges( VNumber recipient_id ) const;

  /**
   * @brief Brings the ack retry of one relayed ChatMessage forward after its only hop refused it as RateLimited.
   *
   * The hop's per-origin bucket refills within a couple of ticks, so the
   * full ack-retry interval is a poor wait: the retry comes once the
   * bucket is due to hold room again, refusals from one hop queued one
   * refill's worth a tick behind each other (m_rateLimitedRetryBacklogByHop).
   * **Deliberately capped**: at most GossipConfig::relayRateLimitedRetriesInARow
   * early retries in a row per (message, recipient) through the same hop
   * (0: none), then
   * the normal interval again -- a hop that refuses for ever must not earn
   * many times the traffic it would see without this. The count starts
   * over when the hop changes, and goes with the copy once acknowledged
   * (retryUnacknowledgedChatMessages() prunes it).
   * @param recipient_id The final recipient the refused envelope was for.
   * @param inner_message What the envelope carried; anything but a tracked ChatMessage is left alone.
   * @param hop_id The hop that refused it.
   * @return True if a retry was brought forward, false if the normal ack retry stays.
   */
  bool retrySoonAfterRateLimitedRefusal( VNumber recipient_id, const Message& inner_message, VNumber hop_id );

  /**
   * @brief Sends one batched ChatMessageRead ack per sender whose m_pendingReadAcks entry has settled.
   *
   * Called every onTickEvent(), same "before the outbox drain" placement
   * and reasoning as retryUnacknowledgedChatMessages() just above -- a
   * sender flushed this tick has its ack already in the outbox by the time
   * usersWithPendingMessages() takes its snapshot. For each sender in
   * m_pendingReadAcks: increments m_pendingReadAckTicksSinceLastEvent for
   * that sender (0 via QHash::operator[] the first time, matching
   * m_pendingDeliveryAckTicksSinceAttempt's own convention); if still below
   * the small flush-delay threshold, leaves the entry queued for a later
   * tick (onMessageMarkedRead() resets the counter to 0 on every new event
   * for that sender, so a fast scroll through many unread messages keeps
   * postponing the flush until the user actually pauses); once the
   * threshold is reached, enqueues one ChatMessageRead per distinct chat_id
   * accumulated for that sender (a sender can have unread messages pending
   * in more than one shared chat at once, e.g. their own private chat and a
   * CustomGroup both belong to) and erases that sender's entry from both
   * maps entirely.
   */
  void flushPendingReadAcks();

  /**
   * @brief Resolves user_uuid to its existing local VNumber, or mints and stores a bare placeholder User if never seen before.
   *
   * The shared find-or-mint decision factored out of
   * onIdentityResolutionRequested(), deliberately without that method's
   * online-status/lastConnection side effects -- a uuid resolved this
   * way (e.g. a member listed inside an incoming Group snapshot) is not
   * "connecting", it may be a peer never directly talked to at all.
   *
   * **user_uuid may be this peer's own uuid**: UserManager::findUserByUuid()
   * already checks the local user first and returns ID_LOCAL_USER for it --
   * do not add a separate special case here, that would just duplicate
   * behavior this already has for free.
   * @param user_uuid The uuid to resolve.
   * @return An existing or freshly-minted local VNumber, never ID_INVALID for a non-null input.
   */
  VNumber resolveOrMintUserId( const QUuid& user_uuid );

  /**
   * @brief Resolves group_uuid to its existing local VNumber, or mints (but does not store) a fresh one if never seen before.
   *
   * Parallel to resolveOrMintUserId(), for a group's own identity instead
   * of a member's. Deliberately never inserts into GroupManager itself --
   * that stays applyIncomingGroupUpdate()'s own job alone (trust-on-first-
   * contact insert, or in-place update); a second insertion point here
   * would risk disagreeing with it about admin-gate timing.
   * @param group_uuid The uuid to resolve.
   * @return An existing or freshly-minted local VNumber, never ID_INVALID for a non-null input.
   */
  VNumber resolveOrMintGroupId( const QUuid& group_uuid );

  /**
   * @brief Translates group's local-VNumber member/admin/avatar-attributor identities into their own network uuids, for sending.
   * @param group The local Group to serialize.
   * @return A GroupPayload ready for Message::Type::Group.
   */
  [[nodiscard]] GroupPayload buildGroupPayload( const Group& group, bool with_cards = false ) const;

  /**
   * @brief The snapshot of group for a resync to peer_id: the keys always, the members' cards only when peer_id has not had these very cards.
   *
   * **In memory, not persisted**: after our restart each peer gets them
   * once more, which a persisted memory would save at the price of trusting
   * it when the peer itself lost its data. **Accepted**: the memory is
   * written when the snapshot is queued, not when it is delivered -- one
   * lost on the way waits for the next change of the cards.
   */
  [[nodiscard]] GroupPayload groupPayloadForResync( VNumber peer_id, const Group& group );

  /** @brief Records that peer_id is being sent group_id's cards whose digest is cards_digest; false (nothing recorded) when it already had these very cards, or there are none. */
  bool noteGroupCardsSent( VNumber peer_id, VNumber group_id, const QByteArray& cards_digest );

  /** @brief A digest of a snapshot's members' cards, in their order; empty for none. */
  [[nodiscard]] static QByteArray groupCardsDigest( const QList<QByteArray>& cards );

  /**
   * @brief The groups' resync at peer_id's connect: one GroupDigest naming the groups it is a member of in our view, or -- to a peer that told us it cannot read one -- one snapshot each.
   *
   * Nothing at all when we share no group with it: a group it believes
   * we share reaches us in its own digest (onGroupDigestReceived()).
   */
  void postGroupResync( VNumber peer_id );

  /** @brief One Message::Type::Group snapshot to peer_id for every group it is a member of in our view (groupPayloadForResync()): the resync for a peer that cannot read a GroupDigest. */
  void postGroupSnapshotsForResync( VNumber peer_id );

  /**
   * @brief When a received group invitation expires here: its life left on the inviter's own clock, bounded by invitationExpirySecs, from now on ours.
   * @param expires_at The invitation's expiresAt, the inviter's clock; invalid gets the longest life.
   * @param sent_at The message's own time on the same clock (its transmission time, else its timestamp); invalid gets the longest life.
   */
  [[nodiscard]] QDateTime invitationExpiryHere( const QDateTime& expires_at, const QDateTime& sent_at ) const;

  /** @brief group's GroupDigest, over its snapshot with the members' cards as we hold them. */
  [[nodiscard]] QByteArray groupDigestOf( const Group& group ) const;

  /**
   * @brief True, and noted, when no group answer went to peer_id for group_id within the last minute: the one rate for every answer about a group.
   *
   * A snapshot asked for, a stray message's reply, an acceptance repeated:
   * each costs a peer one small message and us a large one, so each is
   * answered at most once a minute per peer and group.
   */
  [[nodiscard]] bool takeGroupAnswerTurn( VNumber peer_id, VNumber group_id );

  /**
   * @brief Tells peer_id, not a member of group, so with a signed GroupNotMember: only when we are an admin, never a snapshot.
   * @param peer_id Who is told.
   * @param group The group, as we hold it without them.
   * @param kind Fresh at a removal by hand, so it does not wait behind the lists for every member; Backlog for an answer.
   * @return True when the notice was posted.
   */
  bool tellNotMember( VNumber peer_id, const Group& group, SmartOutbox::Kind kind = SmartOutbox::Kind::Backlog );

  /** @brief Tells user_id, just taken out of group_id, that it was: a GroupNotMember, unless it is known out of sight. Never counts as the once-per-run answer to its digest. */
  void tellRemoved( VNumber group_id, VNumber user_id, SmartOutbox::Kind kind );

  /**
   * @brief removeUserFromGroup() without telling the removed person.
   *
   * **On its own for a removal that must not be announced**: one being blocked, whose
   * block is recorded only after (blockUser()), and an old identity whose
   * new one takes its place -- the same person, the old one most often a
   * device no longer in use.
   * @return As removeUserFromGroup().
   */
  bool takeOutOfGroup( VNumber group_id, VNumber user_id, GroupRefusal* refusal = nullptr );

  /** @brief Reads a GroupNotMember: taken only from an admin of our copy whose key verifies it, newer than our members and any notice taken. */
  void onGroupNotMemberReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Whether a snapshot of the group group_uuid names, held here as local, could change anything here: one we are a member of, or one we accepted an invitation to.
   *
   * A group we left, or never held, takes no snapshot but through an
   * invitation of ours (onGroupMessageReceived()): asking for one would
   * only bring bytes we drop.
   */
  [[nodiscard]] bool couldTakeGroupSnapshot( const QUuid& group_uuid, const Group& local ) const;

  /**
   * @brief Decodes a Message::Type::GroupDigest and asks, in one GroupRequest, for every group whose digest differs from ours or that we do not hold.
   *
   * Only a group whose snapshot could change anything here is asked for
   * (couldTakeGroupSnapshot()), **at most once per group per peer a
   * minute**: whatever a peer posts, it never makes us ask in a loop. **A group the sender is no longer a member
   * of, in our view**, while we are: the sender missed its removal, and is
   * sent our snapshot unasked, once per group per run -- the same correction
   * rejectStrayGroupMessage() sends when such a member writes. Its own is
   * still asked for when the digests differ: our view may be the stale one.
   * A plaintext relay envelope only claims its origin: ignored.
   * @param sender_user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::GroupDigest.
   */
  void onGroupDigestReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Decodes a Message::Type::GroupRequest and answers each group asked with its snapshot (groupPayloadForResync()).
   *
   * **Only a member's**, in our view: any other uuid is ignored, at debug
   * level -- no snapshot reaches anyone today's resync would not send it
   * to. **At most once per group per peer a minute**: a member asking in a
   * loop gets one snapshot a minute; its next connect's digest heals what
   * it missed. A plaintext relay envelope only claims its origin: ignored.
   * @param sender_user_id Numeric id of the sending peer.
   * @param message A Message already confirmed to be of Message::Type::GroupRequest.
   */
  void onGroupRequestReceived( VNumber sender_user_id, const Message& message );


  /**
   * @brief Signs aspect of group as it now stands, with our signing identity -- every local change of a CustomGroup calls it after stamping the aspect.
   *
   * The members aspect first records each member's keys as we hold them
   * (Group::signedMemberKeys()): the admin's word for whose card is whose.
   * With no signing identity the aspect is left unsigned.
   */
  void signGroupAspect( Group& group, GroupAspectSigning::Aspect aspect ) const;

  /** @brief Signs group's trailing aspect of that id as it now stands, over its value as held; with no signing identity it is left unsigned. Only for an aspect this installation sets. */
  void signTrailingAspect( Group& group, quint8 aspect ) const;

  /**
   * @brief As an admin, tells in group the names of the members who have no identity card (GroupMemberNames), signed; true when that changed the group.
   *
   * **A name another admin told stays**: here only a missing one is added,
   * and one who is no longer a member goes. Two admins who know a person by
   * two names would otherwise rewrite each other at every change. Only
   * renamed_user_id, who has just told us their name themselves, replaces theirs.
   */
  bool refreshGroupMemberNames( Group& group, VNumber renamed_user_id = ID_INVALID ) const;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** @brief A 5.x peer has told us their name: told on in the groups we are an admin of, where it is missing or another. */
  void tellLegacyNameToGroups( VNumber user_id );
#endif

  /**
   * @brief Who speaks for each newer aspect of an incoming snapshot: a verified signer, the sender of an unsigned aspect when it cannot sign, or nobody.
   * @param any_verified Set to true when at least one signature verified.
   */
  [[nodiscard]] GroupManager::AspectAuthorities groupAspectAuthorities( const GroupPayload& payload, const Group& local, const Group& incoming,
                                                                        VNumber sender_user_id, bool& any_verified );

  /**
   * @brief True when an unsigned aspect from sender_user_id speaks with its voice -- the sender rule.
   *
   * Only where the sender cannot sign (no signing key pinned: a 5.x
   * peer through the bridge, a build from before signing keys existed)
   * and is proven: a direct link, or a relay envelope end-to-end
   * encrypted by its origin, never a plaintext envelope, whose origin
   * is only its own claim. **Never while the sender's key change waits
   * for confirmation** (User::isE2eKeyChangeUnconfirmed()): an accepted
   * key keeps the link usable, never the authority of the person it may
   * not be -- and a signature by such a signer counts for nothing either
   * (groupAspectAuthorities()).
   */
  [[nodiscard]] bool senderRuleHoldsFor( VNumber sender_user_id ) const;

  /** @brief Marks every pending invitation past its expiry Expired and drops closed records past theirs -- on the tick, scanning only once the earliest pending expiry (m_nextInvitationExpiry) is due. */
  void expireGroupInvitations();

  /** @brief When we are an admin of group_id and its members aspect was last signed by a non-admin (a leave), signs it as ours, same value and timestamp -- so every holder takes it from our resync. */
  void adoptMembersSignature( VNumber group_id );

  /** @brief Acts on an answer to a group invitation once it is durable: completes (inviter), or drops our acceptance on "no longer valid" (invitee). */
  void processGroupInvitationAnswer( const ChatMessage& message );

  /**
   * @brief The inviter's side of an acceptance or a decline: in the approved order, idempotent.
   *
   * No such invitation of ours (missing, not pending, another
   * invitee's), the group gone, or we no admin of it any more: "no
   * longer valid" answered, the record untouched. A decline closes the
   * record. An acceptance must verify -- the signature under her pinned
   * signing key, her card self-signed with her pinned keys -- else it is
   * refused and counted and the record stays Pending (a broken
   * acceptance is not a decline). Then the record closes Accepted and
   * she is added: the members aspect signed with her keys, her card
   * kept, the snapshot broadcast with cards -- or, a member already, the
   * snapshot to her alone.
   */
  [[nodiscard]] Core::InvitationAnswerOutcome completeGroupInvitation( VNumber invitee_id, const GroupInvitationAnswer& answer );

  /** @brief Sends answer in the private chat with to_user_id, on the ordinary pipeline (persisted outbox, relay, Bluetooth); automatic marks it an automatic reply. */
  ChatMessage sendGroupInvitationAnswer( VNumber to_user_id, const GroupInvitationAnswer& answer, bool automatic = false );

  /** @brief Forgets our acceptance of group_uuid (memory and its row); no-op when none. */
  void dropGroupAcceptance( const QUuid& group_uuid );

  /** @brief Drops every acceptance of ours past its invitation's expiry by our clock -- on the tick, scanning only once the earliest is due (m_nextAcceptanceExpiry). */
  void expireGroupAcceptances();

  /** @brief Applies the members' cards of a snapshot against our own copy of group_id: only the keys its members aspect's admin signed make a card that member's. */
  void applyGroupMemberCards( VNumber group_id, const QList<QByteArray>& cards );
  /**
   * @brief Shows the names our copy of group_id tells (GroupMemberNames) on the rows of people never heard from: a stand-in name always, one told before only when names_changed.
   *
   * **The row's profile keeps no date**, so the person's own identity or card, whatever its date, replaces the name.
   */
  void applyGroupMemberNames( VNumber group_id, bool names_changed );

  /**
   * @brief Translates an incoming GroupPayload's uuids into local VNumbers, resolving/minting each via resolveOrMintUserId()/resolveOrMintGroupId().
   *
   * The result is ready to hand to GroupManager::applyIncomingGroupUpdate()
   * as-is -- see that method's own doc comment on why it requires this
   * translation to already be done by its caller. groupType() is
   * hardcoded to Group::CustomGroup: no other kind is ever sent this way
   * (see GroupPayload's own class comment).
   * **Members and admins minted only when asked**: a peer's snapshot names
   * any uuids it likes, so onGroupMessageReceived() translates first with
   * neither minted -- a uuid no row holds is left out -- judges the aspects
   * on that, and translates again minting only the list an admin's aspect
   * will put in place (mintsGroupRows()).
   * @param payload The decoded wire payload.
   * @param mint_members True to mint a row for a member uuid no row holds; false leaves it out.
   * @param mint_admins The same for the admins.
   * @return A fully local-VNumber Group.
   */
  [[nodiscard]] Group translateIncomingGroupPayload( const GroupPayload& payload, bool mint_members = true, bool mint_admins = true );

  /**
   * @brief Whether an incoming aspect's authority may make rows for the uuids it names: an admin of our copy, or of the snapshot for a group we do not hold.
   *
   * A members or admins aspect of anyone else is refused anyway
   * (GroupManager::applyIncomingGroupUpdate()), so the rows its uuids
   * would make are never minted; a copy with no admin at all lets its
   * claimant in, as the update does. Joining (local invalid), the inviter
   * speaks too, as the join's root of trust.
   * @param inviter_id The inviter of an accepted invitation to this group, or ID_INVALID.
   */
  [[nodiscard]] bool mintsGroupRows( const GroupManager::AspectAuthority& authority, const Group& local, const GroupPayload& payload, VNumber inviter_id ) const;

  /**
   * @brief Puts user in the Default group or takes it out by applyDefaultGroupMembership(), then counts the room again (refreshDefaultChatCap()).
   *
   * Called at an arrival and when a peer's preferences arrive: the room's
   * reach follows them at once, not on the next tick.
   */
  void updateDefaultGroupMembership( const User& user );

  /**
   * @brief Makes user a member of the Default group exactly while it is in the room's reach now; true when that changed its membership.
   *
   * In the reach: participating (its own participatesInDefaultChat()) and
   * either Online, a direct link, or reported reachable through a relay
   * (reportedRelayHopFor()). **A relayed peer too**: a copy leaves for it
   * in an envelope through its hop, which forwards it and never sends a
   * copy of its own, and a receiver takes a message of the room arriving
   * that way -- an older 6.x included -- so the room reaches everybody "Online
   * through" somebody says it can. **A 5.x peer only over its direct
   * link**: it cannot take a relay envelope. **Each person once**: the
   * group holds user ids, never paths -- a peer reached through two
   * relays, or back on a direct link, is still one member. Nothing here
   * counts the room again: a caller changing several members does it once.
   */
  [[nodiscard]] bool applyDefaultGroupMembership( const User& user );

  /**
   * @brief The UserPreferences payload this installation announces: preferences, its own build facts, and the OS account under LocalIdentity::accountToAnnounce()'s rule.
   *
   * One builder for both send sites (onPeerConnected()'s announcement and
   * setLocalPreferences()'s broadcast). The account is localIdentitySeed(),
   * the one the uuid was derived from (not the live OS detection), and is
   * announced only with the legacy bridge on -- never in a build without it.
   */
  [[nodiscard]] UserPreferencesPayload localPreferencesPayload( const UserPreferences& preferences ) const;

  /**
   * @brief Our preferences as user_id gets them: the same for every peer but for our device's name, only for whoever isToldOurDeviceName() admits.
   *
   * What went is remembered (m_toldDeviceName), for deviceNameSharingChanged().
   */
  [[nodiscard]] QByteArray localPreferencesBytes( VNumber user_id );

  /** @brief Whether user_id gets our device's name: a native peer that may see our profile's details (canShareProfileWith()), its key not waiting to be confirmed. */
  [[nodiscard]] bool isToldOurDeviceName( VNumber user_id ) const;

  /** @brief What user_id may see of us changed while it is online: our preferences again, with our device's name or without it, when that is what changed. */
  void deviceNameSharingChanged( VNumber user_id );

  /**
   * @brief Queues group's fresh snapshot to every one of its own currently online members (never ID_LOCAL_USER), via the ordinary tick-drained outbox.
   *
   * Shared by updateGroupIdentity()/updateGroupAvatar() -- deliberately
   * scoped to group's own membership, unlike broadcastToOnlinePeers()
   * (used for the local user's own profile/avatar, which every online
   * peer cares about): a group edit is only ever relevant to that group's
   * own members. An offline member picks up the change the same way any
   * reconnecting member does, via onPeerConnected()'s own proactive
   * gossip loop.
   */
  void broadcastGroupUpdateToMembers( const Group& group );

  /**
   * @brief The latest stamp a group aspect may arrive with: our clock plus `GroupsConfig::aspectStampFutureYears`; invalid -- none -- while that clock looks wrong.
   */
  [[nodiscard]] QDateTime groupStampCeiling() const;

  /**
   * @brief The latest stamp that counts in our own copy of a group: groupStampCeiling(), and none without a certain floor under our clock.
   *
   * **Stricter than the incoming one**: refusing an incoming stamp costs a
   * change until the clock is right, while discounting one we hold lets an
   * older value in. The build's date proves the clock is not years behind.
   */
  [[nodiscard]] QDateTime heldGroupStampCeiling() const;

  /** @brief Hands both ceilings, read from the clock now, to GroupManager. */
  void refreshGroupStampCeilings();

  /** @brief The stamp a local change to a group aspect carries: LastWriterStamp's, a known value past heldGroupStampCeiling() counting as none. */
  [[nodiscard]] QDateTime nextGroupStamp( const QDateTime& known ) const;

  /**
   * @brief Asks members online for every group whose copy here holds a stamp past heldGroupStampCeiling(): the others refused that value and hold another.
   *
   * Called when the clock is put right -- a jump, the person's answer --
   * since the digests that would find the difference travel only at a
   * link-up. Asked once more after a minute, as a peer that has just
   * answered for the group ignores the first request.
   */
  void askForGroupsStampedPastTheCeiling();

  /** @brief The second request of askForGroupsStampedPastTheCeiling(), when due. Called at every tick. */
  void askAgainForGroupsStampedPastTheCeiling();

  /**
   * @brief Returns the membersLastModified() timestamp for a membership edit on group: now, or one millisecond past the stored value if now isn't strictly later.
   * @param group The group about to be edited, still carrying its previous membersLastModified().
   */
  [[nodiscard]] QDateTime nextMembersLastModified( const Group& group ) const;


  /** @brief preferences with what the administrator's rc sets in place of the user's own: m_circlesPolicy's list, m_voiceMessagesPolicy. */
  [[nodiscard]] UserPreferences withAdministratorsRules( UserPreferences preferences ) const;
  /** @brief What updateLocalAvatar() and removeLocalAvatar() share: avatar stamped, kept, persisted and sent to every peer. */
  void applyLocalAvatar( UserAvatar avatar );

  /**
   * @brief Puts the display name m_localDisplayName shows over local_user's, its lastModified bumped when the shown name changes.
   * @return Whether the shown name changed.
   */
  bool applyDisplayNameRule( User& local_user );

  /** @brief Saves the local profile as it is now and tells every online peer what changed since previous_profile. */
  void saveAndAnnounceLocalProfile( const UserProfile& previous_profile );

  /** @brief updateLocalPreferences()' work on preferences taken whole, circles included: adopted, saved, announced; true if anything changed. */
  bool replaceLocalPreferences( const UserPreferences& preferences );

  /**
   * @brief Queues message for every currently online remote user, via the ordinary tick-drained outbox.
   *
   * Used only by updateLocalPreferences(): basic preferences are meant for
   * every peer regardless of `Privacy/ShareProfileWith`,
   * the same way handleTransportUp() pushes them to a peer that just
   * connected, unconditionally, before any authorization is even relevant.
   * updateLocalAvatar() uses it too, since the avatar goes to every peer
   * that is not blocked (a blocked one is never online). updateLocalProfile()
   * does **not** -- see broadcastToAuthorizedOnlinePeers() instead.
   */
  void broadcastToOnlinePeers( const Message& message );

  /**
   * @brief Queues message for every currently online remote user this installation currently canShareProfileWith(), via the ordinary tick-drained outbox.
   *
   * Used by updateLocalProfile() -- unlike `UserPreferences`, the
   * extended profile `canShareProfileWith()` gates is never pushed to a
   * peer proactively at connect time (only *requested from* them, see
   * handleTransportUp()'s own comment on why); an already-authorized
   * peer's own on-demand request/response
   * (onUserProfileRequestReceived()/onUserAvatarRequestReceived()) is
   * the only place a *not-yet-online-when-you-edited-it* peer ever
   * actually gets the change. **Not the same list
   * `broadcastToOnlinePeers()` reaches -- deliberately filtered**:
   * pushing an ad-hoc profile/avatar edit to literally every online
   * peer regardless of authorization would silently hand an
   * unauthorized peer the exact content `ContactsOnly` mode exists to
   * withhold, the moment they merely happen to be online for an edit --
   * a real gap this method closes.
   */
  void broadcastToAuthorizedOnlinePeers( const Message& message );



  /**
   * @brief Whether erasing user would leave something pointing at nothing: a message of theirs or to them, a group listing them, our Contact, our block.
   *
   * A private chat with messages counts through chatIdsWithMessages();
   * any other chat through User::appearsInHistory().
   */
  [[nodiscard]] bool hasTraces( const User& user ) const;

  /**
   * @brief Takes user_id off the lists: hidden when hasTraces(), erased with its draft otherwise -- the one step of removeInactiveUsers() and removeFromList().
   * @param why The log line's reason, nothing else.
   * @return Hidden, Erased, or UnknownUser when its row could not be removed.
   */
  RemovalFromList takeOffTheLists( VNumber user_id, const QString& why );

  /** @brief Hides user_id since today's active day, persists it, fails its waiting copies and moves its chat under Archive by the hidden-peer rule -- takeOffTheLists()' answer for a peer with traces. */
  void hideUser( VNumber user_id, const QString& why );

  /**
   * @brief Turns every copy still owed to user_id (Pending or Sent) into Failed, drops it from the outbox, and re-persists each message changed.
   * @return How many copies failed.
   */
  int failWaitingCopiesTo( VNumber user_id );

  /** @brief Marks user_id as appearing in the history the first time a message from or to them is saved here, persisting it -- see User::appearsInHistory(). */
  void noteInHistory( VNumber user_id );

  /**
   * @brief A member just added to a group -- by us, or in a members aspect we applied -- counts as seen today when seen here before: User::lastSeenActiveDay() set, persisted.
   *
   * **Adding is that member's activity**: otherwise an admin who last saw
   * her long ago would remove her by its group's rule on its next pass,
   * undoing another admin's re-invitation. **Never someone never seen
   * here**: two members of one group may never see each other for good
   * (circles), and an admin must not remove someone it has no information
   * about -- those who see her do. The inactive-user sweep reads the same
   * field.
   */
  void noteAddedToGroup( VNumber user_id );

  /** @brief Whether group's remove rule would remove user now: offline, seen here, not an admin, not seen for the rule's active days. */
  [[nodiscard]] bool isRemovableByRule( const Group& group, const User& user ) const;

  /** @brief Whether group's rules carry the local user's signature: the installation that applies their add rule. */
  [[nodiscard]] bool rulesSignedHere( const Group& group ) const;

  /**
   * @brief Applies group_id's add rule (only_user_id: to that one user alone, ID_INVALID for every Contact) and, when with_removal, its remove rule; emits groupRulesApplied() when it did something.
   */
  void applyGroupRulesTo( VNumber group_id, VNumber only_user_id, bool with_removal );

  /** @brief A Contact came online: every group whose add rule names them invites them now, not on the hourly pass. */
  void onUserConnectedForGroupRules( VNumber user_id );

  /**
   * @brief Removes user's row and what is kept only because the row exists (its lease entry, its heard state, its group cards), emitting userRemoved().
   * @return False when the row was already gone.
   */
  bool eraseUserRow( const User& user );

  /** @brief Emits clockStateChanged() only when the verdict actually differs from the last one announced -- never once per tick. */
  void emitClockStateIfChanged();

  /** @brief Reads `[Updates]`'s DismissedVersion, Serial and LastCheckDate -- initializeLocalUser()'s part for the check for a newer BeeBEEP. */
  void loadUpdateSettings( const QSettings& settings );
  /** @brief CatalogueReader accepted a catalogue: `[Catalogue] Serial` and `LastRead` stored. */
  void onCatalogueAccepted( qint64 serial, const QDateTime& when );
  /** @brief What SmartCatalogueCheck decides the catalogue's daily read from, now. */
  [[nodiscard]] CatalogueCheckFacts catalogueCheckFacts();

  /** @brief UpdateChecker read a signed file: its serial stored as `[Updates] Serial`, its version noted (noteNewerVersion()). */
  void onUpdateFileAccepted( qint64 serial, const QString& version, const QString& page );

  /** @brief A server answered today's check: \p date stored as `[Updates] LastCheckDate`. */
  void onUpdateCheckDateChanged( const QDate& date );

  /** @brief UpdateChecker obeyed an offline-signed file's floor reset or revocation: stored as `[Updates] FloorReset` and `OnlineKeyRevoked`. */
  void onUpdateTrustChanged( qint64 floor_reset, bool online_key_revoked );

  /** @brief What a copy of a message already here, or deleted here, is answered: its receipt again, and the pace it was charged given back. */
  void acknowledgeRedelivery( const ChatMessage& chat_message );

  /** @brief Tells m_activeDayCalendar today's local date and persists it if that opened a new active day -- at startup and with every hourly sweep; a new day also asks for the sweep of the waiting copies (waitingCopiesExpiryRequested()). */
  void noteActiveDay();

  /** @brief Reads `[Network] AddedAddresses`, once the settings are there. */
  void loadAddedAddresses();
  /** @brief Searches one added network, alone, as a search asked_by somebody. */
  void searchAddedNetwork( const HostToContact& network, SearchAskedBy asked_by );
  /** @brief Why host is not to be dialed, as far as Core can say: a name is judged by what it resolves to, on the network thread. */
  [[nodiscard]] AddressFieldReader::Refusal refusalOf( const HostEndpoint& endpoint ) const;
  /** @brief The row of one computer looked for. */
  void fillComputerRow( AddedAddressRow* row ) const;
  /** @brief The users online over a direct link whose address matches. */
  [[nodiscard]] QList<VNumber> directUsersAt( const std::function<bool( const NetworkAddress& )>& matches ) const;

  /** @brief The settings to write into: null when there are none, or when this run writes nothing into the data folder (isDataFolderReadOnly()). */
  [[nodiscard]] QSettings* writableSettings() const noexcept;

  /** Set once by initializeLocalUser(); null in a bare-Core unit test that never calls it. See updateLocalProfile()'s own doc comment on what stays working without it. */
  QSettings* mp_settings = Q_NULLPTR;

  /** The administrator's `[Circles]` -- see setCirclesPolicy(). */
  CirclesPolicy m_circlesPolicy;
  /** The administrator's `[Chat] VoiceMessages` -- see setVoiceMessagesPolicy(). */
  std::optional<bool> m_voiceMessagesPolicy;
  /** The administrator's `[BEEP] Send` -- see setBeepSendPolicy(). */
  bool m_beepSendAllowed{ true };
  /** The person's own display name and the administrator's rule over it -- see setDisplayNameRule(). */
  LocalDisplayName m_localDisplayName;
  QString m_defaultDisplayName; /**< See setDefaultDisplayName(). */
  /** The person's own acceptsVoiceMessages(), saved while the rc sets the one in force. */
  bool m_ownAcceptsVoiceMessages{ true };
  /** The administrator's `[PublicAnnouncements]` -- see setPublicAnnouncementsPolicy(). */
  PublicAnnouncementsPolicy m_publicAnnouncementsPolicy;
  bool m_searchesBeyondOwnNetwork{ true }; /**< See setSearchesBeyondOwnNetwork(). */
  ListedHostsPolicy m_listedHostsPolicy;              /**< See setListedHostsPolicy(). */
  AddedAddresses m_addedAddresses;                    /**< See addAddress(). */
  QList<HostToContact> m_userHostsFileLines;          /**< See setHostsFileLines(). */
  QList<HostToContact> m_administratorHostsFileLines; /**< See setHostsFileLines(). */
  QList<NetworkAddress> m_blockedNetworkAddresses;    /**< See setInitialBlockedAddresses(). */
  QHash<QString, QHostAddress> m_lookedUpHosts;       /**< What each name asked for resolved to last, lower case; a null address: it was not found. */
  std::optional<HostToContact> m_searchedNetwork;     /**< The one network the search running asks; nothing: a search of ours. */
  QString m_rcFilePath;              /**< See setPolicyFilePaths(). */
  QStringList m_hostsFilePaths;     /**< See setPolicyFilePaths(). */

  /** See setLocalNodeClass(). */
  NodeClass m_localNodeClass = NodeClass::Standard;
  QString m_localOperatingSystem; /**< See setLocalOperatingSystem(). */
  QString m_interfaceLanguage; /**< See setInterfaceLanguage(). */
  QStringList m_localReadableImageTypes; /**< See setLocalReadableImageTypes(). */

  // The LAN found through Bluetooth (CoreLanFromBluetooth.cpp)
  SmartLanFromBluetooth m_lanFromBluetooth;
  std::function<QList<QNetworkAddressEntry>()> m_ownLanAddressesReader; /**< See setOwnLanAddressesReaderForTest(); unset, OwnLanAddresses::read(). */
  InterfaceVerdictLog m_interfaceVerdicts; /**< What the interface rule decided, logged at refreshLocalLanEndpoints() only when it changes. */
  QList<QNetworkAddressEntry> m_ownLanAddresses;          /**< Our own addresses as refreshLocalLanEndpoints() read them last: the subnets SmartLanFromBluetooth matches. */
  QList<LanEndpoint> m_localLanEndpoints;                  /**< What we send: those addresses with our listener's port and their networks' fingerprints. */
  QHash<VNumber, QList<LanEndpoint>> m_peerLanEndpoints;   /**< What each peer last sent over Bluetooth this run, never saved. */
  QHash<quint64, QList<LanEndpoint>> m_lanEndpointsSentOnLink; /**< What went out on each Bluetooth link, so the same list is not sent twice. */
  QSet<VNumber> m_usersOverBluetooth; /**< isOverBluetooth() as last noted (noteTransportOf()), to signal its flips only. */

  /** Set once by initializeLocalUser(); null in a bare-Core unit test that never calls it. See networkPassword()'s own doc comment. */
  SecretStoreInterface* mp_secretStore = Q_NULLPTR;

  /** This run's network password from `--network-password-file`, never stored -- see setNetworkPasswordOverride(). */
  std::optional<QByteArray> m_networkPasswordOverride;
  std::optional<SmartPasswordProtection::Level> m_minimumPasswordProtection; /**< See setMinimumPasswordProtection(). */

  /** Whether the kept network master key could not be read or written once already: said once, each start then derives again. */
  mutable bool m_networkMasterKeyProblemLogged{ false };
  /**
   * @brief Whether the secret store held a network password when it was last read or written: officeOffer()'s fact.
   *
   * **Deliberately remembered, never asked of the store there**: the
   * offer is read at every publication, and a keychain may wait on its
   * service or ask the person. Every start reads the password before the
   * network starts, and every change writes it, so it is current by then.
   */
  mutable bool m_networkPasswordSaved{ false };

  /** See autoAcceptsE2EKeyChanges(). */
  bool m_autoAcceptE2EKeyChanges = true;
  bool m_keyChangesWaitByPolicy{ false }; /**< See isAutoAcceptKeyChangesLocked(). */
  bool m_deletesSecurely{ true }; /**< See deletesSecurely(): on for the beta. */
  std::optional<bool> m_secureDeletePolicy;
  /** See pendingE2eKey(): the other key last reported for a user, with its source; erased where the flag clears, read only while the user stays pending. */
  QHash<VNumber, QPair<QByteArray, Core::TrustSource>> m_pendingE2eKeys;

  /** See dropsGroupInvitationsFromNonContacts(). */
  bool m_dropGroupInvitationsFromNonContacts = false;

  /** See acceptsGroupInvitationsFromContacts(). */
  bool m_acceptGroupInvitationsFromContacts = false;

  /** See inactiveUserDays(). */
  int m_inactiveUserDays = c_defaultInactiveUserDays;

  /** See groupMemberDays(). */
  int m_groupMemberDays = c_defaultGroupMemberDays;

  /** See setLocalIdentitySeed(). */
  LocalIdentity::OsAccountInfo m_localIdentitySeed;

  /** See autoAcceptMaxSizeMiB(). */
  int m_autoAcceptMaxSizeMiB = defaultAutoAcceptMaxSizeMiB();

  /** See reportDatabaseAvailability()/isDatabaseUnavailable(). */
  bool m_databaseUnavailable = false;

  /** See reportDatabaseAvailability()/databaseOpenFailure(). */
  DatabaseOpenFailure m_databaseOpenFailure = DatabaseOpenFailure::None;
  std::function<bool( const QString&, QString&& )> m_backupExportStart; /**< See setBackupExportStarter(). */
  std::function<void()> m_backupExportCancel;                             /**< See setBackupExportStarter(). */
  std::function<BackupRestoreResult( QString&&, qint64* )> m_backupRestorer;     /**< See setBackupRestorer(); none unless a restore waits. */

  /** A retryDatabaseOpen() whose open has not been reported yet -- see databaseRetryRefused(). */
  bool m_databaseRetryPending = false;

  /** See reportIdentityAvailability()/isIdentityUnavailable(). */
  bool m_identityUnavailable = false;

  /** See reportDataFolderWritable()/isDataFolderUnwritable(). */
  bool m_dataFolderUnwritable = false;

  /** See reportDataFolderWritable()/dataFolderChecked(). */
  QString m_dataFolderChecked;

  /** See reportDataFolderPrivate()/isDataFolderNotPrivate(). */
  bool m_dataFolderNotPrivate = false;
  /** See reportMasterKeptWithData()/isMasterKeptWithData(). */
  bool m_masterKeptWithData = false;
  /** See reportMasterWithoutKeyring()/isMasterWithoutKeyring(). */
  bool m_masterWithoutKeyring = false;
  /** See reportOtherPasswordHosts()/otherPasswordHosts(). */
  QStringList m_otherPasswordHosts;
  /** See reportOwnPasswordHosts()/ownPasswordHosts(). */
  QStringList m_ownPasswordHosts;
  /** See reportLocalNetworkUnreachable()/isLocalNetworkUnreachable(). */
  bool m_localNetworkUnreachable = false;
  /** See isLegacyOwnProfileSeen(). */
  bool m_legacyOwnProfileSeen = false;

  /** See setSecretStoreIsFile(). */
  bool m_secretStoreIsFile = false;
  /** See setDataFolderReadOnly(). */
  bool m_dataFolderReadOnly = false;
  bool m_settingsFileUnwritable = false; /**< See checkSettingsFileWritable(). */
  QString m_settingsFileChecked;          /**< See settingsFileChecked(). */
  int m_ticksSinceSettingsCheck = 0;      /**< Counts up to c_settingsFileCheckTicks. */
  QList<SetAsideEntry> m_setAsideEntries; /**< See setAsideEntries(). */

  /** See reportDatabasePasswordUnsaved()/isDatabasePasswordUnsaved(). */
  bool m_databasePasswordUnsaved = false;
  /** See reportDatabasePasswordUnreadable()/isDatabasePasswordUnreadable(). */
  bool m_databasePasswordUnreadable = false;

  /** See reportNetworkStartProblem()/networkStartProblem(). */
  NetworkStartProblem m_networkStartProblem = NetworkStartProblem::None;
  quint16 m_networkStartProblemPort = 0; /**< See networkStartProblemPort(). */
  QString m_previousExitReason; /**< setPreviousExitReason(): how the previous process ended, as the platform says. */
  QString m_lastRunReportFile;  /**< setLastRunReport(): the crash report this start made. */
  QString m_lastRunReportKind;  /**< setLastRunReport(): its kind. */

  /** @brief searchMechanisms() as the settings hold it, Bluetooth turned off in this BeeBEEP or not. */
  [[nodiscard]] SearchMechanisms storedSearchMechanisms() const;

  /** See reportBluetoothSearchProblem()/bluetoothSearchProblem(). */
  BluetoothSearchProblem m_bluetoothSearchProblem = BluetoothSearchProblem::None;

  /** See reportLowDiskSpace()/isLowDiskSpace(). */
  bool m_lowDiskSpace = false;
  bool m_lowDiskOwnMessagesLost = false; ///< See isLowDiskOwnMessagesLost(); emitted as lowDiskSpaceChanged().
  bool m_savedDataLoaded = false; ///< See isSavedDataLoaded(): set by the first connection to savedDataLoaded()

  /** See reportCacheUnavailable()/isCacheUnavailable(). */
  bool m_cacheUnavailable = false;

  QString m_newerVersion;          /**< See noteNewerVersion(). */
  QString m_newerVersionPage;      /**< See noteNewerVersion(). */
  QString m_dismissedNewerVersion; /**< `[Updates] DismissedVersion`, loaded by loadUpdateSettings(). */
  UpdateConfig m_updateConfig;     /**< See updateConfig(). */

  /** Set once by initializeLocalUser() via E2EIdentityStore::loadOrCreate(); null in a bare-Core unit test that never calls it. See e2eIdentity()'s own doc comment. */
  std::unique_ptr<E2EIdentityKeyExchange> mp_e2eIdentity;
  /** The keys, and the places a Bye named, identityInUseElsewhere() was emitted for this session. */
  QSet<QByteArray> m_identityInUseKeys;   /**< The tokens (identityInUseTokenOf()) told. */
  QSet<QString> m_identityInUseHosts;     /**< The hosts it was refused at: their Announces keep it alive (keepIdentityInUseHeardFrom()). */
  QSet<QString> m_identityInUsePlaces;
  QString m_identityInUseLastPlace;              /**< See identityInUsePlace(). */
  bool m_identityInUseIsCopy = false;            /**< See isIdentityInUseCopy(). */
  bool m_identityInUseOtherKeySeen = false;      /**< Another key was told in this run: a copy no longer takes its place. */
  qint64 m_identityInUseUntilMsecs = 0;          /**< On m_monotonicClock: the last sighting's instant plus its T; past it with nothing seen, expireIdentityInUse() ends the state. */
  QByteArray m_localRunId; /**< This process's run id: setLocalRunId(). */

  /** Derived from mp_e2eIdentity right after it by initializeLocalUser(); see signingIdentity()'s own doc comment. */
  std::unique_ptr<SigningIdentity> mp_signingIdentity;

  /** The pair keys toward each contact: made by initializeLocalUser() right after mp_e2eIdentity, which it refers to, and declared after it so it goes first; null with no E2E private key. */
  std::unique_ptr<CompactPairKeysCache> mp_compactPairKeys;

  /** Made by initializeLocalUser() right after mp_compactPairKeys, which it shares, and declared after it so it goes first; null with no E2E private key. */
  std::unique_ptr<BluetoothRecognition> mp_bluetoothRecognition;

  /** Set when a counter's next id could not be written: warned once, and no compact id for the rest of the run (takeCompactMessageId()). */
  bool m_compactIdsUnkept = false;

  /** Each recipient's counter this run, from its persisted ceiling at its first message. Bounded by the user rows (forgetCompactMessageId()). */
  std::map<QUuid, CompactMessageIdCounter> m_compactIdCounters;

  /** See compactMessageIdSyncs(). */
  int m_compactIdSyncs = 0;

  /** The mesh's envelopes for this device: made by initializeLocalUser() with mp_compactPairKeys, which it shares, and the signing key, declared after it so it goes first; null with no signing identity. */
  std::unique_ptr<CompactInbox> mp_compactInbox;

  /** Set by any change of a user, a key or a block: syncCompactInboxContacts() before the next envelope. */
  bool m_compactInboxContactsDirty = true;

  /** Set with m_compactInboxContactsDirty and by the recognition setting: publishBluetoothAnswerableKeys() at the next tick. */
  bool m_bluetoothAnswerableKeysDirty = true;

  /** The ids of mesh texts saved here, waiting to leave in one ack per contact -- see sendDueMeshAcks(). */
  CompactAckQueue m_compactAckQueue;

  /** Texts sent over the mesh and not yet acknowledged there, by contact: resent at each presence -- see wakeMeshOutbox(). */
  CompactOutbox m_compactOutbox;

  /** Whether a beep is worth the mesh's airtime, and its bucket -- see floodBeepOverMesh(). Its limits from MeshConfig (setMeshConfig()). */
  SmartMeshBeep m_meshBeep;

  /** The compact ids of texts m_compactOutbox gave up, by contact: never sent over the mesh again this run; bounded by the pending messages. */
  QHash<QUuid, QSet<quint32>> m_meshGivenUpIds;

  /** IdentityBinding's signature over our uuid, E2E key and signing key, made once by initializeLocalUser() (where all three are last set); empty with no signing identity. See localIdentityPayload(). */
  QByteArray m_localBindingSignature;

  /** The local user's identity card as localIdentityCard() last signed it; re-signed there when the profile's name, color or version moved. */
  mutable IdentityCardPayload m_localIdentityCard;

  /** True while onRelayMessageReceived() hands an unwrapped envelope to onMessageReceived(): its origin never handshook over the link it came from, so nothing in it may speak for a proven key (applySigningKey()). */
  bool m_deliveringRelayedMessage{ false };
  /** True while a relayed message that was NOT end-to-end encrypted is being delivered: its origin is only the envelope's claim -- the sender rule of a group snapshot does not hold then. **Only an origin's own card reaches the guards on it now** (onRelayMessageReceived() drops any other plain envelope): they stay as a second wall. */
  bool m_deliveringPlaintextRelay{ false };

  VNumberManager& m_vnumberManager;
  UserManager m_userManager;
  GroupManager m_groupManager;
  PresetMessageList m_presetMessages;
  NetworkMonitor m_networkMonitor;
  LocalNetworks m_localNetworks;
  FirewallWatcher m_firewallWatcher;
  UpdateChecker m_updateChecker; /**< See startUpdateChecks(). */
  CatalogueReader m_catalogueReader; /**< See startCatalogue(). */
  SmartOutbox m_outbox;
  InboxMessageManager m_inbox;

  /** See localListenPort()/setLocalListenPort()'s own doc comments. 0 until the network thread actually starts. */
  quint16 m_localListenPort{ 0 };

  /** See setNetworkStarted(): false until ServiceHost has wired directConnectRequested() to a NetworkManager. */
  bool m_networkStarted{ false };
  /** Bumped by setNetworkStarted(): a saved-address wait begun under another network thread dials nothing. */
  quint64 m_knownAddressWaitGeneration{ 0 };
  /** The saved rows loadSavedKnownAddresses()'s wait still holds; dialed at its end unless answered, or earlier by onSavedAddressesNotAnnounced(). */
  QList<KnownAddress> m_knownAddressesAwaitingAnswer;
  /** m_knownAddressWaitGeneration when m_knownAddressesAwaitingAnswer was filled: under another one the rows belong to a gone network thread. */
  quint64 m_knownAddressesAwaitedGeneration{ 0 };
  /** The wait for the answers runs (onSavedAddressesAnnounced()): a later run's end starts no second one. */
  bool m_knownAddressWaitRunning{ false };

  /** Backs isUserBlocked()/blockedUsers() -- keyed by userUuid, never VNumber, same reasoning as BlockedUser's own class comment. Seeded once by loadSavedBlockedUsers(), kept live afterward by blockUser()/unblockUser(). */
  QHash<QUuid, BlockedUser> m_blockedUsers;

  /**
   * @brief Shared identity-recognition logic behind both onIdentityResolutionRequested() and onBluetoothIdentityResolutionRequested().
   *
   * peer_uuid must already be known non-null (each caller's own thin
   * wrapper checks that, along with its transport-specific connection
   * token, before calling this). Rejects (ID_INVALID) a peer_uuid matching
   * the local user's own uuid as a self-connection; otherwise mints or
   * reuses a userId via resolveOrMintUserId(), stamps its lastConnection,
   * and returns it. **Never sets User::Online**: only handleTransportUp()
   * does, once a transport actually announces the link.
   * @param peer_uuid The uuid the link presented.
   * @param judged_on_link True for a native link: a peer not reachable yet is held until its circles are judged (setHoldsPeersUntilJudged()), its entry made before its row is announced.
   * @return The resolved userId, or ID_INVALID if peer_uuid was rejected.
   */
  [[nodiscard]] VNumber resolveIncomingPeerIdentity( const QUuid& peer_uuid, bool judged_on_link, const QByteArray& link_key = QByteArray() );

  /**
   * @brief Shared "a transport just became reachable" logic behind onPeerConnected()/onBluetoothPeerConnected().
   *
   * Records user_id in reachable_users and, when it was not reachable over
   * any transport before, sets User::Online -- the only place that happens,
   * mirrored by handleTransportDown() for Offline. Then runs onPeerConnected()'s full
   * announcement/gossip logic only if user_id was not already reachable
   * over the *other* transport -- see onPeerConnected()'s own comment on
   * why a dual-reachable peer must not receive it twice.
   * @param user_id The peer that just became reachable over one transport.
   * @param reachable_users Which transport's own reachability set to update (m_networkReachableUsers or m_bluetoothReachableUsers).
   * @param declaration_sent True when our SightDeclaration already went out on its first link, while it was held (PendingSightTable).
   */
  void handleTransportUp( VNumber user_id, QSet<VNumber>& reachable_users, bool declaration_sent );

  /** @brief onPeerConnected() for a peer admitted, at once or after its circles were judged: the arrival itself. */
  void runPeerConnected( VNumber user_id, const PendingSightTable::NetworkArrival& arrival, bool declaration_sent );

  /** @brief onBluetoothPeerConnected() for a peer admitted, at once or after its circles were judged: the arrival itself. */
  void runBluetoothPeerConnected( VNumber user_id, bool declaration_sent );

  /**
   * @brief A held peer's link is up: our SightDeclaration goes out on it once, and an Announce of it already heard judges it now.
   *
   * A link up for a peer already refused is closed at once, as the others were.
   */
  void awaitSight( const SightPeer& peer );

  /** @brief A held peer is in sight: its arrival runs as any peer's, then what it sent meanwhile is delivered in order. */
  void admitPeer( const SightPeer& peer );

  /** @brief The key of the link a manager just reported for user_id on one transport, as peerConnected() names none: a held one first. */
  [[nodiscard]] QByteArray arrivingKeyOf( VNumber user_id, bool bluetooth ) const;

  /** @brief The pinned key's link joins a peer reached until now only under another key: what the first link brings and that one withheld goes now. */
  void greetBesideAnotherKey( VNumber user_id );

  /** @brief gone_link went and user_id has others: what its key held, said or closed goes with that key's last link, and user_id goes offline when only held links are left. */
  void forgetKeyOfGoneLink( VNumber user_id, const PeerLink& gone_link );

  /** @brief What ends with user_id's reach over the network: its last judged link there is gone. */
  void endNetworkReach( VNumber user_id );

  /** @brief The transfers and the questions to user_id that went with its network links, whether it was reachable or still held. */
  void dropNetworkAsksOf( VNumber user_id );

  /**
   * @brief Every link of peer closes with a Bye that says why: out of sight, or its circles not declared in time.
   *
   * A held peer is marked refused, so that what still arrives on its links
   * is discarded until they are gone; one already admitted is discarded by
   * onMessageReceived() as known out of sight, and goes offline as its
   * links go. **Only the links of its key**: the person's stay when another
   * key is refused, and the reverse.
   */
  void closeLinksForSight( const SightPeer& peer, LinkByeReason reason );

  /**
   * @brief Keeps message, from user_id while it waits for its circles to be judged, within the hold's room; past it, a peer's links close.
   *
   * Past its own count or circlesHoldBytesPerPeer, user_id is closed. Past
   * circlesHoldBytesTotal, the holder of the most bytes is closed -- the
   * one waiting longest among equals -- until the message fits, user_id
   * itself when it would then hold the most.
   *
   * **Deliberately the largest, never the newcomer nor the oldest
   * message**: identities cost nothing without a network password, so a
   * few of them could fill the total and have every honest peer that
   * arrives after closed; whoever fills it is the one to pay, and a peer of
   * this build, which declares its circles first, holds a handful of small
   * messages. Each close is counted (NetworkStats::noteCirclesHoldOverflow()).
   */
  void holdForSight( const SightPeer& peer, const Message& message );

  /**
   * @brief A held peer's last link is gone: forgotten (forgetUnjudgedPeer()), unless another link of it is still to come up.
   *
   * **Two links dialed at once**: the first may end after the second's
   * identity was resolved to this same id and before it is up. Forgotten
   * then, the row would go from under the second link, which would stay up
   * for nobody: no declaration of ours on it, and closed by the peer as
   * silent. Held afresh instead, for its own wait.
   */
  void endHeldPeer( const SightPeer& peer, const PendingSightTable::Entry& entry );

  /** @brief A held peer's last link is gone: a row this link made for it goes with it, never shown, unless another key is linked under it; a peer known before stays as it was. */
  void forgetUnjudgedPeer( const SightPeer& peer, const PendingSightTable::Entry& entry );

  /** @brief The held peers past their deadline: a silent one is closed (SightNotDeclared), a refused one whose links linger, or one never linked, is forgotten -- on the tick. */
  void expirePendingSight();

  /**
   * @brief Our circles changed: every claim, held peer and link is judged again against them.
   *
   * An installation whose last Announce is now out of sight loses its
   * claim; a linked peer whose fresh values are now out of sight is closed
   * with OutOfSight; a held one gets our new preferences. One now in sight
   * comes in by the normal path at its next Announce.
   */
  void judgeSightAgain();

  /**
   * @brief Our circles changed: the peers a link found out of sight with no network password and now in sight are dialed, once each.
   *
   * Without a password no Announce says a change of circles, so nothing
   * else brings them back before their next anonymous id. Only the side
   * whose circles changed dials; the link judges as always. Nobody still
   * out of sight is dialed, nor one blocked or linked already.
   */
  void redialComingIntoSight();

  /**
   * @brief Remembers user_id as out of sight, when gone_link -- its last network link -- went while its declaration was out of our sight and no network password is set.
   * @param user_id The peer.
   * @param gone_link The link that went: the address it listens at and the network it was on.
   */
  void rememberOutOfSight( VNumber user_id, const PeerLink& gone_link );

  /**
   * @brief Forgets where user was to be dialed again (rememberOutOfSight()) once a link of key on a network of ours is up and has declared.
   *
   * **Never at the link alone**: one that ends without a declaration, the
   * peer silent, judged nothing and would leave nothing to dial.
   */
  void forgetRedialJudgedAfresh( const User& user, const QByteArray& key );

  /**
   * @brief The key of the joined network local_address is ours on: its interface and its fingerprint; empty when on none.
   *
   * **The interface too**: a network not yet identified has no
   * fingerprint, and the interface going is what drops what was learned there.
   */
  [[nodiscard]] QString networkKeyOf( const QHostAddress& local_address ) const;
  /** @brief The key of joined (networkKeyOf()): its interface and its fingerprint. */
  [[nodiscard]] static QString networkKeyOf( const JoinedNetwork& joined );

  /** @brief Whether a peer that declared declared is in our sight: the one judge of a declaration, a link's and a remembered one's. */
  [[nodiscard]] bool isDeclarationInSight( const CircleSight::Facts& declared ) const;

  /**
   * @brief Forgets every circle heard in an Announce, then judges again: the network password changed.
   *
   * **The tokens judge only under a password**, behind its wall: what was
   * heard behind another one, or before there was one, is nobody's word
   * here. Each peer is judged again by its next Announce or by its link.
   */
  void forgetCirclesHeard();

  /**
   * @brief What a change of our circles, or of where they count, sets off: our Announce at once, every claim, held
   * peer and link judged again, circlesChanged(). The one place setCircles() and a change of the network password go.
   */
  void circlesSightChanged();

  /** @brief Our preferences to every online peer: our circles go with them wherever it is. */
  void offerLocalPreferencesToOnlinePeers();

  /** @brief Whether user_id is reachable over any transport -- admitted and linked. */
  [[nodiscard]] bool isLinkedPeer( VNumber user_id ) const noexcept;

  /**
   * @brief Shared "a transport just stopped reaching this peer" logic behind onPeerDisconnected()/onBluetoothPeerDisconnected().
   *
   * Removes user_id from reachable_users, then runs onPeerDisconnected()'s
   * full "gone offline" logic only if user_id is not still reachable over
   * the *other* transport.
   * @param user_id The peer that just stopped being reachable over one transport.
   * @param reachable_users Which transport's own reachability set to update (m_networkReachableUsers or m_bluetoothReachableUsers).
   */
  void handleTransportDown( VNumber user_id, QSet<VNumber>& reachable_users );

  /**
   * @brief We heard from user_id just now: its "last seen" (User::lastConnection()) moves to now.
   *
   * The one place every message received (onMessageReceived(), once the
   * block and the sight let it through; a relayed one for its hop only) and
   * every Announce bound to a known peer (onBoundAnnounceHeard()) passes.
   * "Last seen" is the last time we heard from someone, as on Telegram.
   * **Kept in memory at every call, written at most once a
   * KeepaliveConfig::lastSeenSaveIntervalMsecs per peer** (userSaveRequested()):
   * a crash or a power cut loses at most that much, and the drop and our own
   * stop write it besides. **Deliberately never a relayed origin**: a hop
   * writes a plaintext envelope's origin, and a peer heard only through a
   * relay keeps its last direct link (its active day is stamped instead).
   * **Never the first one**: a peer never linked keeps
   * no lastConnection() -- "never linked" is what that means elsewhere.
   */
  void noteHeardFrom( VNumber user_id );

  /**
   * @brief Auto-pauses every resident file transfer with a disconnecting peer.
   *
   * Called from onPeerDisconnected(), and from onBluetoothPeerDisconnected()
   * when no network link is left either -- not from the shared
   * handleTransportDown() helper: a peer reachable over both transports
   * whose network leg alone drops must still have its large transfers
   * paused, even though handleTransportDown() itself would treat that peer
   * as still online overall; the small ones go on over Bluetooth. Scans both m_activeSendTransfers and m_activeReceiveTransfers
   * for entries matching user_id, tears each down the same way
   * pauseFileTransfer() does (close file, record in
   * m_pausedFileTransferKeys, advance to Paused), but sends no
   * FileTransferControl{Pause} -- there is no live connection left to send
   * it over.
   * @param user_id The peer that just disconnected.
   */
  void pauseFileTransfersForDisconnectedPeer( VNumber user_id );

  /**
   * @brief pauseFileTransfersForDisconnectedPeer()'s work, for any reason a peer's transfers must stop now.
   * @param small_ones_go_on_over_bluetooth True for a lost network link: a small transfer goes on over a Bluetooth link that remains. False for a key change, where every one stops.
   */
  void pauseFileTransfersOf( VNumber user_id, bool small_ones_go_on_over_bluetooth );

  /**
   * @brief A renewal from a peer with no link: a transfer its lost link paused is demand for a link, as a queued message is.
   *
   * **Both ends count**: only the receiver resumes, but either may be the
   * one able to dial -- a firewall may hold the other's dials in -- and
   * the receiver's scan runs on any link that comes up, whoever dialed.
   *
   * **On the Announce, never on a timer**: a peer not heard costs nothing,
   * so a row left from one long gone never dials; a heard one is paced by
   * SmartDialer. **Deliberately DialReason::QueuedMessages**: its spacing
   * and backoff are what this needs, and a
   * reason of its own would cost a second rule in each of them.
   * **No LAN link, not "offline"**: a peer Bluetooth keeps Online is asked
   * too, as a file over its limit waits for the LAN there.
   * @param user The peer heard.
   * @param heard_address Where it is heard now.
   */
  void askLinkForTransfersPausedByItsLoss( const User& user, const NetworkAddress& heard_address );

  /** @brief After a key change is confirmed or verified: the held copies leave now (drainOutboxFor()), and the mesh's texts (wakeMeshOutbox()). */
  void releaseKeyChangeHold( const User& user );

  /**
   * @brief Asks user_id to resend every file this side is receiving from it, from the contiguous bytes already written (ActiveReceiveTransfer::bytesReceived).
   *
   * Used when a link to user_id died while others remain
   * (failOverToRemainingLinks()): chunks or acks lost with it would
   * otherwise leave the sender's window stuck, since nothing pauses a
   * transfer while the peer stays reachable. The sender replaces its
   * session on the FileTransferRequest (activateSendTransfer()); chunks
   * already written arrive again and overwrite identical bytes. A legacy
   * transfer, or one whose last chunk already closed the file, is left
   * alone.
   * @return How many transfers were re-requested.
   */
  int rerequestActiveReceiveTransfersFrom( VNumber user_id );

  /**
   * @brief Asks the database for every download from user_id Completed within FileTransfer/FinalAckResendDays, to acknowledge each again (onFileTransferCompletedDownloadsLoaded()).
   *
   * The other half of rerequestActiveReceiveTransfersFrom(), for a file
   * whose last chunk already arrived: the acknowledgement up to its size
   * may have been in flight on the link that died, and the sender
   * completes only on that one -- it has no timer. Asked on the links
   * left, and at every connection once the last link died too
   * (onFileTransferActiveRowsForPeerLoaded()). **Deliberately read, not
   * remembered**: a restart of either side, or any number of downloads
   * since, must not lose it; the age bound replaces a count.
   */
  void resendFinalFileChunkAcksTo( VNumber user_id );

  /**
   * @brief Hands every batch FileTransferLookupBatcher collected to the database, one fileTransferRowsLookupRequested() each -- run c_collectWindowMsecs after the first id of a collection.
   */
  void flushFileTransferLookups();

  /**
   * @brief Collects one row read for peer_id, scheduling the flush when a collection opens; a drop over the batcher's bound is logged.
   * @param offset An ack's acknowledged offset (Send), 0 for a chunk (Receive).
   */
  void collectFileTransferLookup( VNumber peer_id, FileTransferRecord::Direction direction, const QUuid& message_id, FileSizeType offset );

  /**
   * @brief Recovers what a link to user_id may have taken with it when it died while other links to the peer remain, TCP or Bluetooth.
   *
   * The peer never went offline, so nothing pauses and resumes the way a
   * reconnect does: unacknowledged chat messages are resent at the next
   * tick, active incoming file transfers are re-requested, and the read
   * cursors are checked again, as on connect. Both ends see the link die,
   * so each recovers its own half.
   */
  void failOverToRemainingLinks( VNumber user_id, quint64 lost_link_id );

  /** @brief Polls mp_powerSaveProbe; entering power saving closes every peer's standby Bluetooth links (closeStandbyBluetoothLinks()). */
  void checkPowerSaving();

  /**
   * @brief While the device saves power, asks BluetoothManager to close user_id's Bluetooth links if it also has a network link.
   *
   * A Bluetooth link to a peer with a network link is only a standby,
   * kept open for an instant failover; in power saving the radio is
   * worth more. Run when power saving starts and whenever a link comes
   * up while it lasts, so a Bluetooth link found by a later search is
   * closed as well. **Deliberately nothing reopens it** when power
   * saving ends or the network goes: Bluetooth links only come from a
   * user-triggered search. A repeated request for a link already closing
   * is a no-op there.
   */
  void closeStandbyBluetoothLinks( VNumber user_id );

  /**
   * @brief Announces user_id at its primary link's address -- or, when that one cannot be announced, at its first other link's -- if that differs from User::networkAddress(): the address is updated and gossiped to the other peers.
   *
   * Called when a later link comes up, a link goes away, or the primary
   * moves on RTT; a peer's first link is announced by onPeerConnected().
   * **Loopback is never announced**: 127.0.0.1 only reaches the peer from
   * this machine, and would point every other peer at itself. **Nor is an
   * IPv6 link-local address** (isShareableAddress()). **The preferred IP
   * family goes first** (`[Network] PreferIPv6`): the primary may be of
   * either family, since class and RTT choose it, so a link of the
   * preferred family is announced whenever one can be, the primary first.
   */
  void updateAnnouncedNetworkAddress( VNumber user_id );

  /**
   * @brief Pushes connect-time gossip after a new direct connection: this node's other peers to the new one, and the new one to the others.
   *
   * Called for **every** new connection, whichever side dialed. It used
   * to be the dialing side only, to avoid near-duplicate lists; that
   * meant a peer reconnecting *inbound* was never re-announced, which
   * became a real gap once route withdrawal
   * (gossipWithdrawnPeerToOthers()) can remove a relay candidate: the
   * route would never come back. The duplication is small and
   * harmless -- addCandidate() on a known candidate only refreshes it.
   * One-shot per connection, not periodic re-gossip. **Held until its
   * signing key is pinned** when none is pinned yet: the event's
   * audience is decided by "heard under the pinned key", which on a
   * first meeting only the identity exchange makes true -- see
   * releaseJoinEventAwaitingIdentity().
   * @param new_peer_id The peer this installation just connected to.
   * @param new_peer_address That peer's own dialable NetworkAddress, as reported by NetworkManager::peerConnected().
   */
  void pushConnectTimeGossip( VNumber new_peer_id, const NetworkAddress& new_peer_address );

  /**
   * @brief True for an address worth telling another host about: dialable (host and port) and not an IPv6 link-local address.
   *
   * **An IPv6 link-local address stays on this host**: its scope id names
   * one of this host's interfaces, so another host would dial it out of an
   * interface of its own that happens to carry the same name or index.
   * Neither gossiped nor persisted as a known address; a peer found only
   * that way is found again by discovery.
   */
  [[nodiscard]] static bool isShareableAddress( const NetworkAddress& network_address );

  /**
   * @brief Re-sends a single, up-to-date PeerListGossip entry for peer_id to every other network-reachable peer.
   *
   * Shared by pushConnectTimeGossip() and
   * onUserIdentityMessageReceived(). **Why a second call site is
   * needed**: pushConnectTimeGossip() fires before the new peer's own
   * UserIdentity message (the only thing carrying its real E2E key) can
   * arrive, baking an empty key into the gossiped entry -- a relay-only
   * peer would otherwise never learn the real key and would silently
   * drop encrypted envelopes from it. A no-op when peer_id has no known
   * dialable NetworkAddress yet.
   * @param peer_id The peer whose freshly-learned info (in particular, e2ePublicKey()) should be re-gossiped.
   * @param to_every_mate Its list of circles changed: owed to every mate, those hearing it too (postGossipEventAbout()).
   */
  void gossipUpdatedPeerToOthers( VNumber peer_id, bool to_every_mate = false );

  /**
   * @brief Sends the join event pushConnectTimeGossip() held for peer_id, if it holds one: the identity exchange with peer_id has ended.
   *
   * Called when peer_id's UserIdentity arrives over its own link, after
   * applySigningKey(): the key it brought is pinned by then, and the
   * event's audience (SmartGossipAudience) counts it. **The same call when
   * it brings no key**, or one that does not verify: the exchange has
   * ended all the same, and the event goes to everybody, as for any peer
   * not heard under a pinned key. Never from a relayed UserIdentity, which
   * pins nothing.
   * @param peer_id The peer whose UserIdentity was just handled.
   */
  void releaseJoinEventAwaitingIdentity( VNumber peer_id );

  /**
   * @brief Posts one single-entry gossip event about peer_id (its arrival, a new address, its withdrawal) to every other network-reachable peer in the gossip circle (isInGossipCircle()) and owed it (SmartGossipAudience decides who is owed it, unless to_every_mate).
   * @param payload_bytes The GossipPayload, already serialized: the same bytes for every recipient.
   * @param to_every_mate Past SmartGossipAudience: a new list of circles is owed even to whoever hears the subject.
   */
  void postGossipEventAbout( VNumber peer_id, const QByteArray& payload_bytes, bool to_every_mate = false );

  /**
   * @brief Tells every other network-reachable peer that this node just lost its direct link to peer_id, as one withdrawn GossipEntry.
   *
   * Sent to every reachable peer, not only those peer_id was once announced
   * to: a receiver with no such candidate simply ignores it, so this node
   * never has to remember who heard what. Skipped for a peer with no
   * dialable network address -- such a peer is never announced in the first
   * place.
   * @param peer_id The peer this node is no longer directly connected to.
   */
  void gossipWithdrawnPeerToOthers( VNumber peer_id );

  /**
   * @brief Emits sendMessageRequested() or sendBluetoothMessageRequested() for recipient_id, on its primary link's transport (primaryLinkIsBluetooth()).
   *
   * Shared by onTickEvent()'s direct-delivery path and its
   * relay-fallback path (message wrapped in a RelayEnvelopePayload,
   * recipient_id being the next hop rather than the message's own final
   * recipient), by onRelayMessageReceived()'s own forward-onward case,
   * by the profile and avatar requests and by file chunks and their
   * acks -- the "which transport" decision is identical everywhere: the
   * primary link's, Bluetooth ranking last.
   * @param recipient_id Numeric id of whoever message is being sent/forwarded to next -- not necessarily a relayed message's own true final recipient.
   * @param message The message to send, exactly as constructed by the caller (already wrapped in a RelayEnvelopePayload where relevant).
   * @param send_class_hint The sender's class wish, for a network link only: a Bluetooth link has no send classes, and a relay envelope never carries one (the hop's link is a third person's).
   */
  void sendToReachablePeer( VNumber recipient_id, const Message& message, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );

  /**
   * @brief True when user_id's primary link is a Bluetooth one: the peer has no network link.
   *
   * With no link recorded at all (a test feeding only peer-level events,
   * or a peer reached through the legacy bridge), known Bluetooth-reachable
   * and not network-reachable.
   */
  [[nodiscard]] bool primaryLinkIsBluetooth( VNumber user_id ) const;

  /**
   * @brief Whether every live direct link of user_id proves another key than the pin: nothing for the person may leave on them.
   *
   * PeerLinkTable makes a disputed link the primary only when it is all
   * there is, so this is "the primary link is disputed". **Withheld, not
   * closed**: the link stays up (the warning is in the chat), but whatever
   * is for the person -- the outbox, receipts, file transfers, live
   * frames, a peer check -- waits for a link proving the pin, or for the
   * person to accept that key (the pin moves, the link is no longer
   * disputed). Each send would be encrypted only to the link's other end,
   * which proved a key the person never accepted.
   */
  [[nodiscard]] bool isReachedOnlyThroughAnotherKey( VNumber user_id ) const;

  /**
   * @brief True when a file transfer of file_size may move chunks to peer_id right now.
   *
   * Over a network link, whenever the peer is network-reachable; over
   * Bluetooth, the only link left, only up to
   * c_maxBluetoothFileTransferBytes (1 MiB) -- since a Bluetooth link
   * carries a few KB/s. Never through a relay, to a link proving another
   * key, or to a replaced key the person has not confirmed yet.
   */
  [[nodiscard]] bool fileTransferCanRunNow( VNumber peer_id, FileSizeType file_size ) const;

  /**
   * @brief On the tick: a download that could move and has had no chunk for its wait asks its sender again, from the bytes it holds.
   *
   * **The net, not a cause**: a stream gone into a link that died with it,
   * a request or a chunk lost on the way -- whatever it was, the side that
   * waits knows it waits. **The clock runs only while the download could
   * move** (a link up that may carry it, not closed, not reopening): no
   * link is the reconnect's to resume, and a slow link sends a chunk
   * often enough never to trip it. A plain request: the sender replaces
   * whatever it was streaming. Each ask doubles the next wait, capped,
   * and any chunk brings it back. **Bounded**: after
   * OutboxConfig::fileTransferStallAsksMax asks with no chunk in between
   * it asks no more until the peer's next link-up or chunk -- never fails:
   * a sender holding the request behind its concurrency cap answers
   * nothing, and the chunk bounds already cap what the partial can hold.
   * The count starts again whenever the download could not move.
   */
  void askStalledDownloadsAgain();

  /** @brief A link to peer_id came up: its downloads may ask again, and those set aside by their stall resume. */
  void restartStallAsksOf( VNumber peer_id );

  /**
   * @brief Closes an active download that is about to be Paused, whatever pauses it, and saves how far it got.
   *
   * **Saved here, not only every fileTransferCheckpointInterval chunks**:
   * that is 2 MiB by default and a file over Bluetooth is at most 1 MiB, so
   * each resume of one asked for it all again from its first byte. Only
   * the contiguous bytes the worker reported written. An in-memory voice
   * note has none: nothing of it outlives the pause.
   */
  void closePausedReceive( const QUuid& message_id );

  /**
   * @brief A download whose stall asks are spent: Paused, held by nobody, its file closed, its slot given back.
   *
   * Never failed: restartStallAsksOf() resumes it at its peer's next
   * link-up, a reconnect or a restart resumes it as any row nobody holds,
   * and its person may resume or cancel it.
   */
  void setStalledDownloadAside( const QUuid& message_id );

  /**
   * @brief Ends a download whose bytes are worth nothing: Failed, its file closed and removed, its checkpoint back to 0.
   *
   * A chunk outside the offer's declared size. The checkpoint goes to 0 with the file, or a retry would
   * resume from bytes that are not there. The sender is told nothing: a
   * chunk it streams later finds no download and asks the Failed row,
   * which never answers with an ack.
   * @param why The log's reason, English.
   */
  void failReceiveTransfer( const QUuid& message_id, const char* why );

  /**
   * @brief The hop this installation should hand a message for user_id to right now, when it originates that message: an online group admin, else the best usable relay candidate.
   *
   * First walks every CustomGroup user_id belongs to, looking for an admin
   * `User::Online` and not blocked; the first one found wins, on the
   * (documented) assumption that a group admin is presumed to know every
   * member and is a strictly better-informed relay than an arbitrary peer
   * gossip happened to report. An admin whose announced relay mode is Off
   * is skipped like an offline one. `ID_LOCAL_USER` is always excluded from
   * that search, even when this installation genuinely is (one of) the
   * group's admin(s) -- relaying a message through yourself is
   * meaningless, so that case is treated exactly like "no admin found"
   * for this recipient, not specially. Falls back to the first candidate
   * `RelayRoutingTable::candidatesFor()` ranks best (contacts-only hops
   * after equally healthy open ones, isContactsOnlyRelayHop()) that is online,
   * not blocked and relaying (isRelayingHop()) -- the right answer for a 1:1
   * chat, and for a group member with no reachable *other* admin.
   *
   * @warning **Origin-only, deliberately.** Called from `onTickEvent()`
   * alone, for a message this installation itself is originating --
   * `onRelayMessageReceived()`'s own forwarding branch uses
   * `usableForwardingHopFor()` instead, on purpose: applying the
   * admin preference at every forwarding hop too would let two online
   * admins who both can't reach the recipient directly bounce the
   * envelope back and forth to each other (each seeing the other as "the
   * admin") until `hopCount()` happens to run out, burning hops that
   * could have made real progress via the ordinary gossip path instead. A
   * preference this installation applies once, at the moment it first
   * hands a message off, is safe; the same preference applied again by
   * every subsequent hop is not.
   *
   * The single rule both onTickEvent()'s outbox drain and
   * retryUnacknowledgedChatMessages() apply, so the retry never decides a
   * recipient is reachable when the drain would then refuse to send.
   * Deliberately never checks whether user_id itself is online first --
   * both callers already do.
   * @param user_id The final recipient this installation cannot currently reach directly.
   * @return The hop to hand the envelope to, or ID_INVALID if none is usable right now.
   */
  [[nodiscard]] VNumber usableRelayHopFor( VNumber user_id ) const;

  /**
   * @brief The hop a relay node should forward an envelope for final_recipient_id to: the best candidate that is online, not blocked, relaying, and not the peer the envelope just came from.
   *
   * **Never back to arrived_from_id** (split horizon): with several
   * candidates per user, two nodes that each list the other as a candidate
   * would otherwise bounce an envelope between them until hopCount() runs
   * out. No group-admin preference here -- see usableRelayHopFor()'s own
   * warning on why that stays origin-only.
   * @param final_recipient_id The envelope's final recipient, not directly online from this node.
   * @param arrived_from_id Whoever handed this envelope to this node.
   * @return The hop to forward to, or ID_INVALID if none is usable.
   */
  [[nodiscard]] VNumber usableForwardingHopFor( const QUuid& final_recipient_uuid, VNumber arrived_from_id ) const;

  /** @brief True if hop is online, not blocked and announced a relay mode other than Off -- usable as a next hop at all. */
  [[nodiscard]] bool isRelayingHop( const User& hop ) const;

  /** @brief True if hop_id announced RelayMode::ContactsOnly -- ranked after equally healthy open hops by RelayRoutingTable::candidatesFor(). */
  [[nodiscard]] bool isContactsOnlyRelayHop( VNumber hop_id ) const;


  /**
   * @brief Decides whether this node agrees to forward envelope, which is not addressed to it.
   *
   * In order: the local relay mode is Off -> RelayDisabled; ContactsOnly and
   * neither the declared origin nor final_recipient_id is isRelayContact() ->
   * OutsideRelayScope; the budgets can't cover envelope_bytes -> RateLimited.
   * Checked before hop count and routing, so a node that doesn't relay always
   * says so. **Only an admitted envelope spends rate budget**, in both
   * limiters or in neither. The origin is looked up, never minted.
   *
   * **Two budgets, both must cover it.** The neighbour's
   * (m_relayNeighbourRateLimiter, keyed by the link's proven uuid): what one
   * link may make this node forward, whatever origins its envelopes name --
   * a fresh forged origin per envelope no longer escapes the limit. The
   * origin's, **keyed by the neighbour and the origin together**
   * (m_relayRateLimiter): fairness among the origins one link carries, so
   * one chatty origin does not spend the whole link; and since a hop cannot
   * authenticate the origin, a neighbour naming a victim as origin spends
   * only that origin's budget on its own link, never on another's.
   * @param neighbour_uuid The private uuid of the neighbour that handed the envelope over (its link proved it).
   * @return The refusal reason, or std::nullopt if the envelope may be forwarded.
   */
  [[nodiscard]] std::optional<RelayRefusalPayload::Reason> relayAdmissionRefusal( const RelayEnvelopePayload& envelope, VNumber final_recipient_id, qint64 envelope_bytes, const QUuid& neighbour_uuid );

  /**
   * @brief Queues a RelayRefusal for envelope_id back to to_user_id -- the peer that handed this node the envelope.
   *
   * Through the outbox like every other message, so an older peer whose
   * protocol version doesn't cover Message::Type::RelayRefusal simply never
   * receives one (onTickEvent()'s drain check). A null envelope_id is
   * ignored.
   */
  void sendRelayRefusal( VNumber to_user_id, const QUuid& envelope_id, RelayRefusalPayload::Reason reason );

  /**
   * @brief Whether no relay refusal goes to to_user_id at all: ours (but RelayDisabled) or one passed back from further on.
   *
   * **Deliberately silence, not one reason**: relaying for contacts only, a
   * refusal that comes back where a forward never answers would tell any
   * neighbour, uuid by uuid, which of its choosing are our contacts -- on
   * TCP a second of silence is an answer too. So toward a neighbour that is
   * not a relay contact nothing comes back, as for a forward; its origin
   * leaves the message to its ack retry. RelayDisabled says only our mode,
   * which our preferences announce anyway.
   */
  [[nodiscard]] bool withholdsRelayRefusalFrom( VNumber to_user_id ) const;

  /**
   * @brief Reacts to a RelayRefusal from the hop this node handed an envelope to.
   *
   * Ignored unless m_relayEnvelopeTracker remembers that exact envelope as
   * handed to sender_user_id. Otherwise: the refusing hop gets one more
   * delivery failure toward the final recipient, then
   * - **forwarded here**: the refusal is passed back to the peer this node
   *   got the envelope from. Deliberately not re-routed at this hop: routes
   *   are learned one intermediate deep, so an intermediate
   *   almost never has a better candidate, and the origin knows best.
   * - **originated here**: the original message is re-queued at once, but
   *   only if the recipient is directly online or some *other* usable hop
   *   exists now. **Never immediately back to the hop that just refused**:
   *   that would bounce the same message every tick. With no alternative
   *   the message is left to the ordinary ack retry
   *   (retryUnacknowledgedChatMessages()) and to re-announcement; a
   *   non-chat message is dropped, exactly as a silent relay drop was.
   */
  void onRelayRefusalReceived( VNumber sender_user_id, const Message& message );

  /**
   * @struct PeerListBaseDigest
   * @brief This node's own full set of gossipable peer uuids and its digest, built once per tick pass -- see peerListBaseDigest().
   *
   * The set is what makes deriving one sender's expectation cheap: XOR the
   * sender itself back out, XOR in the peers only that sender reaches and
   * this node does not already have.
   */
  struct PeerListBaseDigest
  {
    QSet<QUuid> uuids;
    PeerListDigestPayload digest;
    QSet<QUuid> routedUuids; /**< Every user reached only through a hop (RelayRoutingTable::routedUsers()), not already in uuids -- see peerListDigestIsAcceptable(). */
  };

  /**
   * @struct PendingPeerListDigest
   * @brief One sender's digest that disagreed with this node's view, waiting for a quiet peer list to be looked at again.
   *
   * **Two stamps, for two different questions.** firstSeenAtMsecs is when
   * this peer first disagreed and is never restarted by a later digest
   * from it (only the value is replaced), because
   * GossipConfig::maxMismatchWaitMsecs is a cap on the *whole* wait and a
   * network that never goes quiet must still reach it. **That backstop
   * covers one case only**: our own set never settling, with a digest we
   * have no reason to distrust. A digest the sender has itself made
   * obsolete -- an event from it arrived afterwards -- is not evidence
   * after thirty seconds any more than after two, so it is dropped
   * outright rather than aged into a request; see
   * onGossipMessageReceived(). Letting the backstop override that would
   * turn every early pair of a ramp longer than maxMismatchWaitMsecs
   * into a list, the requests climbing with the ramp.
   */
  struct PendingPeerListDigest
  {
    PeerListDigestPayload digest;
    qint64 firstSeenAtMsecs = 0;
  };

  /**
   * @brief Every peer this node reaches directly, with a dialable address, except excluded_peer_id -- the one builder behind the full list, the digest it stands for, and the expectation a peer's own digest is compared with.
   *
   * **One function, so the three can never drift**: a list and a digest
   * that disagreed about which peers count would make two honest nodes
   * argue for ever.
   * @param excluded_peer_id Whoever the list is meant for, left out of it; ID_INVALID excludes nobody, which is what peerListBaseDigest() wants.
   */
  [[nodiscard]] QList<GossipEntry> peerListEntriesFor( VNumber excluded_peer_id ) const;

  /**
   * @brief Queues an authoritative full PeerListGossip to peer_id: every other network-reachable peer with a dialable address.
   *
   * **An empty list is sent too**: "I reach nobody else" is a real
   * answer, and the only one that can heal a receiver still holding the
   * last stale relay candidate through us. 21 bytes of digest a cycle
   * bought the room for it.
   */
  void sendPeerListTo( VNumber peer_id );

  /**
   * @brief Queues a PeerListDigest to peer_id: what sendPeerListTo() would have said, in 21 bytes.
   *
   * What the connect-time push and the periodic refresh send: 21 bytes
   * in place of the whole list, which in a large mesh would be most of
   * an idle node's traffic. Always sent, count 0 included -- see
   * sendPeerListTo() on why an empty answer matters.
   */
  void sendPeerListDigestTo( VNumber peer_id );

  /**
   * @brief Asks peer_id for the full peer list at once, if this node is still bootstrapping -- the first GossipConfig::bootstrapRequests peers to arrive after having none at all.
   *
   * **A node with no peers has nothing a digest can be compared
   * against**: every settled peer's digest disagrees with a set that
   * is still filling up, and the newcomer's own set keeps moving
   * while the others' dials trickle in, so it is never quiet and
   * asks nobody until maxMismatchWaitMsecs rescues it 30 s later.
   * One list at startup buys that back.
   *
   * **Two peers and not one**, by default: the first peer to connect may
   * itself be a newcomer with nothing to tell.
   *
   * "At once" means on the same tick-driven outbox as every other
   * announcement: at this moment this peer is the only thing in our own
   * outbox, so the next tick sends it -- unlike the *answer*, which
   * leaves a queue full of the join its sender is announcing to everybody
   * else and is therefore delivered on the spot
   * (onPeerListRequestReceived()).
   */
  void sendBootstrapPeerListRequestTo( VNumber peer_id );

  /**
   * @brief Sends everything queued for user_id right now -- directly if it is reachable, else wrapped for a relay hop -- and says whether anything was delivered.
   *
   * The body of `onTickEvent()`'s round-robin drain, factored out so
   * that one recipient can also be served **outside** the tick, ahead of
   * the OutboxConfig::maxUsersDrainedPerTick queue (a fresh message
   * leaves at once; post() is the general form of that).
   *
   * **The whole queue, in order, never one message**: an older event must
   * not arrive after the newer answer that supersedes it.
   *
   * @return true when messages were actually delivered, which is what
   *   counts against the tick's own cap; false for a blocked recipient
   *   (whose queue is discarded) and for an unreachable one with no
   *   usable relay hop (whose queue is kept for a later tick).
   */
  /**
   * @brief Hands one outgoing message to SmartOutbox and carries out its verdict.
   *
   * **The call site says what the message is, never how it leaves** (the
   * rule for a `Smart` class): pick the Kind that describes it and this
   * does the rest, including deciding nothing itself.
   * @param recipient_id Who the message is for.
   * @param message The message.
   *
   * **New demand for a peer that is not Online asks for a dial**
   * (DialReason::QueuedMessages): the traffic, not a timer, is what
   * upgrades a relayed peer to a direct link. SmartOutbox says which
   * messages count (QueuedAndDial and SendNowAndDial: never a Backlog
   * retry), and it is asked here, where a message is posted, never on the
   * tick's drain passing the same queue again. SendNowAndDial is a fresh
   * message through a relay: it leaves at once through the hop and still
   * asks for the dial.
   *
   * **The relay fact only where it is read**: outboxRelayHopFor() walks the
   * groups and the routing table, and SmartOutbox reads ThroughRelay for a
   * Fresh message alone -- for FanOut and Backlog it would be thrown away.
   * A blocked recipient is None: the drain discards its queue, and it must
   * not spend the relayed budget on the way.
   * @param kind What this message is -- see SmartOutbox::Kind.
   * @param send_class_hint The sender's class wish, queued with the message (OutboxEntry) and handed to the link when it leaves directly.
   */
  void post( VNumber recipient_id, const Message& message, SmartOutbox::Kind kind, std::optional<SmartSendClass::Class> send_class_hint = std::nullopt );

  /**
   * @brief Asks for an on-demand dial to the address user_id was last seen at (RelayRoutingTable::lastAddress()), if there is one worth a SYN.
   *
   * **Online is checked first, the table never trusted alone** (the relay
   * routing table holds only peers not directly reachable): a peer we
   * already hold needs no dial. Blocked peers and addresses that are not
   * shareable are skipped. **No floor here**: SmartDialer drops a
   * QueuedMessages request inside dialOnDemandMinIntervalMsecs for the same
   * address, so ten messages in a row are one dial.
   */
  void requestDialForQueuedMessages( VNumber user_id );

  /** @brief requestDialForQueuedMessages()'s half on the LAN: the peer's last address, unless a local fault or its being out of sight rules a dial out. */
  void dialLastAddressForQueuedMessages( const User& user );

  /**
   * @brief Posts the same message to every recipient as a fan-out, so it rides the tick under the cap.
   *
   * **A convenience with a purpose**: it makes the fan-out rule hard to
   * get wrong by accident, since a loop of post( ..., Kind::Fresh )
   * over a hundred recipients is exactly the burst the cap exists to
   * spread out.
   */
  void postToAll( const VNumberSet& recipient_ids, const Message& message );

  /**
   * @brief Sends what waits for user_id: directly when it is Online, else through a relay hop, sealed to its key -- or, with no key, nothing but our own card.
   * @return Whether anything left; false costs the tick nothing.
   */
  bool drainOutboxFor( VNumber user_id );

  /**
   * @brief The relay hop drainOutboxFor() would use for user_id right now, or ID_INVALID.
   *
   * **One function for both sides**: post() tells SmartOutbox a recipient
   * is reachable through a relay from exactly this answer, so a message
   * sent at once is never one the drain would then refuse to relay.
   */
  [[nodiscard]] VNumber outboxRelayHopFor( VNumber user_id ) const;

  /**
   * @brief This node's own full entry set as a uuid set and its digest, built once per tick pass.
   *
   * **Built once and shared, never per sender**: a newcomer on a LAN of
   * a thousand has a thousand disagreeing digests coming due on the same
   * tick, and rebuilding the entry list for each would be a million User
   * copies in one slot -- against the target of never stalling the event
   * loop for more than 100 ms. Each sender's own expectation is then
   * derived from this in time proportional to the relay candidates
   * through that one sender.
   */
  [[nodiscard]] PeerListBaseDigest peerListBaseDigest() const;

  /**
   * @brief What this node expects sender_id's own peer list to contain: the base set without the sender, plus whatever only that sender reaches.
   *
   * On a flat LAN this is exactly the sender's own list and nothing is
   * ever asked for. It cannot converge for an asymmetric pair (the sender
   * cannot reach a peer this node can), which is what the remembered view
   * of the last full list is for -- see peerListDigestIsAcceptable().
   * @param sender_id The peer whose digest is being judged.
   * @param base peerListBaseDigest(), built once by the caller.
   */
  [[nodiscard]] PeerListDigestPayload expectedPeerListDigestFrom( VNumber sender_id, const PeerListBaseDigest& base ) const;

  /**
   * @brief True when a digest from sender_id needs no list at all: it matches the expectation, the widened expectation, or the remembered view of that sender's last full list.
   *
   * **Any of them, not all**: the expectation is the flat-LAN shortcut,
   * which needs no list ever, not even at startup; the remembered view
   * is what settles a pair whose views genuinely differ, after exactly
   * one list. The one acceptance rule, used in the one place acceptance
   * is decided -- the tick pass.
   *
   * **The widened expectation** also counts every user this node
   * reaches through *any* hop: a peer X that we reach only through H1
   * is, on a LAN where only we cannot dial it, in every other sender's
   * list too -- without it, the list from H1 that brought X would be
   * followed by one from every other peer. **The narrow one still
   * counts**: a route that has gone stale (its user left, the
   * withdrawal withheld because we heard it ourselves) is in nobody's
   * list, and must not make every sender disagree.
   */
  [[nodiscard]] bool peerListDigestIsAcceptable( VNumber sender_id, const PeerListDigestPayload& digest, const PeerListBaseDigest& base ) const;

  /**
   * @brief Decodes a Message::Type::PeerListDigest and records it as a disagreement to look at again on a later tick, called from onMessageReceived().
   *
   * **Deliberately decides nothing here**: acceptance is judged only in
   * checkPendingPeerListDigests(), which builds the base digest once for
   * every peer that came due rather than once per arriving message -- the
   * difference between O(N) and O(N^2) during a newcomer's burst. The cost
   * is that an agreeing digest is forgotten one tick later instead of at
   * once, which nothing observes.
   *
   * A malformed payload is logged and ignored; the connection stays open,
   * as the architecture rules demand.
   * @param sender_user_id Whoever sent the digest.
   * @param message A Message already confirmed to be of Message::Type::PeerListDigest.
   */
  void onPeerListDigestReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Answers a Message::Type::PeerListRequest with one authoritative full list, at most one per GossipConfig::minMsecsBetweenListAnswers per peer.
   *
   * The rate limit is what a peer asking in a loop costs us; an ignored
   * request is logged at debug and nothing else happens -- never a
   * refusal message, and never a closed connection.
   * @param sender_user_id Whoever asked.
   */
  void onPeerListRequestReceived( VNumber sender_user_id );

  /**
   * @brief A PeerCheck ("please check X") arrived from sender_user_id: a hint, never a state.
   *
   * SmartPeerCheck decides from the facts stated here (decodable, X known
   * and not us, the sender, X and we members of the group as we know it,
   * X Online over a native link, X not already not responding) whether our
   * own check of X is scheduled; nobody is ever shown as anything on a
   * hint. Ignored hints are counted by reason and logged at debug --
   * never answered, never a closed connection.
   */
  void onPeerCheckReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief A peer's LAN endpoints arrived: kept, and dialed where SmartLanFromBluetooth says.
   *
   * **Only from a peer whose Bluetooth link proves its pinned key**, and
   * never relayed: an envelope's origin is only claimed, and the mesh has
   * no such message. Malformed, it is dropped and the link kept.
   */
  void onLanEndpointsMessageReceived( VNumber user_id, const Message& message );

  /**
   * @brief Sends our LAN endpoints to user_id over its proven Bluetooth link, when they differ from what that link carried last.
   *
   * To a peer whose Bluetooth link proves its pinned key, Contact or
   * Discovered, not blocked, whose preferences say
   * LinkCapability::LanEndpoints -- never to a link proving another key,
   * never over the mesh. **Deliberately whether or not a network link is
   * up too**: the Bluetooth link is then standby, and when the network
   * goes the peer already has what it needs.
   */
  void sendLanEndpointsIfDue( VNumber user_id );

  /**
   * @brief Asks SmartLanFromBluetooth about user_id's endpoints and dials what it says.
   * @param report_skipped Whether the endpoints not dialed are reported too (lanFromBluetoothReported()): yes when they have just arrived, not at a retry.
   */
  void dialLanFromBluetooth( VNumber user_id, bool report_skipped );

  /** @brief Emits userTransportChanged() when isOverBluetooth( user_id ) flipped since it was last noted: at the end of every link and transport event. */
  void noteTransportOf( VNumber user_id );

  /** @brief The id of a live Bluetooth link of user_id proving its pinned key; 0 when it has none. */
  [[nodiscard]] quint64 provenBluetoothLinkId( VNumber user_id ) const;

  /**
   * @brief A peer could not read a type we sent it: learn its version, stop sending it that type, tell the user once.
   *
   * The peer's appVersion goes onto its UserSystemInfo (relearned per
   * connect, as UserPreferences' is). The first notice per (peer, type)
   * drops whatever of that type is still queued for that peer
   * (SmartOutbox::removeIf()) and raises one System notification; from
   * then on post() and sendToReachablePeer() drop that type for that
   * peer. **Never answered**: a notice is not an unknown type, and a
   * notice naming a type we do not send (UnknownTypeLedger::isTypeWeSend())
   * is ignored, as is one relayed in plaintext (its origin only claimed).
   */
  void onUnknownTypeNoticeReceived( VNumber sender_user_id, const Message& message );

  /** @brief True when user_id told us it cannot read message's type this run (onUnknownTypeNoticeReceived()); logs the drop at debug. Asked by post() and sendToReachablePeer(). */
  [[nodiscard]] bool isRefusedByPeer( VNumber user_id, const Message& message ) const;

  /** @brief The upgrade nudge: once per run, when user announces an appVersion newer than ours and its name is known -- never for a 5.x peer, never on an unknown type. Asked on UserPreferences and again on the UserIdentity that brings the name. */
  void nudgeIfPeerIsNewer( const User& user );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Says in user_id's private chat that this 5.x peer has updated BeeBEEP: a system line, never a notification.
   *
   * Called by onPeerConnected() when a native connection with a real address
   * clears the legacy mark -- the moment the "5.x" tags go, so the line and
   * the tags never disagree; also by noteNativeProofOfLegacyPeer(), for the
   * same mark cleared by a native proof. **Said once per return, not
   * once ever**: after a restart the mark does not come back (the bridge's
   * directory turned the record new-generation at that proof), so the line
   * is said again only after the peer's 5.x client connected through the
   * bridge in between -- true again at that moment. **Never a
   * chat-list row**: a system line is not a message, so a chat with no
   * history gets no row; the line waits there for the chat to be opened.
   */
  void noteLegacyPeerUpgraded( VNumber user_id );

  /**
   * @brief A native identity of user_id was proven: if it is known as a 5.x peer, it is one no longer.
   *
   * Called by closeLegacyLinkOf() at the identity's first native proof, and
   * by onBluetoothIdentityResolutionRequested() for an identity that has
   * one. A relay envelope reaches it through the first proof
   * (deliverRelayEnvelopeHere(), only for a key the person confirmed). Removes
   * the mark, tells the bridge's directory (legacyPeerProvenNative(), this
   * for any peer), emits legacyPeersChanged() and says the upgrade in the private chat
   * (noteLegacyPeerUpgraded()). No live bridge connection is left to
   * contradict it: the identity's first native proof closed it
   * (closeLegacyLinkOf()). A direct native connection clears the mark in
   * runPeerConnected() too.
   */
  void noteNativeProofOfLegacyPeer( VNumber user_id );

  /**
   * @brief Keeps where user_id's first key to confirm showed up: the first direct link proving it, by onPeerLinkUp().
   *
   * Only while isFirstKeyToConfirm() and no place is kept yet, and only for
   * a link proving the pinned key: a host for a network link, "nearby" for
   * Bluetooth. **Never overwritten**: the first place is what the person
   * judges. A relay gives none, as it brings no link.
   */
  void notePlaceOfFirstKeyToConfirm( VNumber user_id, const PeerLink& link );

  /**
   * @brief The identity of user_id proved itself natively: every BeeBEEP 5 connection presenting it is closed, its bridge offers forgotten, the mark cleared.
   *
   * Called only by noteNativeProof(), where User::nativeProofAt() goes from
   * unset to set. A bridge connection opened before that proof -- an
   * impostor's, typing the uuid -- would otherwise still carry what the
   * routing sends when no native link is up. Logged at warning.
   */
  void closeLegacyLinkOf( VNumber user_id );
#endif

  /** @brief The earliest pending check's jitter is up: re-reads the facts for each due suspect, then asks NetworkManager to probe (peerCheckRequested()). */
  void onPeerCheckTimer();

  /** @brief Arms m_peerCheckTimer for the earliest pending check, or stops it. */
  void armPeerCheckTimer();

  /** @brief True while user_id is Online over a native network link of ours: never a legacy 5.x peer, never Bluetooth-only, never relayed. */
  [[nodiscard]] bool isNativeDirectPeer( VNumber user_id ) const;

  /**
   * @brief Looks again at every digest that disagreed, and asks for the list where it still does. Called from onTickEvent().
   *
   * A disagreement waits for this node's own reachable set to have been
   * quiet for GossipConfig::quietMsecs (at most maxMismatchWaitMsecs,
   * however busy the network stays) and is then compared **against the
   * expectation as it is by then**: a join or a leave that was in flight
   * has arrived meanwhile and the two agree, which is what makes a
   * newcomer's first minute free. Only a disagreement that survives the
   * wait sends a PeerListRequest, at most maxRequestsPerTick per tick and
   * at most one per peer per minMsecsBetweenRequests.
   *
   * **The first list cancels the others**: while a request sent in an
   * earlier tick is still outstanding
   * (hasOutstandingPeerListRequest()), nothing is judged -- the
   * disagreements wait for that list to be applied, and are then
   * compared with an expectation that already counts the routes it
   * brought. So N digests that all lack the same peer cost one list,
   * not N; the tick in which the first requests leave is bounded by
   * maxRequestsPerTick.
   *
   * **No timer per peer**: the tick is the only clock this needs.
   * @param now_msecs The tick's instant on m_monotonicClock, read once by onTickEvent() for this and askAboutHeardUnreached().
   */
  void checkPendingPeerListDigests( qint64 now_msecs );

  /**
   * @brief "Heard, not reached": asks one peer for its full list when SmartHeardUnreached says a peer heard first-hand is due. Called from onTickEvent(), after checkPendingPeerListDigests().
   *
   * At most one request a tick, never while an earlier one is outstanding,
   * and at most one per uuid per announced start (SmartHeardUnreached).
   * **Does not start GossipConfig::minMsecsBetweenRequests' limiter**,
   * like the bootstrap: if the peer asked links X a moment after answering,
   * its own digest must be able to bring X at once, not 30 s later.
   */
  void askAboutHeardUnreached( qint64 now_msecs );

  /**
   * @brief Whether a PeerListRequest sent before the tick running now is still waiting for its list -- dropping the ones older than GossipConfig::maxMismatchWaitMsecs, whose answer is not coming.
   *
   * **A peer that let one expire no longer holds anybody**: it is marked
   * (m_peerListRequestsUnanswered) and its requests are left out of the
   * answer until a full list of its own arrives -- one peer that never
   * answers cut the repair of everyone's digests from maxRequestsPerTick a
   * tick to a few every maxMismatchWaitMsecs.
   */
  [[nodiscard]] bool hasOutstandingPeerListRequest( qint64 now_msecs );

  /**
   * @brief Whether peer_id may be sent a PeerListRequest of any kind now: not a legacy peer (the bridge drops the request), none of ours outstanding there, and its last full list older than GossipConfig::minMsecsBetweenListAnswers.
   *
   * **The second half is the answerer's own rule, applied before asking**:
   * a request inside that window is ignored by a peer applying the same
   * numbers, and a request ignored is a route learned 30 s late.
   */
  [[nodiscard]] bool mayAskForPeerList( VNumber peer_id, qint64 now_msecs ) const;

  /** @brief Queues one PeerListRequest to peer_id and marks it outstanding -- the one place every kind of request is sent from. */
  void postPeerListRequest( VNumber peer_id, qint64 now_msecs );

  /** @brief Our interfaces user_id is heard on first-hand under its pinned signing key; empty when it is not (none pinned, no live claim) -- SmartGossipAudience's fact. */
  [[nodiscard]] QSet<int> heardInterfacesOf( VNumber user_id ) const;

  /** @brief Whether uuid has a live Broadcast claim that counts: under the pinned signing key when one is pinned, any otherwise (a uuid with no row -- the peer we cannot dial). */
  [[nodiscard]] bool isHeardFirstHand( const QUuid& uuid ) const;

  /** @brief Whether uuid has no link of ours and no relay route: nothing but a list can bring it. */
  [[nodiscard]] bool isUnreached( const QUuid& uuid ) const;

  /** @brief Our own side of CircleSight: the local circles and node class. */
  [[nodiscard]] CircleSight::Facts localSightFacts() const;

  /** @brief What uuid's preferences declared of its circles and class on a link still up -- the names, which an Announce never carries; none otherwise. */
  [[nodiscard]] std::optional<CircleSight::Facts> lastDeclaredSightFacts( const QUuid& uuid ) const;

  /** @brief What user's pinned key declared on a direct link still up; none otherwise -- one of declaredInSight()'s two sources. */
  [[nodiscard]] std::optional<CircleSight::Facts> linkDeclaredSightFacts( const User& user ) const;

  /**
   * @brief Whether the peer user, of uuid, is in our sight by what it declared last: its Announce heard (tokens), its link's declaration -- the link up, or gone and kept (KeptLinkWord) -- or a far list not seen since that word, **whichever arrived later**; a far list alone when nothing else; none when nothing.
   *
   * Neither is always the fresher: a change goes out at once in the
   * Announce and through the outbox in the preferences, so either may
   * arrive first. **Deliberately the order of arrival**: neither carries
   * anything that orders it against the other.
   * @param user The row of uuid, or an invalid User when it has none.
   * @param uuid The peer.
   */
  [[nodiscard]] std::optional<bool> declaredInSight( const User& user, const QUuid& uuid ) const;

  /** @brief Whether a verdict reads the lists hops carry, unsigned, beside the peer's own words. */
  enum class FarLists
  {
    Counted, /**< Yes: a verdict that can change again (a dial, a way through a hop, what is shown). */
    LeftOut  /**< No: a verdict with no way back. */
  };

  /** @brief declaredInSight(), with the far lists or without. */
  [[nodiscard]] std::optional<bool> declaredInSight( const User& user, const QUuid& uuid, FarLists far_lists ) const;

  /** @brief Whether user_id said itself that it is out of our sight -- its link's declaration or its Announce, never a list a hop carried: what a decision with no way back asks. */
  [[nodiscard]] bool isOutOfSightByOwnWord( VNumber user_id ) const;

  /**
   * @brief Whether a far subject's own token list (CircleSubjectToken), read with key, puts it in our sight.
   *
   * In sight when it shares one of our circles, or when neither of us has
   * any. **The class does not travel**: unsigned, a hop could make anyone a
   * relay; a far one is read as Standard.
   */
  [[nodiscard]] bool isFarListInSight( const QUuid& subject, const QList<QByteArray>& tokens, const QByteArray& key ) const;

  /** @brief The key a far subject's list is read with: its row's pin, else the key its hint holds, else reported_key. */
  [[nodiscard]] QByteArray farSubjectKey( const User& known_user, const QUuid& subject, const QByteArray& reported_key ) const;

  /** @brief Judges every far list again against our circles: rows whose verdict changed are redrawn, a subject now in sight is asked of its reporter. */
  void judgeFarSightAgain();

  /**
   * @brief True when neither our own reachable set nor the gossip arriving from our peers has moved for GossipConfig::quietMsecs.
   *
   * What checkPendingPeerListDigests() waits for, as opposed to the public
   * isReachablePeerSetQuiet(), which is about our own list alone: a digest
   * is only worth judging once the views on both sides have stopped
   * moving -- see m_gossipEventReceivedAtMsecs.
   */
  [[nodiscard]] bool areGossipViewsQuiet() const noexcept;

  /**
   * @brief Periodic gossip refresh, as a digest.
   *
   * Called every onTickEvent(). A peer is sent a PeerListDigest again for
   * either of two reasons, both sharing GossipConfig::maxDigestsPerTick so
   * a large LAN is spread over several ticks rather than sent in one
   * burst:
   *
   * - **it is due**: GossipConfig::digestIntervalTicks have passed since
   *   its last one. The safety net for a withdrawal or an announcement
   *   that got lost; normal changes still travel event-driven, and the
   *   whole list only travels when a receiver asks.
   * - **what it holds is stale**: our own reachable set has changed since
   *   that peer's last digest -- which includes a peer that has never had
   *   one, so this is also where a new connection's first digest comes
   *   from.
   *
   * **Nothing is sent at all while our own set is still moving**, and this
   * is the rule the whole digest turns on: a digest is a snapshot of the
   * sender's set, and nothing at the receiver can bring a stale snapshot
   * up to date. A digest sent mid-burst describes a world of k peers
   * while the receiver, once settled, expects N-2, so it disagrees and
   * asks for the list: every node would ask all the others, and the
   * N x (N-1) lists would still be sent, only later. Waiting for quiet
   * costs a couple of seconds and sends every digest from a complete set,
   * so on a flat LAN they all match and no list travels at all. Bounded
   * by GossipConfig::maxMismatchWaitMsecs since our set was last quiet,
   * so constant churn cannot silence us for ever.
   */
  void refreshGossipDigestsToPeers();

  /**
   * @brief Decodes a Message::Type::Relay envelope and either unwraps it (if addressed here) or forwards it onward, called from onMessageReceived().
   *
   * `originUuid()`/`finalRecipientUuid()` are `QUuid`s, resolved to
   * local `VNumber`s via `resolveOrMintUserId()`. A copy of an envelope
   * already received (same `envelopeId()`, m_relayEnvelopeDeduplicator)
   * is dropped before anything else. Addressed here: decrypts if
   * `isE2eEncrypted()` (static-static ECDH between this installation's
   * own identity and the origin's cached key), then re-dispatches the
   * unwrapped `Message` through this same `onMessageReceived()` switch,
   * attributed to the resolved origin rather than whoever actually
   * forwarded it. A nested `Relay`-typed inner message is rejected,
   * never recursively unwrapped. Not addressed here: forwards to the
   * next hop (direct connection preferred over
   * usableForwardingHopFor()'s best candidate, never back to
   * sender_user_id -- deliberately not usableRelayHopFor()'s admin
   * preference, an origin-only decision, see that method's own doc
   * comment on why) with a decremented `hopCount()`, dropping it once
   * that reaches zero or no reachable next hop is known. A relay hop
   * forwarding ciphertext never attempts to decrypt it -- only the
   * addressed-here branch above ever does. Malformed input at any stage
   * is logged and dropped, same tolerance as every sibling handler.
   * @param sender_user_id Numeric id of whichever peer actually handed this envelope over -- the previous relay hop, not necessarily the resolved originUuid().
   * @param message A Message already confirmed to be of Message::Type::Relay.
   */
  void onRelayMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief The addressed-here half of onRelayMessageReceived(): opens envelope (E2E or plain) and delivers its message as from its origin.
   *
   * **An E2E envelope whose origin's key is not here yet is held, not
   * dropped** (m_relayEnvelopeHold): the two ends of a relayed exchange
   * pin each other's keys at different moments, and a message arriving
   * in that window would otherwise wait for its sender's ack retry, 30 s
   * later.
   * **So is one the pinned key does not open**: the origin may have come
   * back under the same uuid with a new key (a new installation) and
   * sealed to us before that key reached here through gossip or its
   * identity; dropping it lost every kind with no end-to-end ack and made
   * a chat message wait for its retry.
   * Released by releaseHeldRelayEnvelopes() when a key is pinned; **one
   * released that the key does not open is held again for the time it has
   * left**, never as new: the key that released it may be a neighbour's
   * junk report under that uuid, and dropping it then lost the genuine
   * envelope to a gossip entry. One released with no key at all is
   * dropped.
   * @param sender_user_id The link it came by (the last hop).
   * @param message The Relay message as received, still sealed.
   * @param envelope Its decoded envelope.
   * @param released_held_at When it was first held, for one coming out of the hold; -1 for one just arrived.
   */
  void deliverRelayEnvelopeHere( VNumber sender_user_id, const Message& message, const RelayEnvelopePayload& envelope, qint64 released_held_at );

  /**
   * @brief Holds message, still sealed, until a key of origin_uuid is pinned; false when the bounds hold nothing (both at zero).
   * @param sender_user_id The link it came by (the last hop).
   * @param message The Relay message as received.
   * @param origin_uuid The uuid the envelope names as its origin: the hold's key, so an origin nobody knows gets no row before it opens.
   * @param until What it waits for, for the log.
   * @param held_at_msecs When it was first held, for one held again after a release; -1 for one held now. One whose time is up is not held.
   * @return True when held (the same neighbour's older ones may have been dropped to make room, counted as expired).
   */
  [[nodiscard]] bool holdRelayEnvelope( VNumber sender_user_id, const Message& message, const QUuid& origin_uuid, const char* until, qint64 held_at_msecs = -1 );

  /**
   * @brief Whether this is the first Relay envelope of this kind of drop handed over by neighbour since its link came: warned then, a debug line after.
   *
   * **Keyed by the link's neighbour, never by the envelope's origin**, which a peer may make up: bounded by who links to us. The
   * entries go with the neighbour's last link (forgetRelayDropsOf()), so a flapping neighbour warns again once per link.
   */
  [[nodiscard]] bool firstRelayDropFrom( VNumber neighbour, RelayDrop kind );

  /** @brief When neighbour has no link left, its relay drops warned about are forgotten (firstRelayDropFrom()). */
  void forgetRelayDropsOf( VNumber neighbour );

  /**
   * @brief The replay counter of the next sealed envelope to recipient_uuid (RelayReplayCounter): the one place it is taken.
   *
   * The counter is made at the first sealed envelope of this start from the
   * clock and the persisted high half, which is written back then and again
   * whenever a recipient's sequence wraps -- before the envelope leaves.
   */
  [[nodiscard]] quint64 nextRelayReplayCounter( const QUuid& recipient_uuid );

  /**
   * @brief Whether a sealed envelope of origin_uuid that opened here is new by its replay counter: the one place it is judged.
   *
   * Each origin's RelayReplayWindow starts from the highest its row keeps;
   * an accepted counter raises it, and the rows raised in one turn of the
   * event loop are written at its end (flushRelayReplayHighest()).
   * @return The window's verdict; anything but Accepted is a replay.
   */
  [[nodiscard]] RelayReplayWindow::Verdict acceptRelayReplayCounter( const QUuid& origin_uuid, quint64 counter );

public:
  /**
   * @brief Writes the highest replay counter of each origin raised since the last write to its row: at the end of the turn, and at shutdown before the database closes.
   *
   * A row is written with userSaveRequested(): nothing to show. An origin
   * with no row yet keeps its window in memory until it has one.
   */
  void flushRelayReplayHighest();

private:

  /**
   * @brief Stamps origin_id's User::lastSeenActiveDay() with today when an E2E envelope of theirs carried something they did.
   *
   * A peer reached only through a relay never opens a link here, so the
   * direct stamps (resolveIncomingPeerIdentity(), handleTransportDown()) never see
   * it, and the inactive-user sweep and a group's "remove after N days"
   * rule (isRemovableByRule()) would count an active peer as gone.
   * **Deliberately first-hand evidence only**: a message, a receipt or a
   * read, a reaction, an edit, a deletion or the acknowledgment of one --
   * what the origin itself did, inside an envelope sealed with its pinned
   * key, so no hop can write it in its name. Never a plaintext envelope
   * (any hop could have written its origin), never the peer-list gossip
   * (a third node's hearsay), never the typing notice or a profile
   * request. At most one write a day per peer: nothing when the day is
   * already today.
   * @param origin_id The envelope's resolved origin.
   * @param inner_type The type of the message the envelope carried.
   */
  void stampActiveDayHeardThroughRelay( VNumber origin_id, Message::Type inner_type );

  /** @brief Opens, in arrival order, every envelope held for origin_id: a key of it was just pinned. */
  void releaseHeldRelayEnvelopes( VNumber origin_id );

  /** @brief Opens what origin_uuid sealed to us and is held, now that its key is here -- on a row, or on the hint of someone who has none yet. */
  void releaseHeldRelayEnvelopesOf( const QUuid& origin_uuid );

  /**
   * @brief Decodes a Message::Type::PeerListGossip payload and reacts to each reported peer, called from onMessageReceived().
   *
   * Each GossipEntry's QUuid resolves to a local VNumber via
   * resolveOrMintUserId(); for a peer not already Online, requests a
   * direct connection attempt when a dialable address was reported and
   * records sender_user_id as one more relay candidate toward it in
   * m_relayRoutingTable (**deliberately optimistic, not
   * failure-gated**: no channel exists yet for a failed attempt to be
   * reported back, and a candidate is simply never used once the peer
   * goes Online for real). **States the fact, never decides the dial**:
   * every reported address is remembered in m_relayRoutingTable and
   * handed on as a DialReason::Gossip request; whether it is dialed --
   * a prefix known good, an unknown prefix's one probe, the address's
   * backoff -- is SmartDialer's call on the network thread. A non-empty
   * `e2ePublicKey` is applied via applyE2EIdentityUpdate()
   * (`TrustSource::NetworkGossip`) -- a fast-path cache of its key.
   * Malformed input is logged and dropped.
   * @param sender_user_id Numeric id of whoever sent this gossip.
   * @param message A Message already confirmed to be of Message::Type::PeerListGossip.
   */
  void onGossipMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Applies an authoritative full peer list from sender_user_id: it becomes the remembered view, and every relay candidate held through that sender and absent from it is dropped.
   *
   * **The one place a gossip message may remove something it does not
   * mention**. Without it, a single lost withdrawal would leave this
   * node holding a route its hop no longer has, the two views would
   * disagree at every digest cycle, and the whole list would travel
   * again every time, for ever -- which is exactly the cost the digest
   * exists to remove.
   *
   * An entry naming the local user or the sender itself is skipped: the
   * sender's own list never contains either, so honoring one would only
   * let a buggy peer pin us to a view that can never agree.
   * @param sender_user_id Whoever sent the list.
   * @param payload A GossipPayload whose isFullList() is true.
   */
  void applyAuthoritativePeerList( VNumber sender_user_id, const GossipPayload& payload );

  /** @brief hop_id stopped being a route to user_uuid: the one way a single route is forgotten, so that a hint charged to it moves on and its card is asked of the hop that remains. */
  void forgetRelayRoute( const QUuid& user_uuid, VNumber hop_id );

  /** @brief hop_id is no route to anyone any more: the one way every route through a hop is forgotten, see forgetRelayRoute(). */
  void forgetRelayRoutesVia( VNumber hop_id );

  /** @brief Asks each hop that took over a hint for the card its former reporter still owed. */
  void askForCardsAfterRecharge( const RelayRoutingTable::Recharges& recharges );

  /** @brief How many rows neighbour_uuid's cards made and whose people are still unmet, counted from the rows so that a restart gives nobody its allowance again. */
  [[nodiscard]] int cardRowsMintedBy( const QUuid& neighbour_uuid ) const;

  /** @brief Whether neighbour_uuid may still make a row from a card (GossipConfig::cardRowsPerNeighbour). */
  [[nodiscard]] bool mayMintFromCardsOf( const QUuid& neighbour_uuid ) const;

  /** @brief The row of user_uuid was just made from neighbour_uuid's card: charges it, and starts its active days. */
  void noteRowMintedFromCard( const QUuid& user_uuid, const QUuid& neighbour_uuid );

  /**
   * @brief Keeps the remembered view of sender_user_id's peer list current under its own single-entry announcements and withdrawals.
   *
   * **Only when a full list from that sender is already remembered**: with
   * no remembered view there is nothing to keep current, and building one
   * out of events alone would be a guess. **Why it has to be kept current
   * at all**: for an asymmetric pair (the sender cannot reach a peer this
   * node can) the expectation never agrees with the sender's digest, so
   * the remembered view is the only thing that ever can -- and without
   * this, every join or leave on the sender's side would make the whole
   * list travel again.
   * @param sender_user_id Whoever sent the events.
   * @param payload A GossipPayload whose isFullList() is false.
   */
  void applyPeerListEventsToRememberedList( VNumber sender_user_id, const GossipPayload& payload );

  /**
   * @brief Drops every piece of per-peer gossip state for user_id -- called the moment this node's own network link to that peer is gone.
   *
   * All of it describes one TCP session's gossip with that peer: the
   * digest countdown, the remembered view of its list, a mismatch waiting
   * to be looked at again, and the two rate-limit stamps. **Deliberately
   * before handleTransportDown()'s early return for a peer still reachable
   * over Bluetooth**: gossip only ever travels over the network transport,
   * so a peer that keeps a Bluetooth link but loses its TCP one has no
   * gossip session left either -- a removal after that return would leak
   * one entry per such peer.
   * @param user_id The peer whose network link just went away.
   */
  void forgetPeerListGossipState( VNumber user_id );

  /** @brief Recomputes whether user_id counts as not responding (every link silent) and emits userNotRespondingChanged() only when that answer changes. */
  void updateNotRespondingState( VNumber user_id );

  /**
   * @brief Dials user_id again at its LAN address, a Redial, when every link of it has just gone silent.
   *
   * **An address on a network still joined**: its address, else where its
   * latest Announce was heard, else where any claim of it lies. A network
   * left keeps the links over it until they time out, and its address was
   * the one dialed again, in vain, while the peer was a few metres away on
   * the network still joined. Nothing dialed when no address qualifies;
   * every address qualifies while no network is known.
   * @param user_id The user updateNotRespondingState() found silent on every link.
   */
  void redialSilentPeer( VNumber user_id );

  /** @brief Whether host lies on one of the networks joined now; true while none is known. */
  [[nodiscard]] bool isOnJoinedNetwork( const QHostAddress& host ) const;

  /**
   * @brief Reacts to a peer requesting to start/resume streaming a file we offered.
   *
   * Decodes the request and, since Core keeps no resident copy of the
   * Send row's localPath/fileSize (finishSendingFile() persisted them
   * once), asks the database for the row through
   * fileTransferLookupRequested(); onFileTransferSendLookupCompleted()
   * then moves it to Requesting and starts streaming from the
   * requested offset.
   * @param requester_user_id Whoever sent this request.
   * @param message A Message already confirmed to be of Message::Type::FileTransferRequest.
   */
  void onFileTransferRequestMessageReceived( VNumber requester_user_id, const Message& message );

  /**
   * @brief Reacts to a peer's out-of-band file-transfer state change (reject/pause/resume/cancel).
   *
   * `Reject` advances the matching Send-side row to Rejected. `Pause`
   * tears down whichever resident transfer this installation has for the
   * message, mirroring the peer's own teardown. `Resume` only logs -- the
   * actual restart waits for a fresh FileTransferRequest. `Cancel` tears
   * down any resident/paused/pending-offer state on both possible
   * directions, deletes the Receive-side partial file if any, and ends
   * the row(s) as Canceled.
   * @param sender_user_id Whoever sent this control message.
   * @param message A Message already confirmed to be of Message::Type::FileTransferControl.
   */
  void onFileTransferControlMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Shared cleanup behind every cancelFileTransfer() outcome and onFileTransferCancelLookupCompleted().
   *
   * Has the chunk worker close and delete local_path_to_delete if non-empty
   * (discardReceiveFileRequested(): the Receive-side partial file, removed
   * on the worker's thread behind any write still queued -- on Windows a
   * file still open there cannot be removed; empty for a Send-side cancel,
   * which never touches the user's own source file), emits
   * fileTransferRecordRemoved(), and notifies the peer via
   * FileTransferControl{Cancel}.
   * @param message_id The transfer being canceled.
   * @param peer_uuid The other side's persistent uuid.
   * @param peer_id The other side's local VNumber, to route the control message to.
   * @param direction Which side of the transfer this installation was.
   * @param local_path_to_delete The Receive-side partial file to delete; empty for a Send-side cancel.
   */
  void finalizeCancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid, VNumber peer_id,
                                    FileTransferRecord::Direction direction, const QString& local_path_to_delete );

  /**
   * @brief Reacts to one slice of file data.
   *
   * Looks up the matching resident `ActiveReceiveTransfer` (populated by
   * `acceptFileTransfer()`; a chunk for any other message id, or one whose
   * `fileClosed` is already true (the final chunk already arrived -- a
   * retransmitted duplicate), is silently discarded. **Two checks before
   * any write**: a chunk from anyone but the download's own peer is
   * dropped and counted (a group member knows the id of a file the others
   * fetch), and a chunk outside the offer's declared size -- an offset past
   * it, data running past it, a last chunk not ending at it -- fails the
   * download (failReceiveTransfer()), since otherwise a small offer could
   * write the disk full at ever higher offsets. The actual write is
   * requested from `FileTransferIOWorker` (`writeChunkRequested()`) rather
   * than done inline -- see `FileTransferIOWorker`'s own class comment for
   * why (a disk-write tail-latency outlier would otherwise block this,
   * Core's own, thread). Every bookkeeping step that follows the write --
   * advancing `bytesReceived`, the cumulative `FileChunkAck` reply,
   * `fileTransferProgress()`, the throttled checkpoint, the `Transferring`
   * transition, and kicking off `beginReceiveVerification()` on the last
   * chunk -- happens in `onChunkWriteCompleted()`, once the write actually
   * finishes.
   * @param sender_user_id Whoever sent this chunk.
   * @param message A Message already confirmed to be of Message::Type::FileChunk.
   */
  void onFileChunkMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Reacts to FileTransferIOWorker::chunkWriteCompleted() -- the actual continuation of onFileChunkMessageReceived(), see that method's own doc comment for why the split.
   *
   * A completion for a message id no longer in `m_activeReceiveTransfers`
   * (paused/canceled/failed in the meantime), or whose `fileClosed` is
   * already true, is silently ignored -- the same "stale, drop it"
   * contract every other late-arriving file-transfer signal here already
   * has. `ok` false marks the transfer `Failed` and requests the worker
   * forget its handle; otherwise it does the bookkeeping that follows a
   * written chunk (see onFileChunkMessageReceived()).
   */
  void onChunkWriteCompleted( const QUuid& message_id, FileSizeType offset, qint64 bytes_written, bool ok, bool is_last );

  /**
   * @brief The I/O worker handed over a voice note received in memory (takeReceiveBufferRequested()): hashed off this thread, then vaulted, or Failed on a mismatch.
   * @param message_id The note's message.
   * @param bytes Its bytes; empty when the worker held none.
   */
  void onReceiveBufferTaken( const QUuid& message_id, const QByteArray& bytes );

  /**
   * @brief Reacts to FileTransferIOWorker::receiveFileOpenFailed() -- openReceiveFile()/openReceiveFileForResume() could not open (or truncate) the destination file.
   *
   * Marks the Receive-side transfer Failed and removes the resident
   * entry, the outcome of activateReceiveTransfer()'s own former
   * synchronous open check -- now surfaced asynchronously instead (a
   * failed reopen is a terminal Failed, never a silent retry).
   */
  void onReceiveFileOpenFailed( const QUuid& message_id, const QString& error_message );

  /**
   * @brief Reacts to FileTransferIOWorker::receiveFileOpenedForResume(): the partial file is open at offset, so the resumed transfer asks its sender from there.
   *
   * **The request waits for the file**: offset is the smaller of the
   * checkpoint and the file's size on disk, known only on the worker's
   * thread. bytesReceived follows it (and the progress shown); a
   * checkpoint above it is lowered and persisted, so a second crash never
   * resumes past the bytes either. Only the report the transfer awaits is
   * taken: one for a transfer no longer active (paused, canceled, failed,
   * its peer gone in the meantime) or already answered (a second open of
   * the same message) is dropped, so one resume sends one request.
   */
  void onReceiveFileOpenedForResume( const QUuid& message_id, FileSizeType offset );

  /**
   * @brief Reacts to a cumulative acknowledgment, advancing the sender's own sliding window.
   *
   * Looks up the matching resident `ActiveSendTransfer` (populated by
   * `onFileTransferSendLookupCompleted()`); an ack for any other message
   * id is silently discarded. Advances `lastAckedOffset`, freeing window
   * room, then -- unless this ack just completed the transfer -- calls
   * `pumpSendTransfer()` immediately to refill it (see that method's own
   * doc comment for why waiting for the next tick was the real throughput
   * bottleneck). Once `lastAckedOffset` reaches the file's own size, the
   * transfer is done from the sender's own point of view (the peer has
   * everything, no hash check needed on this side -- this installation
   * already knows the bytes are correct, it is their own source of
   * truth) -- marks `Completed`, closes the file, and removes the
   * resident entry.
   * @param sender_user_id Whoever sent this acknowledgment.
   * @param message A Message already confirmed to be of Message::Type::FileChunkAck.
   */
  void onFileChunkAckMessageReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Decodes an incoming Message::Type::TypingIndicator and applies it.
   *
   * A malformed payload is logged and dropped, connection stays open (a
   * decode failure never closes the connection); an unresolvable
   * group_uuid (resolveIncomingChatId() returns ID_INVALID) is dropped
   * the same way onChatMessageReceived() already drops one. No
   * isUserBlocked() check here either -- onMessageReceived()'s own
   * dispatch is already the single choke point for that, same as every
   * other Message::Type.
   * @param sender_user_id Whoever sent this notice.
   * @param message A Message already confirmed to be of Message::Type::TypingIndicator.
   */
  void onTypingIndicatorReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Handles an incoming Message::Type::ChatMessageReaction.
   *
   * Decodes, resolves the chat via resolveIncomingChatId() (an unknown
   * group is dropped exactly like TypingIndicator), then additionally
   * drops a reaction into a CustomGroup from a sender who isn't one of
   * its members -- the same door onChatMessageReceived() closes, minus
   * the automatic reply (a reaction isn't worth one). Emits
   * reactionApplyLookupRequested(); the rest happens in
   * onReactionApplyLookupCompleted(). No isUserBlocked() check here either
   * -- onMessageReceived()'s own dispatch is the single choke point.
   * @param sender_user_id Whoever sent this reaction -- the reactor, by construction.
   * @param message A Message already confirmed to be of Message::Type::ChatMessageReaction.
   */
  void onChatMessageReactionReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Handles one Message::Type::ChatMessageEdit or ChatMessageDelete: the chat resolved and its membership checked (as a reaction's), then the message looked up (receivedChangeLookupRequested()).
   * @param sender_user_id The peer it came from.
   * @param message The change.
   */
  void onChatMessageChangeReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Handles one Message::Type::ChatMessageChangeAck: the recipient applied our change -- it is owed no more, if the answer names the change still current.
   * @param sender_user_id The recipient.
   * @param message The acknowledgment.
   */
  void onChatMessageChangeAckReceived( VNumber sender_user_id, const Message& message );

  /**
   * @brief Handles one Message::Type::ChatPollVote: decoded, its chat resolved, a group's non-member and the room dropped, then the poll looked up.
   * @param sender_user_id The voter.
   * @param message The vote.
   */
  void onChatPollVoteReceived( VNumber sender_user_id, const Message& message );

  /** @brief deleteMessageForMe()'s memory half: everything owed or remembered for message_uuid here is forgotten, nothing asked of the database. */
  void forgetMessageHere( const QUuid& message_uuid );

  /** @brief Reads the rules on how long the messages are kept, and the dates MessageRetentionClock wrote. */
  void loadKeepMessagesRules( const QSettings& settings );
  /**
   * @brief Tells MessageRetentionClock the date of now, and writes it down; not while the clock looks wrong, when it is a floor's and not a day lived.
   * @param now The instant the messages' ages are read against: the same one, so that no change of the clock falls between the two.
   * @return True when that date may make messages old.
   */
  bool noteDateForMessageRetention( const QDateTime& now );
  /** @brief messageRetentionSweep() at an instant and an active day. */
  [[nodiscard]] MessageRetentionSweep messageRetentionSweepAt( MessageRetention::Moment moment, const QDateTime& now, int today_active_day ) const;
  /** @brief The next batch of the sweep of now: its sweep judged at this instant; nothing, the sweep over, when the date is not trusted. */
  bool requestDueMessagesBatch( const MessageRetentionCursor& from );
  /** @brief Asks for a sweep's first batch; any sweep before it ends where it is. */
  void startDueMessagesSweep();
  /** @brief Writes down the active day the administrator's rule was first read, or forgets it without one; after the day is counted, or the rule would count a day early. */
  void noteKeepMessagesPolicy();
  /** @brief Whether the administrator's rule, when there is one, may delete on an active day: not on the one it was first read. */
  [[nodiscard]] bool mayKeepMessagesPolicyDelete( int today_active_day ) const noexcept;
  /** @brief Gives a restore's hold its day, this one, or ends it once that day is past; after the day is counted, as noteKeepMessagesPolicy(). */
  void noteKeepMessagesHeldDay();
  /** @brief Writes m_keepMessagesHold down. */
  void saveKeepMessagesHold();
  /** @brief Whether a rule deletes messages another keeps: a choice that counts on a restore's first day though nobody was asked. */
  [[nodiscard]] static bool isShorterKeepMessagesRule( MessageRetention::Rule rule, MessageRetention::Rule than );
  /** @brief The person's own rule for a chat, whatever the administrator's. */
  [[nodiscard]] std::optional<MessageRetention::Rule> ownChatKeepMessagesRule( VNumber chat_id ) const;
  /** @brief Stores a chat's own rule, or takes it away, with no sweep. @return True if it changed. */
  bool storeChatKeepMessagesRule( VNumber chat_id, std::optional<MessageRetention::Rule> rule );
  /** @brief Whether a file transfer of message_uuid is running, paused, queued or offered here, in memory -- what cancelFileTransfer() can end without the database. */
  [[nodiscard]] bool isFileTransferTrackedHere( const QUuid& message_uuid ) const;

  /** @brief Connects the connection test's runner to Core's own signals and to the outbox; once, from the constructor. */
  void wireConnectionTestRunner();
  /**
   * @brief Handles one Message::Type::ConnectionTestRequest: answered with what this node sees of the link, after a dial back.
   *
   * **Only over a direct link**: a request that came inside a relay
   * envelope is ignored -- the test is about the path its own dial took,
   * and the way back would aim at whatever address a hop carried.
   */
  void onConnectionTestRequestReceived( VNumber sender_user_id, const Message& message );
  /** @brief Handles one Message::Type::ConnectionTestReply: handed to the running test, which takes it only from the peer it asked. */
  void onConnectionTestReplyReceived( VNumber sender_user_id, const Message& message );
  /** @brief Sends a request or a reply of the connection test; a request to a peer that told us it cannot read one is refused here, and the test told at once. */
  void sendConnectionTestMessage( VNumber user_id, const Message& message );

  /**
   * @brief Records sender_id as currently doing activity in chat_id, emitting typingStateChanged() only when that is news -- a first notice, or a switch between typing and recording; a refresh of the same activity just resets their expiry counter silently.
   * @param activity Typing or RecordingVoice -- never Idle, which goes through clearTyping().
   */
  void markTyping( VNumber chat_id, VNumber sender_id, ChatActivity activity );

  /**
   * @brief Clears sender_id's own typing state in chat_id, if any, emitting typingStateChanged(); a silent no-op if they weren't marked as typing there.
   *
   * Shared tail for three callers: an explicit Idle notice
   * (onTypingIndicatorReceived()), the tick-based expiry sweep
   * (expireStaleTypingIndicators()), and disconnect cleanup
   * (handleTransportDown()).
   */
  void clearTyping( VNumber chat_id, VNumber sender_id );

  /**
   * @brief Called every onTickEvent(): ages every tracked typing entry by one tick, clearing (via clearTyping()) any that have gone c_typingExpiryTicks ticks with no refresh.
   *
   * The safety net for a lost "stopped" notice or a peer that vanished
   * mid-typing without sending one.
   */
  void expireStaleTypingIndicators();

  /**
   * @brief Clears every chat's own typing entry for user_id -- called once handleTransportDown() confirms they're truly offline (no transport left), so a stale "is typing" balloon doesn't linger until the tick-based expiry alone would eventually catch it.
   */
  void clearTypingForDisconnectedUser( VNumber user_id );

  /**
   * @brief Reacts to FileTransferIOWorker::chunkReadCompleted() -- the actual continuation of pumpSendTransfer(), which only ever requests a read, never performs one itself.
   *
   * A completion for a (message_id, peer_uuid) no longer in
   * `m_activeSendTransfers` (paused/canceled/completed/rejected in the
   * meantime) is silently ignored. `ok` false marks the transfer Failed;
   * otherwise builds and sends the `FileChunk` `Message`. Completions
   * arrive in the same order their reads were requested in
   * (`FileTransferIOWorker` processes its own queue serially), so chunks
   * reach the wire in strictly increasing offset order -- not that it
   * would matter either way, since `FileChunkPayload` carries its own
   * explicit `byteOffset()`.
   */
  void onChunkReadCompleted( const QUuid& message_id, const QUuid& peer_uuid, FileSizeType offset, const QByteArray& data, bool ok );

  /**
   * @brief Reacts to FileTransferIOWorker::sendFileOpenFailed() -- openSendFile() could not open the local source file for reading.
   *
   * Marks the Send-side transfer Failed and removes the resident entry --
   * the outcome of activateSendTransfer()'s own former synchronous
   * open/seek check, now surfaced asynchronously instead.
   */
  void onSendFileOpenFailed( const QUuid& message_id, const QUuid& peer_uuid, const QString& error_message );

  /** @brief Reacts to FileTransferIOWorker::sendSourceChanged(): at another size, endSendForSource() with SourceChanged; at the offer's size, hashed again first (recoverSendBytes()) -- a touched file with the content offered is served. */
  void onSendSourceChanged( const QUuid& message_id, const QUuid& peer_uuid );

  /**
   * @brief Ends a Send row whose original is not the file offered: Failed, fileTransferSourceEnded() with reason, the recipient told Unavailable (never a 5.x one: its engine says it).
   * @param key The row.
   * @param peer_id The recipient, ID_INVALID when not known here (nothing is posted then).
   * @param reason SourceChanged or NoLongerAvailable.
   */
  void endSendForSource( const QPair<QUuid, QUuid>& key, VNumber peer_id, FileTransferControlPayload::Reason reason );

  /**
   * @brief Periodic backstop: drives every resident ActiveSendTransfer forward by one tick's worth of chunks.
   *
   * Called from onTickEvent(), strictly after the ordinary per-peer
   * outbox drain -- the "chat/control messages first" half of the
   * priority-interleaving rule, this method is the other half.
   * Steady-state refilling now happens immediately on each ack (via the
   * shared pumpSendTransfer()); this sweep's remaining job is catching a
   * transfer back up after a lost ack or a peer becoming reachable again,
   * and enforcing fairness (one global `FileTransfer/BytesPerTick` budget
   * shared across every active transfer this tick).
   */
  void streamActiveSendTransfers();

  /**
   * @brief (messageId, peerUuid) -- the composite key m_activeSendTransfers, m_pausedFileTransferKeys, and the concurrency queue all need instead of messageId alone.
   *
   * A group send has one independent Send-side session per recipient,
   * all sharing the exact same messageId -- messageId alone cannot tell
   * two recipients' own sessions apart, (a second recipient's own
   * request/pause/queue entry would silently clobber a first's in every
   * one of these maps). A Receive-side entry's own peerUuid (always
   * exactly one sender) makes this just as valid a key there too, so
   * one key type serves every entry these maps hold, regardless of
   * direction -- see resolveSendTransferKey() for how the public
   * pauseFileTransfer()/resumeFileTransfer()/cancelFileTransfer() API
   * (still keyed by messageId alone, with an *optional* disambiguating
   * peerUuid) maps back onto this.
   */
  using PeerTransferKey = QPair<QUuid, QUuid>;

  /** @brief Counts a link lost by @p user_id, or its key changed: every request it made before is served no more (serveFileTransferRequest()). */
  void countLinkLossOf( VNumber user_id );

  /** @brief A transfer a lost link paused, not a person: it asks for a link to its peer, over Bluetooth too when Bluetooth can carry file_size. */
  void notePausedByLostLink( const PeerTransferKey& key, FileSizeType file_size );
  /**
   * @brief A link was lost under this transfer, a download or a send: counts the try when it kept nothing new, starts the count over when it did.
   *
   * To be called while the transfer is still active. After
   * OutboxConfig::fileTransferFruitlessTriesMax in a row a download no
   * longer resumes by itself over Bluetooth, and neither side asks for a
   * Bluetooth link for it (hasSpentItsTries()). **Deliberately each side by
   * its own count**: a sender learns nothing of the receiver's, and a request
   * that reaches it a link late must not make it ask once more after the
   * receiver has stopped; a request on a link that exists is still served.
   */
  void noteTryOverLostLink( const PeerTransferKey& key, bool kept_something );
  /**
   * @brief Drops the counts and the requests waiting to be counted of every transfer neither active nor paused: completed, cancelled, failed.
   *
   * Run at each request and at each lost link, so neither grows on a
   * computer that never loses a link; a send that ends drops its own at once
   * (rememberEndedSend()). **A send whose original is hashed again keeps its
   * request** (m_sendRecoveries), as a paused one does. Only a first serve,
   * neither paused nor active while its row is read, can lose a request to
   * another arriving in that moment: one try uncounted, one ask more at
   * worst.
   */
  void dropTriesOfEndedTransfers();
  /** @brief Whether this transfer lost OutboxConfig::fileTransferFruitlessTriesMax links in a row with nothing gained (noteTryOverLostLink()). */
  [[nodiscard]] bool hasSpentItsTries( const PeerTransferKey& key ) const;

  /**
   * @brief Remembers key as a send this run knows ended, completed or canceled (m_endedSendKeys), the oldest forgotten past FileTransfer/EndedSendsRemembered.
   */
  void rememberEndedSend( const PeerTransferKey& key );

  /**
   * @brief Tells peer_id the file of message_id can no longer be sent: FileTransferControl{Unavailable}, through the outbox.
   * @param peer_id The receiver.
   * @param message_id The message.
   */
  void sendFileTransferUnavailable( VNumber peer_id, const QUuid& message_id );

  /**
   * @brief Starts serving a Send row a peer requested: Requesting, then streaming now or queued for a slot -- the body shared by a plain request and a retry.
   * @param record The requester's Send row.
   * @param requester_id Who asked.
   * @param requested_offset From the request, range-checked here.
   */
  void serveFileTransferRequest( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @brief Checks a Send row's bytes before a retry serves them again, or finds a voice note's again; then serves it, else ends it.
   *
   * **A retry of the person's own file hashes the original again**
   * (FileTransferPreparer off this thread), whatever its size and last
   * change say: a receiver asks again after its hash check failed, which
   * a coarse clock let pass (an edit within FAT's two seconds that kept the
   * size). A different hash ends the row SourceChanged, an unreadable file
   * NoLongerAvailable (endSendForSource()). **A file BeeBEEP made comes
   * from the vault** (vaultFetchRequested()), one fetch per content hash
   * however many rows wait for it (m_vaultFetchesInFlight), served from
   * memory (onVaultFetchCompleted()); one of a kind this build does not
   * know is never fetched: NoLongerAvailable. **One recovery in flight per
   * row** (m_sendRecoveries): a second retry meanwhile is dropped; **an
   * original that no longer matches is remembered for the session**
   * (m_mismatchedSendSources), so a peer asking again and again never makes
   * this side hash a large file twice.
   * @param record The Send row.
   * @param requester_id Who asked.
   * @param requested_offset Where to serve from.
   */
  void recoverSendBytes( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @brief Opens a Send row of a file BeeBEEP made over its bytes in memory (openSendBytesRequested()), or finds them in the vault first: false when the open waits for them, or the row ended.
   * @param record The Send row: its vaultKind is set.
   * @param requester_id Who asked.
   * @param requested_offset Where to serve from.
   * @return True when the open was requested and the transfer may stream.
   */
  [[nodiscard]] bool openVaultSend( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @struct QueuedFileTransferActivation
   * @brief One transfer waiting for a concurrency slot.
   *
   * `activate` is the exact activation call (`activateSendTransfer()`/
   * `activateReceiveTransfer()`/`activateResumedReceiveTransfer()`) this
   * entry would have run immediately, had a slot been free -- captured as a
   * closure so promoteQueuedFileTransferIfSlotFree() doesn't need to know
   * which of the three it is. The rest is only what cancelFileTransfer()/
   * pauseFileTransfer() (and their peer-initiated counterparts) need to
   * unwind a still-queued (never activated) entry; peerUuid itself is not
   * repeated here -- it already lives in this entry's own PeerTransferKey.
   */
  struct QueuedFileTransferActivation
  {
    VNumber peerId{ ID_INVALID };
    FileTransferRecord::Direction direction{ FileTransferRecord::Direction::Send };
    QString localPathToDeleteOnCancel; /**< Empty for Send, and for a fresh Receive accept (no file allocated yet) -- only a queued resume has an existing partial file. */
    std::function<void()> activate;
  };

  /**
   * @brief True if fewer than `FileTransfer/MaxConcurrent` transfers are currently active, counting both directions together.
   *
   * One shared cap, deliberately symmetric across Send and Receive -- a
   * transfer this installation is sending and one it is receiving both
   * count against the exact same limit, unlike the legacy codebase's own
   * unbounded-uploads asymmetry.
   */
  [[nodiscard]] bool hasFreeFileTransferSlot() const;

  /** @brief `FileTransfer/MaxConcurrent`, the cap hasFreeFileTransferSlot() counts against. */
  [[nodiscard]] int maxConcurrentFileTransfers() const;

  /**
   * @brief True if a download from peer_id may start now: a slot is free and that peer's downloads hold fewer than max( 1, cap - 1 ).
   *
   * What every download's activation asks, and the queue's promotion:
   * one peer never holds every slot, so the others' transfers go on.
   */
  [[nodiscard]] bool hasFreeReceiveSlotFor( VNumber peer_id ) const;

  /**
   * @brief Defers a transfer's own activation until a concurrency slot frees.
   *
   * Records `activate` (a closure capturing whatever
   * activateSendTransfer()/activateReceiveTransfer() itself would have
   * needed) plus what cancelFileTransfer() needs to unwind a still-queued
   * entry that never ran: `peer_id`/`direction`, and
   * `local_path_to_delete_on_cancel` (only a queued *resume* has an
   * existing partial file worth deleting). A re-request for an
   * already-queued key updates the stored closure in place.
   */
  void enqueueFileTransferActivation( const PeerTransferKey& key, VNumber peer_id,
                                       FileTransferRecord::Direction direction, const QString& local_path_to_delete_on_cancel,
                                       std::function<void()> activate );

  /**
   * @brief Removes and returns a queued transfer's own bookkeeping, if any -- shared by every place a queued (never yet activated) transfer can be pulled back out: cancelFileTransfer(), pauseFileTransfer(), and a peer-initiated Action::Cancel/Pause.
   * @param out Filled with the removed entry's contents; untouched if this returns false.
   * @return True if key was queued (and has now been removed).
   */
  bool takeQueuedFileTransferActivation( const PeerTransferKey& key, QueuedFileTransferActivation& out );

  /**
   * @brief Resolves message_id (+ an optional, disambiguating peer_uuid) to exactly one PeerTransferKey currently tracked in the active/paused/queued maps.
   *
   * With peer_uuid: returns `{message_id, peer_uuid}` unconditionally,
   * the caller checks whether it's actually tracked. Without it: scans
   * every Send-side entry for message_id (a group send has one
   * independent session per recipient) -- exactly one match resolves it
   * (the common 1:1 case), more than one is genuinely ambiguous and
   * returns a null key. Only with no Send-side candidate at all does this
   * fall back to the Receive side, never ambiguous by construction (one
   * installation only ever holds one).
   */
  [[nodiscard]] PeerTransferKey resolveSendTransferKey( const QUuid& message_id, const QUuid& peer_uuid ) const;

  /**
   * @brief Promotes at most one queued transfer per tick, if a concurrency slot is currently free.
   *
   * **Deliberately at most one per call**: a promoted Send-side
   * activation's own async database lookup doesn't grow
   * `m_activeSendTransfers` until it completes, so promoting several in
   * one tick risks transiently exceeding the cap. Called first thing in
   * onTickEvent(), before that method's own outbox snapshot, so a
   * Receive-side promotion's freshly enqueued FileTransferRequest is
   * already in the outbox this same tick.
   */
  void promoteQueuedFileTransferIfSlotFree();

  /** @brief Stops the ways whose time is over, publishes the search's progress, and says its end. */
  void applySearchDue( const SmartSearchProgress::Due& due );

  /** @brief Emits searchProgressChanged() when the progress is another one. */
  void publishSearchProgress();

  /** @brief The users online or reached through a relay, as the Users list counts them: never a blocked or hidden one, nor a mark of the mesh alone. */
  [[nodiscard]] QSet<VNumber> reachableUserIds() const;

  /** @brief Sets unansweredRunAddresses(), emitting unansweredRunAddressesChanged() on a change. */
  void setUnansweredRunAddresses( int addresses );

  /**
   * @brief Actually starts streaming a Send-side transfer -- the activation body onFileTransferSendLookupCompleted() runs immediately when a slot is free, or hands to enqueueFileTransferActivation() otherwise.
   *
   * Factored out so both paths run the exact same code -- registers a new
   * resident `ActiveSendTransfer`, emits `Transferring`, requests
   * `record.localPath` be opened for reading (`openSendFileRequested()`),
   * and immediately calls `pumpSendTransfer()` for the initial window
   * burst. **Deliberately no synchronous open/seek failure check** -- the
   * open itself is async (`FileTransferIOWorker`), so a failure surfaces
   * slightly later via `onSendFileOpenFailed()` instead of this method's
   * own return path; this method itself cannot fail synchronously.
   */
  void activateSendTransfer( const FileTransferRecord& record, VNumber requester_id, FileSizeType requested_offset );

  /**
   * @brief Actually starts a fresh Receive-side transfer -- the activation body acceptFileTransfer() (and, for a restart-survived Accepted row, onFileTransferResumeLookupCompleted() too) runs immediately when a slot is free, or hands to enqueueFileTransferActivation() otherwise.
   *
   * Names the file now (FileTransferDestination::uniquePath() in the
   * download folder) and creates its partial beside it,
   * "<name>.beepart", empty, after checking the room there again (a voice
   * note has no partial: received in memory); registers a new resident
   * `ActiveReceiveTransfer`, advances the record to `Requesting`, requests
   * the partial be opened (`openReceiveFileRequested()`), and sends
   * `FileTransferRequest{ requestedOffset = 0 }`. A folder without room or
   * that takes no file: failReceiveSave(), false. A later open failure
   * surfaces via `onReceiveFileOpenFailed()`.
   */
  bool activateReceiveTransfer( const FileTransferRecord& record, VNumber sender_id );

  /** @brief The folder whose room a download needs: the download folder, where the partial sits beside the file it becomes; the data folder for a voice note, received in memory and kept in the vault there. */
  [[nodiscard]] QString receiveFolderPath( const FileTransferRecord& record ) const;

  /** @brief True when folder_path's disk holds file_size and DiskSpace::c_minimumFreeBytes more (setFreeSpaceCheckForTest()). */
  [[nodiscard]] bool hasRoomToReceive( const QString& folder_path, FileSizeType file_size ) const;

  /**
   * @brief Ends record's download before a byte, since folder_path takes no file: Failed, no path, and fileTransferSaveFailed() naming the folder.
   *
   * **Deliberately nothing to the sender**: its offer stands, and once
   * another folder is chosen Try again asks it (retryFileTransfer()).
   * A voice note's folder is not the person's choice: no sentence, the
   * row's plain Failed.
   */
  void failReceiveSave( FileTransferRecord record, const QString& folder_path, const char* why );

  /**
   * @brief Starts receiving a 6.x voice note into the I/O worker's memory, from offset 0: never a file, never a checkpoint.
   *
   * **Deliberately no resume**: a note is small (under a megabyte at the
   * default rate, at most ChatMessageAttachment::c_maxVoiceMessageBytes),
   * and memory does not outlive a pause or a restart -- each asks from 0.
   * The last chunk's ack is held until the vault holds the note, so a crash
   * in between leaves the sender asking, never Completed over nothing.
   * @param record The Receive row.
   * @param sender_id Who serves it.
   */
  void activateReceiveInMemory( const FileTransferRecord& record, VNumber sender_id );

  /**
   * @brief Actually resumes a paused/restart-survived Receive-side transfer -- the activation body onFileTransferResumeLookupCompleted()'s own Receive branch runs immediately when a slot is free, or hands to enqueueFileTransferActivation() otherwise.
   *
   * Registers a new resident `ActiveReceiveTransfer`, advances the record
   * to `Requesting`, requests the existing partial file be reopened and
   * truncated down to `record.bytesCheckpoint` or its own size if smaller
   * (`openReceiveFileForResumeRequested()`); `FileTransferRequest` goes out
   * on the worker's report (onReceiveFileOpenedForResume()), from the
   * offset it opened at -- at once for a 5.x peer, whose engine keeps its
   * own partial. Same async-failure caveat
   * as `activateReceiveTransfer()` above -- a reopen/truncate failure
   * surfaces via `onReceiveFileOpenFailed()`, not synchronously here.
   */
  void activateResumedReceiveTransfer( const FileTransferRecord& record, VNumber peer_id );

  /**
   * @brief Kicks off async SHA-256 verification of a just-fully-received file, reporting back via a plain private slot, not a round trip ServiceHost needs to know about.
   *
   * Reuses `FileTransferPreparer::prepare()` with `should_cache = false`
   * purely for its already-established single-pass hashing behavior --
   * there is nothing to cache here, the partial is already in its
   * folder; only the returned `contentHash` is ever consulted.
   */
  void beginReceiveVerification( const QUuid& message_id );

  /**
   * @brief Completes beginReceiveVerification()'s own QtConcurrent round trip.
   *
   * A content-hash match renames the partial in place, dropping its
   * ".beepart", and marks the Receive-side record `Completed` there; a
   * mismatch marks it `Failed` and deletes the corrupt partial outright. Either way the resident
   * `ActiveReceiveTransfer` entry is removed.
   */
  void onFileTransferReceiveVerificationCompleted( const QUuid& message_id, const FileTransferPreparationResult& result );

  /**
   * @struct ActiveSendTransfer
   * @brief Resident, streaming-only state for a Send-side transfer currently exchanging bytes -- never persisted, rebuilt fresh by onFileTransferSendLookupCompleted() each time streaming (re)starts.
   *
   * Deliberately not `FileTransferRecord` itself: this is Core's own
   * transient streaming bookkeeping (an open file handle, a live window),
   * not the durable row -- keeping them distinct types makes it obvious at
   * a glance which of the two a given piece of code is touching.
   */
  struct ActiveSendTransfer
  {
    // No QFile* here -- the actual handle lives in m_fileTransferIOWorker,
    // opened by openSendFileRequested() and closed by
    // closeSendFileRequested(); see FileTransferIOWorker's own class
    // comment for why this state moved off Core's thread.
    QUuid peerUuid;
    VNumber peerId{ ID_INVALID };
    FileSizeType fileSize{ 0 };
    FileSizeType nextOffsetToSend{ 0 }; /**< Where the next chunk read begins; monotonically increasing. */
    FileSizeType lastAckedOffset{ 0 };  /**< The sliding window's own low-water mark -- see streamActiveSendTransfers(). */
    FileSizeType ackedAtStart{ 0 };     /**< lastAckedOffset when this request's part began: what a try gained is above it (noteTryOverLostLink()). */
    QByteArray contentHash;        /**< The content offered: what a vault send's bytes are held by. */
    QString localPath;             /**< Where the bytes are read from: the person's original; empty for a file BeeBEEP made, read from memory. */
    QString fileName;              /**< ChatMessageAttachment::fileName, duplicated here rather than looked up again, for the rows rebuilt from a live send. */
    std::optional<VaultKind> vaultKind; /**< FileTransferRecord::vaultKind: set for a file BeeBEEP made, streamed from its bytes in memory. */
    bool isLegacy{ false };        /**< Moved by the legacy file transfer engine on the old file port, not by Core's chunk pump: every read/ack path skips it, the engine's reports drive it. */
    QString sourcePath;            /**< The user's original (FileTransferRecord::sourcePath): what is served, checked against sourceModifiedMsecs and fileSize. */
    qint64 sourceModifiedMsecs{ 0 }; /**< FileTransferRecord::sourceModifiedMsecs: kept for the row onSendFileOpenFailed() rebuilds. */
  };

  /**
   * @brief Requests as many chunk reads for one Send-side transfer as its sliding window (and bytes_budget) currently allow -- the shared body behind streamActiveSendTransfers(), onFileChunkAckMessageReceived(), and activateSendTransfer().
   *
   * Also the one place enforcing network-only reachability (a
   * Bluetooth/relay-only peer makes no progress here, silently). Called
   * from all three sites so a freed sliding-window slot is refilled
   * immediately rather than waiting for the next tick; only *requests*
   * a chunk read via `readChunkRequested()`, never touches the file
   * itself (`FileTransferIOWorker` owns that).
   *
   * **Reentrancy note**: re-reads `m_activeSendTransfers.find(key)` fresh
   * at the top of each iteration rather than holding a reference across
   * the `emit` -- a same-thread (test) delivery can run the entire
   * read -> completion chain synchronously, nested inside that very
   * `emit`, and a failure there can erase this map entry.
   * @param bytes_budget Decremented as reads are requested; the ack/activation
   * call sites pass an effectively unbounded value since the window check
   * alone is what should bound a single transfer's own refill, while
   * streamActiveSendTransfers() passes its real per-tick budget, shared
   * (and decremented) across every transfer in that sweep.
   */
  void pumpSendTransfer( const PeerTransferKey& key, qint64 chunk_size, int window_size, qint64& bytes_budget );

  /**
   * @brief Ends a Send transfer whose every byte the peer holds: the voice vault for a voice note, Completed otherwise, the send-cache reference check, the I/O worker's file closed, the active entry removed.
   *
   * The tail of onFileChunkAckMessageReceived(), shared with the legacy
   * engine's completion report (onLegacyFileTransferCompleted()).
   * @param transfer A copy of the active entry, which this function removes.
   */
  void finishSentFile( const PeerTransferKey& key, const ActiveSendTransfer& transfer, VNumber peer_user_id );


  /**
   * @struct ActiveReceiveTransfer
   * @brief Resident, streaming-only state for a Receive-side transfer currently exchanging bytes -- the receiving counterpart to ActiveSendTransfer.
   */
  struct ActiveReceiveTransfer
  {
    // No QFile* here -- the actual handle lives in
    // m_fileTransferIOWorker, opened by
    // openReceiveFileRequested()/openReceiveFileForResumeRequested()
    // and closed by closeReceiveFileRequested(); see
    // FileTransferIOWorker's own class comment for why this state moved
    // off Core's thread.
    QUuid peerUuid;
    VNumber peerId{ ID_INVALID };
    FileSizeType fileSize{ 0 };
    FileSizeType bytesReceived{ 0 };     /**< End of the contiguous bytes written from offset 0 -- all the cumulative FileChunkAck may claim, see onChunkWriteCompleted(). */
    QMap<FileSizeType, FileSizeType> writtenBeyondGap; /**< Written ranges (offset -> end) starting past bytesReceived, folded into it once the gap before them fills. */
    FileSizeType lastChunkEnd{ -1 };     /**< End of the chunk flagged last, once written; -1 before. The file is complete when bytesReceived reaches it. */
    FileSizeType bytesAtStart{ 0 };      /**< bytesReceived when this link's part began: what a try gained is above it. */
    FileSizeType bytesCheckpointed{ 0 }; /**< Last value actually persisted -- see fileTransferCheckpointChanged()'s own doc comment on why this lags. */
    int chunksSinceLastCheckpoint{ 0 };
    QByteArray expectedContentHash;
    QString localPath;             /**< Needed again once the last chunk arrives, to hash-verify the assembled file -- see beginReceiveVerification(). */
    QString fileName;              /**< The attachment's own original file name (FileTransferRecord::fileName) -- carried along purely to name the file once onFileTransferReceiveVerificationCompleted() moves it to fileTransferDestinationFolderPath(). */
    bool firstChunkSeen{ false };  /**< Drives the one-time Requesting -> Transferring transition. */
    qint64 lastChunkAtMsecs{ -1 }; /**< On m_monotonicClock: the last chunk to arrive, or the tick that first saw it able to move; -1 before. */
    qint64 stallWaitMsecs{ 0 };    /**< The wait before the next ask (askStalledDownloadsAgain()), doubled by each; 0: OutboxConfig::fileTransferStallMsecs. */
    int stallAsks{ 0 };            /**< Asks in a row with no chunk in between, while it could move; at OutboxConfig::fileTransferStallAsksMax it asks no more until a link-up (restartStallAsksOf()). */
    bool dyingForTest{ false };    /**< Testing only: dieAfterReceiveCheckpointForTest() fired for it -- no later chunk is written or acked while the process ends. */
    bool fileClosed{ false };      /**< True once the last chunk's write has completed (or the transfer failed) and closeReceiveFileRequested() has been sent -- a retransmitted duplicate chunk arriving after that is a harmless no-op. */
    bool awaitingResumeOpen{ false }; /**< A resume asked the worker to reopen the partial file and has not heard where (onReceiveFileOpenedForResume()): no request goes out, bytesReceived is not yet checked against the disk, and only the first report is taken. */
    bool isVoiceMessage{ false };  /**< Mirrors FileTransferRecord::isVoiceMessage -- routes onFileTransferReceiveVerificationCompleted() through the beecache.db vault instead of the ordinary Downloads move. */
    bool isLegacy{ false };        /**< Written by the legacy file transfer engine, not by the I/O worker: no file is opened here, the engine's reports drive it. */
    bool inMemory{ false };        /**< A voice note from a 6.x received into the I/O worker's memory (activateReceiveInMemory()): no file, no checkpoint, its last ack held until the vault has it. */
  };

  /**
   * @struct PendingVoiceAck
   * @brief An in-memory voice note checked whole, whose last FileChunkAck waits for the vault's write (onVoiceMessageCachePersistCompleted()).
   */
  struct PendingVoiceAck
  {
    VNumber peerId{ ID_INVALID };
    FileSizeType fileSize{ 0 };
  };
  QHash<QUuid, PendingVoiceAck> m_voiceAcksAwaitingVault; /**< By message id. */

  /**
   * @brief Ends a Receive transfer whose bytes at transfer.localPath are known good: the voice vault for a voice note, else the move to fileTransferDestinationFolderPath() and the Completed row.
   *
   * The tail of onFileTransferReceiveVerificationCompleted() after the
   * hash check, shared with the legacy engine's completion report, which
   * has no hash to check.
   * @param transfer A copy of the entry, already removed from m_activeReceiveTransfers.
   */
  void finishReceivedFile( const QUuid& message_id, const ActiveReceiveTransfer& transfer );

  /**
   * Send-side transfers currently exchanging bytes, keyed by
   * PeerTransferKey (messageId, peerUuid) -- see ActiveSendTransfer's
   * and PeerTransferKey's own doc comments. Never messageId alone: a
   * group send has one independent session per recipient sharing the
   * same messageId, which messageId alone cannot tell apart.
   */
  QHash<PeerTransferKey, ActiveSendTransfer> m_activeSendTransfers;

  /** Receive-side transfers currently exchanging bytes, keyed by messageId -- see ActiveReceiveTransfer's own doc comment. */
  QHash<QUuid, ActiveReceiveTransfer> m_activeReceiveTransfers;

  /** The receive transfer dieAfterReceiveCheckpointForTest() armed a crash for; null when none (always, in a release build). */
  QUuid m_dieAfterReceiveCheckpointForTest;

  /**
   * @brief Owns every actual QFile a chunk stream reads from or writes to.
   *
   * Owned directly by Core (wired to it in Core's own constructor), only
   * relocated to its own thread by `ServiceHost` via `moveToThread()` --
   * a bare `Core` in a test never does that, so Qt's `AutoConnection`
   * keeps every request/completion pair direct and synchronous there,
   * which is what keeps the synchronous file-transfer tests of `Core`
   * working unmodified.
   */
  FileTransferIOWorker m_fileTransferIOWorker;

  /**
   * @brief Gates and, once cleared, starts processing an incoming ChatMessage's own file attachment.
   *
   * Called from onChatMessageSaved() once persistence of the announcing
   * ChatMessage itself is confirmed. The acceptsFileTransfers() check
   * happens synchronously here (already-resident local preference, no
   * reason to wait); passing it, the actual dedup check is asynchronous
   * (fileTransferDedupCheckRequested()/onFileTransferDedupCheckCompleted())
   * since it needs the database thread.
   * @param chat_message The already-persisted, already-acknowledged received message; hasAttachment() is true.
   */
  void processIncomingAttachment( const ChatMessage& chat_message );

  /**
   * @brief The end of onFileTransferDedupCheckCompleted(): the new record, Completed on the file already here or Offered.
   *
   * Takes the message out of m_pendingIncomingAttachmentChecks; nothing
   * when it is gone (deleted while its saved file was hashed again).
   * @param already_here True only once the saved file was hashed again and held the same bytes.
   */
  void settleIncomingAttachment( const QUuid& message_id, const FileTransferRecord& existing_completed_record, bool already_here );

  /**
   * @brief This installation's own data folder -- the directory the settings and beebeep.db live in.
   *
   * Factored out of sendFile()'s own original inline computation once
   * acceptFileTransfer() needed the identical resolution.
   * @return QFileInfo(mp_settings->fileName()).absolutePath(); QDir::tempPath() when mp_settings is null (a bare Core in a unit test -- see mp_settings's own doc comment for this established fallback shape).
   */
  [[nodiscard]] QString dataFolderPath() const;

  /**
   * @brief The user-visible folder a completed Receive-side file transfer is moved into.
   *
   * **Deliberately not** rooted under dataFolderPath() -- that's
   * BeeBEEP's own private bookkeeping, this is what a human opens
   * afterward. `Settings::fileTransferDestinationFolder` overrides the
   * platform default when set (also this method's own test seam). With
   * no override and no mp_settings (a bare Core in a unit test), falls
   * back under dataFolderPath() -- never a real, shared, machine-specific
   * folder from an unopted-in test.
   * @return An absolute folder path, not yet guaranteed to exist -- the caller creates it (QDir::mkpath()) before use.
   */
  [[nodiscard]] QString fileTransferDestinationFolderPath() const;

  /** @brief Tells LogText the data folder and the download folder, so a log line names a person's file by its folder's kind; at the settings' arrival and at each download folder change. */
  void registerLogFolders() const;

  std::function<bool( const QString&, qint64 )> m_freeSpaceCheck; /**< See setFreeSpaceCheckForTest(); unset, DiskSpace::hasEnoughFreeSpace(). */

  /** Peers currently reachable over a live network (TCP) connection -- see handleTransportUp()/handleTransportDown(). */
  QSet<VNumber> m_networkReachableUsers;

  /**
   * The remote host address of each peer's current direct network connection, native or legacy -- what effectiveRelationship() judges by.
   *
   * **Deliberately not User::networkAddress()**: that one outlives the
   * connection and is never set for a legacy peer, whose address is the
   * bridge's. Filled by onDirectNetworkConnection(), emptied by onPeerDisconnected().
   */
  QHash<VNumber, QHostAddress> m_directPeerHostAddresses;

  /** The rc's `[Network] PasswordHoldersAreContacts` (setPasswordHoldersAreContactsByPolicy()). */
  bool m_passwordHoldersAreContacts{ false };
  /** The administrator's `[Office] Locked` (setOfficeLockedByPolicy()). */
  bool m_officeLocked{ false };

  /** An incoming attachment's own ChatMessage, kept only for the lifetime of its async dedup round trip -- see processIncomingAttachment()/onFileTransferDedupCheckCompleted(). */
  QHash<QUuid, ChatMessage> m_pendingIncomingAttachmentChecks;

  /** Accepted file offers by chat, in the order they were made, until each goes to the duplicate check -- see drainQueuedFileOffers(). */
  QHash<VNumber, QList<QueuedFileOffer>> m_queuedFileOffersByChat;

  /** Hashed files waiting for the send-side duplicate check, by message id -- see onFileTransferSendDuplicateCheckCompleted(). */
  QHash<QUuid, PreparedFileOffer> m_preparedFileOffers;
  QList<SameFileQuestion> m_sameFileQuestions;           /**< One shown at a time, in the order asked. */
  QSet<PeerTransferKey> m_resumesAskedByPeer;            /**< A peer's Resume, looked up: only a row that peer held takes it. */
  QHash<SameFileActionKey, bool> m_sameFileAnswers;      /**< An action's answer, for its files still being hashed. */

  /**
   * @brief Receive-side FileTransferRecords currently awaiting an explicit acceptFileTransfer()/rejectFileTransfer() decision.
   *
   * A narrow, deliberately bounded exception to "no in-memory
   * FileTransferRecord repository": this holds only offers not yet
   * decided, not the whole table, and only so accept()/reject() can
   * re-upsert the complete row (localPath + state together) without a
   * second database round trip. In-memory only, reopen-losable by
   * design, the same shape as m_pendingDeliveryAcks/m_inbox -- an offer
   * still pending across an app restart is reloaded from the database by
   * loadPersistedPendingFileOffers().
   */
  QHash<QUuid, FileTransferRecord> m_pendingIncomingFileOffers;

  /**
   * @brief Paused (or restart-survived in-flight) transfers, keyed by PeerTransferKey (messageId, peerUuid) -- value is simply which direction, everything else (peerUuid) already lives in the key.
   *
   * Populated by pauseFileTransfer(), disconnect, a peer-initiated
   * Pause/Cancel, and loadPersistedActiveFileTransfers() at startup;
   * drained by resumeFileTransfer()/cancelFileTransfer(). Keyed by
   * PeerTransferKey, not messageId alone, for the same group-send
   * reason as m_activeSendTransfers.
   */
  QHash<PeerTransferKey, FileTransferRecord::Direction> m_pausedFileTransferKeys;

  /**
   * @brief The rows of m_pausedFileTransferKeys a lost link paused, not a person: what askLinkForTransfersPausedByItsLoss() reads.
   *
   * A key gone from there is dropped on the next read. **Every row of a
   * start counts**: the database does not say who paused one, and the
   * link a person's row asks for at worst is one its scan resumes anyway.
   */
  QSet<PeerTransferKey> m_transfersPausedByLostLink;

  /** The rows of m_transfersPausedByLostLink Bluetooth can carry that had no connection since: what hasTransferAwaitingBluetooth() reads, dropping one gone from there. */
  QSet<PeerTransferKey> m_transfersAwaitingBluetooth;

  /** Transfers, downloads and sends, whose last links were lost with nothing gained, and how many in a row (noteTryOverLostLink()); in memory only. */
  QHash<PeerTransferKey, int> m_fruitlessTries;

  /** Sends a request reached since their peer's last lost link: each one try of the receiver's, counted at the next loss (noteTryOverLostLink()). */
  QSet<PeerTransferKey> m_sendsAskedSinceLostLink;

  /** How many times each peer was left with no link, or changed its key (pauseFileTransfersOf()): what a request's note is checked against. */
  QHash<VNumber, quint64> m_linkLossesOf;

  /** Sends a request reached, with the count of m_linkLossesOf at its arrival: served only if it is still the count (serveFileTransferRequest()). */
  QHash<PeerTransferKey, quint64> m_requestsNotedAtLinkLoss;

  /** The rows of m_pausedFileTransferKeys setStalledDownloadAside() paused: resumed by restartStallAsksOf(); a key gone from there is dropped there. */
  QSet<PeerTransferKey> m_downloadsSetAsideByStall;

  /**
   * @brief The row reads a peer's final acks and stray chunks need, grouped into one database task per peer.
   */
  FileTransferLookupBatcher m_fileTransferLookups;

  /**
   * @brief Sends this run knows ended -- completed, or canceled by either side: a final ack for one costs no read, and a request or a row read for one reopens or completes nothing.
   *
   * A request can cross the final ack: its lookup read the row before
   * finishSentFile()'s Completed was written, and re-activated a finished
   * send the receiver no longer answered. A cancel joins for the same
   * reason: a final ack whose row was read before the cancel must not
   * complete it. Remembered when the ack is processed, before a voice
   * note's vault write (forgotten if that fails: Failed stays
   * requestable). **A cache, not the truth**: a key forgotten, or one
   * ended in an earlier run, costs one read and is decided by its row.
   * **Bounded** by FileTransfer/EndedSendsRemembered
   * (m_endedSendKeysOrder, oldest first, forgets the oldest).
   */
  QSet<PeerTransferKey> m_endedSendKeys;
  QList<PeerTransferKey> m_endedSendKeysOrder;
  /**
   * @brief The FileTransferRequests left unanswered per user while its key change waits for the person, served at confirmE2EKeyChange().
   *
   * **The side that knows asks again**: the requester sent once and waits,
   * and only a reconnect of its own would ask a second time. At most
   * c_maxRequestsHeldForKeyChange per user, the newest dropped beyond;
   * forgotten at a disconnect, after which the reconnect asks anyway.
   */
  QHash<VNumber, QList<Message>> m_requestsHeldForKeyChange;

  /** @brief What recoverSendBytes() resumes once the bytes are back: the row, who asked and from where. */
  struct SendBytesRecovery
  {
    FileTransferRecord record;
    VNumber requesterId{ ID_INVALID };
    FileSizeType requestedOffset{ 0 };
  };

  /** @brief The Send rows whose bytes recoverSendBytes() is finding again, one at a time per row. */
  QHash<PeerTransferKey, SendBytesRecovery> m_sendRecoveries;

  /**
   * @struct AttachmentForwardRequest
   * @brief One forward waiting for its message's lookup: a file's (no messageId), or a voice note's.
   */
  struct AttachmentForwardRequest
  {
    VNumber chatId{ ID_INVALID };
    QUuid messageId;
    QUuid groupUuid;
    VNumberSet recipients;
    VNumber forwardedFromSenderId{ ID_INVALID };
    QString forwardedFromSenderName;
    QUuid actionId;
    ChatMessageAttachment attachment; /**< The forwarded message's, once looked up. */
    VaultKind kind{ VaultKind::Voice }; /**< What the forwarded content is in the vault, once looked up. */
  };
  QHash<QUuid, QList<AttachmentForwardRequest>> m_attachmentForwardLookups; /**< By the forwarded message. */
  QHash<QByteArray, QList<AttachmentForwardRequest>> m_vaultForwardsByHash; /**< Waiting for the vault. */

  QSet<QUuid> m_vaultReadLookups; /**< requestVaultAttachment()'s messages waiting for their rows. */
  QHash<QByteArray, QHash<QUuid, VaultKind>> m_vaultReadsByHash; /**< requestVaultAttachment()'s messages waiting for the vault, with their kind, by content hash. */

  /**
   * The bytes of each file BeeBEEP made that an open send streams
   * (openSendBytesRequested()), by content hash: one copy for every
   * recipient, the worker's buffers sharing it. Dropped when the worker
   * says its last buffer over them closed (onSendBytesReleased()).
   */
  QHash<QByteArray, QByteArray> m_vaultBytes;

  /** Bytes just fetched from the vault (onVaultFetchCompleted()), for the rows it serves now; emptied as it returns. */
  QHash<QByteArray, QByteArray> m_fetchedVaultBytes;

  /** The content hashes asked of the vault and not answered yet: one fetch per hash, however many rows wait. */
  QSet<QByteArray> m_vaultFetchesInFlight;

  /**
   * @struct PendingCreatedFile
   * @brief A file BeeBEEP made, hashed, waiting for the vault to take it before it is offered (sendCreatedFile()).
   */
  struct PendingCreatedFile
  {
    VNumber chatId{ ID_INVALID };
    QUuid groupUuid;
    VNumberSet recipients;
    QString fileName;
    QString mimeType;
    FileTransferPreparationResult preparation;
    qint64 durationMs{ 0 };
    QByteArray waveform;
    bool reducedForBluetooth{ false };
    std::optional<ForwardedAttachmentOrigin> forwardedFrom;
    QUuid actionId;
    QString originalPath; /**< A reduced or converted picture's original (sendCreatedFile()). */
  };
  QHash<QUuid, PendingCreatedFile> m_pendingCreatedFiles; /**< By message id, until onCreatedFileVaultStoreCompleted(). */

  /** @brief Originals (source path and the hash offered, joined) whose content no longer matched this run: never hashed again. */
  QSet<QString> m_mismatchedSendSources;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief Clears the local profile's imported birth date when BirthDateRules refuses it (in the future by the trusted clock, before 1900), with a log line.
   *
   * **Dropped, never the whole import refused**: an old installation kept
   * whatever its settings said; the rest of the profile comes in all the
   * same. **The local user's only**: an imported peer's is peer data, shown
   * as it arrives, as its vCard is live through the bridge.
   * @return True if the date was dropped.
   */
  bool dropRefusedBirthDate( UserProfile& profile ) const;

  /**
   * @brief Makes the Send transfer of key resident and active for the legacy engine's reports.
   *
   * From the offer finishSendingFile() kept in m_legacySendOffers when
   * there is one; otherwise (after a restart) starts a database lookup,
   * answered by onFileTransferSendLookupCompleted() through
   * activateLegacySendTransfer(), and parks the report in
   * m_pendingLegacySendReports meanwhile.
   * @return True when the active entry exists now; false while the lookup runs.
   */
  bool legacySendTransferIsActive( const PeerTransferKey& key );

  /** @brief Creates the flagged active Send entry for record, announces Requesting, and applies any report parked while the row was looked up. */
  void activateLegacySendTransfer( const FileTransferRecord& record, VNumber requester_id );

  /** @brief A legacy engine report that arrived before its Send row was resident. */
  struct PendingLegacySendReport
  {
    FileTransferState state{ FileTransferState::None };
    FileSizeType bytesTransferred{ 0 };
    QString completedPath;
    bool completed{ false };
  };

  /**
   * @brief Whether user_id's queue must wait for a voice note's offer: the drain's one gate toward a 5.x.
   *
   * Looks at what waits for user_id: each voice note whose offer to this
   * peer was not made in this run is offered now as recorded (no
   * converter), or its WAV facts are asked (legacyVoiceFactsRequested(),
   * once per message however many 5.x wait for it) and the whole queue
   * stays, in order, until onLegacyVoiceFactsReady() or
   * c_legacyVoiceFactsTimeoutMs. **In the drain, never at the send**: the
   * message posted again at a start, a forward and a retry reach a 5.x
   * through here too, and none leaves before its offer.
   * @return True while user_id's queue waits.
   */
  [[nodiscard]] bool holdsForLegacyVoiceOffers( VNumber user_id );

  /** @brief Gives every 5.x waiting for message_id's facts its offer (as the WAV, or as recorded when wav_sha256 is empty) and drains their queues. */
  void releaseLegacyVoiceFacts( const QUuid& message_id, qint64 wav_size, const QByteArray& wav_sha256 );

  /** @brief Vaults a 5.x's note received in memory under its row's identity: the Opus it became when converted, else bytes as they came. */
  void vaultLegacyVoice( const QUuid& message_id, const QByteArray& bytes, bool converted, const QByteArray& waveform, qint64 duration_ms );

  /** @brief A 5.x's note whose conversion to Opus is asked and not yet answered (onLegacyVoiceReceivedInMemory()). */
  struct PendingLegacyVoiceConversion
  {
    QByteArray bytes;    ///< The note as the 5.x sent it: what is vaulted if the conversion never answers.
    quint64 serial{ 0 }; ///< Tells this wait's timeout from a later wait's for the same message.
  };

  /** @brief A voice note's WAV facts asked for one or more 5.x peers (holdsForLegacyVoiceOffers()). */
  struct PendingLegacyVoiceFacts
  {
    ChatMessageAttachment attachment;
    VNumberSet peerIds;  ///< The 5.x peers whose queue waits for it.
    quint64 serial{ 0 }; ///< Tells this wait's timeout from a later wait's for the same message.
  };

  bool m_legacyVoiceConversionAvailable = false;                                ///< See setLegacyVoiceConversionAvailable().
  int m_legacyVoiceFactsTimeoutMs = c_legacyVoiceFactsTimeoutMs;                ///< See setLegacyVoiceFactsTimeoutMsecs().
  int m_legacyVoiceConversionTimeoutMs = c_legacyVoiceConversionTimeoutMs;      ///< See setLegacyVoiceConversionTimeoutMsecs().
  QHash<QUuid, PendingLegacyVoiceFacts> m_pendingLegacyVoiceFacts;              ///< By message uuid: the WAV facts asked and not yet answered.
  QSet<PeerTransferKey> m_legacyVoiceOffersMade;                                ///< The voice offers to a 5.x made this run; the engine keeps one made in an earlier run.
  QHash<QUuid, ActiveReceiveTransfer> m_legacyVoicesReceivedInMemory;          ///< By message id: a 5.x's note whole in memory, being converted or vaulted, its last chunk not yet confirmed.
  QHash<QUuid, PendingLegacyVoiceConversion> m_pendingLegacyVoiceConversions;   ///< By message id: a 5.x's note whose conversion is asked, its bytes kept for the bound.
  QHash<QUuid, ChatMessageAttachment> m_legacyVoicesConverted;                  ///< By message id: the Opus a 5.x's note became, announced once the vault holds it.
  quint64 m_nextLegacyVoiceFactsSerial = 1;
  quint64 m_nextLegacyVoiceConversionSerial = 1;
  QHash<PeerTransferKey, FileTransferRecord> m_legacySendOffers;                 ///< The Send rows offered to a legacy peer this run, by key; what the engine's first report activates without a database round trip.
  QHash<PeerTransferKey, PendingLegacySendReport> m_pendingLegacySendReports;   ///< Reports waiting for a Send row lookup.
#endif

  /** FIFO order of PeerTransferKeys waiting for a concurrency slot -- see QueuedFileTransferActivation's own doc comment (declared above, next to hasFreeFileTransferSlot()). Popped from the front by promoteQueuedFileTransferIfSlotFree(). */
  QList<PeerTransferKey> m_queuedFileTransferOrder;

  /** Queued transfers, keyed by PeerTransferKey -- see QueuedFileTransferActivation's own doc comment. */
  QHash<PeerTransferKey, QueuedFileTransferActivation> m_queuedFileTransferActivations;

  /** Peers currently reachable over a live Bluetooth connection -- see handleTransportUp()/handleTransportDown(). */
  QSet<VNumber> m_bluetoothReachableUsers;

  /** Next-hop routing state for multi-hop relay, learned from incoming PeerListGossip -- see onGossipMessageReceived(). */
  RelayRoutingTable m_relayRoutingTable;

  /** Envelopes recently handed to a next hop, so a RelayRefusal can be matched -- see onRelayRefusalReceived(). */
  RelayEnvelopeTracker m_relayEnvelopeTracker{ 60, GossipConfig().relayTrackedEnvelopesMax };

  /** Each reachable peer's live links, TCP and Bluetooth, and its primary one -- see onPeerLinkUp()/onPeerLinkDown(). */
  PeerLinkTable m_peerLinks;

  /** Envelopes recently received, so a copy arriving over a second link is dropped -- see onRelayMessageReceived(). */
  RelayEnvelopeDeduplicator m_relayEnvelopeDeduplicator;

  /** (origin, envelope id) of the sealed envelopes opened here, kept 30 minutes and 4096 at most: a replay after the deduplicator forgot is still refused -- see deliverRelayEnvelopeHere(). */
  RelayEnvelopeDeduplicator m_openedRelayEnvelopes{ 30 * 60, 4096 };

  /** The replay counters of the sealed envelopes this node sends: made at the first one of this start (nextRelayReplayCounter()). */
  std::optional<RelayReplayCounter> m_relayReplayCounter;

  /** Per origin, which of its sealed envelopes opened here are taken (acceptRelayReplayCounter()). */
  QHash<QUuid, RelayReplayWindow> m_relayReplayWindows;

  /** The pinned key each window of m_relayReplayWindows was started for: under another one the window starts afresh. */
  QHash<QUuid, QByteArray> m_relayReplayWindowKeys;

  /** The origins whose highest accepted counter rose this turn: written at its end (flushRelayReplayHighest()). */
  QSet<QUuid> m_relayReplayHighestDue;

  /** Whether flushRelayReplayHighest() is already queued for this turn. */
  bool m_relayReplayFlushArmed{ false };

  /** E2E envelopes addressed here that came before their origin's key: held sealed until it is pinned -- see deliverRelayEnvelopeHere(). */
  RelayEnvelopeHold m_relayEnvelopeHold;

  /** The Relay drops each linked neighbour was warned about, one bit per RelayDrop: firstRelayDropFrom(). */
  QHash<VNumber, quint8> m_relayDropsWarned;

  /**
   * @struct AskedIdentityCard
   * @brief One identity card asked for: of whom, and when (the monotonic clock) -- see requestIdentityCardsFrom().
   */
  struct AskedIdentityCard
  {
    VNumber askedOf{ ID_INVALID };
    qint64 atMsecs{ 0 };
    bool forGroup{ false }; ///< Asked as a group's member: judged by the keys its admin signed, see onIdentityCardsReceived().
  };

  /** The identity cards asked and not yet arrived, by the uuid they name; dropped when they arrive or once identityCardRequestMsecs passed. */
  QHash<QUuid, AskedIdentityCard> m_identityCardsAsked;

  SmartMemberCardRequests m_memberCardRequests;    ///< Whom each missing member's card was asked of: askForMissingMemberCards().
  std::optional<qint64> m_memberCardsLookedForAt;  ///< When askForMissingMemberCards() last ran (the monotonic clock); none: at the next tick.

  /**
   * @struct OwedIdentityCard
   * @brief One ask this node could not answer yet: who asked, and when (the monotonic clock) -- see sendOwedIdentityCard().
   */
  struct OwedIdentityCard
  {
    VNumber askerId{ ID_INVALID };
    qint64 atMsecs{ 0 };
  };

  /** The cards asked of us before they were here, by the uuid they name: one entry per asker, dropped when the card is handed over or the ask is older than identityCardRequestMsecs. */
  QHash<QUuid, QList<OwedIdentityCard>> m_identityCardsOwed;

  /**
   * The cards answered to each asker, by the uuid they name, and when (the monotonic clock): asked again within
   * identityCardRequestMsecs, a card is not sent again. **An answer per request, never per repeat**: a peer that asks for
   * the same cards in a loop and never reads would grow our send queue by every card each time. Swept with
   * m_identityCardsOwed; an asker's entry goes with its gossip state.
   */
  QHash<VNumber, QHash<QUuid, qint64>> m_identityCardsAnswered;

  /** When each peer was last sent our avatar, and which one (its lastModified): the same one asked again within identityCardRequestMsecs is not sent again. */
  QHash<VNumber, QPair<QDateTime, qint64>> m_avatarAnsweredAt;

  /** When each peer was last asked for its identity through a relay (the monotonic clock) -- see requestIdentityThroughRelay(); removed by its answer. */
  QHash<VNumber, qint64> m_identityRequestedThroughRelay;
  QHash<VNumber, qint64> m_ownCardSentThroughRelay; ///< sendOwnCardThroughRelay(): when, by origin, on the monotonic clock.

  /** Per-origin envelope/byte budgets this node spends when forwarding -- see relayAdmissionRefusal(). Refilled every tick. */
  RelayRateLimiter m_relayRateLimiter{ GossipConfig().relayOriginEnvelopesPerTick, GossipConfig().relayOriginEnvelopeBurst, GossipConfig().relayOriginBytesPerTick,
                                       GossipConfig().relayOriginByteBurst, 1024 }; /**< Per (neighbour, origin): see relayAdmissionRefusal(). Its 1024 origins stay a constant. */
  /** Per neighbour, the link that handed the envelope over: what forged origins cannot escape (relayAdmissionRefusal()). */
  RelayRateLimiter m_relayNeighbourRateLimiter{ GossipConfig().relayNeighbourEnvelopesPerTick, GossipConfig().relayNeighbourEnvelopeBurst,
                                                GossipConfig().relayNeighbourBytesPerTick, GossipConfig().relayNeighbourByteBurst, 1024 };

  /** Ticks since each network-reachable peer last received a PeerListDigest -- see refreshGossipDigestsToPeers(). Reset by pushConnectTimeGossip() and by answering a PeerListRequest, dropped when the peer's network link goes away. */
  QHash<VNumber, int> m_ticksSinceGossipDigest;

  /** For each peer, the digest of the members' cards each group last carried to it -- noteGroupCardsSent(). Bounded by the peers we sent a group to times their groups; a peer's entry goes with the peer (removeInactiveUsers()). */
  QHash<VNumber, QHash<VNumber, QByteArray>> m_groupCardsSent;

  /** For each peer, when (on m_monotonicClock) each group's snapshot last answered its GroupRequest -- onGroupRequestReceived(). Bounded by the peers times their groups; a peer's entry goes with the peer (eraseUserRow()). */
  QHash<VNumber, QHash<VNumber, qint64>> m_groupAnsweredAtMsecs;

  /** For each peer, when (on m_monotonicClock) we last checked its digest of each group -- onGroupDigestReceived(), before our digest is computed. Only a group we hold or are joining reaches it (couldTakeGroupSnapshot() comes first), so it is bounded by the peers times our groups; a peer's entry goes with the peer (eraseUserRow()). */
  QHash<VNumber, QHash<QUuid, qint64>> m_groupAskedAtMsecs;

  /** For each peer, the groups it is no longer a member of whose snapshot it was sent unasked this run -- onGroupDigestReceived(). Bounded as m_groupAnsweredAtMsecs. */
  QHash<VNumber, QSet<VNumber>> m_groupRemovalsTold;

  /** Connected peers whose join event waits for the end of their identity exchange -- see pushConnectTimeGossip(), releaseJoinEventAwaitingIdentity(). Dropped with the peer's network link. */
  QSet<VNumber> m_joinEventsAwaitingIdentity;

  /** As a receiver: each far subject's own list and our verdict on it (FarSightTable), bounded by GossipConfig::hintsMax. The third source of declaredInSight(), after a link and an Announce. */
  FarSightTable m_farSight;

  /**
   * @struct RememberedPeerList
   * @brief The uuid set of the last authoritative peer list one sender gave us, and that set's own digest.
   *
   * **The set and the digest side by side, not one derived from the
   * other**: the set says whether an incoming announcement or withdrawal
   * really changes membership (XOR is its own inverse, so folding an
   * already-known uuid in would fold it back out), and the digest makes
   * the comparison against an incoming PeerListDigest a 20-byte equality
   * instead of a rebuild.
   *
   * **Only for a sender that has actually sent us a full list**, which on
   * a flat LAN -- where every node's view already agrees -- is nobody.
   */
  struct RememberedPeerList
  {
    QSet<QUuid> uuids;
    PeerListDigestPayload digest;
    qint64 receivedAtMsecs{ 0 }; /**< On m_monotonicClock -- see mayAskForPeerList(). */
  };

  /** What each sender's own peer list last looked like -- see RememberedPeerList and applyAuthoritativePeerList(). */
  QHash<VNumber, RememberedPeerList> m_rememberedPeerLists;

  /** Digests that disagreed and are waiting for a quiet peer list -- see checkPendingPeerListDigests(). */
  QHash<VNumber, PendingPeerListDigest> m_pendingPeerListDigests;

  /**
   * The value m_reachablePeerSetVersion had when each peer was last sent a
   * digest. A peer whose stamp is behind the current version holds a
   * picture of a world that has moved since, and is sent a fresh digest as
   * soon as ours is quiet again -- see refreshGossipDigestsToPeers().
   */
  QHash<VNumber, quint64> m_peerListDigestSetVersions;

  /** When this node last asked each peer for its list, on m_monotonicClock -- GossipConfig::minMsecsBetweenRequests. */
  QHash<VNumber, qint64> m_peerListRequestSentAtMsecs;

  /** When this node last answered each peer with a full list, on m_monotonicClock -- GossipConfig::minMsecsBetweenListAnswers. */
  QHash<VNumber, qint64> m_peerListAnswerSentAtMsecs;

  /**
   * @struct OutstandingPeerListRequest
   * @brief When one of our PeerListRequests left: the clock for its expiry, the tick for "sent in an earlier one".
   *
   * **A tick serial, not a comparison of milliseconds**: two ticks can fall
   * within the same millisecond (a test, a loaded machine catching up), and
   * a request of the tick running now must never hold that same tick.
   */
  struct OutstandingPeerListRequest
  {
    qint64 sentAtMsecs{ 0 };
    quint64 tickSerial{ 0 };
  };

  /**
   * Our PeerListRequests whose list has not arrived yet -- see
   * checkPendingPeerListDigests(). **Bounded**: one per linked peer at
   * most, removed with the list, with the peer, or once older than
   * GossipConfig::maxMismatchWaitMsecs (hasOutstandingPeerListRequest()).
   */
  QHash<VNumber, OutstandingPeerListRequest> m_outstandingPeerListRequests;
  /**
   * The peers whose last PeerListRequest expired unanswered: their
   * requests no longer hold the others' judgement
   * (hasOutstandingPeerListRequest()) until a full list of theirs arrives.
   * **Bounded**: a linked peer at most once, removed with the list or the
   * peer.
   */
  QSet<VNumber> m_peerListRequestsUnanswered;

  /** onTickEvent()'s count, for OutstandingPeerListRequest::tickSerial. */
  quint64 m_gossipTickSerial{ 0 };

  /** "Heard, not reached" -- see askAboutHeardUnreached(). */
  SmartHeardUnreached m_heardUnreached;
  QSet<QUuid> m_unreachableWarned; /**< Peers heard and not reached already said in the log this run (onDialFailedOnTheWire()). */
  QSet<QHostAddress> m_unreachableHostsWarned; /**< The same for the hosts of Announces no link bound, c_unboundAnnouncesMax at most: anybody can announce. */
  /**
   * The one monotonic clock behind every gossip deadline: the quiet signal
   * and the two rate limits. **Monotonic and not the wall clock**: a
   * machine waking from sleep, or an NTP step, must not make a peer look
   * as though it had been quiet for an hour -- or for minus an hour.
   * Started in Core's own constructor, never restarted, so every stamp
   * taken from it stays comparable.
   */
  QElapsedTimer m_monotonicClock;

  /** When m_networkReachableUsers last gained or lost a peer, on m_monotonicClock -- see msecsSinceReachablePeerSetChanged(). */
  qint64 m_reachablePeerSetChangedAtMsecs = 0;

  /** When our own reachable set was last found quiet, on m_monotonicClock -- the bound that keeps constant churn from silencing refreshGossipDigestsToPeers() for ever. */
  qint64 m_reachablePeerSetLastQuietAtMsecs = 0;

  /**
   * When a single-entry gossip event last arrived from anybody, on
   * m_monotonicClock. **Part of "are the views quiet", beside our own
   * set**: a join on a LAN of any size takes seconds to reach everybody,
   * and a stream of "W joined" from the others is exactly the sign that
   * what our peers believe is still moving -- judging a digest against our
   * own view in the middle of that is what makes a spurious list travel.
   * Deliberately one stamp and not one per sender: the question is whether
   * the LAN has settled, not whether one peer has. The public
   * isReachablePeerSetQuiet() stays about our own list alone, which is the
   * question the user list's "Searching" line asks.
   */
  qint64 m_gossipEventReceivedAtMsecs = 0;

  /**
   * How many times m_networkReachableUsers has gained or lost a peer.
   * **A counter and not the millisecond stamp beside it**: a startup burst
   * connects several peers inside one millisecond, so two genuinely
   * different states of our own world would carry the same stamp and a
   * peer would be left holding a digest of the wrong one.
   */
  quint64 m_reachablePeerSetVersion = 0;

  /**
   * How many bootstrap list requests have gone out since
   * m_networkReachableUsers was last empty -- see
   * sendBootstrapPeerListRequestTo(). Reset when it empties again
   * (go_online after go_offline, a network coming back), so a node that
   * has to start over from nothing bootstraps again.
   */
  int m_bootstrapPeerListRequestsSent = 0;

  /**
   * The users every link of which has stopped answering.
   * **Runtime only, never persisted and never a User field**: the peer is
   * still Online -- this says "it owes us an answer and has not given
   * one", which stops being true the moment it speaks.
   */
  QSet<VNumber> m_notRespondingUsers;

  /** Our own interfaces in "connection problems" -- see onLocalConnectionProblemsChanged(). */
  QSet<QString> m_connectionProblemInterfaces;

  /** The tunable numbers behind the peer-list digest -- see gossipConfig(). */
  GossipConfig m_gossipConfig;

  /** The tunable numbers behind the keepalive and the probe on send -- see keepaliveConfig(). */
  KeepaliveConfig m_keepaliveConfig;

  /** "Please check X": whom to tell, and what to do when told -- see onPeerSuspected() / onPeerCheckReceived(). */
  SmartPeerCheck m_peerCheck;

  /** What this run did about a type one side did not know, and the one nudge -- see onUnsupportedMessageTypeReceived() / onUnknownTypeNoticeReceived(). */
  UnknownTypeLedger m_unknownTypeLedger;
  PeerWarnOnce m_malformedWarned; ///< warnMalformed()'s memory: one warning per (peer, type) in a run.

  /** The plugin host, built in the constructor -- see pluginHost(). A pointer so that Core.h needs only a forward declaration. */
  std::unique_ptr<PluginHost> mp_pluginHost;

  /** What warnGroupPairsApartIn() last found in a group: its members, and the pairs of them apart. */
  struct GroupSightJudgement
  {
    VNumberSet members;
    QSet<std::pair<VNumber, VNumber>> pairsApart;
  };

  /** Per admin group, its last judgement (warnGroupPairsApart()): only the groups we manage. */
  QHash<VNumber, GroupSightJudgement> m_groupPairsApart;

  /** Per chat, the system lines written this run (addSystemLine()) -- runtime only, never saved: a handful per run at most (the nudge once, a "not delivered" once per peer and type). */
  QHash<VNumber, QList<ChatMessage>> m_systemLines;

  /**
   * @brief Writes a system line into chat_id: kept in m_systemLines and announced through chatSystemLineAdded().
   * @param chat_id ID_DEFAULT_CHAT, or a peer's user id for its private chat.
   * @param text The line, already translated.
   */
  void addSystemLine( VNumber chat_id, const QString& text );

  /** @brief OfficeSwitches' facts as stored now, with the rc's rules. */
  [[nodiscard]] OfficeSwitches::Facts officeFacts() const;

  /** @brief Applies a change of what Office puts in use: the circles judged again, the network restarted for the password. */
  void applyOfficeChange( bool circles_applied_before, bool password_applied_before );

  /** @brief groupSightBlockerOf(), the pending invitations counted only with with_invitees: an acceptance is judged against the members alone. */
  [[nodiscard]] std::optional<VNumber> groupSightBlocker( VNumber group_id, VNumber user_id, bool with_invitees ) const;

  /** @brief One person as GroupSightRule reads it: ourselves with all our circles, anyone else with the circles of ours its row last shared. */
  [[nodiscard]] GroupSightRule::Person groupSightPersonOf( VNumber user_id ) const;

  /**
   * @brief Warns the admin, in each group of ours that holds only_user_id (every group of ours when ID_INVALID), of a pair newly apart.
   *
   * **A line in our own copy, never sent**: it is our circles' verdict on
   * two people, and nobody else's to read. One line per pair at the change
   * that parts it, again only after it came together again. A group not
   * judged yet is noted silently, so a start or a group just joined warns of
   * nothing it did not see change. **Nothing either about somebody who has
   * just joined**: another administrator judges by its own circles and may
   * add a person who never shared one of ours with a member, and "no longer"
   * would be false; what the members do not share is said under Members.
   */
  void warnGroupPairsApart( VNumber only_user_id );

  /** @brief warnGroupPairsApart() for one group, if we are its admin. */
  void warnGroupPairsApartIn( VNumber group_id );

  /** Single-shot, armed for the earliest pending check of m_peerCheck: its own timer, not the 1 s tick, whose phase would bunch the jittered probes. */
  QTimer m_peerCheckTimer;

  /** See chatDraft(). One entry per chat with a non-blank draft; seeded by loadSavedChatDrafts(). */
  QHash<VNumber, ChatDraft> m_chatDrafts;

  /** The drafts changed since their row was last asked for -- written by flushChatDrafts() when m_chatDraftSaveTimer fires. */
  QSet<VNumber> m_unsavedChatDraftIds;

  /** Single-shot, restarted on every draft change: its own timer, not the 1 s tick, so the row follows the last keystroke by a full second and never by a fraction of one. */
  QTimer m_chatDraftSaveTimer;

  /** @brief Drops chat_id's draft from memory and asks for its row to go; emits chatDraftChanged() when there was one. */
  void dropChatDraft( VNumber chat_id );

  /**
   * @brief Puts from_chat_id's messages and its state into to_chat_id: linkContact()'s and associateChat()'s private chat.
   *
   * What Core keeps per chat follows as the database's rows do (the last
   * message and reaction, the newer of the two; the unread counts, added;
   * a draft and a pin, where the new chat has none; muted and archived by
   * hand, either one), and from_chat_id is left as a chat never written in:
   * what was owed to the old identity is forgotten as clearChat() forgets
   * it, its waiting copies failed. Then chatMergeRequested() for the rows,
   * chatMerged() for the models.
   */
  void mergeChatInto( VNumber from_chat_id, VNumber to_chat_id );
  /** @brief mergeChatInto()'s part for how long the messages are kept: the longer of the two rules, with no sweep. */
  void mergeChatKeepMessagesRules( VNumber from_chat_id, VNumber to_chat_id );

  /** @brief Suggests a Contact new_id may be (linkSuggestionFor()), once its card is proven; nothing when none fits. */
  void considerLinkSuggestion( VNumber new_id );
  /** @brief Drops every suggestion user_id is part of, as the new identity or as the Contact named. */
  void dropLinkSuggestionsWith( VNumber user_id );

  /** The tunable numbers behind the tick-driven outbox -- see outboxConfig(). */
  OutboxConfig m_outboxConfig;

  /** The tunable numbers of the dial discipline -- see dialConfig(). */
  DialConfig m_dialConfig;

  /** The tunable numbers of the lease -- see announceConfig(). */
  AnnounceConfig m_announceConfig;
  /** What each key linked under a user last declared (SightDeclaration): fresh, so weighed against an Announce by which came later, read again when our circles change. **Per key**: only personKeyOf()'s is the person's. Dropped with the key's last link, so bounded by the links (PendingSightTable::c_maxOtherKeys a user, and the pin). */
  QHash<VNumber, QHash<QByteArray, LiveLinkWord>> m_liveLinkWords;
  /** The last AnnounceBinding of each key linked that is not the person's (yet): never bound, taken if that key becomes theirs (takeKeyAsPerson()). Dropped with the key's last link, bounded as m_liveLinkWords. */
  QHash<VNumber, QHash<QByteArray, AnnounceBindingPayload>> m_bindingsOfOtherKeys;
  /** What each peer's last link declared, kept once the link is gone (keepLinkWord()): its latest word until a newer one. Dropped with its key and its row, so bounded by the rows. */
  QHash<VNumber, KeptLinkWord> m_keptLinkWords;
  /** Linked peers that closed a link on our declaration (onPeerRefusedOutOfSight()): remembered at their last link down. Emptied as each becomes unreachable. */
  QSet<VNumber> m_refusedByPeerOutOfSight;
  /** Numbers each declaration of circles as it arrives, an Announce or a link's preferences: which came later, where two may share a millisecond. */
  qint64 m_sightDeclarationsArrived{ 0 };
  /** Users met on a direct link for the first time whose UserPreferences have not arrived yet -- knowsPreferencesOf(); removed as they arrive or with the row, so bounded by the rows. */
  QSet<VNumber> m_firstPreferencesAwaited;
  /** The suggestions shown, new identity -> the Contact it may be (linkSuggestionFor()). */
  QHash<VNumber, VNumber> m_linkSuggestions;
  /** Every pair suggested this run, new identity and Contact: once per pair. */
  QSet<QUuid> m_sharedLegacyAccounts; ///< See onLegacySharedAccountsKnown().
  VNumberSet m_partedFromLegacy;        ///< Who partFromLegacyInstallation() was done for in this run: never twice, what is written since is the native person's.
  QHash<QUuid, QUuid> m_upgradedInstallations; ///< See onLegacyUpgradedInstallationMet(): native uuid to the 5.x row's.
  QSet<QPair<VNumber, VNumber>> m_linkSuggestedPairs;
  /**
   * The last UserPreferences each peer sent, as its bytes: what a PreferencesExchange compares (preferencesDigestOf())
   * and applies again when they did not change. **In memory only**: its app version and system are not persisted
   * with the row either, so after a restart we hold none and the peer sends them whole.
   */
  QHash<VNumber, QByteArray> m_peerPreferencesBytes;
  /**
   * Peers whose PreferencesExchange on their current link declared preferences other than the copy we keep: their
   * whole UserPreferences are on their way, until the deadline it maps to (m_monotonicClock, KeepaliveConfig::circlesHoldWaitMsecs after the
   * exchange). Their gossip meanwhile records them as relay candidates whatever relay mode their row still has -- see
   * onGossipMessageReceived(). **A deadline, not only a mark**: preferences that never come (malformed, lost) stop
   * counting at it, with no timer. Cleared at each link-up (offerPreferences()), on arrival, when the last link goes
   * and with the row, so bounded by the rows.
   */
  QHash<VNumber, qint64> m_peerPreferencesOnTheirWay;
  /** How often a peer's preferences are applied (KeepaliveConfig::preferencesPaceCount, preferencesPaceWindowMsecs). */
  SmartNewestPace m_preferencesPace;
  /** True while applyDuePreferences() applies one the pace held: it is not paced again. */
  bool m_applyingPacedPreferences{ false };
  /** How often a peer's presence status is applied (KeepaliveConfig::presencePaceCount, presencePaceWindowMsecs). */
  SmartNewestPace m_presencePace;
  /** The person's own presence set by hand: Available or Busy -- see setOwnPresence(). */
  PresenceStatus m_ownPresenceByHand{ PresenceStatus::Available };
  /** Busy's end, UTC; invalid for "until changed" or while Available. */
  QDateTime m_ownBusyEndsAtUtc;
  /** True while one of our calls is on -- see onPluginSessionsChanged(). */
  bool m_inCall{ false };
  /** True while this computer is left alone -- see setOwnIdle(). */
  bool m_ownIdle{ false };
  /** awayAfterMinutes() as last read or set: what ownPresenceStatus(), noexcept, reads; the value itself with no settings. */
  int m_awayAfterMinutesCached{ 10 };
  /** The minutes while the person has not chosen: the rc's, else 10 -- see setAwayAfterMinutesDefault(). */
  int m_awayAfterMinutesDefault{ 10 };
  /** The status last told, to see a change; and when it was set, UTC msecs by our clock, the payload's setAtMsecs. */
  PresenceStatus m_ownPresenceTold{ PresenceStatus::Available };
  qint64 m_ownPresenceSetAtMsecs{ 0 };
  /** The linked peers told something other than Available: they hear Available when it comes back. Forgotten with the last link. */
  QSet<VNumber> m_toldPresenceOtherwise;
  /** The linked peers whose copy of our preferences names our device (localPreferencesBytes()). Forgotten with the last link. */
  QSet<VNumber> m_toldDeviceName;
  /** When each peer's "last seen" was last written (Core's monotonic clock), for noteHeardFrom()'s pace. Forgotten at the drop, which writes it. */
  QHash<VNumber, qint64> m_lastSeenSavedAtMsecs;
  /**
   * A peer's newest status not yet shown, with when it was kept (Core's monotonic clock): one per peer. Kept for an
   * unconfirmed key, it lives with the link; kept for a sender not Online yet, only the identity's own wait
   * (NetworkDefaults::c_identityWaitMsecs) -- a link that never came up says nothing at the next one.
   */
  QHash<VNumber, std::pair<QByteArray, qint64>> m_presenceWaiting;
  /** See setHoldsPeersUntilJudged(). */
  bool m_holdsPeersUntilJudged{ false };
  /** The peers held until their circles are judged -- see setHoldsPeersUntilJudged(); one entry per linked peer at most. */
  PendingSightTable m_pendingSight;
  /** Admitted peers whose links closeLinksForSight() is closing: asked once, emptied as each goes offline, so bounded by the linked users. */
  QSet<SightPeer> m_linksClosingForSight;
  /** The lease's claims -- see leases(); expired on onTickEvent(). */
  ReachabilityLeaseTable m_leases;
  /** The UI's facts and the decision they make with the switch -- see isBluetoothAlwaysOn(). */
  bool m_bluetoothPermissionGranted{ false };
  bool m_bluetoothServicesStarted{ false }; /**< See setBluetoothServicesStarted(). */
  bool m_bluetoothAdapterPowered{ false }; /**< See setBluetoothAdapterPowered(): false until the watch reads a powered adapter. */
  bool m_applicationForeground{ true };
  bool m_bluetoothAlwaysOn{ false };
  bool m_bluetoothSearchUnderWay{ false }; /**< From startBluetoothSearch() to stopBluetoothSearch(), or to the problem that ended it. */
  int m_toldDefaultChatTextBytes{ 0 };     /**< What maxDefaultChatTextBytesChanged() last told; 0 before the first. */
  bool m_systemSuspended{ false }; /**< See isSystemSuspended(). */
  /** What this device serves on the air -- see ownBluetoothBeaconId(); renewed every bluetoothBeaconRotateSecs. */
  QByteArray m_ownBluetoothBeaconId;
  QByteArray m_ownBluetoothPresence;
  qint64 m_ownBluetoothPresenceAtMsecs{ 0 };
  /** Whom the mesh's flood of the presence is for, until the next rotation: the beacon's slots without those only met. */
  QList<BluetoothRecognition::Contact> m_ownMeshPresenceRecipients;
  /** Everybody with a slot in m_ownBluetoothPresence, those only met included. */
  QSet<QUuid> m_ownBluetoothPresenceSlots;
  /** Met over Bluetooth since the last rotation, with no slot: noteMetOverBluetooth(). */
  QSet<QUuid> m_metWithoutSlot;
  /** When m_metWithoutSlot's rotation is due, on m_monotonicClock. */
  qint64 m_metRotationAtMsecs{ 0 };
  /**
   * The key a person's public beep is signed with: random, made fresh at
   * each rotation of the beacon id (or at the first beep before one), never
   * the identity's and never persisted. A listener links the beeps of one
   * rotation, and nothing across rotations.
   */
  std::unique_ptr<SigningIdentity> mp_bluetoothSessionKey;
  /** The strangers' session keys hidePublicSender() hides, until this process ends. */
  QSet<QByteArray> m_hiddenPublicSenders;
#if !defined( QT_NO_DEBUG )
  /** A Debug build's venue for sendDebugPublicAnnouncement(), made at its first send. */
  std::unique_ptr<SigningIdentity> mp_debugVenueKey;
#endif
  /** When floodOwnMeshPresence() last flooded, on m_monotonicClock. */
  qint64 m_ownMeshPresenceAtMsecs{ 0 };
  /** Counts the rotations: the window SmartPresenceSlots moves over who does not fit. */
  quint64 m_ownBluetoothPresenceRotation{ 0 };
  /** What every Announce of a bound id declared of its circles (tokens), in sight or not; expired with the claims. */
  CirclesHeard m_circlesHeard;
  /** The peers a link found out of sight with no network password, to be dialed when our circles bring them into sight. */
  OutOfSightRedials m_outOfSightRedials;
  /** Whose each Announce id is, as linked peers proved it, and the stamps they told: onAnnounceBindingReceived(). */
  AnnounceBindingTable m_announceBindings;
  /** Our own ids per scope, from the network thread (onOwnAnnounceIdsChanged()), and when they came: the next ones' delays count from then. */
  QList<OwnAnnounceScope> m_ownAnnounceScopes;
  qint64 m_ownAnnounceScopesAtMsecs{ 0 };
  /**
   * @struct UnboundAnnounce
   * @brief An Announce of an id no link bound yet, kept until its claim would end.
   */
  struct UnboundAnnounce
  {
    HeardAnnounce heard;
    qint64 expiresAtMsecs{ 0 };
  };
  /** The most Announces of unbound ids kept at once: past it a new one is only dialed, as before any link. */
  static constexpr int c_unboundAnnouncesMax = 1024;
  /** Announces heard before a link said whose: onAnnounceBindingReceived() takes them; expired with the claims. */
  QHash<QByteArray, UnboundAnnounce> m_unboundAnnounces;
  /** User rows with a live Broadcast claim, as last signalled by heardInBroadcastChanged() -- one per user row at most, removed with the claim or the row. */
  QSet<VNumber> m_heardInBroadcast;
  /** Linked users that announced a newer profile / avatar during this tick, and during the previous one (due now) -- askAnnouncedChanges(); two generations, each emptied every tick, so bounded by the rows. */
  QHash<VNumber, quint8> m_announcedChangesNoted;
  QHash<VNumber, quint8> m_announcedChangesDue;
  /** Linked users whose profile / avatar the connect-time requests asked for, until the link's first binding or the answer: what they asked is not noted again. Emptied at the disconnection, so bounded by the rows. */
  QSet<VNumber> m_profileAskedAtConnect;
  QSet<VNumber> m_avatarAskedAtConnect;
  /** Known linked users whose connect-time requests wait for the link's AnnounceBinding, each with the monotonic time they go anyway (postIdentityRequestsWhenBound()). Emptied at the binding, the bound or the disconnection, so bounded by the rows. */
  QHash<VNumber, qint64> m_identityRequestsAwaitingBinding;

  /** The tunable numbers of the chat with all contacts -- see defaultChatConfig(). */
  DefaultChatConfig m_defaultChatConfig;
  GroupsConfig m_groupsConfig;
  /** The groups whose far-future aspect stamps were logged in this run (GroupManager::setStampCeiling()): said once each. */
  QSet<QUuid> m_farFutureStampGroups;
  /** When askAgainForGroupsStampedPastTheCeiling() asks, on m_monotonicClock; nothing when no request waits for it. */
  std::optional<qint64> m_farStampGroupsAskAgainAt;
  MessageChangeConfig m_messageChangeConfig;
  /** The connection test, both halves -- see startConnectionTest() and ConnectionTestRunner. */
  ConnectionTestRunner m_connectionTestRunner;
  FileTransferPolicy m_fileTransferPolicy; /**< See setFileTransferPolicy(). */
  QStringList m_lockedParameters; /**< Set by the administrator's rc: refused by setNamedParameter(). */
  /** The message database's numbers -- see databaseConfig(). */
  DatabaseConfig m_databaseConfig;
  /** The console's numbers -- see consoleConfig(). */
  ConsoleConfig m_consoleConfig;
  /** The compact links' numbers -- see meshConfig(). */
  MeshConfig m_meshConfig;
  /** A phone's periodic wake's numbers -- see wakeConfig(). */
  WakeConfig m_wakeConfig;
  /** The health checks' numbers -- see diagnosticsConfig(). */
  DiagnosticsConfig m_diagnosticsConfig;
  /**
   * The saved addresses, as loadSavedKnownAddresses() was given them and
   * persistKnownAddress() added to since: what a background wake announces
   * to and dials. Stale rows the database dropped meanwhile only cost a
   * failed dial.
   */
  QList<KnownAddress> m_savedKnownAddresses;
  bool m_backgroundWakeOpen{ false };       /**< onBackgroundWake() ran and backgroundWakeSettled() has not followed yet. */
  bool m_backgroundWakeRoundOpen{ false };  /**< The open wake's saved-address round still waits to dial. */
  bool m_backgroundWakeDialsAsked{ false }; /**< The open wake asked NetworkManager when its dials settle: only then does dialsSettled() settle it. */
  QElapsedTimer m_backgroundWakeClock;      /**< Since the open wake began, for backgroundWakeSettled(); the CPU is awake throughout. */

  /** The earliest expiry of an invitation we sent that is still pending; invalid when none is -- expireGroupInvitations() scans nothing before it. */
  QDateTime m_nextInvitationExpiry;

  /** The invitations we accepted whose group has not arrived yet, by group uuid -- one per group, bounded by the invitations the user accepted, each dropped on adoption, "no longer valid" or expiry. */
  QHash<QUuid, GroupAcceptance> m_groupAcceptances;
  /** The earliest expiry among m_groupAcceptances; invalid when none expires -- expireGroupAcceptances() scans nothing before it. */
  QDateTime m_nextAcceptanceExpiry;

  /** Whether the room of whoever is online now may be sent to, on the recent peak of the people online in it; reads m_monotonicClock. */
  SmartDefaultChatCap m_defaultChatCap;
  /** How fast each sender may write to the room -- ours under ID_LOCAL_USER, each peer's on arrival; reads m_monotonicClock. */
  SmartDefaultChatPace m_defaultChatPace;
  /** The numbers of m_strangerChatPace -- see strangerChatConfig(). */
  StrangerChatConfig m_strangerChatConfig;
  /** How fast a non-contact may write in its private chat with us, two buckets per sender; reads m_monotonicClock. */
  SmartStrangerChatPace m_strangerChatPace;
  /** How many identified links and new identities this node takes -- see networkLimitsConfig(). */
  NetworkLimitsConfig m_networkLimitsConfig;
  /** How many identities this node has no row for one host may bring, a bucket per host; reads m_monotonicClock. */
  SmartNewIdentityPace m_newIdentityPace;
  /** New identities refused by m_newIdentityPace since start: the first and every hundredth are warned about. */
  quint64 m_newIdentityRefusals{ 0 };

  /**
   * When each still-tracked message of the room was sent, on
   * m_monotonicClock -- what failLateDefaultChatCopies() judges against
   * DefaultChatConfig::copyDeadlineMsecs. Never filled at start: the
   * room queues nothing across a restart. Bounded by
   * m_pendingDeliveryAcks: an entry whose message left it is swept on
   * the next pass.
   */
  QHash<QUuid, qint64> m_defaultChatCopySentAt;

  /** defaultChatReachableUsers(): who the room reached as last announced by defaultChatReachChanged() -- refreshDefaultChatCap() compares against it. */
  VNumberSet m_defaultChatReachableUsers;

  /** reportedRelayHopFor() as last announced by userRelayHopChanged(), only the users that had a hop -- refreshReportedRelayHops() compares against it. */
  QHash<VNumber, VNumber> m_reportedRelayHops;

  /** See lastDefaultChatRefusal() and lastDefaultChatRefusalReason(). */
  DefaultChatRefusal m_lastDefaultChatRefusal = DefaultChatRefusal::None;
  QString m_lastDefaultChatRefusalReason;

  /** The ids a caller gave requestChatHistory()/requestChatHistoryUntil() whose chatHistoryLoaded() has not come: a second request under one of them is refused. */
  QSet<QUuid> m_historyRequestsInFlight;
  /** The id a caller gave the one search running (requestChatSearch()), until its chatSearchFinished(), its cancel or the next search; null for none. */
  QUuid m_chatSearchInFlight;

  /**
   * Own instance, not shared with ServiceHost's/NetworkManager's own
   * SecurityManager -- only ever used here
   * for the raw-key AES-256-GCM path (encryptBufferWithKey()/
   * decryptBufferWithKey()), which touches none of the instance's
   * password-KDF cache state, so a dedicated instance costs nothing
   * beyond what a shared one would; keeps Core's own dependency list
   * (still just VNumberManager&) unchanged rather than threading a second
   * reference through every existing test call site's constructor.
   */
  SecurityManager m_securityManager;

  /** Process-wide traffic/dial/tick counters -- see networkStats(). Owned here, written from the network thread, read from wherever asks. */
  NetworkStats m_networkStats;
  /** The mesh pair's counters -- see meshStats(). Written from the Bluetooth thread. */
  MeshStats m_meshStats;

  /** Since the previous onTickEvent() on Core's own thread -- the gap NetworkStats turns into an event-loop lateness. */
  QElapsedTimer m_sinceLastTick;

  /**
   * Peers connected since onTickEvent() last ran, still waiting for
   * their reconnect read-cursor check -- staggered by one tick since
   * deciding whether a peer is owed a ChatMessageReadRequest needs a
   * database round trip (chat messages are never resident), so it can't
   * be answered synchronously from onPeerConnected() itself; see that
   * method's own comment and readCursorCheckRequested().
   */
  QList<VNumber> m_pendingReadCursorChecks;

  /**
   * Every locally-sent ChatMessage with a copy still in flight -- a
   * recipient Pending or Sent -- keyed by messageUuid(), pruned once none
   * is (isCopyStillOwed()): what is delivered waits for its read on disk.
   * In-memory only; after a restart loadUndeliveredOutgoingChatMessages()
   * re-seeds it from the database with every message still undelivered to
   * someone. The SENDER's own bookkeeping of what
   * *we* sent -- not m_unreadCounts below, the RECEIVER's.
   */
  QHash<QUuid, ChatMessage> m_pendingDeliveryAcks;

  /** The delivery receipts due this turn, per recipient (postDeliveryReceipt()). */
  QHash<VNumber, QList<QUuid>> m_deliveryReceiptsDue;

  /** The recipients of m_deliveryReceiptsDue in the order their first receipt fell due: the frames leave in it. */
  QList<VNumber> m_deliveryReceiptRecipients;

  /** Whether flushDeliveryReceipts() is already queued for this turn. */
  bool m_deliveryReceiptFlushArmed{ false };

  /** What refreshWaitingMessages() last announced, per chat: the count and the recipients owed (currentWaitingMessages()). */
  QHash<VNumber, std::pair<int, QList<VNumber>>> m_waitingMessagesByChat;

  /**
   * Every message whose own local reaction (or its removal) still has to
   * reach at least one recipient's transport socket, keyed by
   * messageUuid() -- the reaction-side twin of m_pendingDeliveryAcks,
   * drained by markReactionDispatchedIfTracked(), re-seeded after a
   * restart by loadUndeliveredOutgoingChatMessages() from the persisted
   * pending sets.
   */
  QHash<QUuid, ChatMessage> m_pendingReactionDeliveries;

  /**
   * Own messages whose latest edit or deletion is still owed to someone,
   * by messageUuid(): each a copy of the message as it is now, its
   * ChatMessage::pendingChangeRecipientIds() the recipients owed. A
   * recipient leaves it on the receiver's acknowledgment; re-seeded at
   * start by requeuePendingChange().
   */
  QHash<QUuid, ChatMessage> m_pendingChangeDeliveries;

  /**
   * Ticks since a change was last sent to each recipient, by message --
   * only for the recipients it was actually sent to: one owed but held
   * (its copy not acknowledged yet) has no entry until releaseHeldChange().
   */
  QHash<QUuid, QHash<VNumber, int>> m_pendingChangeTicksSinceAttempt;

  /**
   * Polls whose local vote is still owed to someone, by messageUuid(): a
   * copy of the poll, its local vote's ChatPollVote::pendingRecipientIds
   * the recipients owed. A recipient leaves on the receiver's
   * acknowledgment; re-seeded at start by requeuePendingVote().
   */
  QHash<QUuid, ChatMessage> m_pendingVoteDeliveries;
  /** The look-ups of the local user's votes in flight, per poll, in order: -1 for votePoll(), else the answer togglePollAnswer() tapped. */
  QHash<QUuid, QList<int>> m_voteLookups;
  /** The local user's last vote this run, per poll: newer than the stored one, which is written after the next look-up may have read it. */
  QHash<QUuid, ChatPollVote> m_ownVotesThisRun;

  /** Ticks since the local vote was last sent to each recipient, by poll -- the change's countdown, for votes. */
  QHash<QUuid, QHash<VNumber, int>> m_pendingVoteTicksSinceAttempt;

  /**
   * The copies that had reached a socket before this run started, by
   * message: the restart put them back to Pending in memory, so only this
   * says they may be stored on the other side (SmartMessageChange).
   */
  QHash<QUuid, VNumberSet> m_copiesLeftBeforeStart;

  /**
   * Ticks elapsed since retryUnacknowledgedChatMessages() last (re)sent to
   * each recipient of an m_pendingDeliveryAcks entry, keyed by messageUuid()
   * then by recipientId -- a tick count rather than a QDateTime on purpose,
   * matching m_ticksSinceLastInactiveUserCheck's own reasoning: tests drive
   * time by calling onTickEvent() repeatedly, never by actually sleeping, so
   * anything gating a retry has to be countable that way too. A recipient
   * missing from the inner hash reads back 0 via QHash::operator[] --
   * equivalent to "just sent, nothing elapsed yet", so
   * markChatMessageSentIfTracked() does not need to seed it itself. Entries
   * are left behind once a recipient moves past Sent rather than proactively
   * erased -- harmless, since retryUnacknowledgedChatMessages() only ever
   * reads a recipient still in ReceiptState::Sent -- and the whole outer
   * entry is dropped alongside m_pendingDeliveryAcks' own once no copy
   * is in flight (isCopyStillOwed()).
   */
  QHash<QUuid, QHash<VNumber, int>> m_pendingDeliveryAckTicksSinceAttempt;

  /**
   * The relay hop each still-unacknowledged ChatMessage was last
   * dispatched through, keyed by messageUuid() then recipientId; absent
   * for a direct send. How relay-candidate health gets reported without
   * any wire change: the recipient's DeliveryAck credits that hop
   * (recordDeliverySucceeded()), an ack timeout in
   * retryUnacknowledgedChatMessages() debits it (recordDeliveryFailed()).
   * Set by markChatMessageSentIfTracked(), dropped with the ack or with
   * the m_pendingDeliveryAcks entry.
   */
  QHash<QUuid, QHash<VNumber, VNumber>> m_pendingDeliveryAckRelayHops;

  /**
   * Early retries after a RateLimited refusal, keyed by messageUuid() then
   * recipientId: the hop that refused and how many in a row it has had
   * (retrySoonAfterRateLimitedRefusal()). Pruned each tick of every copy no
   * longer Sent.
   */
  QHash<QUuid, QHash<VNumber, QPair<VNumber, int>>> m_rateLimitedRetriesInARow;

  /**
   * Per refusing hop, how many RateLimited retries are already queued
   * ahead: each new one waits one more tick per bucket refill's worth, and
   * the count drains by that much each tick.
   */
  QHash<VNumber, int> m_rateLimitedRetryBacklogByHop;

  /**
   * Locally-Read message uuids not yet acknowledged on the wire, keyed by
   * sender then by chat_id -- onMessageMarkedRead()'s own accumulator. The
   * per-chat inner level (rather than a flat `QHash<VNumber,
   * QList<QUuid>>`) exists because one `ChatMessageReadPayload` can only
   * ever name one chat (`ChatMessageReadPayload::chatUuid()`), and a
   * single sender can have unread messages pending across more than one
   * shared chat at once (their own private chat, plus any CustomGroup both
   * belong to) -- flattening this would either cross-contaminate two
   * chats' message ids into one payload or silently drop all but one
   * chat's worth per sender. **Deliberately in-memory-only**, same
   * tradeoff as m_pendingDeliveryAcks: a restart loses whatever hadn't
   * flushed yet, but that just means those few messages' Read state is
   * re-announced the ordinary way (a later markMessageRead() call, or a
   * whole-chat markChatRead()) rather than lost. Drained and erased
   * entirely, per sender, by flushPendingReadAcks().
   */
  QHash<VNumber, QHash<VNumber, QList<QUuid>>> m_pendingReadAcks;

  /**
   * Ticks elapsed since onMessageMarkedRead() last accumulated a new read
   * event for each sender in m_pendingReadAcks -- reset to 0 on every new
   * event for that sender, incremented once per onTickEvent() by
   * flushPendingReadAcks(), same "ticks, not wall-clock time" reasoning as
   * m_pendingDeliveryAckTicksSinceAttempt. A sender missing from
   * m_pendingReadAcks has no entry here either -- flushPendingReadAcks()
   * only ever iterates the former, erasing both together once flushed.
   */
  QHash<VNumber, int> m_pendingReadAckTicksSinceLastEvent;

  /** Per-chat count of received messages not yet Read -- see loadUnreadCounts(). */
  QHash<VNumber, int> m_unreadCounts;

  /** Per-chat count of those that mention the local user -- see unreadMentionCounts(). */
  QHash<VNumber, int> m_unreadMentionCounts;
  /** See unreadCountsAtLoad(). */
  QHash<VNumber, int> m_unreadCountsAtLoad;
  /** See unreadMentionCountsAtLoad(). */
  QHash<VNumber, int> m_unreadMentionCountsAtLoad;

  /** Every chat with at least one persisted ChatMessage -- see loadChatIdsWithMessages()/chatIdsWithMessages(). */
  QSet<VNumber> m_chatIdsWithMessages;
  QSet<QUuid> m_writtenHereMessageUuids; ///< Rows written here in another user's name: loaded at start, grown by addPluginMissedAttempt(), shrunk by deleteMessageForMe(); one per missed call

  /** Per-chat most recent message -- see loadLastMessages()/lastMessages(). */
  QHash<VNumber, ChatMessage> m_lastMessageByChatId;

  /** The timestamp every chat message is stored, ordered and shown under here, written or received -- never the sender's own date. Seeded by loadLastMessages(). */
  SmartChatMessagePlacement m_chatMessagePlacement;

  /**
   * The one pinned message per chat, if any. A chat with nothing
   * pinned is simply absent, never present with a null uuid (same
   * "absent means none" convention
   * m_unreadCounts/m_lastMessageByChatId already use). Loaded once
   * from `PinnedMessageStore::loadAll()` in `initializeLocalUser()`,
   * kept live from then on by `pinMessage()`/`unpinMessage()`; stays
   * empty for the lifetime of a bare `Core` in a unit test that never
   * calls `initializeLocalUser()` (`mp_settings` still null), the same
   * established "no-op, not a crash" shape several other
   * `mp_settings`- backed features already have.
   */
  QHash<VNumber, QUuid> m_pinnedMessageByChatId;

  /** See isChatMuted(). Seeded from MutedChatStore by initializeLocalUser(); empty for a bare Core in a unit test. */
  QSet<VNumber> m_mutedChatIds;

  /** See isChatArchivedByHand(). Seeded from ArchivedChatStore by initializeLocalUser(); empty for a bare Core in a unit test. */
  QSet<VNumber> m_archivedChatIds;

  /** See notificationsEnabled(). */
  bool m_notificationsEnabled = true;

  /** See notificationSoundEnabled(). */
  bool m_notificationSoundEnabled = true;
  /** See beepSound(): the value read at load or last set, always one of BeepSoundNames. */
  QString m_beepSound;
  /** See setBeepSoundDefault(). */
  QString m_beepSoundDefault;

  /** See windowAlertEnabled(): the person's choice; nullopt until they make one. */
  std::optional<bool> m_windowAlertEnabled;
  /** See setWindowAlertDefault(). */
  bool m_windowAlertDefault = true;
  /** See windowShownOnMessage(): the person's choice; nullopt until they make one. */
  std::optional<bool> m_windowShownOnMessage;
  /** See setWindowShownOnMessageDefault(). */
  bool m_windowShownOnMessageDefault = false;
  /** See newMessagesBarEnabled(): the person's choice; nullopt until they make one. */
  std::optional<bool> m_newMessagesBarEnabled;
  /** See setNewMessagesBarDefault(). */
  bool m_newMessagesBarDefault = false;

  /**
   * Per-chat most recent reaction -- see lastReactions(). Seeded by
   * loadLastReactions() from the database, kept live by
   * updateLastReaction(); stays empty for a bare `Core` in a unit test that
   * never loads it.
   */
  QHash<VNumber, ChatLastReaction> m_lastReactionByChatId;

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /** Peers currently known to be reached through the legacy 5.x bridge -- see isLegacyPeer(). In-memory only; rebuilt from the bridge's saved addresses and live bridge connections. */
  VNumberSet m_legacyPeerIds;
  /** The 5.x peers whose last HELLO had no delivery receipt (5.8.4, 5.8.5): see neverAcknowledges(). In-memory only, set at each bridge link-up. */
  VNumberSet m_legacyPeersWithoutReceipts;
  /** The host each live bridge link of a user comes from (empty when not known), for the review of first keys: in memory only, true only while the link is up. */
  QHash<VNumber, QString> m_legacyLinkHosts;
#endif

  /**
   * Per-chat, per-sender ticks elapsed since their last started/refresh
   * typing signal. A sender absent from chat_id's own inner hash is
   * simply not currently typing there; an empty inner hash is erased
   * outright rather than left as a dangling empty entry (mirrors
   * m_pendingReadAcks's own "erase both together once flushed"
   * convention). Purely in-memory, never persisted -- see decision 2's
   * own "ephemeral" framing.
   */
  QHash<VNumber, QHash<VNumber, int>> m_typingTicksSinceLastSignal;

  /** What each sender in m_typingTicksSinceLastSignal is doing -- same keys, kept in lockstep by markTyping()/clearTyping(). */
  QHash<VNumber, QHash<VNumber, ChatActivity>> m_typingActivityByChatId;

  /**
   * Per-chat list of currently-typing sender ids, oldest-start-first -- last()
   * is "whoever started typing most recently", currentlyTypingInChat()'s own
   * answer (one balloon, not a per-typer list). Kept in lockstep with
   * m_typingTicksSinceLastSignal by markTyping()/clearTyping() -- never touched
   * anywhere else.
   */
  QHash<VNumber, QList<VNumber>> m_typingOrderByChatId;

  /**
   * Ticks elapsed since removeInactiveUsers() last ran automatically --
   * see onTickEvent()'s own comment. A plain tick-counter throttle
   * rather than a separate owned QTimer: keeps this on the one existing
   * heartbeat.
   */
  int m_ticksSinceLastInactiveUserCheck = 0;

  /** The days this installation ran, counted by itself: removeInactiveUsers() measures a peer's absence in these, never against the system clock. Loaded by initializeLocalUser(). */
  ActiveDayCalendar m_activeDayCalendar;
  MessageRetentionClock m_messageRetentionClock;
  MessageRetention::Rule m_keepMessagesRule{ MessageRetention::Rule::Forever }; /**< The person's own, whatever the administrator's. */
  QHash<VNumber, MessageRetention::Rule> m_keepMessagesRuleByChatId; /**< The chats with a rule of their own, the person's too. */
  std::optional<MessageRetention::Rule> m_keepMessagesPolicy; /**< See setKeepMessagesPolicy(). */
  QString m_keepMessagesPolicyWarning;
  int m_keepMessagesPolicyReadDay{ 0 }; /**< The active day m_keepMessagesPolicy was first read; 0 until it is written down: it deletes nothing. */
  KeepMessagesHold m_keepMessagesHold; /**< The first day of use after a restore. */
  bool m_keepMessagesHoldBegan{ false }; /**< See keepMessagesHoldBegan(). */
  quint64 m_dueMessagesSweepId{ 0 };    /**< The sweep of now: an answer to an earlier one asks for nothing more. */
  std::optional<int> m_dueMessagesSweepDaysLater; /**< Testing only, see runDueMessagesSweepForTest(): the days added, the clock's guard not asked. */
  qsizetype m_dueMessagesSwept{ 0 };    /**< What the sweep of now has deleted so far. */
  ClockGuard m_clockGuard;
  bool m_lastReportedClockLooksWrong = false; /**< What clockStateChanged() last said, so the same verdict is never announced twice. */
  QString m_lastReportedClockFloor = QStringLiteral( "None" );

  /** Ticks elapsed since sweepExpiredFileTransferOffers() last ran automatically -- same shape/reasoning as m_ticksSinceLastInactiveUserCheck just above. */
  int m_ticksSinceLastFileTransferOfferSweep = 0;

  /** Ticks elapsed since m_localNetworks was last refreshed by onTickEvent() -- same shape/reasoning as m_ticksSinceLastInactiveUserCheck above. */
  int m_ticksSinceLastNetworkRefresh = 0;

  /** Polled by checkPowerSaving(); not owned, nullptr when none was set. */
  PowerSaveProbeInterface* mp_powerSaveProbe = nullptr;

  /** The probe's answer at the last poll. */
  bool m_isPowerSaving = false;

  /** Ticks elapsed since checkPowerSaving() last ran -- same shape/reasoning as m_ticksSinceLastInactiveUserCheck above. */
  int m_ticksSinceLastPowerSaveCheck = 0;

  SmartSearchProgress m_searchProgress;     /**< When each way of a search is over, and what is shown of it. */
  SearchProgress m_publishedSearchProgress; /**< What searchProgressChanged() last told. */
  quint32 m_searchAsk{ 0 };                 /**< The last number broadcastRequested() carried. */

  int m_unansweredRunAddresses{ 0 }; /**< unansweredRunAddresses(). */
};

// Inline Functions
inline FileTransferIOWorker& Core::fileTransferIOWorker() noexcept { return m_fileTransferIOWorker; }

inline UserManager& Core::userManager() noexcept { return m_userManager; }
inline ActiveDayCalendar& Core::activeDayCalendar() noexcept { return m_activeDayCalendar; }
inline ClockGuard& Core::clockGuard() noexcept { return m_clockGuard; }
inline bool Core::clockLooksWrong() const noexcept { return m_clockGuard.looksWrong(); }
inline const ClockGuard& Core::clockGuard() const noexcept { return m_clockGuard; }
inline const UserManager& Core::userManager() const noexcept { return m_userManager; }
inline GroupManager& Core::groupManager() noexcept { return m_groupManager; }
inline const GroupManager& Core::groupManager() const noexcept { return m_groupManager; }
inline PresetMessageList& Core::presetMessages() noexcept { return m_presetMessages; }
inline const PresetMessageList& Core::presetMessages() const noexcept { return m_presetMessages; }
inline NetworkMonitor& Core::networkMonitor() noexcept { return m_networkMonitor; }
inline const QSet<QString>& Core::connectionProblemInterfaces() const noexcept { return m_connectionProblemInterfaces; }
inline const NetworkMonitor& Core::networkMonitor() const noexcept { return m_networkMonitor; }
inline LocalNetworks& Core::localNetworks() noexcept { return m_localNetworks; }
inline const LocalNetworks& Core::localNetworks() const noexcept { return m_localNetworks; }
inline FirewallWatcher& Core::firewallWatcher() noexcept { return m_firewallWatcher; }
inline const FirewallWatcher& Core::firewallWatcher() const noexcept { return m_firewallWatcher; }
inline NetworkStats& Core::networkStats() noexcept { return m_networkStats; }
inline const GossipConfig& Core::gossipConfig() const noexcept { return m_gossipConfig; }
inline const KeepaliveConfig& Core::keepaliveConfig() const noexcept { return m_keepaliveConfig; }
inline const OutboxConfig& Core::outboxConfig() const noexcept { return m_outboxConfig; }
inline const DialConfig& Core::dialConfig() const noexcept { return m_dialConfig; }
inline const NetworkLimitsConfig& Core::networkLimitsConfig() const noexcept { return m_networkLimitsConfig; }
inline const AnnounceConfig& Core::announceConfig() const noexcept { return m_announceConfig; }
inline const ReachabilityLeaseTable& Core::leases() const noexcept { return m_leases; }
inline bool Core::isBluetoothAlwaysOn() const noexcept { return m_bluetoothAlwaysOn; }
inline bool Core::isSystemSuspended() const noexcept { return m_systemSuspended; }
inline const QByteArray& Core::ownBluetoothBeaconId() const noexcept { return m_ownBluetoothBeaconId; }
inline const QByteArray& Core::ownBluetoothPresence() const noexcept { return m_ownBluetoothPresence; }
inline const QSet<VNumber>& Core::heardInBroadcastUserIds() const noexcept { return m_heardInBroadcast; }
inline qint64 Core::leaseClockMsecs() const { return m_monotonicClock.elapsed(); }
inline const DefaultChatConfig& Core::defaultChatConfig() const noexcept { return m_defaultChatConfig; }
inline const StrangerChatConfig& Core::strangerChatConfig() const noexcept { return m_strangerChatConfig; }
inline const GroupsConfig& Core::groupsConfig() const noexcept { return m_groupsConfig; }
inline const MessageChangeConfig& Core::messageChangeConfig() const noexcept { return m_messageChangeConfig; }
inline const ConnectionTestConfig& Core::connectionTestConfig() const noexcept { return m_connectionTestRunner.config(); }
inline const ConnectionTestRunner& Core::connectionTestRunner() const noexcept { return m_connectionTestRunner; }
inline ConnectionTestRunner& Core::connectionTestRunner() noexcept { return m_connectionTestRunner; }
inline const DatabaseConfig& Core::databaseConfig() const noexcept { return m_databaseConfig; }
inline const ConsoleConfig& Core::consoleConfig() const noexcept { return m_consoleConfig; }
inline const MeshConfig& Core::meshConfig() const noexcept { return m_meshConfig; }
inline int Core::compactMessageIdSyncs() const noexcept { return m_compactIdSyncs; }
inline const WakeConfig& Core::wakeConfig() const noexcept { return m_wakeConfig; }
inline UpdateChecker& Core::updateChecker() noexcept { return m_updateChecker; }
inline CatalogueReader& Core::catalogueReader() noexcept { return m_catalogueReader; }
inline const UpdateConfig& Core::updateConfig() const noexcept { return m_updateConfig; }
inline const DiagnosticsConfig& Core::diagnosticsConfig() const noexcept { return m_diagnosticsConfig; }
inline bool Core::isDefaultChatSendingAllowed() const noexcept { return m_defaultChatCap.maySend(); }
inline DefaultChatRefusal Core::lastDefaultChatRefusal() const noexcept { return m_lastDefaultChatRefusal; }
inline const QString& Core::lastDefaultChatRefusalReason() const noexcept { return m_lastDefaultChatRefusalReason; }
inline int Core::defaultChatOnlineUsers() const noexcept { return m_defaultChatCap.onlineUsers(); }
inline int Core::defaultChatOnlineUsersPeak() const noexcept { return m_defaultChatCap.onlineUsersPeak(); }
inline const VNumberSet& Core::defaultChatReachableUsers() const noexcept { return m_defaultChatReachableUsers; }
inline const NetworkStats& Core::networkStats() const noexcept { return m_networkStats; }
inline MeshStats& Core::meshStats() noexcept { return m_meshStats; }
inline const MeshStats& Core::meshStats() const noexcept { return m_meshStats; }
inline const E2EIdentityKeyExchange* Core::e2eIdentity() const noexcept { return mp_e2eIdentity.get(); }
inline const SigningIdentity* Core::signingIdentity() const noexcept { return mp_signingIdentity.get(); }
inline bool Core::isSearching() const noexcept { return m_searchProgress.isSearching(); }
inline quint16 Core::localListenPort() const noexcept { return m_localListenPort; }
inline void Core::setNetworkStarted( bool started ) noexcept { m_networkStarted = started; ++m_knownAddressWaitGeneration; }
inline bool Core::isNetworkStarted() const noexcept { return m_networkStarted; }
inline const QHash<VNumber, int>& Core::unreadCounts() const noexcept { return m_unreadCounts; }
inline const QHash<VNumber, int>& Core::unreadMentionCounts() const noexcept { return m_unreadMentionCounts; }
inline const QHash<VNumber, int>& Core::unreadCountsAtLoad() const noexcept { return m_unreadCountsAtLoad; }
inline const QHash<VNumber, int>& Core::unreadMentionCountsAtLoad() const noexcept { return m_unreadMentionCountsAtLoad; }
inline const QSet<VNumber>& Core::chatIdsWithMessages() const noexcept { return m_chatIdsWithMessages; }
inline const QHash<VNumber, ChatMessage>& Core::lastMessages() const noexcept { return m_lastMessageByChatId; }
inline const QHash<VNumber, ChatLastReaction>& Core::lastReactions() const noexcept { return m_lastReactionByChatId; }
inline const QHash<VNumber, ChatDraft>& Core::chatDrafts() const noexcept { return m_chatDrafts; }
inline const QHash<VNumber, QUuid>& Core::pinnedMessageUuids() const noexcept { return m_pinnedMessageByChatId; }
inline const QHash<VNumber, std::pair<int, QList<VNumber>>>& Core::waitingMessagesByChat() const noexcept { return m_waitingMessagesByChat; }
inline const QHash<VNumber, QHash<VNumber, ChatActivity>>& Core::chatActivities() const noexcept { return m_typingActivityByChatId; }
inline const QHash<VNumber, QList<VNumber>>& Core::typingUsersByChat() const noexcept { return m_typingOrderByChatId; }
inline const QHash<VNumber, QList<ChatMessage>>& Core::systemLinesByChat() const noexcept { return m_systemLines; }
inline const QHash<QUuid, GroupAcceptance>& Core::groupAcceptancesByUuid() const noexcept { return m_groupAcceptances; }
inline const QHash<QUuid, VNumberSet>& Core::copiesLeftBeforeStart() const noexcept { return m_copiesLeftBeforeStart; }
inline const QSet<VNumber>& Core::mutedChatIdSet() const noexcept { return m_mutedChatIds; }
inline const QSet<VNumber>& Core::archivedChatIdSet() const noexcept { return m_archivedChatIds; }
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
inline bool Core::isLegacyPeer( VNumber user_id ) const { return m_legacyPeerIds.contains( user_id ); }
#endif

// Needed for e2eIdentityMismatchDetected()'s own signal parameter -- the
// first raw enum type any Core signal has ever carried (every other one
// so far uses VNumber/QString/QByteArray/bool/int, or a Q_DECLARE_METATYPE'd
// class like User/Notification), so QSignalSpy/QVariant storage needs
// this explicit registration; nothing enum-typed in this codebase has
// needed it before now.
Q_DECLARE_METATYPE( Core::TrustSource )
Q_DECLARE_OPERATORS_FOR_FLAGS( Core::BlockOptions )

inline std::optional<SmartPasswordProtection::Level> Core::minimumPasswordProtection() const noexcept { return m_minimumPasswordProtection; }

#endif // MM_CORE_H
