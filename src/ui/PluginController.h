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


#ifndef MM_PLUGINCONTROLLER_H
#define MM_PLUGINCONTROLLER_H

#include "CoreTypes.h"
#include "PluginInviteCandidate.h"
#include "PluginInviteOutcome.h"
#include "PluginManifest.h"
#include "SmartPluginInvitePolicy.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUrl>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

class CoreClient;
class CoreStatePlugins;
class CoreStateUsers;
class MiniAppInstaller;
class MiniAppViewController;
class PluginGuiPartLink;
class PluginSessionMirror;
class QWindow;
struct PluginLoadNotice;
struct PluginSession;

/**
 * @class PluginController
 * @brief The plugin host as QML sees it (context property `pluginController`): the registry, the participant picker's candidates, the sessions in progress, the loader's notices.
 *
 * A thin adapter over the plugin host as Core published it (CoreClient):
 * every list is a QVariantList of maps built on demand from the state,
 * every decision stays in the host and SmartPluginInvitePolicy. What needs
 * Core's own facts -- the picker's verdicts, an invitation's outcome,
 * playing alone -- is asked, and comes back as a signal; a change is
 * posted, and comes back as state and signals. **An empty registry shows nothing** in a
 * chat: isEmpty() gates the conversation's Play/Tools entry; the Apps tab
 * is always there, its tools giving it content. Answering an invitation is
 * ChatMessageListModel::answerPluginInvitation()'s -- the row is there,
 * as the group invitation's answer is.
 */
class PluginController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantList plugins READ plugins NOTIFY pluginsChanged )
  Q_PROPERTY( QVariantList turnedOffPlugins READ turnedOffPlugins NOTIFY pluginsChanged )
  Q_PROPERTY( QVariantList chatMenuApps READ chatMenuApps NOTIFY pluginsChanged )
  Q_PROPERTY( bool isEmpty READ isEmpty NOTIFY pluginsChanged )
  Q_PROPERTY( QVariantList sessions READ sessions NOTIFY sessionsChanged )
  Q_PROPERTY( QStringList loadNotices READ loadNotices NOTIFY loadNoticesChanged )
  Q_PROPERTY( QVariantList loadNoticeItems READ loadNoticeItems NOTIFY loadNoticesChanged )
  Q_PROPERTY( bool canInstallBundles READ canInstallBundles CONSTANT )
  Q_PROPERTY( bool miniAppsAllowed READ miniAppsAllowed NOTIFY pluginsChanged )
  Q_PROPERTY( bool hasGamesSwitch READ hasGamesSwitch NOTIFY pluginsChanged )
  Q_PROPERTY( bool gamesSwitchLocked READ gamesSwitchLocked NOTIFY pluginsChanged )
  Q_PROPERTY( bool gamesOn READ gamesOn NOTIFY pluginsChanged )
  Q_PROPERTY( int gamesUnderWay READ gamesUnderWay NOTIFY sessionsChanged )
