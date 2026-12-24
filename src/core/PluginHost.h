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


#ifndef MM_PLUGINHOST_H
#define MM_PLUGINHOST_H

#include "CoreTypes.h"
#include "DeliveryClass.h"
#include "PluginCapability.h"
#include "PluginConfig.h"
#include "PluginInvitation.h"
#include "PluginInvitationAnswer.h"
#include "PluginInviteCandidate.h"
#include "PluginInviteOutcome.h"
#include "PluginInvokeResult.h"
#include "PluginInviteRecord.h"
#include "PluginLoadNotice.h"
#include "PluginMissedAttempt.h"
#include "PluginOutboxEntry.h"
#include "PluginParticipant.h"
#include "PluginParticipantPath.h"
#include "PluginPolicy.h"
#include "PluginSession.h"
#include "PluginSessionControlPayload.h"
#include "PluginSessionOption.h"
#include "PluginSessionRuntime.h"
#include "RcFile.h"
#include "LiveChannelSendKey.h"
#include "LiveChannelTransportInterface.h"
#include "SendPriority.h"
#include "SmartPluginInvitePolicy.h"

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QList>
#include <QLoggingCategory>
#include <QObject>
#include <QString>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <optional>

class ChatMessage;
class Core;
class Message;
class PluginDataPayload;
class PluginInterface;
struct PluginMode;
class QThread;

/**
 * @class PluginHost
 * @brief The one place plugins meet BeeBEEP: the registry, the capability list, the sessions from the invite to the end, and every PluginData in or out.
 *
 * Owned by Core, built in Core's own constructor with a reference to it --
 * **not a singleton**: Core is the one object that knows the peers, and
 * the host asks it (User::status(), peerLinks(), the outbox, the chat
 * pipeline) rather than the other way round. Core keeps one case and a
 * handful of thin forwarders; the logic is here.
 *
 * **What it decides**: how each DeliveryClass leaves and what an incoming
 * PluginData must satisfy; the invite flow: the invitation and its answer
 * as chat messages, whom the inviter waits for, when the session starts
 * (Action::Start to each participant, acked by an Ack with sequence 0 and
 * re-posted like a Durable until then), busy answered by itself, **at
 * most one active live session**, any number of open ones; suspend and
 * resume of a persistent session; and what the record says of every
 * session it ever took part in. Whom a contact may be invited by is
 * SmartPluginInvitePolicy's verdict: this class states the facts to it.
 *
 * **Every container here is bounded**: one registered plugin per id; one
 * record per session this side took part in, an Ended one pruned
 * `[Plugins] endedSessionKeepDays` after its last change; one runtime per
 * Active session, with PluginSessionRuntime's own bounds inside.
 */
class PluginHost : public QObject
{
  Q_OBJECT
public:
  explicit PluginHost( Core& core, QObject* parent = nullptr );
  ~PluginHost() override;

  // Configuration

  /** @brief The tunable numbers. */
  [[nodiscard]] inline const PluginConfig& config() const noexcept;
  void setConfig( const PluginConfig& config );

  /**
   * @brief The monotonic clock the deadlines and retries are measured on: Core's, injected so a test can move it.
   *
   * A live channel takes it only in the inline mode (setLiveChannelThreaded( false )), where its worker runs on this thread; on the live
   * channel thread the worker keeps its own monotonic clock, since every timestamp it compares is its own and it reads nothing of Core's.
   */
  void setMonotonicClock( std::function<qint64()> now_msecs );

  /** @brief Test seam: what makes a LiveChannel's socket; a real UdpLiveChannelTransport by default. */
  void setLiveChannelTransportFactory( std::function<std::unique_ptr<LiveChannelTransportInterface>()> factory );

  /** @brief Test seam: where a LiveChannel's keys come from; QRandomGenerator::system() by default. */
  void setLiveChannelKeySource( LiveChannelSendKey::KeySource key_source );

  /** @brief Test seam: false runs every LiveChannel's worker on this object's thread, every call direct (a test's injected clock); true, the default, on the one LiveChannelThread. */
  void setLiveChannelThreaded( bool threaded );

  /**
   * @brief The administrator's switch (RcPolicy::pluginPolicy()), the loader's copy of it too.
   *
   * The loader never opens a disabled category's library; the host is the last line: registerPlugin() refuses one
   * whoever brings it (`--test-plugin` included), and an invitation to a plugin not here whose category is disabled is
   * answered unavailable with nothing shown (isInvitationSuppressed()) -- one to a game stays in the chat, answered the same.
   */
  void setPolicy( const PluginPolicy& policy );
  [[nodiscard]] inline const PluginPolicy& policy() const noexcept;

  /** @brief True when an invitation to this plugin must be answered unavailable and shown to nobody: plugins disabled altogether, or its category disabled and the plugin not registered here; never one to a game. Core asks before saving or counting the message; the UI hides an older bubble by the same rule. */
  [[nodiscard]] bool isInvitationSuppressed( const PluginInvitation& invitation ) const;

  /** @brief Core dropped a suppressed invitation from user_id before saving it: the answer Unavailable goes out at once, pluginInvitesSuppressed counts it, nothing is signalled. */
  void answerSuppressedInvitation( VNumber user_id, const PluginInvitation& invitation );

  /** @brief True when a received missed attempt must be shown to nobody: the invitation's rule (isInvitationSuppressed()) -- Core acknowledges it and saves nothing. */
  [[nodiscard]] bool isMissedAttemptSuppressed( const PluginMissedAttempt& attempt ) const;

  /**
   * @brief True for a received row a ring folds into its call's one row: the invitation of a mode that rings here, an answer to such a session of ours.
   *
   * **Read as it arrives, never unread**: the ringing interface is the
   * invitation's notification, the call's badge or its missed attempt
   * the row the chat shows -- the attempt alone counts, once. Core stores
   * such a row Read for the local user and does not count it; no read
   * receipt goes back for it (the person did not read it: the ring
   * did its work). A mode or session unknown here is not one.
   * @param message The received message, its sender another user.
   */
  [[nodiscard]] bool isReadOnArrival( const ChatMessage& message ) const;

  /** @brief How many non-contacts' last notified lines are remembered now (writeNonContactLine()): never more than its bound. */
  [[nodiscard]] qsizetype nonContactLinesRemembered() const noexcept { return m_nonContactLineAt.size(); }

  /**
   * @brief Claims session_id's one missed-attempt row in this run; false when it is claimed already.
   *
   * **One row per attempt**: every row of an attempt carries the uuid its
   * session and its invitee derive (PluginMissedAttempt::messageUuidFor()), so the
   * database keeps one across restarts; this claim covers the run, while
   * a first copy may still be on its way to the disk. Kept in memory for
   * endedSessionKeepDays.
   */
  [[nodiscard]] bool claimMissedAttempt( const QUuid& session_id );

  /**
   * @brief True when an attempt of user_uuid, no contact of ours, may be notified now: the first within `nonContactAttemptLineSecs`; false, counted, for the others.
   *
   * **The one window for both ways an attempt arrives**: a call that comes
   * here, its line written by this host (writeNonContactLine()), and a missed
   * attempt its caller sends by itself, which any build can do without calling.
   */
  [[nodiscard]] bool takeNonContactNotice( const QUuid& user_uuid );

  /** @brief A refusal the loader wants the user to know about once: kept (loadNotices()), loadNoticeAdded(). Nothing is raised at load time: no GUI listens yet. */
  void addLoadNotice( const PluginLoadNotice& notice );

  /** @brief Takes off the list the notices of folder or of anything inside it (the folder was removed: nothing is left to say of it); loadNoticesRemoved() when there were some. @return How many went. */
  int removeLoadNotices( const QString& folder );

  /** @brief Every notice added since the start, in order -- what the UI shows once when it comes up and `list_plugins` lists. The one list: the loader's notices() reads it. Bounded by the plugin folders' contents. */
  [[nodiscard]] inline const QList<PluginLoadNotice>& loadNotices() const noexcept;

  /** @brief A plugin the rc policy skips in silence, but that a console check must be able to see (list_plugins' `skipped`): never a notice. */
  void addSkippedPlugin( const PluginLoadNotice& skipped );
  /** @brief What addSkippedPlugin() collected this run. */
  [[nodiscard]] inline const QList<PluginLoadNotice>& skippedPlugins() const noexcept;

