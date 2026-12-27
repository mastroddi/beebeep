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

#ifndef MM_CORECLIENT_H
#define MM_CORECLIENT_H

#include "AnnounceConfig.h"
#include "ChatActivity.h"
#include "IdentityInUseKind.h"
#include "ChatArchiveContent.h"
#include "ChatArchiveImportResult.h"
#include "AttachmentForwardSource.h"
#include "ChatDraft.h"
#include "ChatForwardItem.h"
#include "ForwardedAttachmentOrigin.h"
#include "ChatMention.h"
#include "ChatMessage.h"
#include "ChatMessageAttachment.h"
#include "ChatMessageReceiptReason.h"
#include "ChatMessageReceiptSummary.h"
#include "ChatMessageWithdrawalReason.h"
#include "ChatPollElector.h"
#include "ChatPollVote.h"
#include "ChatTextFormat.h"
#include "ChatTextSearch.h"
#include "CircleList.h"
#include "CorePublication.h"
#include "BackupExport.h"
#include "BackupExportResult.h"
#include "BackupRestoreResult.h"
#include "CorePublisher.h"
#include "CoreState.h"
#include "CoreTypes.h"
#include "DefaultChatRefusal.h"
#include "EffortLevel.h"
#include "FileTransferControlPayload.h"
#include "AddedAddressesAnswer.h"
#include "AddressFieldReader.h"
#include "FirstKeyToConfirm.h"
#include "RemovalFromList.h"
#include "FileTransferRecord.h"
#include "GroupAcceptance.h"
#include "GroupInvitation.h"
#include "GroupRefusal.h"
#include "GroupRules.h"
#include "HostEndpoint.h"
#include "MessageRetention.h"
#include "ManualDialTarget.h"
#include "NetworkAddress.h"
#include "Notification.h"
#include "PluginInvitation.h"
#include "PluginInviteCandidate.h"
#include "PluginInviteOutcome.h"
#include "PluginInviteRecord.h"
#include "PluginInviteVerdicts.h"
#include "PluginInvokeResult.h"
#include "PluginLoadNotice.h"
#include "PluginSession.h"
#include "PluginSessionControlPayload.h"
#include "SearchDistance.h"
#include "SmartAttachmentQuality.h"
#include "SmartPollRules.h"
#include "SupportFacts.h"
#include "TranslatableText.h"
#include "TrustSource.h"
#include "User.h"
#include "UserPreferences.h"
#include "UserProfile.h"
#include "VNumberSet.h"
#include "WaitingMessages.h"

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QRandomGenerator>
#include <QTimer>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <utility>

class Core;
class PluginInterface;
struct ConsoleServerConfig;
struct ConsoleFolderState;
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
struct LegacyImportReport;
struct LegacyInstallation;
#endif

/**
 * @class CoreClient
 * @brief The interface's one door to Core: the state Core published last, Core's signals re-emitted after that state, and requests posted to Core's thread.
 *
 * Lives on the interface's thread. Each CorePublication it receives is
 * applied in three steps: the new state replaces the old, then the turn's
 * signals are re-emitted here under Core's own names, then the answers
 * the turn holds run their continuations. A slot that runs because of one
 * of these signals reads state() and finds there what the signal
 * announced.
 *
 * - **A read** is a getter of state(), never a call into Core.
 * - **A change** is post(): fire-and-forget, its effect comes back as
 *   state and signals.
 * - **A question whose answer the interface needs** is ask(): Core
 *   computes it on its thread, and the continuation runs here after the
 *   state of the same turn, so it sees its own effect; a context gone by
 *   then drops it.
 *
 * **Nothing here waits on Core.** Each domain's signals and their relays
 * live in CoreClient<Domain>.cpp.
 */
class CatalogueReader;

class CoreClient : public QObject
{
  Q_OBJECT
public:
  /**
   * @brief Attaches to publisher and starts from Core's state as it is now.
   *
   * The attach and the relays run on the publisher's thread, in one call:
   * no turn of Core comes between the first state and the first relayed
   * signal. On the same thread (the tests' harness) at once; on another,
   * through a wait of at most `coreStartupBudgetMsecs`'s default, past
   * which the process ends -- a Core that answered its build and not this
   * is stuck, and the interface would have no state to show.
   * @param core Must outlive this object; only ever handed to the work posted to its thread.
   * @param publisher Core's publisher; must outlive this object.
   * @param parent Optional QObject parent.
   */
  CoreClient( Core& core, CorePublisher& publisher, QObject* parent = nullptr );

  /** @brief Stops the relays and detaches from the publisher: nothing collected for this client is delivered any more. */
  ~CoreClient() override;

  /** @brief What Core published last. Valid until the next publication is applied: keep a value, never a reference, across an event. */
  [[nodiscard]] inline const CoreState& state() const noexcept;

  /** @brief The same state, shared: for a reader on another thread (an image provider), safe to keep and to call from any thread. */
  [[nodiscard]] std::shared_ptr<const CoreState> sharedState() const;

  /**
   * @brief Posts mutation to Core's thread, fire-and-forget.
   * @param mutation Runs on Core's thread with Core; what it changes comes back as state and signals.
   */
  void post( std::function<void( Core& )> mutation );

  /** @brief The catalogue as the screen reads it: \p done runs on \p receiver's thread with the Mini Apps, the last read, whether there is a catalogue and whether it may be read. */
  void readCatalogue( CatalogueReader* reader, const QString& language, QObject* receiver, std::function<void( const QVariantList&, const QDateTime&, bool, bool )> done );

  /**
   * @brief The icons of the catalogue's entries, id to PNG, each checked already: \p done runs on \p receiver's thread.
   *
   * The catalogue's own; where it has not come, that of the Mini App
   * installed here, when it is the same version.
   */
  void readCatalogueIcons( CatalogueReader* reader, QObject* receiver, std::function<void( const QHash<QString, QByteArray>& )> done );

  /** @brief Runs \p work on Core's thread, where the catalogue's reader and installer live. */
  void postToCatalogue( std::function<void()> work );

  /**
   * @brief Asks Core a question: compute runs on Core's thread, then on this one runs after the state of the same turn.
   * @param compute Runs on Core's thread with Core; its result is copied to this thread.
   * @param context Whose end drops the continuation (the QObject context rule); may be null for none.
   * @param then Runs on this thread with the answer, once the turn's state is in place.
   */
  template<typename T>
  void ask( std::function<T( Core& )> compute, QObject* context, std::function<void( T )> then );

  /**
   * @brief Nothing posted still to run, nothing collected by the publisher, every publication applied: what a test waits for.
   *
   * **Safe from this thread while Core runs on its own**: what it reads of
   * the publisher (isIdle(), publishedSequence()) is atomic, and the
   * publisher marks itself busy inside the emission, before a post's count
   * drops. What it cannot see is work of Core not yet begun -- a datagram
   * still in the network's thread -- so a test settles by a round trip to
   * Core's thread first, then by this.
   */
  [[nodiscard]] bool isSettled() const;

  /** @brief The sequence of the last publication applied; 0 before the first. */
  [[nodiscard]] inline quint64 appliedSequence() const noexcept;

