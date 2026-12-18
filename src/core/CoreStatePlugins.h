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


#ifndef MM_CORESTATEPLUGINS_H
#define MM_CORESTATEPLUGINS_H

#include "ChatMessage.h"
#include "MiniAppInfo.h"
#include "PluginInvitation.h"
#include "PluginLoadNotice.h"
#include "PluginManifest.h"
#include "PluginPolicy.h"
#include "PluginSession.h"
#include "PluginSessionOption.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariantMap>

#include <optional>

class Core;

/**
 * @class CoreStatePlugins
 * @brief What the interface reads of the plugin host: each session record by id and each loaded plugin's manifest.
 *
 * One domain of CoreState, rebuilt whole when PluginHost says a record,
 * the registry, a session's run, mute or options changed. A chat's preview
 * reads it for a call's ring ("In progress", "Ended 4:12") and a plugin's
 * names on an invitation row; the plugin screens, the bars and the ring
 * read the registry in order, the policy, each record and what a session
 * running here offers (Mute, its switches, the mirror of its state
 * object a plugin screen reads) from it.
 *
 * **Deliberately without the send sequence**: it moves with every Durable
 * message a session sends, with no signal, and no reader needs it: it stays
 * 0 here. **updatedAtMsecs is as of the last rebuild**: a send moves it with
 * no signal too, so the order it gives (newest change first) follows the
 * last signalled change, and differences() leaves it out.
 *
 * **The length of a session running here moves on between publications**,
 * as CoreStateApp's clock does: PluginHost's monotonic elapsed time, read
 * at the rebuild and advanced on a timer started then. A session not
 * running here (suspended, ended, still inviting) has none: -1, frozen.
 * The bar and the record's close keep one base, whatever the wall clock
 * does.
 */
class CoreStatePlugins
{
public:
  CoreStatePlugins() = default;

  /** @brief The domain as Core holds it now. Called on Core's thread, by CorePublisher alone. */
  [[nodiscard]] static CoreStatePlugins fromCore( const Core& core );

  /** @brief PluginHost::session(), without the send sequence; an invalid session for an unknown id. */
  [[nodiscard]] PluginSession session( const QUuid& session_id ) const;

  /** @brief Every record PluginHost keeps, ended ones included until pruned, newest change first (updatedAtMsecs, then the session id). */
  [[nodiscard]] QList<PluginSession> sessions() const;

  /** @brief PluginHost::ringingInvitations(). */
  [[nodiscard]] inline const QList<ChatMessage>& ringingInvitations() const noexcept;

  /** @brief The manifest of the plugin plugin_id names, or nothing when no such plugin is loaded. */
  [[nodiscard]] std::optional<PluginManifest> findManifest( const QString& plugin_id ) const;

  /** @brief The loaded plugins' manifests in registration order (PluginHost::plugins()). */
  [[nodiscard]] QList<PluginManifest> manifests() const;

  /** @brief The Mini Apps a person turned off (PluginHost::setPluginTurnedOff()), in registration order: never in manifests() nor found by findManifest() -- as if not installed --, listed apart to turn on again. */
  [[nodiscard]] QList<PluginManifest> turnedOffManifests() const;
  /** @brief The turned-off plugin_id's manifest, or nullopt for one not turned off. */
  [[nodiscard]] std::optional<PluginManifest> findTurnedOffManifest( const QString& plugin_id ) const;

  /** @brief Whether plugin_id is a mini app: installed from a bundle folder or a .beebundle file, whatever its category. */
  [[nodiscard]] bool isBundle( const QString& plugin_id ) const;

  /** @brief What plugin_id's manifest says of it for a person (MiniAppPlugin::info()); an empty one for a plugin that is no mini app. */
  [[nodiscard]] MiniAppInfo miniAppInfo( const QString& plugin_id ) const;
  /** @brief PluginHost::pluginOrigin(): the folder plugin_id was registered from (":/miniapps/..." inside the app); empty when unknown. */
  [[nodiscard]] QString pluginOrigin( const QString& plugin_id ) const;
  /** @brief PluginHost::isPluginSigned(). */
  [[nodiscard]] bool isPluginSigned( const QString& plugin_id ) const;
  /** @brief PluginHost::isInstalledFromFile(): in the data folder's `plugins/`, so it may be uninstalled. */
  [[nodiscard]] bool isInstalledFromFile( const QString& plugin_id ) const;

  /** @brief PluginHost::policy(): what the administrator allows. */
  [[nodiscard]] inline const PluginPolicy& policy() const noexcept;
  /** @brief PluginHost::areGamesTurnedOff(): the person's switch for all the games. */
  [[nodiscard]] bool areGamesTurnedOff() const noexcept { return m_gamesTurnedOff; }

  /** @brief PluginConfig::miniAppOpenInBrowser: a mini-app opens in the system browser even where a web view renders it. */
  [[nodiscard]] inline bool miniAppOpenInBrowser() const noexcept;

  /** @brief PluginHost::isRemovableFolder() of a notice's path: its folder may be removed from its card. */
  [[nodiscard]] bool isRemovableNoticeFolder( const QString& path ) const;
  /** @brief PluginHost::loadNotices(): what the loader refused this run, oldest first. */
  [[nodiscard]] inline const QList<PluginLoadNotice>& loadNotices() const noexcept;