  // The registry

  /**
   * @brief Adds a plugin; false for a null plugin, an empty id, no mode, or an id already registered.
   *
   * The plugin stays owned by its loader, **which unregisters it before Core goes away**: the host deletes the
   * sessions it holds when it is destroyed, and a session object is the plugin's code. The capability list changes,
   * so the local UserPreferences are updated and announced.
   */
  bool registerPlugin( PluginInterface* plugin );

  /** @brief Whether a plugin with manifest would be registered: every check registerPlugin() makes but the id already taken -- what a manifest replacing a registered one in place must pass too. */
  [[nodiscard]] bool isRegistrable( const PluginManifest& manifest ) const;

  /**
   * @brief The registered plugin_id's manifest changed in place (a newer copy of a bundle, PluginLoader): the capability list is
   * announced again and registryChanged() emitted. **Its sessions are untouched** -- each keeps what it read at its start, the next
   * one starts on the new manifest; never through unregisterPlugin(), which ends them for every participant.
   */
  void pluginChanged( const QString& plugin_id );

  /** @brief The version of the Mini App \p id, turned off or not; 0 when it is not here, or is not a Mini App. */
  [[nodiscard]] quint32 miniAppVersion( const QString& id ) const;
  /** @brief The icon's PNG of the Mini App \p id, turned off or not; empty when it is not here, is not a Mini App or brings none. */
  [[nodiscard]] QByteArray miniAppIconPng( const QString& id ) const;

  /**
   * @brief Where the registered plugin_id came from: its folder, or ":static" for one linked into the executable -- what `list_plugins` shows.
   *
   * Said by the loader once it registered the plugin; a plugin registered directly (`--test-plugin`, a test) has none. Ignored for an id not registered.
   */
  void setPluginOrigin( const QString& plugin_id, const QString& origin );
  /** @brief What setPluginOrigin() said for plugin_id; empty when nothing was said or the id is not registered. */
  [[nodiscard]] QString pluginOrigin( const QString& plugin_id ) const;

  /** @brief Says whether the registered plugin_id passed a signature check under BeeBEEP's plugin key (or came inside the app, signed with it as a whole); said by the loader, like its origin. Ignored for an id not registered. */
  void setPluginSigned( const QString& plugin_id, bool is_signed );
  /** @brief What setPluginSigned() said for plugin_id; false when nothing was said or the id is not registered. */
  [[nodiscard]] bool isPluginSigned( const QString& plugin_id ) const;

  /** @brief The data folder's `plugins/`, where a Mini App from a file is installed (MiniAppInstaller says it at its start); empty: none. */
  void setInstallFolder( const QString& folder );
  /** @brief True when the registered plugin_id's origin is a direct child of setInstallFolder()'s folder: put there from a file, so it may be uninstalled. */
  [[nodiscard]] bool isInstalledFromFile( const QString& plugin_id ) const;
  /** @brief True when folder is a real folder (no link), a direct child of setInstallFolder()'s folder as written (no ".."), no dot-folder, with no plugin registered from it: one the loader refused, which may be removed. */
  [[nodiscard]] bool isRemovableFolder( const QString& folder ) const;

  /** @brief Removes the plugin with plugin_id; its open sessions end with Reason::Unavailable. False when unknown. */
  bool unregisterPlugin( const QString& plugin_id );

  /**
   * @brief The application is quitting: from now on a plugin going changes no announced capability and sends nothing.
   *
   * **Deliberately one switch, before the plugins are unloaded**: each
   * unregister used to re-announce the local preferences to every online
   * peer, three times within a millisecond just before the Bye, and a peer
   * could read "no calls" for an instant before it read the departure. The
   * Bye says it all. An unload or a turn-off while the application runs
   * still announces. Never turned back off: a quit does not come back.
   */
  void beginQuit() noexcept { m_quitting = true; }

  /**
   * @brief The ids a person turned off, read from their settings before the loader registers anything: each is registered turned off.
   *
   * Replaces what was said before; a registered plugin's state is not changed by it (setPluginTurnedOff() does that).
   */
  void setTurnedOffIds( const QSet<QString>& plugin_ids );

  /**
   * @brief Turns the registered plugin_id off (or on again): off, it is **as if not installed** -- absent from plugins(),
   * findPlugin() and capabilities(), so from every list and menu, the announcement and an invitation's answer (`Unavailable`).
   *
   * **Deliberately still registered**: its loader keeps it, its origin and signature stay known, a newer copy still replaces it in
   * place, and turning it on again needs no new scan. Turning off ends its sessions under way (inviting, active, suspended) for
   * everybody, as an uninstall does. The capability list is announced again, registryChanged() and pluginTurnedOffChanged() emitted.
   * @param plugin_id The registered plugin's id; an unregistered one is refused.
   * @param turned_off True to turn it off, false to turn it on again.
   * @param sessions_ended When given, set to how many sessions turning off ended (0 when nothing changed, or on turning on).
   * @return False for an id not registered, or already in that state.
   */
  bool setPluginTurnedOff( const QString& plugin_id, bool turned_off, int* sessions_ended = nullptr );
  /** @brief True when the registered plugin_id is turned off, by itself (setPluginTurnedOff()) or with all the games. */
  [[nodiscard]] bool isPluginTurnedOff( const QString& plugin_id ) const;
  /**
   * @brief Turns all the games off (or on again) at once: each is as if not installed, as one turned off by itself.
   *
   * **Beside each one's own state, never over it**: a game the person had turned off alone is still off when the games are on
   * again, and one registered meanwhile is off with the rest. Turning off ends the games' sessions under way for everybody.
   * The capability list is announced again, registryChanged() and gamesTurnedOffChanged() emitted.
   * @param turned_off True to turn them off, false to turn them on again.
   * @param sessions_ended When given, set to how many sessions turning off ended.
   * @return False when already in that state.
   */
  bool setGamesTurnedOff( bool turned_off, int* sessions_ended = nullptr );
  /** @brief setGamesTurnedOff()'s state: the person's switch alone, never the policy's word. */
  [[nodiscard]] bool areGamesTurnedOff() const noexcept { return m_gamesTurnedOff; }
  /** @brief Every registered plugin, on or off, in registration order. */
  [[nodiscard]] QList<PluginInterface*> registeredPlugins() const;
  /** @brief The registered plugins turned off one by one, in registration order: what the Apps tab lists apart, to turn on again. No game while the games are all off. */
  [[nodiscard]] QList<PluginInterface*> turnedOffPlugins() const;

  /** @brief plugin_id's sessions not over -- inviting, active, put aside, live or not: what turning it off or uninstalling it ends. */
  [[nodiscard]] int sessionsUnderWay( const QString& plugin_id ) const;

  /** @brief Every registered plugin not turned off, in registration order. */
  [[nodiscard]] QList<PluginInterface*> plugins() const;

  /** @brief The plugin with plugin_id, or nullptr -- nullptr too for one turned off. */
  [[nodiscard]] PluginInterface* findPlugin( const QString& plugin_id ) const;
  /** @brief The registered plugin with plugin_id, turned off or not, or nullptr: for what must see it either way (the installer's version rule). */
  [[nodiscard]] PluginInterface* findRegisteredPlugin( const QString& plugin_id ) const;

  /** @brief What this node announces: one entry per registered plugin not turned off, id and version. */
  [[nodiscard]] QList<PluginCapability> capabilities() const;

  /** @brief Pushes capabilities() into the local UserPreferences when the list there differs -- done on every registry change, and again by Core::initializeLocalUser() once the local user is loaded (a plugin registered before that would otherwise be lost with the loaded preferences). */
  void announceCapabilities();

  // The invite flow

  /** @brief SmartPluginInvitePolicy's verdict on inviting user_uuid to plugin_id's mode_id, from the facts this side knows -- someone not a contact yet judged as once added by hand ("add and go on"); NoCapability for an unknown plugin or mode. */
  [[nodiscard]] SmartPluginInvitePolicy::Verdict inviteVerdict( const QString& plugin_id, const QString& mode_id, const QUuid& user_uuid ) const;