  /**
   * @brief Turns the jitter mode on (a seed) or off (nullopt): each publication applied after a random delay, in order.
   * @return False, and nothing changes, in a Release build: the mode exists in Debug builds alone.
   */
  bool setJitter( std::optional<quint32> seed );

  // Users and groups: CoreClientUsers.cpp. Each posts Core's call of the same name.
  void requestUserProfileDetails( VNumber user_id );
  void setUserRelationship( VNumber user_id, User::Relationship relationship );
  /** @brief Core::linkContact(): the contact moves from old_id to new_id, its chat with it. Posted. */
  void linkContact( VNumber new_id, VNumber old_id );
  /** @brief Core::keepBoth(): two separate contacts, kept in new_id's row. Posted. */
  void keepBoth( VNumber new_id );
  /** @brief Core::associateChat(): from_id's private chat joins to_id's. Posted. */
  void associateChat( VNumber from_id, VNumber to_id );
  /** @brief Pins new_key for user_id as the person chose; then runs on this thread after the turn's signals (the "key changed" note it raised among them). */
  void acknowledgeE2EIdentityMismatch( VNumber user_id, const QByteArray& new_key, TrustSource source, QObject* context, std::function<void()> then );
  /** @brief The person confirms user_id's new key: Core::confirmE2EKeyChange(), what waited for it leaves. */
  void confirmE2EKeyChange( VNumber user_id );
  /** @brief The person says user_id's first key is not theirs: Core::refuseE2EKeyChange(), the key refused and the 5.x user back. */
  void refuseE2EKeyChange( VNumber user_id );
  /** @brief Gets Core::firstKeysToConfirm(): the 5.x colleagues whose first key waits, with when and where it showed up. */
  void askFirstKeysToConfirm( QObject* context, std::function<void( QList<FirstKeyToConfirm> )> then );
  /** @brief "Confirm all": Core::confirmAllFirstKeys(), every waiting first key confirmed but a flagged one. Posted. */
  void confirmAllFirstKeys();
  /**
   * @brief Adds text to Core's circles as they are on its thread, then Core::setCircles(); a refusal is said in the log.
   *
   * **Deliberately the change, not the list**: a list built from the
   * published copy would lose a circle added in a turn not yet published.
   */
  void addCircle( const QString& text );
  /** @brief Core::setOfficeEnabled(): Settings > Office's master switch; a refusal (locked) is said in the log, the state unchanged. */
  void setOfficeEnabled( bool enabled );
  /** @brief Core::setCirclesPaused(): the circles' own switch, the names kept; refused as setOfficeEnabled() is. */
  void setCirclesPaused( bool paused );
  /** @brief Removes the circle named text from Core's circles as they are on its thread, as addCircle() adds. */
  void removeCircle( const QString& text );
  /** @brief SupportFacts::fromCore() for then: what the support file says, gathered on Core's thread; then reads the files off it. */
  void askSupportFacts( QObject* context, std::function<void( SupportFacts )> then );
  /** @brief Who is reached through a relay at address (Core::relayedUserAt(), ID_INVALID for none), whether it is on one of our networks and whether it is blocked, for then. */
  void askManualDialTarget( const NetworkAddress& address, QObject* context, std::function<void( ManualDialTarget )> then );
  /** @brief Core::addedAddressRows() and whether a network may be added, for then. */
  void askAddedAddresses( QObject* context, std::function<void( AddedAddressesAnswer )> then );
  /** @brief Core::addAddress(), asked by the person; for then why not (AddressFieldReader::refusalName()), "networkNotStarted" when it is in the list and the start will try it, or nothing. */
  void addAddress( AddressFieldReader::Kind kind, const QString& text, QObject* context, std::function<void( QString )> then );
  /** @brief Core::removeAddedAddress(). */
  void removeAddedAddress( const HostToContact& host );
  /** @brief Core::createCustomGroup(), then Core::setGroupRules() in the same turn when rules are not the ones it starts with; then gets the new group's id, ID_INVALID when refused. */
  void createCustomGroup( const QString& name, const QString& color, const GroupRules& rules, QObject* context, std::function<void( VNumber )> then );
  /**
   * @brief Core::inviteOrAddToGroup(); then gets the refusal, GroupRefusal::None when the invitation went or the 5.x peer was added.
   *
   * **A peer met directly becomes a Contact first** (Core::isInvitableAsNewContact()),
   * and only once nothing else would refuse the invitation: a Contact made
   * for an invitation that never left would be a decision the person did
   * not take.
   */
  void inviteOrAddToGroup( VNumber group_id, VNumber user_id, const QString& text, QObject* context, std::function<void( GroupRefusal )> then );
  void withdrawGroupInvitation( VNumber group_id, const QUuid& invitation_id );
  void addUserToGroup( VNumber group_id, VNumber user_id );
  void updateGroupIdentity( VNumber group_id, const QString& name, const QString& color_hex );
  void updateGroupAvatar( VNumber group_id, const QByteArray& png_bytes );
  void leaveGroup( VNumber group_id );
  void removeUserFromGroup( VNumber group_id, VNumber user_id );
  void setGroupAdmin( VNumber group_id, VNumber user_id, bool is_admin );
  void claimGroupAdmin( VNumber group_id );
  void setGroupRules( VNumber group_id, const GroupRules& rules );
  /**
   * @brief Core::groupMembersOutOfSightOfEachOther() for then: the pairs of members that do not see each other, each pair and the list by id.
   *
   * **Deliberately an ask, not part of the state**: Core computes it from
   * every member's declared circles, pair by pair, and tells no change of
   * it when two peers' circles change between themselves.
   */
  void askGroupMembersOutOfSightOfEachOther( VNumber group_id, QObject* context, std::function<void( QList<std::pair<VNumber, VNumber>> )> then );

  /** @brief Core::groupSightBlockers() for then: each person refused from group_id by its circles, to the member refusing it. An ask for the same reason as the pairs. */
  void askGroupSightBlockers( VNumber group_id, QObject* context, std::function<void( QHash<VNumber, VNumber> )> then );