public:
  /**
   * @param client The interface's door to Core: every read and request.
   * @param parent Optional QObject parent.
   */
  explicit PluginController( CoreClient& client, QObject* parent = nullptr );
  ~PluginController() override;

  // The registry

  /**
   * @brief One map per registered plugin: id, name, category ("game"/"utility"/"communication"), bundle (a mini app), storeUrl,
   * what a mini app's manifest says of it (description, authorName, ..., iconUrl: its MiniAppIconProvider URL, empty for none), hasSessionScreen,
   * modes [{id, name, pace, isLive, minPlayers, maxPlayers, persistent, solo, ...}], soloModes (the modes played alone: Play)
   * and groupModes (the modes this build offers to play with others: Play with...).
   */
  [[nodiscard]] QVariantList plugins() const;
  /**
   * @brief The Mini Apps the composer's "+" lists (PluginMode::inChatMenu), as the Apps tab orders them: {id, modeId, name, icon, iconUrl};
   * `icon` is the category's, for one without its own.
   */
  [[nodiscard]] QVariantList chatMenuApps() const;
  /** @brief True while no plugin is registered: nothing plugin-related is shown anywhere. */
  [[nodiscard]] bool isEmpty() const;
  /**
   * @brief False where the administrator turned off both the games and the utilities, or plugins altogether ([Plugins] in the
   * rc, PluginPolicy): the Apps tab has no Mini Apps section then, its tools stay. Games off alone leaves the section for the rest.
   */
  [[nodiscard]] bool miniAppsAllowed() const;
  /** @brief True where the Apps tab shows the Games row: plugins are on, and the games are the person's choice or on for good. No row at all where the administrator or a domain turned them off. */
  [[nodiscard]] bool hasGamesSwitch() const;
  /** @brief True when it is not the person who decides the games: where the row is shown, they are on, locked. */
  [[nodiscard]] bool gamesSwitchLocked() const;
  /** @brief True while the games are on here, whoever decided. */
  [[nodiscard]] bool gamesOn() const;
  /** @brief The games' sessions not over, put aside too: what turning the games off ends. */
  [[nodiscard]] int gamesUnderWay() const;
  /** @brief The Mini Apps a person turned off, each as a map of plugins() (`turnedOff` true): the Apps tab's "Turned off" section. */
  [[nodiscard]] QVariantList turnedOffPlugins() const;
  /** @brief Maps of plugins() in the order the Apps tab lists them: by `listName`, the name shown there. */
  Q_INVOKABLE [[nodiscard]] QVariantList sortedForList( const QVariantList& plugins ) const;
  /** @brief The map of plugins() for plugin_id, or of turnedOffPlugins() for one turned off; empty when unknown. */
  Q_INVOKABLE [[nodiscard]] QVariantMap plugin( const QString& plugin_id ) const;
  /**
   * @brief Gives p_window plugin_id's own icon, masked by MiniAppIcon, when its bundle carries one; BeeBEEP's (a null window icon) otherwise.
   *
   * QML's `Window` has no icon property: a game's window takes it through
   * here. **Deliberately setIcon() alone**: the window stays in BeeBEEP's
   * taskbar group, its own icon shown in its title bar, on its own button
   * where the taskbar does not combine an app's windows, and in the
   * switcher -- no window class or application id of its own.
   */
  Q_INVOKABLE void applyMiniAppIcon( QWindow* p_window, const QString& plugin_id ) const;

  // The picker

  /**
   * @brief Asks for every remote user with SmartPluginInvitePolicy's verdict for plugin_id's mode_id: invitableUsersReady() follows, never before this returns.
   *
   * Each user is {userId, displayName, colorHex, avatarVersion, isOnline, verdict, invitable, reasonText}.
   * `reasonText` is the greyed line under a contact that cannot be invited ("Does not have Chess", "Offline", ...)
   * and the hint under one whose capability is unknown ("May not have Chess"); empty for an invitable one.
   */
  Q_INVOKABLE void requestInvitableUsers( const QString& plugin_id, const QString& mode_id );

  /**
   * @brief Puts a session together with these users (their VNumber ids): PluginHost::startInviting(); inviteFinished() follows, never before this returns.
   *
   * Its outcome is {sessionId (empty when nothing was created), invited: [userId], refused: [{userId, displayName, reasonText}]};
   * a refusal is also said as noticeRequested().
   */
  Q_INVOKABLE void invite( const QString& plugin_id, const QString& mode_id, const QVariantList& user_ids );

  /**
   * @brief Plays plugin_id's mode_id alone (a mode for one): a session with nobody else, nothing on the wire.
   *
   * **One session for one per plugin** (PluginHost::playAlone()): when one
   * already runs, it is shown again (openSessionRequested()); one put aside
   * is resumed; else a new one opens. A new or resumed session's screen
   * opens on sessionStarted(), as any session's; one that could not open is
   * said as noticeRequested().
   * @param plugin_id The plugin to play.
   * @param mode_id Its mode for one.
   * @param chat_id The chat whose "+" opened it, ID_INVALID from Apps: the session's `openedFromChat` while it runs, the latest
   * opening's -- where a picture made there goes. **Known here alone**: never in the session's record, never told to the Mini App.
   */
  Q_INVOKABLE void playAlone( const QString& plugin_id, const QString& mode_id, VNumber chat_id = ID_INVALID );

  // The sessions

  /** @brief Every session this side knows that is not over -- inviting, active, suspended -- as sessionMap() builds them, newest change first. */
  [[nodiscard]] QVariantList sessions() const;
  /** @brief The sessions() that live in chat_id: the group's, or the private chat of a two-party session. */
  Q_INVOKABLE [[nodiscard]] QVariantList sessionsForChat( VNumber chat_id ) const;
  /** @brief The map of one session (Ended included, until pruned); empty when unknown. */
  Q_INVOKABLE [[nodiscard]] QVariantMap session( const QString& session_id ) const;

  /** @brief The inviter's explicit start with whoever accepted; nothing when it cannot start (the session's canStartNow). */
  Q_INVOKABLE void startWithAccepted( const QString& session_id );
  /** @brief Ends the session for everybody. */
  Q_INVOKABLE void endSession( const QString& session_id );
  /** @brief Puts a persistent active session aside on this side. */
  Q_INVOKABLE void suspendSession( const QString& session_id );
  /**
   * @brief Runs a suspended session again; sessionStarted() follows when it does.
   *
   * @param session_id The suspended session.
   * @param over_its_chat True from the session's own screen, which stays where it is: `openedFromChat` is kept. Else (the Apps tab) the
   * session is taken up from no chat, and it is cleared.
   */
  Q_INVOKABLE void resumeSession( const QString& session_id, bool over_its_chat = false );
  /** @brief A screen asks for the session's screen to be shown again (the sessions list's Open): openSessionRequested() for Shell.qml, which owns the navigation. */
  Q_INVOKABLE void requestOpenSession( const QString& session_id );

  // The session screen

  /** @brief The plugin's QML screen for the session (PluginManifest::sessionScreenUrl); an empty URL when the session has none. */
  Q_INVOKABLE [[nodiscard]] QUrl sessionScreenUrl( const QString& session_id ) const;
  /**
   * @brief Where the session's screen goes (SessionScreenPlacement): "stack" (over its chat), "window" (a window of its own: a
   * mini-app's page in a web view on a desktop, or a plugin that asks for one) or "host" (a mini-app on a phone: the stack, around the
   * web view a window-level host keeps). "stack" for an unknown session.
   */
  Q_INVOKABLE [[nodiscard]] QString sessionScreenPlacement( const QString& session_id ) const;
  /**
   * @brief What the plugin's screen binds to as `session`: its GUI part when the plugin made one, else the mirror of its state object
   * (PluginSessionMirror); null for a session not running here or with no state.
   */
  Q_INVOKABLE [[nodiscard]] QObject* sessionScreenObject( const QString& session_id ) const;

  // A game as a file

  /** @brief What decides whether a mini-app's page goes in a web view here; not owned. Called once, before the interface loads; without it every page is the browser's. */
  void setMiniAppView( const MiniAppViewController* view ) noexcept { mp_miniAppView = view; }

  /** @brief Where a Mini App a person chose in a file is put (the process's MiniAppInstaller); not owned. Called once, before the interface loads. */
  void setBundleInstaller( MiniAppInstaller* installer );
  /** @brief True when this executable can install a Mini App from a file (a mini-app build with its installer): the Apps tab's Install is shown only then. */
  [[nodiscard]] bool canInstallBundles() const noexcept { return mp_bundleInstaller != nullptr; }
  /**
   * @brief Installs the `.beebundle` file off the interface's thread (MiniAppInstaller::startInstall()), every check before a byte reaches the disk.
   *
   * bundleInstallFinished() follows once, never before this returns.
   */
  Q_INVOKABLE void startBundleInstall( const QUrl& file );

  /**
   * @brief Uninstalls the Mini App plugin_id, one installed from a file (the map's `uninstallable`): MiniAppInstaller::uninstall() on
   * Core's thread, its sessions under way ended. uninstallFinished() follows once, never before this returns.
   */
  Q_INVOKABLE void uninstallBundle( const QString& plugin_id );
  /**
   * @brief Turns the Mini App plugin_id off, or on again (the map's `canTurnOff`): PluginHost::setPluginTurnedOff() on Core's thread.
   * Off it is as if not installed, its sessions under way ended; the setting is kept per person. pluginsChanged() follows.
   */
  Q_INVOKABLE void setTurnedOff( const QString& plugin_id, bool turned_off );
  /** @brief The Games row's switch: PluginHost::setGamesTurnedOff() on Core's thread, kept per person. pluginsChanged() follows. */
  Q_INVOKABLE void setGamesOn( bool on );
  /** @brief Removes the folder of a notice the loader gave (loadNoticeItems' `uninstallable`): MiniAppInstaller::uninstallFolder(); uninstallFinished() follows. */
  Q_INVOKABLE void uninstallFolder( const QString& path );

  // The loader's notices

  /** @brief What the loader refused this run, one translated line each -- shown once by Shell.qml when it comes up, listed by the plugins screen for the run. */
  [[nodiscard]] QStringList loadNotices() const;
  /** @brief The same notices as maps: text (translated), path, name (the folder's), uninstallable (a folder of the data folder's `plugins/` that may be removed from its card). */
  [[nodiscard]] QVariantList loadNoticeItems() const;

  /** @brief The translated line the picker shows for a verdict; empty for Invitable. InLiveSession names the plugin: liveSessionBusyText() says it better where the host is at hand. */
  [[nodiscard]] static QString reasonText( SmartPluginInvitePolicy::Verdict verdict, const QString& plugin_name, bool is_game );
  /** @brief The toast naming whoever outcome made a contact first (PluginInviteOutcome::addedAsContacts); empty for nobody. RingController's too. */
  [[nodiscard]] static QString addedAsContactsText( const CoreStateUsers& users, const PluginInviteOutcome& outcome );

  /**
   * @brief Why a live session of plugin_id cannot start now: the same plugin already runs one here ("You are already in a call").
   *
   * One live session per plugin (PluginHost::hasActiveLiveSession()), so
   * what runs is always the plugin that was wanted. **By what the mode is,
   * never by a plugin's name, where that says it**: a
   * mode that rings is a call, a Game one a game; anything else is named
   * (a screen share, a tool). Empty when no live session of plugin_id runs.
   * @param plugins The plugin host as published: whose active live session is meant.
   * @param plugin_id The plugin whose session cannot start.
   */
  [[nodiscard]] static QString liveSessionBusyText( const CoreStatePlugins& plugins, const QString& plugin_id );