  /**
   * @brief Every remote user with its verdict for plugin_id's mode_id -- the participant picker's data; empty for an unknown plugin or mode.
   *
   * **Deliberately alphabetical**, as the participant pickers of WhatsApp
   * and Telegram: by display name in the application's language, case
   * ignored (NameCollator), the uuid deciding between equal names, so the
   * list never follows the order users happen to be stored in.
   */
  [[nodiscard]] QList<PluginInviteCandidate> invitableUsers( const QString& plugin_id, const QString& mode_id ) const;

  /**
   * @brief Puts a session together: the record (Inviting), one invitation in each invitee's private chat.
   *
   * Refused whole (a null sessionId) for an unknown plugin or mode, an invitee count outside the mode's players, a
   * live mode while a live session is active here, or when nobody can be invited; a single invitee the policy
   * refuses is listed in the outcome and the rest are invited. The session starts on the last acceptance (Start
   * to each, the plugin's onStarted() here).
   *
   * **A mode that rings is the pager's**: an invitee not reachable now gets no invitation but a missed attempt
   * (PluginMissedAttempt, Unreachable), delivered when it comes back -- it can never ring there; its seat is
   * Unavailable at once. When nobody else was invited the record ends at once (Unavailable) and the outcome keeps
   * its sessionId, so the caller reads "not reachable now" against it.
   */
  PluginInviteOutcome startInviting( const QString& plugin_id, const QString& mode_id, const QList<QUuid>& invitees );

  /** @brief Takes old_user's seat (declined, busy, unavailable or expired -- never pending or accepted) away and invites new_user to it -- the same user again, if wanted ("invite again" after an expiry); the outcome's sessionId is null when refused. */
  PluginInviteOutcome replaceParticipant( const QUuid& session_id, const QUuid& old_user, const QUuid& new_user );

  /**
   * @brief True when the inviter may start session_id with whoever accepted: nothing pending, a refused seat simply left out, accepted + 1 >= minPlayers (and, for a live mode, every accepted invitee online).
   *
   * **Deliberately allowed before every seat is settled**: otherwise a
   * table with one seat refused waits for the latest expiry -- up to seven
   * days for a correspondence mode -- for a replacement nobody will make.
   * The automatic start (every seat settled) is untouched; this is the
   * explicit "Start with these players".
   */
  [[nodiscard]] bool canStartWithAccepted( const QUuid& session_id ) const;

  /** @brief Starts session_id with whoever accepted (canStartWithAccepted()): launch() -- the runtime here, Start to each. False when it cannot start. */
  bool startWithAccepted( const QUuid& session_id );

  /**
   * @brief Answers an invitation received from inviter_uuid: the answer message in their private chat, and the record's state.
   *
   * The invitation is the block the received message carries (what the UI and the console hold); a record is made
   * from it when none exists (a live invite after a restart). False when it expired by our clock, when the record is
   * not waiting for our answer, when accepting a plugin or mode this side does not have, or when accepting a live mode
   * while a live session of the same plugin is active here.
   */
  bool answerInvitation( const QUuid& inviter_uuid, const PluginInvitation& invitation, bool accept );

  /**
   * @brief True while a session of a live mode (LiveTurnBased, RealTime) of plugin_id is Active here: one live session per plugin.
   *
   * **Deliberately per plugin, not per process**: a call and a screen share run side by side, two calls never -- the
   * host keeps that rule for every plugin, so none has to remember refusing a second session of its own.
   */
  [[nodiscard]] bool hasActiveLiveSession( const QString& plugin_id ) const;

  /**
   * @brief Ends every live session (a call, a screen share, a live table) user_uuid takes part in or is invited to: its key was replaced.
   *
   * Called by Core when a key change leaves user_uuid unconfirmed. **Deliberately live modes only**: a correspondence
   * game waits, its moves held like a text (SmartKeyChangeHold); a live one would carry the person's voice, screen
   * or play to whoever holds the new key, and no new one starts until the person confirms (the invite verdict,
   * answerInvitation(), openSession(), adoptSession()).
   * @return How many sessions ended.
   */
  int endLiveSessionsWith( const QUuid& user_uuid );

  /** @brief The session of a mode for one (SmartPluginInvitePolicy::isSoloMode()) of plugin_id running here; null when none: one such session per plugin, and Play again shows it. */
  [[nodiscard]] QUuid activeSoloSession( const QString& plugin_id ) const;

  /**
   * @brief Plays plugin_id alone: the session for one running here, else the one put aside (resumed), else a new one of mode_id.
   *
   * **One session for one per plugin, whatever its state**: a persistent
   * game for one quit while open is Suspended after a restart, and Play
   * then picks it up instead of opening a second beside it.
   * @param plugin_id A registered plugin.
   * @param mode_id Its mode for one, for a new session.
   * @param already_running Set to true when the session returned was running before the call (to be shown again); may be null.
   * @return The session's uuid; null when nothing could be opened or resumed.
   */
  QUuid playAlone( const QString& plugin_id, const QString& mode_id, bool* already_running = nullptr );

  // Sessions

  /**
   * @brief Starts a session on this side, everybody having agreed: the record, the plugin's session object, onStarted().
   *
   * The invite flow calls this on the last acceptance (then sends Start to each participant); a test calls it directly.
   * @param plugin_id A registered plugin.
   * @param mode_id One of its modes.
   * **A mode for one** (SmartPluginInvitePolicy::isSoloMode()) opens with nobody but the local user and nothing on the
   * wire: no invitation, no Start, no chat (chat_id is ignored); any other mode needs at least one other participant.
   * @param participants The other participants; the local user is added when absent. Empty for a mode for one.
   * @param chat_id The chat the session lives in: a CustomGroup's uuid, or null for the 1-to-1 chat of two participants.
   * @param session_id The uuid to use, or null to mint one.
   * @return The session's uuid; null when the plugin or mode is unknown, the participants do not fit the mode (others for a mode for one, nobody else for any other), a live session is already active here for a live mode, a session for one of the plugin already runs for a mode for one, or the plugin refused the session.
   */
  QUuid openSession( const QString& plugin_id, const QString& mode_id, const QList<QUuid>& participants, const QUuid& chat_id, const QUuid& session_id = QUuid() );

  /** @brief Starts a session this side was invited to, from the record the inviter's Start describes; false when the plugin, the mode or the record is not acceptable. */
  bool adoptSession( const PluginSession& record );

  /** @brief Ends a session for everybody: an End control to every other participant, onEnded() locally when it runs, the record Ended. Works on an Inviting or Suspended session too. False when unknown or already ended. */
  bool endSession( const QUuid& session_id, PluginSessionControlPayload::Reason reason );

  /** @brief Puts a persistent Active session aside: onSuspended(), the session object gone, the record Suspended, its Durable messages kept for the resume. False for a session that is not Active or not persistent. */
  bool suspendSession( const QUuid& session_id );

  /** @brief Runs a Suspended session again: a session object, onStarted() with the same participants, the pending Durable messages posted again, and (on the inviter's side) Start to each participant once more. False when not Suspended, the plugin missing, or a live session is active here for a live mode. */
  bool resumeSession( const QUuid& session_id );

  /** @brief The records of every session this side knows: Inviting, Active, Suspended, and Ended until pruned. */
  [[nodiscard]] QList<PluginSession> sessions() const;

  /** @brief The record of session_id; invalid when unknown. */
  [[nodiscard]] PluginSession session( const QUuid& session_id ) const;

  /**
   * @brief The invitations of a ringing mode that ring here now, oldest first: their records still Inviting, not past their expiry.
   *
   * **The ring is a fact, not only an event**: inviteReceived() may fire
   * before any interface listens -- the network starts before the window
   * attaches -- so the interface reads this at its start too. Expired by
   * the same rule the heartbeat closes them with (isOwnInvitationExpired()),
   * before the heartbeat ran.
   */
  [[nodiscard]] QList<ChatMessage> ringingInvitations() const;

  /**
   * @brief True when data held for session_id (dataWaitingForSession()) is news for the user -- "<name> made a move, resume the game".
   *
   * Only for a Suspended session of a correspondence mode that does not ring: the game set aside, whose next move waits for
   * the user to open it. **Deliberately never for a session waiting for its Start** (this side accepted, the Start on its way):
   * the inviter's first data may outrun the Start by a few milliseconds, and the session runs and gets it a moment later -- a
   * notice then would be about nothing. Nor for a live or ringing mode: everybody is at the table, or the call is being answered.
   */
  [[nodiscard]] bool isWaitingDataNews( const QUuid& session_id ) const;