  // The application's own and the settings: CoreClientApp.cpp. Each runs Core's call of the same name, or the one named.
  /** @brief Core::updateLocalProfile() with the local profile as edit leaves it; edit runs on Core's thread with Core's trusted date. */
  void updateLocalProfile( std::function<void( UserProfile& profile, const QDate& today )> edit );
  /** @brief Core::updateLocalPreferences() with the local preferences as edit leaves them; edit runs on Core's thread. */
  void updateLocalPreferences( std::function<void( UserPreferences& preferences )> edit );
  void updateLocalAvatar( const QByteArray& png_bytes );
  void removeLocalAvatar();
  /**
   * @brief The first run's network password through Core::updateNetworkPassword() (the switch on), then
   * Core::confirmLocalProfile() -- only when that password is the one in force; then( confirmed ) answers.
   *
   * **Never a start sealed by a password nobody kept**: a store that refuses it, or an administrator's minimum it does
   * not reach, leaves the profile unconfirmed, so nothing starts. An empty password confirms at once, as before.
   */
  void confirmLocalProfile( const QString& network_password, QObject* context, std::function<void( bool confirmed )> then );
  /** @brief Core::deleteSetAside(): the archive's entry the person confirmed. */
  void deleteSetAside( const QString& entry_name );
  /** @brief Core::useSeparateIdentity(); separateIdentityReady() follows. */
  void useSeparateIdentity();
  void startFreshDatabase();
  /** @brief Core::startWithNewKeys(). */
  void startWithNewKeys();
  /** @brief Core::retryDatabaseOpen(). */
  void retryDatabaseOpen();
  /** @brief Core::dismissNewerVersion(): "Not now" on the bar of a newer BeeBEEP. */
  void dismissNewerVersion();
  /** @brief Turns one way of searching on or off, the others as Core has them (Core::setSearchMechanisms()). */
  void setSearchByNetwork( bool enabled );
  void setSearchByBluetooth( bool enabled );
  void setSearchByMulticast( bool enabled );
  void searchUsersAgain();
  /** @brief Core::recheckLocalNetwork(): the person is back in front. */
  void recheckLocalNetwork();
  /** @brief Core::searchUsers() the ways Core has on, Bluetooth left out: what a refused Bluetooth permission still allows. */
  void searchUsersWithoutBluetooth();
  /** @brief Core::searchUsers() by the network alone, as far as distance, this once: the saved distance stays. */
  void searchUsersAt( SearchDistance distance );
  void stopSearch();
  void setBluetoothPermissionGranted( bool granted );
  void setEffortLevel( EffortLevel level );
  /** @brief Core::updateNetworkPassword(); then gets whether anything changed, and whether the store refused the password (nothing changed then). */
  void updateNetworkPassword( bool use_network_password, const QString& password, QObject* context, std::function<void( bool, bool )> then );
  /**
   * @brief Core::networkPassword() for then: the one read of the secret store the interface makes, never part of the published state.
   *
   * For the screen that shows the password, once as it opens; the
   * secret store may wait on its service or ask the person.
   */
  void askNetworkPassword( QObject* context, std::function<void( QByteArray )> then );
  /** @brief Core::startBackupExport(): the password moved on in Core's thread; then gets whether it started (backupExportFinished() follows only then). */
  void startBackupExport( const QString& target_path, QString password, QObject* context, std::function<void( bool started )> then );
  /** @brief Core::cancelBackupExport(). */
  void cancelBackupExport();
  /** @brief Core::restoreBackup(): the password moved on in Core's thread; then gets the answer and, for NotEnoughSpace, the bytes needed. */
  void restoreBackup( QString password, QObject* context, std::function<void( BackupRestoreResult result, qint64 needed_bytes )> then );
  /** @brief Core::setPanicModeEnabled() unless already so; then gets whether it changed. */
  void setPanicModeEnabled( bool enabled, QObject* context, std::function<void( bool )> then );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  void setLegacyBridgeEnabled( bool enabled );
#endif
  /** @brief Core::setDownloadFolder(); an empty path goes back to the system's folder. */
  void setDownloadFolder( const QString& folder_path );
  void setUseBonjour( bool enabled );
  void setBluetoothUsed( bool used );
  void setBluetoothAlwaysOnEnabled( bool enabled );
  void setBluetoothRecognisedBy( BluetoothRecognisedBy recognised_by );
  /** @brief Core::setHearsPeopleNearbyOverBluetooth(); refused there while the rc locks it. */
  void setHearsPeopleNearbyOverBluetooth( bool hears );

  /** @brief Core::setDeletesSecurely(); refused there while the rc locks it. */
  void setDeletesSecurely( bool on );
  /** @brief Core::setShowsBusinessesAnnouncements(); refused there while the rc locks it. */
  void setShowsBusinessesAnnouncements( bool shows );
  /** @brief Core::setBeepDistanceOverBluetooth(); refused there for another word or while the rc locks it. */
  void setBeepDistanceOverBluetooth( const QString& word );
  /** @brief Core::setEarlierBeepsOverBluetooth(); refused there for another number or while the rc locks it. */
  void setEarlierBeepsOverBluetooth( int beeps );
  /** @brief Core::unblockVenue(). */
  void unblockVenue( const QByteArray& venue_key );
  void setPreferIPv6( bool prefer_ipv6 );
  void setProfileShareContactsOnly( bool value );
  /** @brief Core::setStatusSharedWithContacts(). */
  void setStatusSharedWithContacts( bool value );
  /** @brief Core::setOwnPresence(). */
  void setOwnPresence( PresenceStatus status, qint64 duration_secs );
  /** @brief Core::setOwnIdle(): IdleWatcher's verdict. */
  void setOwnIdle( bool idle );
  /** @brief Core::setAwayAfterMinutes(). */
  void setAwayAfterMinutes( int minutes );
  /** @brief Core::setAutoAcceptE2EKeyChanges() unless already so; then gets whether it changed. */
  void setAutoAcceptE2EKeyChanges( bool enabled, QObject* context, std::function<void( bool )> then );
  /** @brief Core::setDropGroupInvitationsFromNonContacts() unless already so; then gets whether it changed. */
  void setDropGroupInvitationsFromNonContacts( bool enabled, QObject* context, std::function<void( bool )> then );
  /** @brief Core::setAcceptGroupInvitationsFromContacts() unless already so; then gets whether it changed. */
  void setAcceptGroupInvitationsFromContacts( bool enabled, QObject* context, std::function<void( bool )> then );
  void setInactiveUserDays( int days );
  void setNotificationsEnabled( bool enabled );
  void setNotificationSoundEnabled( bool enabled );
  /** @brief Core::setBeepSound(). */
  void setBeepSound( const QString& value );
  /** @brief Core::setOwnBeepFile(); then gets whether the file was taken. */
  void setOwnBeepFile( const QString& source_path, QObject* context, std::function<void( bool )> then );
  void setWindowAlertEnabled( bool enabled );
  void setWindowShownOnMessage( bool shown );
  void setNewMessagesBarEnabled( bool enabled );
  void setGroupMemberDays( int days );
  /** @brief Core::setAutoAcceptMaxSizeMiB(); then gets whether the value, clamped, changed. */
  void setAutoAcceptMaxSizeMiB( int size_mib, QObject* context, std::function<void( bool )> then );
  /** @brief Core::blockUser(), with its two options. */
  void blockUser( VNumber user_id, bool empties_kept_data, bool removes_from_groups );
  /** @brief Core::unblockUser() for a remote user Core knows; nothing for another id. */
  void unblockUser( VNumber user_id );
  /** @brief Core::removeFromList(); then gets what it did, or why it refused. */
  void removeFromList( VNumber user_id, QObject* context, std::function<void( RemovalFromList )> then );
  /** @brief Core::acceptUserClockTime(); then gets whether the time was taken. */
  void acceptUserClockTime( const QDateTime& stated_now, QObject* context, std::function<void( bool )> then );
  void confirmSystemClock();
  /** @brief CoreServices::startConsoleServer() on Core's side; then gets the error, empty when the console runs. config's passwords go no further than the server. */
  void askStartConsole( const QString& name, const ConsoleServerConfig& config, QObject* context, std::function<void( QString )> then );
  /** @brief ConsoleFolderSetting::state(), the folder looked at again on Core's side; default-constructed before the services run. */
  void askConsoleFolder( QObject* context, std::function<void( ConsoleFolderState )> then );
  /** @brief ConsoleFolderSetting::choose() on Core's side. */
  void askChooseConsoleFolder( const QString& folder, QObject* context, std::function<void( ConsoleFolderState )> then );
  /** @brief ConsoleFolderSetting::forget() on Core's side. */
  void askForgetConsoleFolder( QObject* context, std::function<void( ConsoleFolderState )> then );
  /** @brief CoreServices::stopConsoleServer() on Core's side. */
  void stopConsole();
  // The chat archives and the 5.x import: CoreClientArchive.cpp. Each reaches ServiceHost on Core's side, and does nothing where Core runs without one.
  /** @brief ChatArchiveService::loadContent(); chatArchiveContentLoaded() follows. */
  void loadChatArchiveContent( const QUuid& archive_id );
  /** @brief ChatArchiveService::remove(); chatArchivesChanged() then chatArchiveRemoved() follow. */
  void removeChatArchive( const QUuid& archive_id );
  void raiseSystemNotification( const TranslatableText& text );
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  /**
   * @brief ServiceHost::importLegacyInstallation( folder ) once the saved data is loaded; then gets its report, the error "not started" before.
   *
   * **Deliberately an ask that waits on Core's side**: the import reads the
   * old files and waits for the database there, up to its own bound, and
   * the interface only shows that it is under way.
   */
  void askImportLegacyInstallation( const QString& folder, QObject* context, std::function<void( LegacyImportReport )> then );
  /** @brief The error of askImportLegacyInstallation()'s report before the saved data is loaded. */
  static constexpr QLatin1StringView c_legacyImportNotStarted{ "not started" };
  /**
   * @brief The first-start prefill from an old installation: its nickname and color over the defaults, then Core::importLegacyLocalProfile().
   *
   * On Core's side because the import is keyed by the local user's private
   * uuid, which never reaches the interface.
   * @param installation The old installation read at first start.
   * @param display_name_given True when `--display-name` was given: its name stays, and the old nickname is not written.
   */
  void prefillLocalProfileFromLegacy( const LegacyInstallation& installation, bool display_name_given );
#endif
  // The networks and the connection test: CoreClientNetwork.cpp. Each runs Core's call of the same name, or the one named.
  void setSearchDistance( SearchDistance distance );
  /** @brief FirewallWatcher::recheck(). */
  void recheckFirewall();
  /** @brief FirewallWatcher::readBeforeListening(). */
  void readFirewallBeforeListening();
  /** @brief Core::startConnectionTest(); then gets the test's id, null when refused, and the refusal's word. */
  void startConnectionTest( const HostEndpoint& endpoint, QObject* context, std::function<void( std::pair<QUuid, QString> )> then );
  // PresetMessageList's add(), update(), remove(), move() and sortByName(); a refusal by Core is said in the log.
  void addPresetMessage( const QString& name, const QString& text );
  void updatePresetMessage( VNumber preset_id, const QString& name, const QString& text );
  void removePresetMessage( VNumber preset_id );
  void movePresetMessage( VNumber preset_id, int position );
  void sortPresetMessagesByName();