signals:
  void pluginsChanged();
  void sessionsChanged();
  void loadNoticesChanged();
  /** @brief A session runs here (started, adopted on a Start, resumed): Shell.qml opens its screen when the plugin has one. */
  void sessionStarted( const QString& session_id );
  /** @brief requestOpenSession(): Shell.qml shows the session's screen. */
  void openSessionRequested( const QString& session_id );
  /** @brief A line for the user about an invitation that could not go out ("Could not invite Paola: offline"): Shell.qml's snackbar. */
  void noticeRequested( const QString& text );
  /** @brief requestInvitableUsers()' answer: the users as it says, by name. */
  void invitableUsersReady( const QString& plugin_id, const QString& mode_id, const QVariantList& users );
  /** @brief invite()'s outcome, as it says; after the turn's state, so sessions() has the new session. */
  void inviteFinished( const QString& plugin_id, const QString& mode_id, const QVariantMap& outcome );
  /** @brief startBundleInstall()'s outcome: {ok (false when refused), message (what the person reads), name, pluginId}. */
  void bundleInstallFinished( const QVariantMap& result );
  /** @brief uninstallBundle()'s or uninstallFolder()'s outcome: ok, the words said (also in the snackbar, noticeRequested()), and the plugin id (empty for a folder). */
  void uninstallFinished( bool ok, const QString& text, const QString& plugin_id );