  /**
   * @brief Who has data waiting for session_id, known here but not running: the senders dataWaitingForSession() named.
   *
   * **The state behind that one-time notice**, for whoever was not listening when it went out -- a console client that
   * connects after the start, or again. Filled by the first held arrival from each sender, emptied when the session starts
   * here or ends. Sorted, so two reads of one state compare equal.
   */
  [[nodiscard]] QList<QUuid> dataWaitingFrom( const QUuid& session_id ) const;

  /**
   * @brief The guests of session_id offered to continue it, their answer awaited: on the host's side of a resumable session (PluginMode::resumable), each came back without it.
   *
   * Sorted, so two reads of one state compare equal; empty when the session does not run here or nobody is offered.
   */
  [[nodiscard]] QList<QUuid> resumeOfferedTo( const QUuid& session_id ) const;

  /** @brief The local user's own uuid. */
  [[nodiscard]] QUuid localUserId() const;

  /** @brief The participants of session_id with their display names, the local user included; empty when unknown. */
  [[nodiscard]] QList<PluginParticipant> sessionParticipants( const QUuid& session_id ) const;
  /** @brief Who opened session_id (PluginHostInterface::inviterId()); null when unknown. */
  [[nodiscard]] QUuid sessionInviter( const QUuid& session_id ) const;

  /** @brief The session's state object (PluginSessionInterface::stateObject()) for an Active session_id, on Core's thread alone: the console reads it; nullptr otherwise. */
  [[nodiscard]] QObject* sessionStateObject( const QUuid& session_id ) const;
  /** @brief The mirrored values of session_id's state object as last read (PluginSessionStateWatch); empty when it does not run here or has none. */
  [[nodiscard]] QVariantMap sessionState( const QUuid& session_id ) const;
  /** @brief session_id's state object has a QObject* property the mirror leaves out. */
  [[nodiscard]] bool sessionStateHasObjects( const QUuid& session_id ) const;
  /** @brief Reads again the state of every session that notified since its last read; true when a mirrored value changed. At the turn's end, by CorePublisher. */
  bool refreshSessionStates();
  /** @brief Calls the Q_INVOKABLE name of session_id's state object (PluginSessionStateWatch::invoke()); a refusal when it does not run here. */
  [[nodiscard]] PluginInvokeResult invokeSessionMethod( const QUuid& session_id, const QString& name, const QVariantList& args );
  /** @brief session_id's plugin handed value to its GUI part (PluginHostInterface::sendToGuiPart()): guiPartMessage(), when it runs here. */
  void sendToGuiPart( const QUuid& session_id, const QVariant& value );
  /** @brief A value from session_id's GUI part, to PluginSessionInterface::onGuiPartMessage(); dropped when it does not run here. */
  void deliverGuiPartMessage( const QUuid& session_id, const QVariant& value );
  /** @brief The interface beside Core makes GUI parts from now on, or no longer (PluginHostInterface::makesGuiParts()); none by default. */
  void setMakesGuiParts( bool makes ) noexcept { m_makesGuiParts = makes; }
  [[nodiscard]] bool makesGuiParts() const noexcept { return m_makesGuiParts; }
  /**
   * @brief The interface beside Core lists no microphone (it says so again at each change); false by default.
   *
   * **Deliberately a fact the interface gives**: Core opens no audio device, and a headless BeeBEEP has no interface to
   * ask, so its invitations ring as before. While true, an invitation to a mode that needs the microphone is answered
   * NoMicrophone at once and written as a missed attempt: a ring whose only possible action is Decline wastes the
   * caller's wait and this person's attention, and they still learn someone called.
   */
  void setMicrophoneMissing( bool missing ) noexcept { m_microphoneMissing = missing; }
  [[nodiscard]] bool isMicrophoneMissing() const noexcept { return m_microphoneMissing; }
  /**
   * @brief The person's microphone and speaker as device ids (empty: the system's default), told by the interface.
   *
   * **The interface owns the choice** (its `[Audio]` settings): it tells
   * the host at its start and at each change, and the host keeps them for
   * PluginHostInterface::chosenAudioDeviceId(). With no interface beside
   * Core (headless, the relay) nothing is told and a call opens the
   * system's default.
   */
  void setChosenAudioDevices( const QByteArray& microphone_id, const QByteArray& speaker_id )
  {
    m_chosenMicrophoneId = microphone_id;
    m_chosenSpeakerId = speaker_id;
  }
  /** @brief What setChosenAudioDevices() told for input (the microphone) or the speaker; empty for the default. */
  [[nodiscard]] QByteArray chosenAudioDeviceId( bool input ) const { return input ? m_chosenMicrophoneId : m_chosenSpeakerId; }
  /** @brief How long session_id has run here, on the host's monotonic clock (the base its close takes, so the bar and the badge agree); -1 when it does not run here. */
  [[nodiscard]] qint64 sessionElapsedMsecs( const QUuid& session_id ) const;
  /** @brief Whether session_id runs here and has something to mute (PluginSessionInterface::canMute()). */
  [[nodiscard]] bool canMuteSession( const QUuid& session_id ) const;
  /** @brief Whether session_id runs here muted (PluginSessionInterface::isMuted()). */
  [[nodiscard]] bool isSessionMuted( const QUuid& session_id ) const;
  /** @brief A running session still owes user_uuid a Durable or Bounded datum, unacknowledged: what the host's tick sends again once they are online. O(running sessions x their pending). */
  [[nodiscard]] bool hasPendingDataFor( const QUuid& user_uuid ) const;
  /** @brief Mutes or unmutes session_id through its plugin, then sessionMutedChanged(); false when it runs nowhere here or has nothing to mute. */
  bool setSessionMuted( const QUuid& session_id, bool muted );
  /** @brief The switches session_id's mode offers (PluginMode::sessionOptions) while it runs here; empty otherwise. */
  [[nodiscard]] QList<PluginSessionOption> sessionOptions( const QUuid& session_id ) const;
  /** @brief Whether option_id is on in session_id (PluginSessionInterface::isSessionOptionOn()); false when it runs nowhere here or its mode has no such option. */
  [[nodiscard]] bool isSessionOptionOn( const QUuid& session_id, const QString& option_id ) const;
  /** @brief Turns option_id on or off in session_id through its plugin, then sessionOptionChanged(); false when it runs nowhere here or its mode has no such option. */
  bool setSessionOption( const QUuid& session_id, const QString& option_id, bool on );
  /**
   * @brief True while session_id runs here and this side captures its screen for it: a mode that captures the screen, opened here.
   *
   * What the sharing bar, the tray and the console read. **The inviter
   * is the one who captures** (PluginMode::capturesScreen): an invitee
   * of the same mode only receives, and sees no "you are sharing".
   */
  [[nodiscard]] bool isCapturingScreen( const QUuid& session_id ) const;

  /** @brief The session's LiveChannel once onLiveChannelReady() was told, else nullptr. */
  [[nodiscard]] LiveChannel* liveChannelForSession( const QUuid& session_id ) const;

  /** @brief The console's liveChannels: every open channel, its pairs, paths and counters -- never a key. */
  [[nodiscard]] QJsonArray liveChannelsJson() const;

  // What a session asks through its PluginHostSessionEndpoint

  /**
   * @brief Sends bytes from session_id to one participant (or, with a null recipient, to every other one) as delivery_class asks.
   * @return The sequence number the bytes carry; 0 when the session is not Active or the recipient is unknown.
   */
  quint32 sendFromSession( const QUuid& session_id, const QUuid& recipient_id, const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs, SendPriority priority );

  /** @brief How participant_id of session_id is reached now; Kind::None when either is unknown. */
  [[nodiscard]] PluginParticipantPath pathInSession( const QUuid& session_id, const QUuid& participant_id ) const;

  /**
   * @brief While held, session_id's incoming data is kept in memory unacked instead of reaching the plugin; released, handed over in order and acked (PluginHostInterface::setDataHeld()).
   */
  void setSessionDataHeld( const QUuid& session_id, bool held );