  // The chats: CoreClientChats.cpp. Each posts Core's call of the same name.
  void setChatMuted( VNumber chat_id, bool muted );
  void setChatArchived( VNumber chat_id, bool archived );
  void clearChat( VNumber chat_id );
  void setKeepMessagesRule( MessageRetention::Rule rule );
  void setChatKeepMessagesRule( VNumber chat_id, std::optional<MessageRetention::Rule> rule );
  /** @brief Core::requestDueMessagesCount(): the request's id, answered by dueMessagesCounted(). */
  [[nodiscard]] QUuid requestDueMessagesCount( VNumber chat_id, MessageRetention::Rule rule );
  void setChatDraft( VNumber chat_id, const QString& text, const QUuid& reply_to );
  /**
   * @brief chat_id's draft as this side last wrote it, else the published one: what a composer opening the chat shows.
   *
   * **Deliberately not state() alone**: a write reaches the published state
   * a moment later, and a chat that changes window is closed in one and
   * opened in the other within that moment -- the new composer would show
   * the sentence without its last words, and then save it so.
   */
  [[nodiscard]] ChatDraft chatDraft( VNumber chat_id ) const;
  /** @brief Core::setChatDraft() with text and the reply the draft has on Core's thread: a draft saved for a chat not open, whose reply this side does not hold. */
  void setChatDraftText( VNumber chat_id, const QString& text );
  void flushChatDraft( VNumber chat_id );
  void markMessageRead( VNumber chat_id, const QUuid& message_uuid );
  void markChatRead( VNumber chat_id );
  void sendChatMessageAgain( const QUuid& message_uuid );
  void editChatMessage( const QUuid& message_uuid, const QString& text, const QList<QUuid>& mention_hints );
  void deleteChatMessageForEveryone( const QUuid& message_uuid );
  void forwardChatMessages( VNumber chat_id, const QList<ChatForwardItem>& items );
  void setMessageStarred( VNumber chat_id, const QUuid& message_uuid, bool starred );
  void markVoicePlayed( VNumber chat_id, const QUuid& message_uuid );
  void deleteMessageForMe( const QUuid& message_uuid );
  /** @brief Core::hidePublicSender(): a stranger's BEEPs over Bluetooth dropped until its key changes. */
  void hidePublicSender( const QByteArray& sender_key );
  /** @brief Core::blockVenue(): a business's announcements dropped, until unblocked; name kept for the list. */
  void blockVenue( const QByteArray& venue_key, const QString& name );
  void unpinMessage( VNumber chat_id );
  /** @brief Core::unpinMessage() when message_uuid is the chat's pinned message on Core's thread, else Core::pinMessage(): two taps in one turn pin and unpin. */
  void toggleMessagePinned( VNumber chat_id, const QUuid& message_uuid );
  void sendChatMessageReaction( const QUuid& message_uuid, const QString& emoji );
  void sendTypingIndicator( VNumber chat_id, ChatActivity activity );
  /** @brief Core::togglePollAnswer(): the tap judged on Core's own vote, so two taps before the answer build on each other. */
  void togglePollAnswer( const QUuid& message_uuid, quint8 answer_index );
  void closePoll( const QUuid& message_uuid );
  /**
   * @brief Core::requestChatHistory() under an id minted here and returned at once, before the request runs on Core's thread.
   *
   * **Deliberately minted here**: the caller guards on the id at once (one
   * page in flight); an id that came back as an answer would leave a turn
   * with none. The request, its cancel and the next request travel the
   * one posted queue in order. Exactly what Core refuses up front is
   * refused here (Core::takesChatHistoryRequest()): null, nothing posted.
   */
  [[nodiscard]] QUuid requestChatHistory( VNumber chat_id, VNumber oldest_message_id, int limit );
  /** @brief Core::requestChatHistoryUntil() as requestChatHistory(): the id minted here, null for what Core refuses up front (Core::takesChatHistoryUntilRequest()). */
  [[nodiscard]] QUuid requestChatHistoryUntil( VNumber chat_id, VNumber oldest_message_id, const QUuid& message_uuid );
  /** @brief Core::requestChatSearch() as requestChatHistory(): the id minted here, null for what Core refuses up front (Core::takesChatSearchRequest()). */
  [[nodiscard]] QUuid requestChatSearch( VNumber chat_id, const ChatTextSearch& search, VNumber before_message_id );
  /** @brief Core::cancelChatSearch(): queued after the search it cancels, before any request posted after it. */
  void cancelChatSearch( const QUuid& request_id );
  /**
   * @brief Core::sendChatMessage(); then gets nullopt when the message went, else why not (Core::lastDefaultChatRefusal(), None for a refusal of another kind).
   *
   * The new row reaches the interface by chatMessageAdded() before then
   * runs: the same turn, its signals first.
   */
  void sendChatMessage( VNumber chat_id, const QString& text, const QUuid& reply_to_message_uuid, VNumber reply_to_sender_id, const QString& reply_to_text_excerpt,
                        const ChatMessageAttachment& reply_to_attachment, const QList<QUuid>& mention_hints, QObject* context,
                        std::function<void( std::optional<DefaultChatRefusal> )> then );
  /** @brief Core::sendPresetMessage(); then as sendChatMessage()'s. */
  void sendPresetMessage( VNumber chat_id, VNumber preset_id, QObject* context, std::function<void( std::optional<DefaultChatRefusal> )> then );
  /** @brief Core::sendCode(); then as sendChatMessage()'s. */
  void sendCode( VNumber chat_id, const QString& code, const QString& language, QObject* context, std::function<void( std::optional<DefaultChatRefusal> )> then );
  /** @brief Core::sendPoll(); then gets nullopt when the poll went, else the rule it broke (None for a refusal of another kind). */
  void sendPoll( VNumber chat_id, const QString& question, const QStringList& answers, bool multiple_answers, QObject* context,
                 std::function<void( std::optional<SmartPollRules::Refusal> )> then );
  /** @brief Core::waitingMessagesIn() for then: computed from what Core still owes each recipient, never part of the published state. */
  void askWaitingMessagesIn( VNumber chat_id, QObject* context, std::function<void( WaitingMessages )> then );
  /** @brief Core::answerGroupInvitation(); then gets whether the answer went, false for an invitation expired or answered meanwhile. */
  void answerGroupInvitation( VNumber inviter_id, const GroupInvitation& invitation, bool accept, QObject* context, std::function<void( bool )> then );