private:
  MiniAppInstaller* mp_bundleInstaller{ nullptr };
  const MiniAppViewController* mp_miniAppView{ nullptr };
  /** @brief notice's translated text with its path shortened to the folder's name: what a person reads of it. */
  [[nodiscard]] static QString noticeLine( const PluginLoadNotice& notice );
  /** @brief The map sessions() lists for one record: ids and names, the state word, whether its mode rings, the chat it lives in, the participants with what their avatars need, the seats while inviting, what the UI may do with it, whom the host waits for (waitingFor: the guests offered to continue it). */
  [[nodiscard]] QVariantMap sessionMap( const PluginSession& record ) const;
  /** @brief The chat a session lives in as a local id: the group's, or the other participant's private chat; ID_INVALID when unknown here. */
  [[nodiscard]] VNumber chatIdOf( const PluginSession& record ) const;
  /** @brief The name of the group a session lives in; empty in a private chat (named by the other) or when unknown here. */
  [[nodiscard]] QString chatNameOf( const PluginSession& record ) const;
  /** @brief The maps requestInvitableUsers() answers with, from the state as it is now. */
  [[nodiscard]] QVariantList candidatesList( const QString& plugin_id, const QList<PluginInviteCandidate>& candidates ) const;
  /** @brief The map invite() answers with; sessionsChanged() when a session came of it, noticeRequested() for whoever was refused. */
  QVariantMap reportInviteOutcome( const QString& plugin_id, const PluginInviteOutcome& outcome );
  /** @brief One mirror per session running here with a state, given the published values; the others' mirrors and GUI parts go. */
  void syncMirrors();
  /** @brief session_id's GUI part, when its plugin makes one: asked for the factory, made here, on the GUI thread. */
  void createGuiPart( const PluginSession& session );
  /** @brief session_id's GUI part and its link, deleted; nothing when it has none. */
  void dropGuiPart( const QUuid& session_id );

  /** @brief A session's GUI part (PluginInterface::createGuiPart()) and the link it was given, from its start to its end or suspension. */
  struct GuiPart
  {
    std::shared_ptr<PluginGuiPartLink> link; /**< Shared only so that QHash may copy the entry: one owner, this controller. */
    QPointer<QObject> object;
  };

  CoreClient& m_client;
  QHash<QUuid, PluginSessionMirror*> m_mirrors; /**< Owned, children: one per session running here with a state. */
  QHash<QUuid, GuiPart> m_guiParts;
  QHash<QString, VNumber> m_openedFromChat; ///< By plugin id, one session for one each: the chat playAlone() was last asked from.
};

#endif // MM_PLUGINCONTROLLER_H