  /** @brief A session asks the user to be notified: notificationRequested() with the session and the plugin's id. */
  void notifyFromSession( const QUuid& session_id, const QString& title, const QString& text );
  /** @brief A session's mute changed by the plugin's own doing: sessionMutedChanged(). */
  void notifySessionMutedChanged( const QUuid& session_id );

  /** @brief "Plugins/<plugin id>" for session_id's plugin. */
  [[nodiscard]] QString settingsGroupForSession( const QUuid& session_id ) const;
  /** @brief PluginHostInterface::setting() for session_id's plugin: the rc file's `[Plugins/<id>]`, then the user's file, else default_value. */
  [[nodiscard]] QVariant settingForSession( const QUuid& session_id, const QString& key, const QVariant& default_value ) const;
  /** @brief The session's plugin remembers one of its own settings: in the user's file, under its group only (PluginHostInterface::setSetting()). */
  void setSettingForSession( const QUuid& session_id, const QString& key, const QVariant& value );
  /**
   * @brief The two files a plugin's settings are read from: the administrator's rc (empty: none) and the user's own.
   *
   * Set by CoreBootstrap with the plugin policy; never written here.
   */
  void setSettingsFiles( const QString& rc_file_path, const QString& user_file_path );

  /** @brief The logging category of session_id's plugin ("beebeep.plugins.<id>"); lcPlugins when unknown. */
  [[nodiscard]] const QLoggingCategory& logCategoryForSession( const QUuid& session_id ) const;

  // What Core forwards

  /**
   * @brief A Message::Type::PluginData from user_id, direct or relayed (the envelope's origin).
   *
   * Unpacks the kind, decodes by kind, applies the rules of the class comment; counts pluginDataReceived / pluginDataDropped / pluginDataDuplicates / pluginDataHeld. Never closes anything.
   */
  void onPluginDataReceived( VNumber user_id, const Message& message );

  /** @brief A Message::Type::LiveChannelFrame from user_id: handed to the live session's channel it belongs to, dropped and counted otherwise. */
  void onLiveChannelFrameReceived( VNumber user_id, const Message& message );

  /** @brief A chat message carrying a PluginInvitation, from user_id in their private chat, once durable: shown (inviteReceived()), or answered Busy / Unavailable by this side alone. */
  void onInvitationReceived( VNumber user_id, const ChatMessage& message );

  /** @brief A chat message carrying a PluginInvitationAnswer, from user_id in their private chat, once durable: the invite's state, then the session starts when everybody agreed. */
  void onInvitationAnswerReceived( VNumber user_id, const ChatMessage& message );

  /** @brief Core's heartbeat: Bounded retries and deadlines, Durable and Start resends, the path check per participant, the invitations' expiry. */
  void onTick();

  /**
   * @brief Sends every receipt still owed: per session and sender, one Ack naming the highest sequence with a bitmap of the 32 below it, again for any left lower.
   *
   * Called by the ack timer ([Plugins] ackDelayMsecs after the first receipt owed), and by a test standing for that time passing.
   * **Deliberately one Ack per burst**: on a Bluetooth link the cost is the writes, not the bytes.
   */
  void flushAcks();

  /** @brief Core's hourly housekeeping: Ended records past `[Plugins] endedSessionKeepDays` are forgotten and their rows removed. */
  void onHousekeepingTick();

  /** @brief The plugin_outbox rows loaded at start: each is re-posted to its recipient as a backlog when a session claims it, and dropped when none does. */
  void loadSavedOutbox( const QList<PluginOutboxEntry>& entries );

  /** @brief The plugin_sessions rows loaded at start: an Active one becomes Suspended (the plugin is not running with it), an old Ended one is pruned, the rest are kept as they were. */
  void loadSavedSessions( const QList<PluginSession>& records );

signals:
  /** @brief A plugin was registered or unregistered: the UI's registry model rebuilds. */
  void registryChanged();

  /** @brief setPluginTurnedOff() changed plugin_id's state: what a person's settings keep. */
  void pluginTurnedOffChanged( const QString& plugin_id, bool turned_off );

  /** @brief A session started on this side (openSession(), adoptSession(), the last acceptance, or a resume). */
  void sessionStarted( const PluginSession& session );

  /** @brief A session ended, locally or by a peer's End; also an invitation that came to nothing (expired, declined by us). */
  void sessionEnded( const QUuid& session_id, PluginSessionControlPayload::Reason reason );

  /** @brief A persistent session was put aside on this side. */
  void sessionSuspended( const QUuid& session_id );

  /**
   * @brief session_id's record was kept, changed or forgotten: what a reader of the records reads again.
   *
   * **Deliberately not for a send alone**: the send sequence and the
   * record's updatedAtMsecs move with every Durable message, and no reader
   * of the records needs them.
   */
  void recordChanged( const QUuid& session_id );

  /** @brief An invitation from someone else was received: message.pluginInvitation(); auto_answer names the answer this side gave by itself ("busy", "unavailable"), empty when the user is asked. */
  void inviteReceived( const ChatMessage& message, const QString& auto_answer );

  /** @brief The loader refused something the user should hear about once (addLoadNotice()). */
  void loadNoticeAdded( const PluginLoadNotice& notice );

  /** @brief removeLoadNotices() took some notices off the list. */
  void loadNoticesRemoved();

  /** @brief setGamesTurnedOff() changed the games' state: what a person's settings keep. */
  void gamesTurnedOffChanged( bool turned_off );

  /** @brief On the inviter's side: a session being put together, its invitations out (startInviting(), from the interface or the console). */
  void invitingStarted( const QUuid& session_id );

  /** @brief On the inviter's side: an invite's state changed -- answered, expired, or replaced. */
  void inviteAnswered( const QUuid& session_id, const QUuid& user_id, PluginInviteRecord::State state );

  /** @brief A participant of an Active session came online or went away. */
  void participantPresenceChanged( const QUuid& session_id, const QUuid& participant, bool online );

  /** @brief Bytes handed to a session -- the console's pluginDataReceived event. */
  void dataReceived( const QUuid& session_id, const QUuid& from, quint32 sequence, const QByteArray& bytes );

  /** @brief Data arrived for a session this side has but is not running (waiting for its Start, or Suspended): held by its sender, delivered once the session runs -- "your move". Once per sender and sequence. */
  void dataWaitingForSession( const QUuid& session_id, const QUuid& from );

  /** @brief A session's LiveChannel path to participant changed: the console's liveChannelPathChanged. */
  void liveChannelPathChanged( const QUuid& session_id, const QUuid& participant, LiveChannelPath path );

  /** @brief A Bounded send reached its deadline unacked. */
  void deliveryFailed( const QUuid& session_id, quint32 sequence );

  /** @brief A session asked the user to be notified; the UI decides how -- not at all while that session's own screen is seen. */
  void notificationRequested( const QUuid& session_id, const QString& plugin_id, const QString& title, const QString& text );

  /** @brief session_id's mute changed, from BeeBEEP's bar or the plugin's own doing: isSessionMuted() says how it is now. */
  void sessionMutedChanged( const QUuid& session_id );

  /** @brief One of session_id's options was turned on or off: isSessionOptionOn() says how it is now. */
  void sessionOptionChanged( const QUuid& session_id, const QString& option_id );

  /** @brief session_id's state object notified since its last read: refreshSessionStates() at the turn's end tells whether a value changed. */
  void sessionStateMaybeChanged( const QUuid& session_id );

  /** @brief session_id's plugin sent value to its GUI part: not published, queued to it as it is. */
  void guiPartMessage( const QUuid& session_id, const QVariant& value );

  /** @brief A plugin_outbox row must be written (upserted by session, recipient and sequence). */
  void outboxEntrySaveRequested( const PluginOutboxEntry& entry );

  /** @brief The plugin_outbox row of (session, recipient, sequence) must be deleted: acked, or its session ended. */
  void outboxEntryRemovalRequested( const QUuid& session_id, const QUuid& recipient_id, quint32 sequence );

  /** @brief A persistent session's record changed and must be written (upserted by its uuid). */
  void sessionSaveRequested( const PluginSession& session );