  // The file transfers and voice notes: CoreClientTransfers.cpp. Each posts Core's call of the same name.
  void requestVoiceMessagePlaybackBytes( const QByteArray& content_hash );
  /** @brief Core::requestVaultAttachment(): answered by vaultAttachmentReady(). Safe from any thread. */
  void requestVaultAttachment( const QUuid& message_uuid );
  /** @brief Core::attachmentQualityFor(): whether a picture is reduced or converted before it is offered, and to what. */
  void askAttachmentQuality( VNumber chat_id, const QString& local_path, const QStringList& readable_mime_types, bool animated, bool converts_unreadable, QObject* context,
                             std::function<void( SmartAttachmentQuality::Verdict )> then );
  /** @brief Core::voiceNoteBitrateFor(): the rate a voice note for chat_id is recorded at. */
  void askVoiceNoteBitrate( VNumber chat_id, int configured_bitrate_bps, QObject* context, std::function<void( int )> then );
  /** @brief Core::sendFile(); then gets the offer's message id, null when Core offered nothing. */
  void sendFile( VNumber chat_id, const QString& local_path, bool reduced_for_bluetooth, QObject* context, std::function<void( QUuid )> then,
                 const std::optional<ForwardedAttachmentOrigin>& forwarded_from = std::nullopt, const QUuid& action_id = QUuid() );
  /** @brief Core::answerSameFileQuestion(). */
  void answerSameFileQuestion( const QUuid& action_id, VNumber chat_id, bool cancel_previous );
  /** @brief Core::findAttachmentForwardSource(): answered by attachmentForwardSourceAnswered(). */
  void findAttachmentForwardSource( VNumber chat_id, const QUuid& source_message_uuid );
  /** @brief Core::forwardVaultAttachment(); then gets the new message's id, null when Core offered nothing. */
  void forwardVaultAttachment( VNumber chat_id, const QUuid& source_message_uuid, VNumber forwarded_from_sender_id, const QString& forwarded_from_sender_name,
                               bool is_voice_message, QObject* context, std::function<void( QUuid )> then, const QUuid& action_id = QUuid() );
  void sendVoiceMessage( VNumber chat_id, const QString& local_path, qint64 duration_ms, const QByteArray& waveform );
  /** @brief Core::sendCreatedFile(): a file BeeBEEP made, from its bytes; then gets the offer's message id, null when Core offered nothing. */
  void sendCreatedFile( VNumber chat_id, const QString& file_name, const QByteArray& bytes, VaultKind kind, qint64 duration_ms, const QByteArray& waveform, bool reduced_for_bluetooth,
                        QObject* context, std::function<void( QUuid )> then, const std::optional<ForwardedAttachmentOrigin>& forwarded_from = std::nullopt, const QUuid& action_id = QUuid(),
                        const QString& original_path = QString() );
  void acceptFileTransfer( const QUuid& message_id );
  void rejectFileTransfer( const QUuid& message_id );
  void pauseFileTransfer( const QUuid& message_id, const QUuid& peer_uuid );
  void resumeFileTransfer( const QUuid& message_id, const QUuid& peer_uuid );
  /** @brief Core::retryFileTransfer(): a failed download asked again. */
  void retryFileTransfer( const QUuid& message_id );
  void cancelFileTransfer( const QUuid& message_id, const QUuid& peer_uuid );
  /** @brief Core::requestFileTransfers() for every active row; then gets the request's id, before its fileTransferListLoaded() can arrive (a later turn). */
  void requestFileTransfers( QObject* context, std::function<void( QUuid )> then );
  /** @brief Core::requestFileTransfers( message_id ): every row of one message, any state; then gets the request's id, before its fileTransferListLoaded() can arrive. */
  void requestFileTransfersOf( const QUuid& message_id, QObject* context, std::function<void( QUuid )> then );
  void requestAttachmentThumbnail( const QByteArray& content_hash );
  void storeAttachmentThumbnail( const QByteArray& content_hash, const QByteArray& thumbnail_bytes );