  /** @brief PluginHost::canStartWithAccepted(): the inviter may start session_id with whoever accepted now. */
  [[nodiscard]] bool canStartWithAccepted( const QUuid& session_id ) const;

  /** @brief PluginHost::hasActiveLiveSession(): a live session of plugin_id runs here. */
  [[nodiscard]] bool hasActiveLiveSession( const QString& plugin_id ) const;

  /** @brief Whether session_id runs here: its plugin's session exists on this side. */
  [[nodiscard]] bool isRunning( const QUuid& session_id ) const;

  /** @brief PluginHost::sessionElapsedMsecs() advanced since the rebuild; -1 when session_id does not run here. */
  [[nodiscard]] qint64 sessionElapsedMsecs( const QUuid& session_id ) const;

  /** @brief PluginHost::canMuteSession(). */
  [[nodiscard]] bool canMuteSession( const QUuid& session_id ) const;

  /** @brief PluginHost::isSessionMuted(). */
  [[nodiscard]] bool isSessionMuted( const QUuid& session_id ) const;

  /** @brief PluginHost::sessionOptions(): the switches session_id's mode offers while it runs here; empty otherwise. */
  [[nodiscard]] QList<PluginSessionOption> sessionOptions( const QUuid& session_id ) const;

  /** @brief PluginHost::isSessionOptionOn(). */
  [[nodiscard]] bool isSessionOptionOn( const QUuid& session_id, const QString& option_id ) const;

  /** @brief PluginHost::isCapturingScreen(): this side shares its screen in session_id. */
  [[nodiscard]] bool isCapturingScreen( const QUuid& session_id ) const;
  /** @brief PluginHost::resumeOfferedTo(): the guests this side, the host of session_id, waits for -- offered to continue it; empty otherwise. */
  [[nodiscard]] QList<QUuid> resumeOfferedTo( const QUuid& session_id ) const;
  /** @brief PluginHost::isInvitationSuppressed(): the policy's one rule (PluginPolicy::suppressesInvitation()) over the published registry. */
  [[nodiscard]] bool isInvitationSuppressed( const PluginInvitation& invitation ) const;
  /** @brief PluginHost::sessionState(): the mirrored values of session_id's state object, by property name; empty when it does not run here. */
  [[nodiscard]] QVariantMap sessionState( const QUuid& session_id ) const;
  /** @brief PluginHost::sessionStateHasObjects(). */
  [[nodiscard]] bool sessionStateHasObjects( const QUuid& session_id ) const;

  /** @brief What differs from whole, by name: what the verify mode reports of a domain no signal marked. */
  [[nodiscard]] QStringList differences( const CoreStatePlugins& whole ) const;

private:
  /** @brief What a session running here offers, as PluginHost said it at the rebuild. */
  struct Running
  {
    qint64 elapsedMsecs{ 0 };
    bool canMute{ false };
    bool muted{ false };
    bool capturingScreen{ false };
    bool stateHasObjects{ false };
    QList<QUuid> resumeOfferedTo;
    QVariantMap state;
    QSet<QString> optionsOn;
    QList<PluginSessionOption> options;

    [[nodiscard]] bool operator==( const Running& other ) const;
  };

  QHash<QUuid, PluginSession> m_sessions;
  QList<ChatMessage> m_ringingInvitations;
  QHash<QString, PluginManifest> m_manifests;
  QStringList m_pluginOrder;     /**< The registration order of m_manifests' keys. */
  QList<PluginManifest> m_turnedOff; /**< turnedOffManifests(); their info, origin and signature in the maps below like the others'. */
  QHash<QString, MiniAppInfo> m_bundles; /**< Every mini app's id, and what its manifest says of it for a person. */
  QHash<QString, QString> m_origins;     /**< Each plugin's folder, as PluginHost says it; none for one registered directly. */
  QSet<QString> m_signed;                /**< The plugins that passed a signature check (or came inside the app). */
  QSet<QString> m_installedFromFile;     /**< The plugins in the data folder's `plugins/`. */
  PluginPolicy m_policy;
  bool m_gamesTurnedOff{ false };
  bool m_miniAppOpenInBrowser{ false };
  QList<PluginLoadNotice> m_loadNotices;
  QSet<QString> m_removableNoticeFolders; /**< The notices' paths PluginHost::isRemovableFolder() allows. */
  QSet<QUuid> m_startableWithAccepted;
  QSet<QString> m_activeLivePlugins;
  QHash<QUuid, Running> m_running;
  QElapsedTimer m_readAt;        /**< Started at the rebuild: how far each running session's length has moved on since. */
};

inline const PluginPolicy& CoreStatePlugins::policy() const noexcept { return m_policy; }
inline bool CoreStatePlugins::miniAppOpenInBrowser() const noexcept { return m_miniAppOpenInBrowser; }
inline const QList<PluginLoadNotice>& CoreStatePlugins::loadNotices() const noexcept { return m_loadNotices; }

inline const QList<ChatMessage>& CoreStatePlugins::ringingInvitations() const noexcept { return m_ringingInvitations; }

#endif // MM_CORESTATEPLUGINS_H