  /** @brief The plugin_sessions row of session_id must be deleted: pruned. */
  void sessionRemovalRequested( const QUuid& session_id );

private slots:
  void onUserConnected( VNumber user_id );
  void onUserDisconnected( VNumber user_id );
  /** @brief A group invitation was received: the game's own group (from a session's inviter, the uuid its Start carries or will carry) is accepted by itself. */
  void onGroupInvitationReceived( const ChatMessage& message );

private:
  /** @brief One registered plugin with the logging category made for it (the name must outlive the category, hence both here, on the heap). */
  struct RegisteredPlugin
  {
    PluginInterface* plugin{ nullptr };
    QString origin;
    bool isSigned{ false };
    bool turnedOff{ false }; ///< setPluginTurnedOff()'s: as if not installed.
    QByteArray categoryName;
    std::unique_ptr<QLoggingCategory> category;
  };

  /** @brief The Active sessions' uuids, a copy safe to iterate while a session ends. */
  [[nodiscard]] QList<QUuid> sessionIds() const;

  /** @brief After a session failed to start: the record that was there before (previous) put back, or none was and the new one is forgotten -- never an Active record with no runtime. */
  void restoreOrForget( QUuid session_id, const std::optional<PluginSession>& previous );

  /** @brief Drops the saved plugin_outbox rows older than endedSessionKeepDays that no session claimed: at load and on the housekeeping tick. */
  void pruneSavedOutbox();
  [[nodiscard]] PluginSessionRuntime* findRuntime( const QUuid& session_id ) const;
  [[nodiscard]] PluginSession* findRecord( const QUuid& session_id ) const;
  /** @brief The invited side: our own unanswered invitation in record is past its expiry at now_msecs (Core's clock, nowEpochMsecs()) -- what the heartbeat closes, and what ringingInvitations() no longer rings. */
  [[nodiscard]] bool isOwnInvitationExpired( const PluginSession& record, qint64 now_msecs ) const;
  [[nodiscard]] const RegisteredPlugin* findRegistered( const QString& plugin_id ) const;
  /** @brief True when registered is as if not installed: turned off by itself, or a game while the games are off. */
  [[nodiscard]] bool isOff( const RegisteredPlugin& registered ) const;
  /** @brief Ends for everybody the sessions not over that matches() says, as their plugin missing here; how many. */
  int endSessionsUnderWay( const std::function<bool( const PluginSession& )>& matches );
  /** @brief The mode of a registered plugin, or one with an empty id -- also for a mode the policy removes (PluginPolicy::allowsMode()), so every path refuses it as absent. */
  [[nodiscard]] PluginMode modeOf( const QString& plugin_id, const QString& mode_id ) const;
  [[nodiscard]] PluginParticipantPath pathTo( const QUuid& user_uuid ) const;
  [[nodiscard]] QUuid uuidOf( VNumber user_id ) const;
  [[nodiscard]] VNumber userIdOf( const QUuid& user_uuid ) const;
  /** @brief Now, in epoch milliseconds by ClockGuard's rules: what the records and the invitations are stamped with. */
  [[nodiscard]] qint64 nowEpochMsecs() const;
  /** @brief The display name of user_uuid, or its uuid when unknown. */
  [[nodiscard]] QString nameOf( const QUuid& user_uuid ) const;

  // The records

  /** @brief Keeps record (a copy on the heap) as the one record of its session; the previous one, if any, is replaced. */
  PluginSession* keepRecord( const PluginSession& record );
  /** @brief saveRecord(), then recordChanged(): for every change of a record but the send sequence's. */
  void touchRecord( PluginSession& record );
  /** @brief Stamps record's updatedAtMsecs and, for a persistent one, asks for its row to be written. */
  void saveRecord( PluginSession& record );
  /** @brief Marks record Ended with reason, the runtime gone if any (onEnded() called), its outbox rows removed; announces sessionEnded(), then withdraws the still undelivered invitation of every offer to continue it. Nothing new goes on the wire here. */
  void closeRecord( PluginSession& record, PluginSessionControlPayload::Reason reason );
  /** @brief Forgets record and its row. The uuid by value: it may be the record's own, deleted in here. */
  void forgetRecord( QUuid session_id );

  // The invite flow

  /** @brief The invitation block for record, expiring by the mode's ring (ringingInviteExpirySecs) or pace. */
  [[nodiscard]] PluginInvitation invitationFor( const PluginSession& record, const PluginMode& mode ) const;
  /** @brief Sends record's invitation to user_uuid in their private chat and adds the Pending invite record; false when the message could not be built. */
  bool sendInvitation( PluginSession& record, const PluginMode& mode, const QUuid& user_uuid );
  /** @brief The pager's case (SmartPluginInvitePolicy::Verdict::SendAsMissed): a missed attempt (Unreachable) to user_uuid instead of an invitation, the invite record Unavailable at once; false when the message could not be built. */
  bool sendMissedAttempt( PluginSession& record, const PluginMode& mode, const QUuid& user_uuid );
  /** @brief The block of a missed attempt at record's session, its names from this side's plugin. */
  [[nodiscard]] PluginMissedAttempt missedAttemptFor( const QString& plugin_id, const QString& mode_id, const QUuid& session_id, qint64 attempt_at_msecs, PluginMissedAttempt::Reason reason ) const;
  /** @brief The invited side of a mode that rings: writes here, once, the missed attempt of inviter_uuid's session (Core::addPluginMissedAttempt()). */
  void writeMissedAttempt( const QUuid& inviter_uuid, const PluginMissedAttempt& attempt, bool read_already = false );

  /**
   * @brief Writes a non-contact's invitation as its line (PluginMissedAttempt::Reason::NotAContact): never a ring, never a card.
   *
   * The line hides the invitation's own row (same session). A call's line
   * is the one unread row of it, notified at most once per person within
   * `nonContactAttemptLineSecs` -- the others written already read and
   * counted; a share's or a game's line is written read, its invitation
   * beside it being the unread row, exactly as a contact's would be. A
   * mode this side lacks writes nothing.
   */
  void writeNonContactLine( const QUuid& inviter_uuid, const PluginInvitation& invitation, qint64 attempt_at_msecs );
  /** @brief On the inviter's side, once an answer or an expiry changed the invites: starts the session when everybody agreed, ends it Expired when nothing is pending and it cannot start any more. */
  void advanceInviting( PluginSession& record );
  /** @brief True when every open seat is accepted and the table is big enough (and, for a live mode, everybody accepted is online -- an offline one is marked Unavailable first); with ignore_refused a declined, busy, unavailable or expired seat not replaced is left out instead of holding the table (startWithAccepted()). */
  [[nodiscard]] bool canStart( PluginSession& record, const PluginMode& mode, bool ignore_refused = false );
  /** @brief The last acceptance came: the chat (the private one, or the CustomGroup reused or created), the runtime, Start to each participant. */
  void launch( PluginSession& record );
  /** @brief The uuid of the CustomGroup with exactly these members, reused or created by the local user (the members invited to it the ordinary way); null when it could not be. */
  [[nodiscard]] QUuid groupChatFor( const QList<QUuid>& participants, const QString& group_name );
  /** @brief Posts record's Start to participant as a pending send with sequence 0, acked by an Ack with sequence 0. */
  void sendStart( PluginSessionRuntime& runtime, const QUuid& participant );
  /** @brief The Start control describing runtime's session, for participant: with our LiveChannel material for it when the session has a channel -- built anew at every post, the key never kept in a message. */
  [[nodiscard]] Message startMessageFor( const PluginSessionRuntime& runtime, const QUuid& participant ) const;
  /** @brief An End control with reason for session_id, Fresh, to every participant but the local user, each once (a refused Start of a session we were invited to: everybody the Start named). */
  void sendEndToAll( const QUuid& session_id, const QList<QUuid>& participants, PluginSessionControlPayload::Reason reason );
  /** @brief An End control with reason for session_id, Fresh, to user_id. */
  void sendEnd( const QUuid& session_id, VNumber user_id, PluginSessionControlPayload::Reason reason );
  /** @brief Sends answer to inviter_uuid in their private chat. */
  bool sendAnswer( const QUuid& inviter_uuid, const PluginInvitationAnswer& answer );
  /** @brief The host's own answer (Busy, Unavailable) to inviter_uuid, at once; the console's word for it ("busy", "unavailable"). */
  QString answerByItself( const QUuid& inviter_uuid, const QUuid& session_id, PluginInvitationAnswer::Answer answer );
  /** @brief The invited side's record of a session, from the invitation received from inviter_uuid: Inviting, the local user's own invite Pending. */
  [[nodiscard]] PluginSession recordFromInvitation( const QUuid& inviter_uuid, const PluginInvitation& invitation, const PluginMode& mode, qint64 sent_at_msecs ) const;
  /** @brief The line "X accepted the invitation to Y (Z)" and the like, into the chat with user_uuid. */
  void writeInviteLine( const QUuid& user_uuid, const QString& text );
  /** @brief A system line into record's own chat (the group's, or the private chat of a two-party session); none for a mode that rings, whose card is its one row. */
  void writeSessionLine( const PluginSession& record, const QString& text );
  /** @brief A ringing session that started here: length (ChatMessage::c_callInterrupted while it runs) written on its invitation's row, on this side, for its card after a restart. */
  void writeCallLength( const PluginSession& record, qint64 length );
  /** @brief "<plugin name> (<mode name>)" as the user reads it, from the manifest when registered, else from the record's ids. */
  [[nodiscard]] QString readableNameOf( const PluginSession& record ) const;
  /** @brief Whether a participant other than the local user has a key change the person has not confirmed (User::isE2eKeyChangeUnconfirmed()). */
  [[nodiscard]] bool hasUnconfirmedKeyAmong( const QList<QUuid>& participants ) const;
  /** @brief The facts SmartPluginInvitePolicy needs about user_uuid alone; what every user shares (the pending count, the live session here) is the caller's. counting_an_add: the picker's question, someone not a contact yet judged as once added by hand; the host's own sending never counts one. */
  [[nodiscard]] SmartPluginInvitePolicy::Facts factsAbout( const QUuid& user_uuid, const QString& plugin_id, bool counting_an_add ) const;
  /** @brief The verdict on user_uuid for mode, with the shared facts read once by the caller (the picker runs over every contact). */
  [[nodiscard]] SmartPluginInvitePolicy::Verdict verdictOn( const QString& plugin_id, const PluginMode& mode, const QUuid& user_uuid, int pending_for_plugin, bool live_session_active, bool counting_an_add ) const;
  /** @brief How many invites this side has pending for plugin_id, over every session it is putting together. */
  [[nodiscard]] int pendingInvitesSentFor( const QString& plugin_id ) const;
  /** @brief How many invites from inviter for plugin_id wait for this side's answer. */
  [[nodiscard]] int pendingInvitesReceivedFrom( const QUuid& inviter, const QString& plugin_id ) const;
  /** @brief A group invitation from a session's inviter naming the group that session's Start carried as its chat: accepted by itself, the user having consented by accepting the game. */
  void acceptGameGroupInvitation( const ChatMessage& message );