  // The plugin host: CoreClientPlugins.cpp. Each posts PluginHost's call of the same name.
  /** @brief PluginHost::endSession() with Reason::Ended: for everybody. */
  void endSession( const QUuid& session_id );
  void suspendSession( const QUuid& session_id );
  /** @brief PluginHost::setPluginTurnedOff(): a Mini App turned off (as if not installed) or on again. */
  void setPluginTurnedOff( const QString& plugin_id, bool turned_off );
  /** @brief PluginHost::setGamesTurnedOff(): all the games at once. */
  void setGamesTurnedOff( bool turned_off );
  void resumeSession( const QUuid& session_id );
  void startWithAccepted( const QUuid& session_id );
  /** @brief PluginHost::setSessionMuted() with the opposite of Core's own isSessionMuted(): two presses in one turn build on each other. */
  void toggleSessionMuted( const QUuid& session_id );
  void setSessionOption( const QUuid& session_id, const QString& option_id, bool on );
  /**
   * @brief PluginHost::invitableUsers() for then: every remote user with the verdict for plugin_id's mode_id, by name.
   *
   * **Deliberately an ask, not part of the state**: a verdict reads facts
   * Core keeps of each peer (its capabilities, the path, the invitations
   * pending), and no signal tells when one of them changes.
   */
  void askInvitableUsers( const QString& plugin_id, const QString& mode_id, QObject* context, std::function<void( QList<PluginInviteCandidate> )> then );
  /** @brief PluginHost::inviteVerdict() of each of user_uuids for every mode of every loaded plugin, for then: asked, as askInvitableUsers() is. */
  void askInviteVerdicts( const QList<QUuid>& user_uuids, QObject* context, std::function<void( PluginInviteVerdicts )> then );
  /** @brief Core::addContactsToGoOn() then PluginHost::startInviting(), one step; then gets its outcome, after the turn's state (the new record in it). */
  void startInviting( const QString& plugin_id, const QString& mode_id, const QList<QUuid>& invitees, QObject* context, std::function<void( PluginInviteOutcome )> then );
  /** @brief PluginHost::playAlone(); then gets the session's id (null when it could not open) and whether it ran already. */
  void playAlone( const QString& plugin_id, const QString& mode_id, QObject* context, std::function<void( std::pair<QUuid, bool> )> then );
  /** @brief PluginHost::answerInvitation(); then gets whether the answer went and, when not, whether the invitation was over (expired on Core's clock, ended, or started without this side). */
  void answerPluginInvitation( const QUuid& inviter_uuid, const PluginInvitation& invitation, bool accept, QObject* context, std::function<void( std::pair<bool, bool> )> then );
  /** @brief PluginHost::invokeSessionMethod(): one of session_id's state object's own Q_INVOKABLEs by name; then gets its value or why nothing was called. */
  void askInvokeSession( const QUuid& session_id, const QString& name, const QVariantList& args, QObject* context, std::function<void( PluginInvokeResult )> then );
  /** @brief PluginHost::findPlugin() for then: the factory a session's GUI part is made by, on the GUI thread (PluginInterface::createGuiPart()); null when not loaded. */
  void askPluginInterface( const QString& plugin_id, QObject* context, std::function<void( PluginInterface* )> then );
  /** @brief PluginHost::deliverGuiPartMessage(): a value from session_id's GUI part, posted in the order sent. */
  void sendToSession( const QUuid& session_id, const QVariant& value );
  /** @brief PluginHost::setMakesGuiParts(): the interface makes its sessions' GUI parts from now on, or no longer. */
  void setMakesGuiParts( bool makes );
  /** @brief PluginHost::setMicrophoneMissing(): this interface lists no microphone, or lists one again. */
  void setMicrophoneMissing( bool missing );
  /** @brief PluginHost::setChosenAudioDevices(): the person's microphone and speaker ids (empty: the system's default), for a call. */
  void setChosenAudioDevices( const QByteArray& microphone_id, const QByteArray& speaker_id );

signals:
  /** @brief A publication's state is in place, before its signals are re-emitted. */
  void stateReplaced();

  /**
   * @brief Core held its turns while this side took no post, and the state is now the newest: emitted once, before what the hold kept replays.
   *
   * A listener of a Pictured signal catches up here, from previous (the
   * state it last saw) to state() -- a diff, never a reset, and what the
   * missed events meant for a person derived once. Not emitted for an
   * ordinary publication.
   */
  void pictureApplied( const CoreState& previous );

  // Users and groups: CoreClientUsers.cpp. Each as Core's signal of the same name.
  void savedDataLoaded();
  void userConnected( VNumber user_id );
  void userDisconnected( VNumber user_id );
  void userUpdated( VNumber user_id );
  void userRemoved( VNumber user_id );
  void groupUpdated( VNumber group_id );
  void groupJoined( VNumber group_id );
  void userBlockedChanged( const QUuid& user_uuid, bool blocked );
  void userNotRespondingChanged( VNumber user_id, bool is_not_responding );
  void userRelayHopChanged( VNumber user_id );
  void userSightChanged( VNumber user_id );
  void nearbyHeard( const QUuid& uuid, VNumber user_id );
  void nearbyLost( const QUuid& uuid, VNumber user_id );
  void userTransportChanged( VNumber user_id );
  void defaultChatReachChanged( int reach );
  void legacyPeersChanged(); /**< Never emitted in a build without the 5.x bridge. */
  void firstKeysToConfirmChanged(); /**< Core::firstKeysToConfirmChanged(); never emitted in a build without the 5.x bridge. */
  void circlesChanged();
  /** @brief Core::officeChanged(), after the state that holds it: the master, the circles' pause or the lock. */
  void officeChanged();
  void joinedNetworksChanged();  /**< LocalNetworks::joinedNetworksChanged(). */
  void e2eIdentityMismatchDetected( VNumber user_id, const QByteArray& new_key, TrustSource source );
  void e2eIdentityUpdateRejected( VNumber user_id, TrustSource source );
  void e2eIdentityKeyChanged( VNumber user_id );
  void hostNotFound( const QString& host_name );
  void manualHostLookedUp( const QString& host_name, const NetworkAddress& network_address );
  void manualDialUnanswered( const NetworkAddress& network_address );
  void manualDialRefused( const NetworkAddress& network_address );