  // The runtime

  /** @brief True when a session of mode cannot start now: another session for one of plugin_id for a mode for one, a live session of plugin_id for a live mode with others. */
  [[nodiscard]] bool isBusyFor( const QString& plugin_id, const PluginMode& mode ) const;

  /** @brief Creates the runtime for record (Active), asks the plugin for its session and starts it; false when refused, the record untouched. */
  bool startSession( PluginSession& record );
  /** @brief A live session started_session_id began: every other live invitation of the same plugin still open here is over -- one received answered Busy (a ringing one leaves its missed attempt, as if it had arrived now), one of ours ended Busy to whoever holds a seat. */
  void closeOtherLiveInvitations( const QUuid& started_session_id );
  /** @brief Tears the runtime of session_id down: onSuspended() or onEnded( reason ), the Durable pending sends back to the saved outbox when kept, the Bounded ones dropped. */
  void stopRuntime( const QUuid& session_id, bool keep_durables, PluginSessionControlPayload::Reason reason );

  /** @brief Posts one pending send now (Fresh for Bounded, Backlog for a Durable retry) and stamps its try; false when the recipient is unknown. */
  bool postPending( const PluginSessionRuntime& runtime, PluginSessionRuntime::PendingSend& pending, bool first_try );
  // The live channel
  void openLiveChannel( PluginSessionRuntime& runtime );
  /** @brief The live channels' thread, started at the first call; nullptr in the inline mode (setLiveChannelThreaded( false )). */
  [[nodiscard]] QThread* liveChannelThread();
  [[nodiscard]] bool isLiveMaterialRefused( const PluginSessionControlPayload& control, VNumber user_id ) const;
  [[nodiscard]] bool takeLiveMaterial( const QUuid& session_id, const QUuid& participant, const PluginSessionControlPayload& control );
  void announceLiveChannel( const QUuid& session_id );
  [[nodiscard]] bool isDirectlyLinked( const QUuid& participant ) const;
  void onLiveFrame( const QUuid& session_id, const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes );
  void onLiveChannelPathChanged( const QUuid& session_id, const QUuid& participant );
  void onLiveChannelFallbackFrame( const QUuid& participant, const QByteArray& frame );
  [[nodiscard]] PluginParticipantPath sessionPathTo( const PluginSessionRuntime& runtime, const QUuid& participant ) const;

  /** @brief Sends an Action::Ack for sequence to user_id, Fresh, with bitmap's bit i naming sequence - 1 - i received too. */
  void sendAck( const QUuid& session_id, VNumber user_id, quint32 sequence, quint32 bitmap = 0 );
  /** @brief sender's datum sequence is owed a receipt: kept for flushAcks(), or sent now with whatever else sender is owed when urgent (a Bounded datum) or [Plugins] ackDelayMsecs is 0. */
  void queueAck( PluginSessionRuntime& runtime, const QUuid& sender, quint32 sequence, bool urgent );
  /** @brief The receipts runtime owes sender, sent now: the highest with the 32 below as a bitmap, repeated for any lower. */
  void flushAcksOf( PluginSessionRuntime& runtime, const QUuid& sender );
  /** @brief A receipt from sender for sequence: its pending send settled (the row removed for a Durable, the retries over for a Bounded). */
  void settleAcked( PluginSessionRuntime& runtime, const QUuid& sender, quint32 sequence );

  /** @brief A control from user_id: Ack settles a pending send; Start adopts or is acked again; End ends the session; the reserved ones are counted. */
  void onSessionControlReceived( VNumber user_id, const PluginSessionControlPayload& control );

  /** @brief A Start from user_id: adopts a session this side accepted, acks one it has, answers End for one it cannot have. */
  void onStartReceived( VNumber user_id, const PluginSessionControlPayload& control );

  /** @brief An End from user_id for a record with or without a runtime. */
  void onEndReceived( VNumber user_id, const PluginSessionControlPayload& control );

  /**
   * @brief participant is back without session_id -- its answer NotHere, or its new invitation to a live mode of the same plugin -- and this side decides what becomes of the session.
   *
   * **Deliberately one function**: every path that learns of the loss comes here. A resumable mode (PluginMode::resumable) running
   * here, the one back a guest: on the host's side the session waits and the guest is offered, once per return, to continue it
   * (offerToContinue()); on another guest's side nothing ends -- the host decides, and its End closes the table here too -- and only
   * the one back's receive window is forgotten (its sequences start again at 1). Anything else ends (endForLostParticipant()).
   */
  void onParticipantLostSession( const QUuid& session_id, const QUuid& participant );

  /**
   * @brief The session ends for everybody because participant lost it: End( Ended ) to every other participant (the one back knows none of them), line in the chat and the record closed.
   *
   * The caller says why in line: "<participant> left: the session ended." when it lost the session, "<name> ended by <participant>."
   * when it declined to continue it, "The session ended: no answer from <participant>." when the offer expired.
   */
  void endForLostParticipant( const QUuid& session_id, const QUuid& participant, const QString& line );

  /**
   * @brief The host's offer to guest, back without session_id, to continue it: a plugin invitation with the same session id and the continue flag, expiring after `[Plugins] miniAppResumeSecs`.
   *
   * What this side never had acked by the guest was for the session it lost: dropped, the snapshot its page asks for at its return
   * replaces it. The session's page hears the guest gone (onParticipantPresenceChanged( false )) until it is re-admitted.
   * @return False when the invitation could not be sent: the caller ends the session.
   */
  bool offerToContinue( const QUuid& session_id, const QUuid& guest );

  /** @brief guest answered the offer to continue session_id: accepted, it is re-admitted (readmitParticipant()); anything else ends the session for everybody. */
  void answerToResumeOffer( const QUuid& session_id, const QUuid& guest, bool accepted );

  /** @brief guest accepted to continue session_id: its window forgotten, this side's unacked sends to it dropped, the Start to it alone, its page told it is here again. */
  void readmitParticipant( const QUuid& session_id, const QUuid& guest );

  /** @brief On the tick: an offer to continue past its expiry ends its session for everybody, its invitation withdrawn when still undelivered. */
  void expireResumeOffers();

  /** @brief Forgets what runtime remembers of participant's data -- the highest sequence, the recent ones, the receipts owed, the data held: what a participant that started its session again sends begins at 1. */
  void forgetReceivedFrom( PluginSessionRuntime& runtime, const QUuid& participant );

  /** @brief Drops runtime's unacked sends to participant (a Durable's outbox row with it), the Start included. */
  void dropPendingTo( PluginSessionRuntime& runtime, const QUuid& participant );

  /** @brief user_id's traffic for session_id, of which this side holds no record: End( NotHere ), once per session and peer until the peer's return or the housekeeping tick (so a lost answer is given again). */
  void answerNotHere( const QUuid& session_id, VNumber user_id );

  /** @brief On the tick: a guest's LiveTurnBased session whose host stayed neither online nor behind a relay for liveHostGoneSecs ends here. */
  void endSessionsWhoseHostStaysGone();

  /** @brief endSession() writing line in the chat instead of "<name> ended." (empty: that one) -- for an end whose cause the line names. */
  bool endSessionSaying( const QUuid& session_id, PluginSessionControlPayload::Reason reason, const QString& line );

  /** @brief Data from user_id: the rules of the class comment, then onDataReceived() and the Ack. */
  void onSessionDataReceived( VNumber user_id, const PluginDataPayload& data );
  /** @brief A participant's datum for a running session: a duplicate acked again, held while the session holds its data, else handed over and acked. */
  void acceptSessionData( PluginSessionRuntime& runtime, VNumber user_id, const QUuid& sender, const PluginDataPayload& data );

  /** @brief Tells every Active session user_uuid takes part in about its presence and, when changed, its path; never online to a session that offered it to continue (it is not back in that one). */
  void tellPresence( const QUuid& user_uuid, bool online );

  /** @brief Tells session_id that participant is here or gone (participantPresenceChanged(), onParticipantPresenceChanged()) and, when changed, its path; false when the session is gone after it. */
  bool tellSessionPresence( const QUuid& session_id, const QUuid& participant, bool online );

  /** @brief Tells session_id about participant's path when it differs from what was last told; false when the session is gone (ended by the plugin inside the callback, or unknown). */
  bool tellPathIfChanged( const QUuid& session_id, const QUuid& participant );

  /** @brief The invitations' expiry, on the tick: the inviter's pending invites past theirs, an invited side's own. */
  void expireInvitations();

  Core& m_core;
  PluginConfig m_config;
  PluginPolicy m_policy;
  QString m_rcFilePath;           /**< The administrator's rc file, a plugin's settings read first; empty: none. */
  QString m_userSettingsFilePath; /**< The user's own settings file, read second. */
  RcFile m_rcFile;                             /**< m_rcFilePath read once, not per key; a 5.x file translated. */
  std::unique_ptr<QSettings> mp_userSettings; /**< m_userSettingsFilePath read. */
  /** (plugin, contact) with a missed attempt of a ringing mode waiting in the outbox: one each until the contact connects. Bounded by contacts times plugins. */
  QSet<std::pair<QString, QUuid>> m_missedInvitationsWaiting;
  /** Session -> when its one missed-attempt row was claimed in this run: claimMissedAttempt(); pruned by the housekeeping after endedSessionKeepDays. */
  QHash<QUuid, qint64> m_missedAttemptRows;
  /** When each non-contact's last notified line was written (writeNonContactLine()): pruned past the window, at most c_nonContactLinesKept. */
  QHash<QUuid, qint64> m_nonContactLineAt;
  QList<PluginLoadNotice> m_skippedPlugins;           /**< What the policy skipped in silence this run; bounded by the plugin folders' contents. */
  QList<PluginLoadNotice> m_loadNotices;              /**< What the loader refused this run; bounded by the plugin folders' contents. */
  std::function<qint64()> m_nowMsecs;
  std::function<std::unique_ptr<LiveChannelTransportInterface>()> m_liveChannelTransportFactory;
  LiveChannelSendKey::KeySource m_liveChannelKeySource;
  bool m_liveChannelThreaded{ true };
  bool m_quitting{ false }; ///< beginQuit(): capabilities no longer announced.
  bool m_makesGuiParts{ false }; ///< An interface's PluginController runs beside Core.
  bool m_microphoneMissing{ false }; ///< The interface lists no microphone: setMicrophoneMissing().
  QByteArray m_chosenMicrophoneId; ///< The person's microphone, the interface's word; empty: the system's default
  QByteArray m_chosenSpeakerId;
  /**
   * The live channels' one thread ("LiveChannelThread"), started at the first channel opened and kept until this object goes: an idle
   * thread with no socket costs no wake-up, and stopping it at the last channel would race a close and the next open (a call ending,
   * the next one ringing). Every channel's worker lives on it, so the frames of every pair are produced on one thread.
   */
  std::unique_ptr<QThread> mp_liveChannelThread;
  bool m_gamesTurnedOff{ false };                     /**< setGamesTurnedOff()'s. */
  QSet<QString> m_turnedOffIds;                       /**< setTurnedOffIds()'s: registered turned off. */
  QString m_installFolder;                            /**< setInstallFolder()'s, clean and absolute; empty: nothing is installed from a file. */
  QList<RegisteredPlugin*> m_plugins;                 /**< Owned here, deleted on unregister and in the destructor -- the QList<Connection*> shape NetworkManager uses. */
  QHash<QUuid, PluginSession*> m_records;             /**< Owned here: every session this side knows, one per uuid; Ended ones until the housekeeping prunes them. */
  QHash<QUuid, PluginSessionRuntime*> m_sessions;     /**< Owned here: one per Active session, deleted when it ends or is suspended and in the destructor. */
  QList<PluginOutboxEntry> m_savedOutbox;             /**< Durable rows of sessions not running: loaded at start, or put back by a suspend; claimed when the session starts. Bounded by the rows. */
  QHash<QUuid, ChatMessage> m_groupInvitationsAwaitingStart; /**< By group uuid: a group invitation from the inviter of a session this side accepted, kept until that session's Start names the group (the invitation travels first on the same link); dropped with the record, or after correspondenceInviteExpirySecs. */
  QHash<QUuid, QHash<QUuid, quint32>> m_heldNoticeHighWater; /**< Per session not running and per sender, the highest sequence dataWaitingForSession() was emitted for; gone with the record. */
  /**
   * @brief Per session, the invitation of a ringing mode received here: what ringingInvitations() hands the interface.
   *
   * **Erased in two places only**, closeRecord() and forgetRecord(), where
   * every ringing record ends (it is never saved); a record that started
   * or was suspended keeps its entry until then, **filtered out** by
   * ringingInvitations(), which carries the correctness.
   */
  QHash<QUuid, ChatMessage> m_ringingInvitationMessages;
  QSet<std::pair<QUuid, QUuid>> m_notHereAnswered; /**< (session, peer) answered End( NotHere ) since the last housekeeping tick; cleared there, and a peer's at its return. Bounded by one period's traffic from known peers. */
  QTimer m_ackTimer;                               /**< Single shot, [Plugins] ackDelayMsecs: flushAcks() once the burst it waits for is in. */
  QHash<QUuid, qint64> m_hostGoneSinceMsecs;       /**< A guest's LiveTurnBased session -> since when its host is gone (monotonic); removed at the host's return or the session's end. */
};

inline const PluginConfig& PluginHost::config() const noexcept { return m_config; }
inline const PluginPolicy& PluginHost::policy() const noexcept { return m_policy; }
inline const QList<PluginLoadNotice>& PluginHost::loadNotices() const noexcept { return m_loadNotices; }
inline const QList<PluginLoadNotice>& PluginHost::skippedPlugins() const noexcept { return m_skippedPlugins; }

#endif // MM_PLUGINHOST_H