  // The application's own: CoreClientApp.cpp. Each as Core's signal of the same name.
  void onlineStateChanged( bool is_online ); /**< NetworkMonitor::onlineStateChanged(). */
  void searchStarted();
  void searchCompleted();
  void searchProgressChanged();
  void bluetoothSearchProblemChanged();
  void localListenPortChanged();
  void connectionProblemsChanged( const QString& interface_name, bool has_problems );
  void defaultChatSendingChanged( bool allowed, int online_users_peak, const QString& reason );
  void maxDefaultChatTextBytesChanged( int max_bytes );
  void keepaliveConfigChanged( const KeepaliveConfig& keepalive_config );
  void defaultChatConfigChanged( const DefaultChatConfig& default_chat_config );
  void inactiveUserDaysChanged( int days );
  void groupMemberDaysChanged( int days );
  void inactiveUsersSwept( const QList<VNumber>& hidden_ids, const QList<VNumber>& erased_ids, int days );
  void notificationRaised( const Notification& notification );
  void databaseAvailabilityChanged();
  void databaseRetryRefused();
  /** @brief Core::databaseNewKeysSetAside(). */
  void databaseNewKeysSetAside( bool done );
  /** @brief Core::backupExportProgress(). */
  void backupExportProgress( BackupExport::Step step, int percent );
  /** @brief Core::backupExportFinished(). */
  void backupExportFinished( BackupExportResult result, qint64 needed_bytes );
  void identityAvailabilityChanged();
  void dataFolderAccessChanged();
  void settingsFileAccessChanged();
  void setAsideEntriesChanged();
  void dataFolderPrivacyChanged();
  void localNetworkUnreachableChanged();
  void legacyOwnProfileSeen();
  void networkStartProblemChanged();
  void lowDiskSpaceChanged();
  void cacheAvailabilityChanged(); /**< Core::cacheAvailabilityChanged(). */
  void newerVersionChanged(); /**< Core::newerVersionChanged(). */
  void identityInUseElsewhere( const QString& where, IdentityInUseKind kind ); /**< Core::identityInUseElsewhere(). */
  void identityInUseChanged(); /**< Core::identityInUseChanged(): state().app().identityInUsePlace() is the new value. */
  void separateIdentityReady( bool ready ); /**< Core::separateIdentityReady(). */
  void clockStateChanged( bool looks_wrong, const QString& violated_floor, const QDateTime& system_clock_now, const QDateTime& floor_value );
  void presetMessagesChanged(); /**< PresetMessageList::presetMessagesChanged(). */
  void consoleFactsChanged();   /**< CoreServices::consoleFactsChanged(); never emitted where Core runs without the services. */

  // The chat archives and the 5.x import: CoreClientArchive.cpp. Never emitted where Core runs without ServiceHost.
  void chatArchivesChanged(); /**< ChatArchiveService::archivesChanged(): the state's chatArchives() is the new list. */
  void chatArchiveContentLoaded( const QUuid& archive_id, const ChatArchiveContent& content, const QHash<QByteArray, QByteArray>& thumbnails, bool ok );
  void chatArchiveRemoved( const QUuid& archive_id, bool ok );
  void chatArchiveImportFinished( const ChatArchiveImportResult& result );
  void serviceNetworkReady( bool started_successfully ); /**< ServiceHost::networkReady(). */

  // The networks and the connection test: CoreClientNetwork.cpp. Each as Core's signal of the same name, or the one named.
  void firewallVerdictChanged(); /**< FirewallWatcher::verdictChanged(). */
  void unansweredRunAddressesChanged(); /**< Core::unansweredRunAddressesChanged(). */
  void announceConfigChanged( const AnnounceConfig& announce_config );
  void addedAddressesChanged();
  void searchDistanceChanged( SearchDistance distance );
  void connectionTestStepsChanged( const QUuid& test_id );
  void connectionTestFinished( const QUuid& test_id );
  // The settings: CoreClientApp.cpp. Each as Core's signal of the same name.
  void searchMechanismsChanged();
  void bonjourEnabledChanged( bool enabled );
  void bluetoothAlwaysOnSettingsChanged();

  /** @brief Relays Core::secureDeleteChanged(). */
  void secureDeleteChanged();
  void downloadFolderChanged();
  void preferIPv6Changed( bool prefer_ipv6 );
  /** @brief Core::minimumPasswordProtectionChanged(), the settings rebuilt first. */
  void minimumPasswordProtectionChanged();
  void shareModesChanged();
  /** @brief Core::ownPresenceStatusChanged(), the settings rebuilt first. */
  void ownPresenceStatusChanged();
  /** @brief Core::awayAfterMinutesChanged(), the settings rebuilt first. */
  void awayAfterMinutesChanged();
  void legacyBridgeEnabledChanged( bool enabled ); /**< Never emitted in a build without the 5.x bridge. */
  void notificationsEnabledChanged( bool enabled );
  void notificationSoundEnabledChanged( bool enabled );
  /** @brief Core::beepSoundChanged(), the settings rebuilt first. */
  void beepSoundChanged();
  void windowAlertEnabledChanged( bool enabled );
  void windowShownOnMessageChanged( bool shown );
  void newMessagesBarEnabledChanged( bool enabled );

  // The file transfers and voice notes: CoreClientTransfers.cpp. Each as Core's signal of the same name.
  void voiceMessagePlaybackBytesReady( const QByteArray& content_hash, const QByteArray& plaintext_bytes, bool ok );
  void vaultAttachmentReady( const QUuid& message_uuid, VaultKind kind, const QByteArray& bytes, bool ok );
  void fileTransferListLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );
  void chatHistoryFileTransfersLoaded( const QUuid& request_id, const QList<FileTransferRecord>& records );
  void fileTransferRecordChanged( const FileTransferRecord& record );
  void fileTransferStateChanged( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state, FileTransferHold held_by = FileTransferHold::None );
  void fileTransferRejected( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason );
  void fileTransferSourceEnded( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason );
  void fileTransferUnavailable( const QUuid& message_id, const QUuid& peer_uuid );
  void fileTransferSaveFailed( const QUuid& message_id, const QUuid& peer_uuid, const QString& folder );
  void fileTransferProgress( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_transferred, FileSizeType total_bytes );
  void fileTransferRecordRemoved( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction );
  void fileTransferWarning( VNumber chat_id, const TranslatableText& text );
  void fileTransferSameFileAsked( const QUuid& action_id, VNumber chat_id, const QString& chat_name, const QStringList& file_names );
  void fileTransferOfferHeld( const QUuid& message_id );
  void fileTransferError( const QUuid& message_id, VNumber chat_id, const TranslatableText& reason );
  void attachmentForwardSourceAnswered( VNumber chat_id, const AttachmentForwardSource& source );
  void attachmentThumbnailReady( const QByteArray& content_hash, const QByteArray& thumbnail_bytes, bool ok );

  // The chats: CoreClientChats.cpp. Each as Core's signal of the same name.
  void chatMutedChanged( VNumber chat_id, bool muted );
  void chatArchivedChanged( VNumber chat_id, bool archived );
  void unreadCountChanged( VNumber chat_id, int unread_count );
  void unreadMentionCountChanged( VNumber chat_id, int unread_mention_count );
  void waitingMessagesChanged( VNumber chat_id );
  void chatDraftChanged( VNumber chat_id );
  void chatMessageAdded( const ChatMessage& message );
  void chatMessageReactionChanged( VNumber chat_id, const QUuid& message_uuid, VNumber message_sender_id, VNumber reactor_id, const QString& emoji, bool is_removal, const QDateTime& at );
  void chatMessageEdited( VNumber chat_id, const QUuid& message_uuid, const QString& text, const QList<ChatMention>& mentions, bool mentions_me, const QDateTime& edited_at, const QDateTime& change_shown_at );
  void chatMessageDeleted( VNumber chat_id, const QUuid& message_uuid, VNumber sender_id, const QDateTime& deleted_at, const QDateTime& change_shown_at );
  void chatMessageReceiptChanged( VNumber chat_id, const QUuid& message_uuid, VNumber recipient_id, ChatMessage::ReceiptState state,
                                  const QDateTime& at, ChatMessageReceiptReason reason, const ChatMessageReceiptSummary& summary );
  void chatCleared( VNumber chat_id );
  void chatMessagesExpired( VNumber chat_id, const QList<QUuid>& message_uuids );
  void keepMessagesRulesChanged();
  void dueMessagesCounted( const QUuid& request_id, qint64 count );
  void chatMerged( VNumber from_chat_id, VNumber to_chat_id );
  void chatHistoryLoaded( const QUuid& request_id, const QList<ChatMessage>& messages );
  void chatSystemLineAdded( const ChatMessage& line );
  void groupAcceptancePersistRequested( const GroupAcceptance& acceptance );
  void groupAcceptanceRemovalRequested( const QUuid& group_uuid );
  void chatSearchFound( const QUuid& request_id, const QList<QUuid>& message_uuids );
  void chatSearchFinished( const QUuid& request_id );
  void pinnedMessageChanged( VNumber chat_id, const QUuid& message_uuid );
  void typingStateChanged( VNumber chat_id, VNumber sender_id, ChatActivity activity );
  void chatMessagesMarkedRead( VNumber chat_id, const QList<QUuid>& message_uuids, const QDateTime& at );
  void chatMessageRecipientsWithdrawn( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, ChatMessageWithdrawalReason reason );
  void chatPollVoteChanged( VNumber chat_id, const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at );
  void chatPollClosed( VNumber chat_id, const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
                       const QList<ChatPollElector>& absentees, bool record_known );
  void chatMessageReactionPendingChanged( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, bool is_removal, bool starts_waiting );
  void chatMessageStarredChanged( VNumber chat_id, const QUuid& message_uuid, bool starred );
  void messageDeleteRequested( const QUuid& message_uuid );
  void chatMessageChangeMissedLegacyPeers( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& legacy_peer_ids, bool is_delete );
  void chatMessageVoicePlayed( VNumber chat_id, const QUuid& message_uuid );
  /** @brief Core::chatMessageVoiceConverted(), relayed: a 5.x's voice note kept as Opus. */
  void chatMessageVoiceConverted( const QUuid& message_uuid, const ChatMessageAttachment& converted );
  void chatMessageCallLengthWritten( VNumber chat_id, const QUuid& message_uuid, qint64 msecs );

  // The plugin host: CoreClientPlugins.cpp. Each as PluginHost's signal of the same name.
  void registryChanged();
  void sessionStarted( const PluginSession& session );
  void sessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason );
  void sessionSuspended( const QUuid& session_id );
  void inviteReceived( const ChatMessage& message, const QString& auto_answer );
  void loadNoticeAdded( const PluginLoadNotice& notice );
  void loadNoticesRemoved();
  void invitingStarted( const QUuid& session_id );
  void inviteAnswered( const QUuid& session_id, const QUuid& user_id, PluginInviteRecord::State state );
  void participantPresenceChanged( const QUuid& session_id, const QUuid& participant, bool online );
  void sessionMutedChanged( const QUuid& session_id );
  void sessionOptionChanged( const QUuid& session_id, const QString& option_id );
  /** @brief PluginHost::dataWaitingForSession(), with PluginHost::isWaitingDataNews() as it stood at the emission: is_news. */
  void dataWaitingForSession( const QUuid& session_id, const QUuid& from, bool is_news );
  void notificationRequested( const QUuid& session_id, const QString& plugin_id, const QString& title, const QString& text );
  /** @brief PluginHost::guiPartMessage(), queued as it comes: bulk data for a GUI part, never waiting for a publication. */
  void guiPartMessage( const QUuid& session_id, const QVariant& value );

private:
  /** @brief Posts work to Core's thread, counted as in flight until it ran there. */
  void postToCore( std::function<void( Core& )> work );

  /** @brief A publication arrives: applied at once, or queued in the jitter mode. */
  void receive( const CorePublication& publication );

  /** @brief The three steps: the state, the signals, the answers -- in the order Core produced the last two. */
  void apply( const CorePublication& publication );

  /** @brief The jitter mode: applies the oldest queued publication, and waits again for the next. */
  void applyDelayed();

  // One function per domain, each in CoreClient<Domain>.cpp.
  void relayUsers();
  void relayApp();
  void relayChats();
  void relayPlugins();
  void relayTransfers();
  void relayNetwork();
  void relayArchive();

  /** @brief post(), and domain rebuilt at the turn's end though Core may change it without a signal. */
  void postChanging( CorePublisher::Domain domain, std::function<void( Core& )> change );

  /** @brief ask(), and domain rebuilt at the turn's end though Core may change it without a signal. */
  template<typename T>
  void askChanging( CorePublisher::Domain domain, std::function<T( Core& )> compute, QObject* context, std::function<void( T )> then );

  Core& m_core;
  CorePublisher& m_publisher;
  std::shared_ptr<const CoreState> mp_state; /**< Replaced on this thread alone, under m_stateMutex: state() reads it here unlocked. */
  mutable QMutex m_stateMutex;               /**< For sharedState(), which another thread may call. */
  quint64 m_appliedSequence{ 0 };

  /** @brief A draft on its way to Core: dropped once the published state holds it, unless another was written since. */
  struct DraftOnItsWay
  {
    ChatDraft draft;
    quint64 write{ 0 };
  };
  void keepDraftUntilPublished( const ChatDraft& draft, std::function<void( Core& )> change );
  QHash<VNumber, DraftOnItsWay> m_draftsOnTheirWay;
  quint64 m_draftWrites{ 0 };

  /** @brief Shared with each piece of posted work, which may finish after this object is gone. */
  std::shared_ptr<std::atomic<int>> mp_postsInFlight;
  QList<QMetaObject::Connection> m_relays;
  std::optional<QRandomGenerator> m_jitter; /**< Set in the jitter mode alone. */
  QList<CorePublication> m_delayed;         /**< The jitter mode's publications waiting, oldest first. */
  QTimer m_jitterTimer;
};

inline const CoreState& CoreClient::state() const noexcept { return *mp_state; }
inline quint64 CoreClient::appliedSequence() const noexcept { return m_appliedSequence; }

template<typename T>
void CoreClient::ask( std::function<T( Core& )> compute, QObject* context, std::function<void( T )> then )
{
  CorePublisher* publisher = &m_publisher;
  const QPointer<QObject> guard( context );
  const bool guarded = context != nullptr;
  postToCore( [ publisher, compute = std::move( compute ), guard, guarded, then = std::move( then ) ]( Core& core )
  {
    T answer = compute( core );
    publisher->appendAnswer( [ guard, guarded, then, answer = std::move( answer ) ]()
    {
      if( !guarded || guard )
        then( answer );
    } );
  } );
}

template<typename T>
void CoreClient::askChanging( CorePublisher::Domain domain, std::function<T( Core& )> compute, QObject* context, std::function<void( T )> then )
{
  CorePublisher* publisher = &m_publisher;
  ask<T>( [ publisher, domain, compute = std::move( compute ) ]( Core& core )
  {
    T answer = compute( core );
    publisher->markDirty( domain );
    return answer;
  }, context, std::move( then ) );
}

#endif // MM_CORECLIENT_H
