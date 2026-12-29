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

#include "ConsoleServer.h"
#include "WrittenAddress.h"
#include "ConsoleGuiAnswerRoute.h"
#include "BirthDateRules.h"
#include "BluetoothBeaconMap.h"
#include "BluetoothMeshFraming.h"
#include "BluetoothSearchProblemWords.h"
#include "ChatArchiveLinkedChat.h"
#include "ChatArchiveService.h"
#include "ChatMessageReaction.h"
#include "CircleRefusalWords.h"
#include "CommandReplyCodeWords.h"
#include "ConsoleCloseReasonWords.h"
#include "ConsoleEventWords.h"
#include "ConsoleScope.h"
#include "ConsoleScopeWords.h"
#include "Core.h"
#include "EchoTestLiveProbe.h"
#include "ExternalPlugin.h"
#include "GroupRefusalWords.h"
#include "GroupTrailingAspect.h"
#include "ConsoleConfigStore.h"
#include "ConnectionTestConfigStore.h"
#include "GroupsConfigStore.h"
#include "GuiStallWatchdog.h"
#include "MessageChangeConfigStore.h"
#include "MeshConfigStore.h"
#include "MeshStatsJson.h"
#include "LocalNetworksConfigStore.h"
#include "DatabaseConfigStore.h"
#include "DatabaseOpenFailureWords.h"
#include "DefaultChatConfigStore.h"
#include "DeliberateCrash.h"
#include "DiagnosticsConfigStore.h"
#include "AnnounceConfigStore.h"
#include "PluginBridgeWords.h"
#include "PluginConfigStore.h"
#include "PluginHost.h"
#include "PluginInterface.h"
#include "PluginManifestFile.h"
#include "DialConfigStore.h"
#include "DialOutcome.h"
#include "DialReason.h"
#include "GossipConfigStore.h"
#include "KeepaliveConfigStore.h"
#include "Log.h"
#include "LogText.h"
#if defined( BEEBEEP_USE_MINI_APPS )
#include "CatalogueInstaller.h"
#include "MiniAppInstaller.h"
#include "MiniAppPlugin.h"
#include "MiniAppSession.h"
#endif
#include "NetworkStartProblemWords.h"
#include "NetworkStatsJson.h"
#include "Notification.h"
#include "PngImage.h"
#include "PresetMessageRefusalWords.h"
#include "SmartSendClass.h"
#include "SupportFacts.h"
#include "SupportFile.h"
#include "TextRules.h"
#include "WakeConfigStore.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMetaProperty>
#include <QLocalSocket>
#include <QPointer>
#include <QSet>
#include <QStringDecoder>
#include <QThread>
#include <QTimeZone>
#include <QTimer>

#include <algorithm>
#include <limits>
#include <utility>

namespace
{

/**
 * The scope each registration declares, as the integer CommandManager
 * keeps: named here once so that every one of registerCommands()' lines
 * reads its word.
 */
constexpr int c_scopeNone = static_cast<int>( ConsoleScope::None );
constexpr int c_scopeRead = static_cast<int>( ConsoleScope::Read );
constexpr int c_scopeUser = static_cast<int>( ConsoleScope::User );
constexpr int c_scopeAdmin = static_cast<int>( ConsoleScope::Admin );
constexpr int c_scopeDebug = static_cast<int>( ConsoleScope::Debug );

#if !defined( QT_NO_DEBUG )
/** note_bluetooth_link's link ids: far above any a manager mints, which count up from 1. A Debug build's only, as the command. */
constexpr quint64 c_consoleBluetoothLinkIdBase = quint64( 1 ) << 62;
#endif

using ArgType = CommandArgumentType;

/** @brief `set`'s two closed value sets, any case admitted and handed on in the canonical spelling (CommandValueShape). */
const CommandValueShape c_onOff{ .type = ArgType::String, .enumValues = { QStringLiteral( "on" ), QStringLiteral( "off" ) }, .caseInsensitive = true };
/** @brief The earlier BEEPs' choices: a number, one of 0, 5, 10, 20 (the handler refuses the others in between). */
const CommandValueShape c_earlierBeeps{ .type = ArgType::Int, .minimum = 0, .maximum = 20, .description = QStringLiteral( "0, 5, 10 or 20: the earlier BEEPs taken and handed on; 0 none" ) };
const CommandValueShape c_contactsOrNobody{ .type = ArgType::String, .enumValues = { QStringLiteral( "contacts" ), QStringLiteral( "nobody" ) }, .caseInsensitive = true };
/** @brief set beepSound's words: "own" is set_beep_file's, with its file. */
const CommandValueShape c_textSizes{ .type = ArgType::String, .enumValues = { QStringLiteral( "Small" ), QStringLiteral( "Default" ), QStringLiteral( "Large" ), QStringLiteral( "Larger" ), QStringLiteral( "Largest" ) }, .caseInsensitive = true };
const CommandValueShape c_beepSounds{ .type = ArgType::String, .enumValues = { QStringLiteral( "beebeep" ), QStringLiteral( "beebeep5" ), QStringLiteral( "system" ) }, .caseInsensitive = true };
const CommandValueShape c_everyoneOrContactsOnly{ .type = ArgType::String, .enumValues = { QStringLiteral( "everyone" ), QStringLiteral( "contactsonly" ) }, .caseInsensitive = true };

/** @brief Every DeliveryClass's word, in the bridge's own table: send_plugin_data's enum can never differ from what its handler reads. */
QStringList deliveryClassWords()
{
  QStringList words;
  for( int value = 0; value < static_cast<int>( DeliveryClass::NumDeliveryClasses ); ++value )
    words.append( PluginBridgeWords::deliveryClassWord( static_cast<DeliveryClass>( value ) ) );
  return words;
}

/** @brief Every SendPriority's word, in the bridge's own table, like deliveryClassWords(). */
QStringList priorityWords()
{
  QStringList words;
  for( int value = 0; value < static_cast<int>( SendPriority::NumSendPriorities ); ++value )
    words.append( PluginBridgeWords::priorityWord( static_cast<SendPriority>( value ) ) );
  return words;
}

/** @brief The bounds of a uuid argument: a non-null QUuid, handed on without braces. */
const CommandValueShape c_uuid{ .format = QStringLiteral( "uuid" ) };
/** @brief The bounds of a TCP port argument (omitted where "any port" is meant, never 0). */
const CommandValueShape c_port{ .minimum = 1, .maximum = 65535 };
/** @brief The bounds of an enum argument matched without case, handed on in its registered spelling. */
const CommandValueShape c_anyCase{ .caseInsensitive = true };
/** @brief The bounds of an id past a JSON number's exact range, sent as its decimal text (close_link's linkId). */
const CommandValueShape c_decimalText{ .pattern = QStringLiteral( "^[0-9]+$" ) };
/** @brief The bounds of an int its handler reads as a 32-bit int: past it would be narrowed in silence, so it is refused. */
const CommandValueShape c_int32{ .maximum = std::numeric_limits<qint32>::max() };
/** @brief The bounds of an int its handler reads as an unsigned 32-bit one. */
const CommandValueShape c_uint32{ .maximum = std::numeric_limits<quint32>::max() };
/** @brief The bounds of an array that must name at least one item. */
const CommandValueShape c_notEmpty{ .minItems = 1 };
/** @brief The bounds of a chat message's text (TextRules). */
const CommandValueShape c_chatText{ .maxLength = TextRules::c_maxChatTextLength };
/** @brief The bounds of a code's language (ChatTextFormat::c_maxLanguageLength). */
const CommandValueShape c_codeLanguage{ .maxLength = ChatTextFormat::c_maxLanguageLength };
/** A group rule's days: 0 off, the same top as the user cleanup's. */
const CommandValueShape c_ruleDays{ .minimum = 0, .maximum = Core::c_maxInactiveUserDays };
/** @brief The size of a mesh frame a test sends: its hop byte and one more at least, at most what the mesh pair carries. */
const CommandValueShape c_meshFrameBytes{ .minimum = 2, .maximum = BluetoothMeshFraming::c_maxFrameSize };
const CommandValueShape c_announcementValidSecs{ .minimum = 1, .maximum = 65535 };

/**
 * A client streaming bytes with no newline (accidentally or otherwise)
 * would grow a socket's read buffer without bound if nothing capped it --
 * this is generous for any real command this console supports today (the
 * largest is a chat message's own text) while still bounding the cost of
 * a misbehaving client. Not a threading concern (see ConsoleServer's own
 * class comment on that) -- purely a memory/CPU one.
 */
constexpr qint64 c_maxBufferedLineBytes = 64 * 1024;

/**
 * The write-side counterpart to c_maxBufferedLineBytes: how far behind a
 * subscribed client's own reading is allowed to fall (see
 * ConsoleServer::broadcastEvent()) before it is disconnected rather than
 * handed yet more data.
 */
constexpr qint64 c_maxBufferedWriteBytes = 64 * 1024;

/**
 * The most bytes a pluginDataReceived event carries; a larger datum is
 * announced by its byteCount alone.
 *
 * **Deliberately a cap for every client, not a choice of the subscription**:
 * the bytes on the console only show what a session received -- a plugin
 * outside the process gets its data through the plugin bridge, never here.
 * A game's move or a test's text is far below it; a screen share's frame
 * part is up to 64 KiB, twice in an event (as text and as base64), and a
 * keyframe of a real screen is several of them in a row: a client taking
 * every event was cut off at c_maxBufferedWriteBytes the moment its
 * instance watched a share.
 */
constexpr qsizetype c_maxPluginDataEventBytes = 4 * 1024;

/**
 * How long ConsoleServer::queueFileTransferProgress() holds a transfer's
 * progress before sending the latest one: ten updates a second is all a
 * progress bar or a script can use.
 */
constexpr int c_fileTransferProgressIntervalMsecs = 100;

/**
 * How many wrong "auth" passwords one connection may send before
 * ConsoleServer disconnects it -- the same "never let one misbehaving
 * client hurt this process" reasoning as the two buffer caps above,
 * applied to a basic brute-force guard instead.
 */
constexpr int c_maxFailedAuthAttempts = 3;

#if !defined( QT_NO_DEBUG )
/** How long crash_now waits after its answer before the process ends: the caller must read the answer before the pipe breaks. Debug only, as crash_now. */
constexpr int c_crashNowDelayMsecs = 200;
#endif

/**
 * How long a handler bridging Core's async database-thread reply into one
 * synchronous response line (handleGetChatHistory()'s own
 * Core::chatHistoryLoaded(), and waitForFileTransfers()'s own
 * Core::fileTransferListLoaded()) waits before giving up -- a defensive
 * ceiling for the "nobody ever replies" case (e.g. the database thread
 * isn't running), not a value expected to matter in practice: the
 * underlying query is always a local SQLite read.
 */
constexpr int c_databaseQueryTimeoutMs = 5000;

/** @brief As c_databaseQueryTimeoutMs, for a count that may open tens of thousands of messages, a batch at a time. */
constexpr int c_countQueryTimeoutMs = 60000;

/** @brief set_keep_messages: the chat follows the general rule again. */
constexpr auto c_asInSettingsWord = "AsInSettings";

/** @brief The rules' words, as MessageRetention::wordOf() writes them, and the chat's. */
const QStringList c_keepMessagesWords{ "Forever", "1Year", "6Months", "1Month", "UntilClose", c_asInSettingsWord };

/** @brief How many entries `get_archive` returns when its `limit` is omitted. */
constexpr int c_defaultArchivePageEntries = 50;

/** @brief An archive's link kind as the console writes it. */
QString archiveLinkWord( ChatArchive::LinkKind kind )
{
  switch( kind )
  {
  case ChatArchive::LinkKind::User:
    return QStringLiteral( "user" );
  case ChatArchive::LinkKind::Group:
    return QStringLiteral( "group" );
  case ChatArchive::LinkKind::Everyone:
    return QStringLiteral( "everyone" );
  case ChatArchive::LinkKind::None:
  case ChatArchive::LinkKind::NumLinkKinds:
    break;
  }
  return QStringLiteral( "none" );
}

/** @brief True when chat_id names a chat of this instance -- on Core's thread. */
bool isKnownChat( Core& core, VNumber chat_id )
{
  return chat_id == ID_DEFAULT_CHAT || core.groupManager().findGroup( chat_id ).isValid()
         || ( chat_id != ID_INVALID && chat_id != ID_LOCAL_USER && core.userManager().findUser( chat_id ).isValid() );
}

/** @brief Runs func on context's thread and waits for it; at once when already there. */
void runOnThreadOf( QObject* context, const std::function<void()>& func )
{
  if( QThread::currentThread() == context->thread() )
    func();
  else
    QMetaObject::invokeMethod( context, func, Qt::BlockingQueuedConnection );
}

QJsonObject makeOk( const QJsonObject& data = QJsonObject() )
{
  QJsonObject response;
  response["ok"] = true;
  response["data"] = data;
  return response;
}

/** @brief A search's optional `distance` (0-2) into *distance, left empty when absent; false for a number out of range. */
bool readSearchDistance( const QJsonObject& request, std::optional<SearchDistance>* distance )
{
  if( !request.contains( QLatin1String( "distance" ) ) )
    return true;
  const int value = request.value( QLatin1String( "distance" ) ).toInt( -1 );
  if( value < 0 || value >= static_cast<int>( SearchDistance::NumSearchDistances ) )
    return false;
  *distance = static_cast<SearchDistance>( value );
  return true;
}

QJsonObject makeError( const QString& message )
{
  QJsonObject response;
  response["ok"] = false;
  response["error"] = message;
  return response;
}

/**
 * @brief The same error, with a stable machine-readable `code` beside the text.
 *
 * **Only from the one table** (CommandReplyCode): the text may be
 * reworded or translated, the code never changes, and `help` lists every
 * one a reply may carry.
 */
QJsonObject makeError( const QString& message, CommandReplyCode code )
{
  QJsonObject response = makeError( message );
  response["code"] = CommandReplyCodeWords::codeWord( code );
  return response;
}

/**
 * @brief A group command's refusal: Core's one reason, its text as `error` and its word as `code` (GroupRefusalWords).
 *
 * **Never an empty code**: a refusal Core returned without its reason (a
 * new path that forgot it) answers a plain "not changed", no code, rather
 * than `"error":""`.
 */
QJsonObject makeError( GroupRefusal refusal )
{
  const QString word = GroupRefusalWords::refusalWord( refusal );
  if( word.isEmpty() )
    return makeError( QStringLiteral( "not changed" ) );

  QJsonObject response = makeError( GroupRefusalWords::refusalText( refusal ) );
  response["code"] = word;
  return response;
}

/**
 * @brief A circles command's refusal: its text as `error`, its word as `code` (CircleRefusalWords), and the name and character it is about.
 *
 * `name` is the refused name as sent, `character` the first character the
 * rules do not allow in it (CharacterNotAllowed only) -- what a client
 * shows beside the field it was typed in.
 */
QJsonObject makeError( CircleRefusal refusal, const QString& name )
{
  QJsonObject response = makeError( CircleRefusalWords::refusalText( refusal ) );
  response["code"] = CircleRefusalWords::refusalWord( refusal );
  if( !name.isNull() )
    response["name"] = name;
  if( refusal == CircleRefusal::CharacterNotAllowed )
    response["character"] = CircleName::refusedCharacter( name );
  return response;
}

/** @brief A preset message command's refusal: its text as `error`, its word as `code` (PresetMessageRefusalWords). */
QJsonObject makeError( PresetMessageRefusal refusal )
{
  QJsonObject response = makeError( PresetMessageRefusalWords::refusalText( refusal ) );
  response["code"] = PresetMessageRefusalWords::refusalWord( refusal );
  return response;
}

/** @brief One preset message as list_preset_messages and presetMessagesChanged carry it; `name` empty when it has none. */
QJsonObject presetMessageToJson( const PresetMessage& preset )
{
  return QJsonObject{ { "id", static_cast<VNumberToJson>( preset.id ) }, { "name", preset.name }, { "text", preset.text }, { "label", preset.label() } };
}

/**
 * @brief Why a send to a chat was refused: the room's own reasons with their codes (Core::lastDefaultChatRefusal()), otherwise fallback with no code.
 * @param core The Core whose last send was refused, read on its thread.
 * @param fallback The text when the room did not refuse it: an invalid chat, an empty text.
 */
QJsonObject makeSendRefusal( const Core& core, const QString& fallback )
{
  switch( core.lastDefaultChatRefusal() )
  {
  case DefaultChatRefusal::TooManyPeople:
    return makeError( core.lastDefaultChatRefusalReason(), CommandReplyCode::DefaultChatTooManyPeople );
  case DefaultChatRefusal::TooLong:
    return makeError( core.lastDefaultChatRefusalReason(), CommandReplyCode::DefaultChatTooLong );
  case DefaultChatRefusal::TooFast:
    return makeError( core.lastDefaultChatRefusalReason(), CommandReplyCode::DefaultChatTooFast );
  case DefaultChatRefusal::NobodyOnline:
    return makeError( core.lastDefaultChatRefusalReason(), CommandReplyCode::DefaultChatNobodyOnline );
  case DefaultChatRefusal::TextOnly:
    return makeError( core.lastDefaultChatRefusalReason(), CommandReplyCode::DefaultChatTextOnly );
  case DefaultChatRefusal::ReceiveOnly:
    return makeError( core.lastDefaultChatRefusalReason(), CommandReplyCode::DefaultChatReceiveOnly );
  case DefaultChatRefusal::None:
    break;
  }
  return makeError( fallback );
}

/** @brief Every preset message, in the user's order. */
QJsonArray presetMessagesToJson( const PresetMessageList& list )
{
  QJsonArray presets;
  for( const PresetMessage& preset : list.presetMessages() )
    presets.append( presetMessageToJson( preset ) );
  return presets;
}

// Every field a peer's own UserProfile/UserPreferences/avatar exposes,
// deliberately including ones no console command can *set* on a remote
// user (only on the local one, via set_profile/set_preferences/set_avatar)
// -- this is the read side of "did my change actually reach that peer",
// not just "what can I edit." The avatar's own raw bytes are never
// included (a JSON reply is the wrong shape for that, same reasoning
// UserAvatarPayload's own wire format already settled) -- avatarHash
// (UserMedia::hash(), the same SHA-256 already used for dedup/equality
// everywhere else UserMedia appears) is enough to verify two peers ended
// up with byte-identical avatars without ever transferring the image
// itself over this channel; empty if the user has none. lastConnection
// (epoch-ms, matching chatMessageToJson()'s own timestamp convention, 0 if
// this peer was never actually connected to) is what Core::removeInactiveUsers()
// itself reads to decide eligibility -- exposed here for the same
// observability reason as avatarHash: a script can watch it directly
// instead of only trusting a removal actually happened.
/** The console spelling of a User::Relationship: "Discovered"/"Contact". */
QString relationshipToString( User::Relationship relationship )
{
  return relationship == User::Contact ? QStringLiteral( "Contact" ) : QStringLiteral( "Discovered" );
}

/** The console spelling of a User::RelationshipOrigin: "Undecided"/"Manual". */
QString relationshipOriginToString( User::RelationshipOrigin origin )
{
  switch( origin )
  {
  case User::Manual:
    return QStringLiteral( "Manual" );
  default:
    return QStringLiteral( "Undecided" );
  }
}

// The relationship fields come last: the stored relationship, who decided
// it, the network that promoted it, the key-change suspension, and what
// the permissions actually read right now -- which is why core is needed,
// not just user.
/** @brief The `lanFromBluetooth` event's outcome word and, for an endpoint not dialed, why. */
std::pair<QString, QString> lanFromBluetoothWords( LanFromBluetoothOutcome outcome )
{
  switch( outcome )
  {
    case LanFromBluetoothOutcome::Dialed: return { QStringLiteral( "dialed" ), QString() };
    case LanFromBluetoothOutcome::Linked: return { QStringLiteral( "linked" ), QString() };
    case LanFromBluetoothOutcome::Unreachable: return { QStringLiteral( "unreachable" ), QString() };
    case LanFromBluetoothOutcome::SkippedLinked: return { QStringLiteral( "skipped" ), QStringLiteral( "alreadyLinked" ) };
    case LanFromBluetoothOutcome::SkippedOtherNetwork: return { QStringLiteral( "skipped" ), QStringLiteral( "otherNetwork" ) };
    case LanFromBluetoothOutcome::SkippedPending: return { QStringLiteral( "skipped" ), QStringLiteral( "pending" ) };
    case LanFromBluetoothOutcome::SkippedUnreachable: return { QStringLiteral( "skipped" ), QStringLiteral( "unreachable" ) };
  }
  return { QString(), QString() };
}

/** @brief A user's LinkCapability bits by name, lowest first; a bit this build does not know as "bit<N>". */
QJsonArray linkCapabilitiesToJson( quint32 bits )
{
  QJsonArray names;
  for( int bit = 0; bit < 32; ++bit )
  {
    const quint32 mask = quint32( 1 ) << bit;
    if( ( bits & mask ) == 0 )
      continue;
    switch( static_cast<LinkCapability>( mask ) )
    {
      case LinkCapability::LanEndpoints: names.append( QStringLiteral( "LanEndpoints" ) ); break;
      case LinkCapability::ReducedPhotos: names.append( QStringLiteral( "ReducedPhotos" ) ); break;
      default: names.append( QStringLiteral( "bit%1" ).arg( bit ) ); break;
    }
  }
  return names;
}

/** @brief The console's word for a presence status: "available", "busy", "inCall", "away", "other" (a newer BeeBEEP's). */
QString presenceWord( PresenceStatus status )
{
  switch( status )
  {
  case PresenceStatus::Available: return QStringLiteral( "available" );
  case PresenceStatus::Busy:      return QStringLiteral( "busy" );
  case PresenceStatus::InCall:    return QStringLiteral( "inCall" );
  case PresenceStatus::Away:      return QStringLiteral( "away" );
  case PresenceStatus::NumPresenceStatus:
  case PresenceStatus::Other: break;
  }
  return QStringLiteral( "other" );
}

QJsonObject userToJson( const User& user, const Core& core )
{
  QJsonObject obj;
  obj["id"] = static_cast<VNumberToJson>( user.id() );
  obj["uuid"] = user.privateUuid().toString( QUuid::WithoutBraces );
  obj["displayName"] = user.profile().displayName();
  obj["firstName"] = user.profile().firstName();
  obj["lastName"] = user.profile().lastName();
  obj["birthDate"] = BirthDateRules::toIsoText( user.profile().birthDate() );
  obj["email"] = user.profile().email();
  obj["phoneNumber"] = user.profile().phoneNumber();
  obj["location"] = user.profile().location();
  obj["info"] = user.profile().info();
  obj["color"] = user.profile().color();
  obj["status"] = user.status() == User::Online ? QStringLiteral( "Online" ) : QStringLiteral( "Offline" );
  // Runtime only, and never a status of its own: the peer is Online and
  // its links are open, it simply owes us an answer -- see
  // Core::userNotRespondingChanged().
  obj["notResponding"] = core.isUserNotResponding( user.id() );
  // Its presence status as received (session-only, "available" while Offline): the GUI shows it only on a contact that counts.
  obj["presence"] = presenceWord( user.peerPresence().status );
  obj["outOfSight"] = core.isUserKnownOutOfSight( user.id() ); // by what it declared lately; false while nothing fresh is known
  // The relay it is reported reachable through ("Online through Massimo"), "" while Online or unreached.
  const User hop = core.userManager().findUser( core.reportedRelayHopFor( user.id() ) );
  obj["relayHop"] = hop.isValid() ? hop.privateUuid().toString( QUuid::WithoutBraces ) : QString();
  obj["inDefaultChatReach"] = core.defaultChatReachableUsers().contains( user.id() ); // a message to the room reaches it now, directly or through relayHop
  obj["queuedMessages"] = core.queuedMessageCount( user.id() ); // waiting in our outbox for it
  obj["participatesInDefaultChat"] = user.preferences().participatesInDefaultChat();
  obj["acceptsFileTransfers"] = user.preferences().acceptsFileTransfers();
  obj["acceptsVoiceMessages"] = user.preferences().acceptsVoiceMessages();
  obj["relayMode"] = UserPreferences::relayModeToString( user.preferences().relayMode() );
  // Of a peer's circles only those it shares with us, in our spelling,
  // never the others it is in; for the local user, all of ours.
  obj["circles"] = QJsonArray::fromStringList( core.circles().sharedWith( user.preferences().circles() ).texts() );
  QJsonArray capabilities; // what this peer announced, empty when it never did
  for( const PluginCapability& capability : user.preferences().pluginCapabilities() )
    capabilities.append( QJsonObject{ { "pluginId", capability.pluginId }, { "pluginVersion", static_cast<qint64>( capability.pluginVersion ) } } );
  obj["pluginCapabilities"] = capabilities;
  // What it announced of its build on its last connect: relearned at each, "" before the first.
  obj["appVersion"] = user.systemInfo().appVersion();
  obj["operatingSystem"] = user.systemInfo().operatingSystem();
  obj["deviceName"] = user.systemInfo().localHostName(); // the last one told, kept while offline; "" when none was
  obj["linkCapabilities"] = linkCapabilitiesToJson( user.preferences().linkCapabilities() );
  obj["readableImageTypes"] = QJsonArray::fromStringList( user.preferences().readableImageTypes() ); // [] when unknown
  QJsonArray lan_endpoints; // what it sent over Bluetooth this run, never saved
  for( const LanEndpoint& endpoint : core.peerLanEndpoints( user.id() ) )
    lan_endpoints.append( QJsonObject{ { "address", endpoint.address.toString() }, { "prefixLength", endpoint.prefixLength },
                                       { "port", endpoint.port }, { "networkId", endpoint.networkId } } );
  obj["lanEndpoints"] = lan_endpoints;
  obj["overBluetooth"] = core.isOverBluetooth( user.id() ); // online with Bluetooth its only link: "Online via Bluetooth"
  obj["avatarHash"] = QString::fromLatin1( user.avatar().avatar().hash().toHex() );
  obj["lastConnection"] = user.lastConnection().isValid() ? user.lastConnection().toMSecsSinceEpoch() : 0;
  obj["hidden"] = user.isHidden(); // the inactive-user sweep hid them, kept for their messages
  obj["chatArchived"] = core.isChatArchived( user.id() ); // their private chat is under "Archive", by hand or because hidden
  obj["lastSeenActiveDay"] = user.lastSeenActiveDay(); // what removeInactiveUsers() actually counts from -- see ActiveDayCalendar
  obj["isFavorite"] = user.isFavorite();
  obj["relationship"] = relationshipToString( user.relationship() );
  obj["relationshipOrigin"] = relationshipOriginToString( user.relationshipOrigin() );
  obj["contactByPolicy"] = core.isContactByPolicy( user.id() ); // counted a contact only by the rc's [Network] PasswordHoldersAreContacts, never stored
  obj["contactSuspendedByKeyChange"] = user.isContactSuspendedByKeyChange();
  obj["keyChangeUnconfirmed"] = user.isE2eKeyChangeUnconfirmed(); // its key was replaced: what we write to it waits for confirm_key_change
  obj["effectiveRelationship"] = relationshipToString( core.effectiveRelationship( user.id() ) );
  obj["e2ePublicKey"] = QString::fromLatin1( user.e2ePublicKey().toHex() ); // the key pinned for this user, "" while none is
  obj["signingPublicKey"] = QString::fromLatin1( user.signingPublicKey().toHex() ); // pinned with it, "" while none is
  obj["proven"] = core.isIdentityProven( user.id() );
  // How the pinned keys came to be trusted: in person, introduced by an admin's signed snapshot, or neither.
  obj["trustSource"] = user.trustLevel() == User::Verified ? QStringLiteral( "verified" )
                       : !user.introducedBy().isNull() ? QStringLiteral( "introduced" ) : QStringLiteral( "unverified" );
  obj["introducedBy"] = user.introducedBy().isNull() ? QString() : user.introducedBy().toString( QUuid::WithoutBraces );
  obj["invitableAsNewContact"] = core.isInvitableAsNewContact( user.id() ); // met directly, not a Contact: an invitation from "All" makes it one
#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  obj["isLegacy"] = core.isLegacyPeer( user.id() ); // a BeeBEEP 5 peer: reached through the bridge now, or last met there
#else
  obj["isLegacy"] = false; // no bridge in this build: no 5.x peer, the field kept for a stable shape
#endif
  return obj;
}

QJsonObject blockedUserToJson( const BlockedUser& blocked_user )
{
  QJsonObject obj;
  obj["userUuid"] = blocked_user.userUuid.toString( QUuid::WithoutBraces );
  obj["displayName"] = blocked_user.displayName;
  obj["firstName"] = blocked_user.firstName;
  obj["lastName"] = blocked_user.lastName;
  obj["blockedAt"] = blocked_user.blockedAt.isValid() ? blocked_user.blockedAt.toMSecsSinceEpoch() : 0;
  return obj;
}

QJsonObject groupToJson( const Group& group )
{
  QJsonObject obj;
  obj["id"] = static_cast<VNumberToJson>( group.id() );
  obj["uuid"] = group.privateUuid().toString( QUuid::WithoutBraces ); // the same group on every member, whatever its local id
  obj["name"] = group.name();
  obj["color"] = group.color();

  QJsonArray member_ids;
  for( VNumber user_id : group.usersId() )
    member_ids.append( static_cast<VNumberToJson>( user_id ) );
  obj["memberIds"] = member_ids;

  QJsonArray admin_ids;
  for( VNumber user_id : group.adminsId() )
    admin_ids.append( static_cast<VNumberToJson>( user_id ) );
  obj["adminIds"] = admin_ids;

  obj["isDefault"] = group.groupType() == Group::DefaultGroup;
  // The rules as every member holds them, signed by the admin who set them
  // last: who that is, and when (0 never set, "" unsigned).
  const GroupTrailingAspect rules_aspect = group.trailingAspect( static_cast<quint8>( GroupAspectSigning::TrailingAspect::Rules ) );
  obj["rules"] = QJsonObject{
    { "addMode", GroupRules::addModeName( group.rules().addMode ) },
    { "removeAfterDays", group.rules().removeAfterDays },
    { "lastModified", rules_aspect.lastModified.isValid() ? rules_aspect.lastModified.toMSecsSinceEpoch() : qint64( 0 ) },
    { "setBy", rules_aspect.signature.isSigned() ? rules_aspect.signature.signerUuid.toString( QUuid::WithoutBraces ) : QString() } };
  return obj;
}

/** @brief A ChatActivity's console name -- the typingStateChanged event's "activity" and send_typing's own argument. */
QString chatActivityToString( ChatActivity activity )
{
  switch( activity )
  {
    case ChatActivity::Typing: return QStringLiteral( "Typing" );
    case ChatActivity::RecordingVoice: return QStringLiteral( "RecordingVoice" );
    case ChatActivity::Idle: default: return QStringLiteral( "Idle" );
  }
}

/** @brief Why a name was refused, for a console error -- empty when it is fine. */
QString nameProblemToString( TextRules::NameProblem problem )
{
  switch( problem )
  {
    case TextRules::NameProblem::Empty: return QStringLiteral( "name must not be empty" );
    case TextRules::NameProblem::FirstCharacterNotLetterOrDigit: return QStringLiteral( "name must start with a letter or a digit" );
    case TextRules::NameProblem::TooLong: return QStringLiteral( "name is longer than %1 characters" ).arg( TextRules::c_maxNameLength );
    case TextRules::NameProblem::TooManyBytes: return QStringLiteral( "name is longer than %1 bytes in UTF-8: use fewer emoji or special characters" ).arg( TextRules::c_maxNameUtf8Bytes );
    case TextRules::NameProblem::None: default: return QString();
  }
}

/**
 * @brief The refusal of a name that breaks TextRules' name rules, code invalidValue; an empty object when it keeps them.
 *
 * **Only a name that changes is judged**, Core's own rule (Core::updateLocalProfile(),
 * Core::updateGroupIdentity()): a name saved before the rules -- or given by a 5.x
 * peer -- never blocks editing another field. Pass the saved name as saved_name,
 * or an empty string where nothing is saved yet (a new group).
 */
QJsonObject nameRefusal( const QString& name, const QString& saved_name )
{
  if( !saved_name.isEmpty() && name == saved_name )
    return QJsonObject();
  const QString problem = nameProblemToString( TextRules::validateName( name ) );
  return problem.isEmpty() ? QJsonObject() : makeError( problem, CommandReplyCode::InvalidValue );
}

/** @brief Why a birth date was refused, for a console error -- empty when it is fine. */
QString birthDateProblemToString( BirthDateRules::BirthDateProblem problem )
{
  switch( problem )
  {
    case BirthDateRules::BirthDateProblem::InFuture: return QStringLiteral( "birthDate must not be in the future" );
    case BirthDateRules::BirthDateProblem::Before1900: return QStringLiteral( "birthDate must not be before %1" ).arg( BirthDateRules::c_earliestYear );
    case BirthDateRules::BirthDateProblem::None: case BirthDateRules::BirthDateProblem::NumBirthDateProblems: default: return QString();
  }
}

QString receiptStateToString( ChatMessage::ReceiptState state )
{
  switch( state )
  {
    case ChatMessage::ReceiptState::Sent: return QStringLiteral( "Sent" );
    case ChatMessage::ReceiptState::Delivered: return QStringLiteral( "Delivered" );
    case ChatMessage::ReceiptState::Read: return QStringLiteral( "Read" );
    case ChatMessage::ReceiptState::Failed: return QStringLiteral( "Failed" );
    case ChatMessage::ReceiptState::Pending: default: return QStringLiteral( "Pending" );
  }
}

/** @brief Why a copy failed, as the console says it: the reason of a `chatMessageReceiptChanged` event; empty for None. */
/** @brief A waiting copy's reason as the console names it. */
QString waitingReasonToString( WaitingReason reason )
{
  switch( reason )
  {
    case WaitingReason::Leaving: return QStringLiteral( "leaving" );
    case WaitingReason::Offline: return QStringLiteral( "offline" );
    case WaitingReason::OutOfSight: return QStringLiteral( "outOfSight" );
    case WaitingReason::NetworkDown: return QStringLiteral( "networkDown" );
    case WaitingReason::KeyChangeUnconfirmed: return QStringLiteral( "keyChangeUnconfirmed" );
    case WaitingReason::NumWaitingReasons: break;
  }
  return QStringLiteral( "leaving" );
}

/** @brief One chat's waiting messages as JSON: chatId, messageCount, recipients (userId, reason, offlineSince ms or 0). */
QJsonObject waitingMessagesToJson( VNumber chat_id, const WaitingMessages& waiting )
{
  QJsonArray recipients;
  for( const WaitingRecipient& recipient : waiting.recipients )
    recipients.append( QJsonObject{ { "userId", static_cast<VNumberToJson>( recipient.userId ) },
                                    { "reason", waitingReasonToString( recipient.reason ) },
                                    { "offlineSince", recipient.offlineSince.isValid() ? recipient.offlineSince.toMSecsSinceEpoch() : qint64( 0 ) } } );
  return QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "messageCount", waiting.messageCount }, { "recipients", recipients } };
}

QString receiptReasonToString( ChatMessageReceiptReason reason )
{
  switch( reason )
  {
    case ChatMessageReceiptReason::NotDeliveredInTime: return QStringLiteral( "notDeliveredInTime" );
    case ChatMessageReceiptReason::WaitedTooLong: return QStringLiteral( "waitedTooLong" );
    case ChatMessageReceiptReason::RecipientHidden: return QStringLiteral( "recipientHidden" );
    case ChatMessageReceiptReason::None: case ChatMessageReceiptReason::NumChatMessageReceiptReasons: default: return QString();
  }
}

/** @brief Why copies were withdrawn, as the console says it: the reason of a `chatMessageRecipientsWithdrawn` event. */
QString withdrawalReasonToString( ChatMessageWithdrawalReason reason )
{
  switch( reason )
  {
    case ChatMessageWithdrawalReason::InvitationExpired: return QStringLiteral( "invitationExpired" );
    case ChatMessageWithdrawalReason::DeletedBySender: return QStringLiteral( "deletedBySender" );
    case ChatMessageWithdrawalReason::OutOfSight: case ChatMessageWithdrawalReason::NumChatMessageWithdrawalReasons: default: return QStringLiteral( "outOfSight" );
  }
}

/** @brief The kind of a chat by Core's own rule (resolveChatParticipants()): `default`, `group` or `private`. */
QString chatKindOf( const Core& core, VNumber chat_id )
{
  if( chat_id == ID_DEFAULT_CHAT )
    return QStringLiteral( "default" );
  const Group group = core.groupManager().findGroup( chat_id );
  return group.isValid() && group.groupType() == Group::CustomGroup ? QStringLiteral( "group" ) : QStringLiteral( "private" );
}

/** @brief A user's display name as a person reads it -- ours included; empty when unknown, never the uuid in its place. */
QString userNameOf( const Core& core, VNumber user_id )
{
  const User user = user_id == ID_LOCAL_USER ? core.userManager().localUser() : core.userManager().findUser( user_id );
  return user.isValid() ? user.profile().displayName() : QString();
}

/** @brief A chat's name as a person reads it: the group's, BEEP's, or the peer's of a private chat. */
QString chatNameOf( const Core& core, VNumber chat_id )
{
  const Group group = core.groupManager().findGroup( chat_id );
  if( group.isValid() && group.groupType() != Group::PrivateGroup )
    return group.name();
  return userNameOf( core, chat_id );
}

QString fileTransferStateToString( FileTransferState state )
{
  switch( state )
  {
    case FileTransferState::Offered: return QStringLiteral( "Offered" );
    case FileTransferState::Accepted: return QStringLiteral( "Accepted" );
    case FileTransferState::Requesting: return QStringLiteral( "Requesting" );
    case FileTransferState::Transferring: return QStringLiteral( "Transferring" );
    case FileTransferState::Paused: return QStringLiteral( "Paused" );
    case FileTransferState::Completed: return QStringLiteral( "Completed" );
    case FileTransferState::Rejected: return QStringLiteral( "Rejected" );
    case FileTransferState::Failed: return QStringLiteral( "Failed" );
    case FileTransferState::Canceled: return QStringLiteral( "Canceled" );
    case FileTransferState::None: default: return QStringLiteral( "None" );
  }
}

QString fileTransferDirectionToString( FileTransferRecord::Direction direction )
{
  return direction == FileTransferRecord::Direction::Send ? QStringLiteral( "Send" ) : QStringLiteral( "Receive" );
}

QString fileTransferControlReasonToString( FileTransferControlPayload::Reason reason )
{
  switch( reason )
  {
    case FileTransferControlPayload::Reason::UserDeclined: return QStringLiteral( "UserDeclined" );
    case FileTransferControlPayload::Reason::LocalPolicyBlocked: return QStringLiteral( "LocalPolicyBlocked" );
    case FileTransferControlPayload::Reason::AlreadyReceived: return QStringLiteral( "AlreadyReceived" );
    case FileTransferControlPayload::Reason::AlreadyDownloading: return QStringLiteral( "AlreadyDownloading" );
    case FileTransferControlPayload::Reason::AwaitingDecision: return QStringLiteral( "AwaitingDecision" );
    case FileTransferControlPayload::Reason::NoLongerAvailable: return QStringLiteral( "NoLongerAvailable" );
    case FileTransferControlPayload::Reason::FileTypeNotAllowed: return QStringLiteral( "FileTypeNotAllowed" );
    case FileTransferControlPayload::Reason::LegacyPolicy: return QStringLiteral( "LegacyPolicy" );
    case FileTransferControlPayload::Reason::SourceChanged: return QStringLiteral( "SourceChanged" );
    case FileTransferControlPayload::Reason::LocalError: default: return QStringLiteral( "LocalError" );
  }
}

QJsonObject fileTransferRecordToJson( const FileTransferRecord& record )
{
  QJsonObject obj;
  obj["messageUuid"] = record.messageId.toString( QUuid::WithoutBraces );
  obj["peerUuid"] = record.peerUuid.toString( QUuid::WithoutBraces );
  obj["direction"] = fileTransferDirectionToString( record.direction );
  obj["state"] = fileTransferStateToString( record.state );
  obj["fileName"] = record.fileName;
  obj["fileSize"] = static_cast<double>( record.fileSize );
  obj["bytesCheckpoint"] = static_cast<double>( record.bytesCheckpoint );
  obj["contentHash"] = QString::fromLatin1( record.contentHash.toHex() );
  obj["localPath"] = record.localPath;
  obj["heldBy"] = record.heldBy == FileTransferHold::ThisPerson ? QStringLiteral( "ThisPerson" ) : record.heldBy == FileTransferHold::OtherPerson ? QStringLiteral( "OtherPerson" ) : QStringLiteral( "None" );
  obj["sourcePath"] = record.sourcePath; // Send only: the original the person chose, served from where it is; empty for a file BeeBEEP made's copy
  if( record.rejectReason )
    obj["rejectReason"] = fileTransferControlReasonToString( *record.rejectReason ); // why it ended on the peer's word: a reject, or NoLongerAvailable on a download
  obj["updatedAt"] = record.updatedAt.isValid() ? record.updatedAt.toMSecsSinceEpoch() : 0;
  obj["offeredActiveDay"] = record.offeredActiveDay; // 0 on a Receive row, and on a Send row the TTL sweep has not stamped yet -- FileTransferRecord::offeredActiveDay
  return obj;
}

/** A stable lower-case name for what an answer to a group invitation came to (the groupInvitationAnswered event). */
QString invitationAnswerOutcomeName( Core::InvitationAnswerOutcome outcome )
{
  switch( outcome )
  {
  case Core::InvitationAnswerOutcome::Joined:        return QStringLiteral( "joined" );
  case Core::InvitationAnswerOutcome::AlreadyMember: return QStringLiteral( "alreadyMember" );
  case Core::InvitationAnswerOutcome::Declined:      return QStringLiteral( "declined" );
  case Core::InvitationAnswerOutcome::NoLongerValid: return QStringLiteral( "noLongerValid" );
  case Core::InvitationAnswerOutcome::Refused:       return QStringLiteral( "refused" );
  }
  return QString();
}

/** A PluginSession record as list_plugin_sessions and the events show it. */
QJsonObject pluginSessionToJson( const PluginSession& session )
{
  QJsonArray participants;
  for( const QUuid& participant : session.participants )
    participants.append( participant.toString( QUuid::WithoutBraces ) );
  QJsonArray invites;
  for( const PluginInviteRecord& invite : session.invites )
  {
    invites.append( QJsonObject{ { "userUuid", invite.userId.toString( QUuid::WithoutBraces ) },
                                 { "state", PluginInviteRecord::stateName( invite.state ) },
                                 { "sentAt", invite.sentAtMsecs },
                                 { "expiresAt", invite.expiresAtMsecs },
                                 { "answeredAt", invite.answeredAtMsecs } } );
  }
  return QJsonObject{ { "sessionId", session.sessionId.toString( QUuid::WithoutBraces ) },
                      { "pluginId", session.pluginId },
                      { "pluginVersion", static_cast<qint64>( session.pluginVersion ) },
                      { "modeId", session.modeId },
                      { "chatUuid", session.chatId.isNull() ? QString() : session.chatId.toString( QUuid::WithoutBraces ) },
                      { "inviterUuid", session.inviterId.toString( QUuid::WithoutBraces ) },
                      { "participants", participants },
                      { "invites", invites },
                      { "state", PluginSession::stateName( session.state ) },
                      { "persistent", session.persistent },
                      { "createdAt", session.createdAtMsecs },
                      { "updatedAt", session.updatedAtMsecs },
                      { "startedAt", session.startedAtMsecs },
                      { "endedAt", session.endedAtMsecs },
                      { "nextSequence", static_cast<qint64>( session.nextSequence ) } };
}

/** A mode's session options as list_plugins shows them. */
QJsonArray sessionOptionsToJson( const QList<PluginSessionOption>& options )
{
  QJsonArray array;
  for( const PluginSessionOption& option : options )
    array.append( QJsonObject{ { "id", option.id }, { "name", option.name }, { "description", option.description }, { "stateWord", option.stateWord } } );
  return array;
}


// The per-recipient half of what Message Info shows. The two instants are
// **this machine's own** arrival times, never the peer's clock (see
// CoreChat.cpp's receiptArrivalTime()): a scripted check can therefore
// compare them against its own wall clock.
//
// **Deliberately only in a reply, never in a broadcast event**: Core
// re-emits chatMessageAdded at every dispatch and every receipt, so a
// message to N peers is ~2N events, and an array of N entries in each is
// N^2 bytes on every subscribed console -- megabytes within a second in
// a large mesh, far past c_maxBufferedWriteBytes.
QJsonArray chatMessageRecipientsToJson( const ChatMessage& message )
{
  QJsonArray recipients_array;
  for( VNumber recipient_id : message.recipients() )
  {
    const RecipientInfo info = message.recipientInfo( recipient_id );
    recipients_array.append( QJsonObject{ { "recipientId", static_cast<VNumberToJson>( recipient_id ) },
                                          { "state", receiptStateToString( info.state ) },
                                          { "deliveredAt", info.deliveryTimestamp.isValid() ? info.deliveryTimestamp.toMSecsSinceEpoch() : 0 },
                                          { "readAt", info.readTimestamp.isValid() ? info.readTimestamp.toMSecsSinceEpoch() : 0 } } );
  }
  return recipients_array;
}

// The same json["id"].toVariant().toULongLong() idiom ChatMessage::fromJsonObject()
// already uses to decode a VNumber -- reused here rather than inventing a
// second convention for the same problem.
VNumber jsonToVNumber( const QJsonValue& value )
{
  return static_cast<VNumber>( value.toVariant().toULongLong() );
}

/** @brief Where a search is, as `status` and `searchCompleted` say it. */
QString searchStateWord( SearchProgress::State state )
{
  switch( state )
  {
  case SearchProgress::State::Searching:
    return QStringLiteral( "searching" );
  case SearchProgress::State::Finished:
    return QStringLiteral( "finished" );
  case SearchProgress::State::Stopped:
    return QStringLiteral( "stopped" );
  case SearchProgress::State::None:
  case SearchProgress::State::NumStates:
    break;
  }
  return QStringLiteral( "none" );
}

QJsonObject searchProgressToJson( const SearchProgress& search )
{
  QJsonArray found;
  for( VNumber user_id : search.foundUsers )
    found.append( static_cast<VNumberToJson>( user_id ) );
  return QJsonObject{ { "state", searchStateWord( search.state ) },
                      { "distance", static_cast<int>( search.distance ) },
                      { "permille", search.permille },
                      { "secondsLeft", search.secondsLeft },
                      { "oneNetwork", search.oneNetwork },
                      { "addressesAsked", search.addressesAsked },
                      { "foundUserIds", found } };
}
} // anonymous namespace

QJsonObject ConsoleServer::pollToJson( const ChatMessage& message ) const
{
  const ChatPoll poll = m_core.countedPoll( message );
  QJsonArray counts;
  for( int count : poll.counts() )
    counts.append( count );
  QJsonArray votes;
  for( const ChatPollVote& vote : poll.votes() )
  {
    if( !vote.hasAnswers() )
      continue;
    QJsonArray answers;
    for( quint8 index : vote.answers )
      answers.append( static_cast<int>( index ) );
    // A closed poll's record keeps the name the voter had then.
    const QString voter_name = poll.isClosed() && poll.recordKnown() && !vote.name.isEmpty() ? vote.name : userNameOf( m_core, vote.voterId );
    votes.append( QJsonObject{ { "voterId", static_cast<VNumberToJson>( vote.voterId ) }, { "voterName", voter_name }, { "answers", answers } } );
  }
  QJsonArray mine;
  for( quint8 index : poll.vote( ID_LOCAL_USER ).answers )
    mine.append( static_cast<int>( index ) );
  QJsonArray not_voted;
  if( !poll.isClosed() )
  {
    for( VNumber user_id : m_core.pollElectorate( message ) )
    {
      if( !poll.vote( user_id ).hasAnswers() )
        not_voted.append( QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) }, { "userName", userNameOf( m_core, user_id ) } } );
    }
  }
  else
  {
    for( const ChatPollElector& absentee : poll.absentees() )
    {
      const VNumber user_id = absentee.uuid == m_core.userManager().localUser().privateUuid() ? ID_LOCAL_USER : m_core.userManager().findUserByUuid( absentee.uuid ).id();
      not_voted.append( QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) }, { "userName", absentee.name } } );
    }
  }
  return QJsonObject{ { "answers", QJsonArray::fromStringList( poll.answers() ) },
                      { "multipleAnswers", poll.multipleAnswers() },
                      { "closed", poll.isClosed() },
                      { "closedAt", poll.isClosed() ? poll.closedAt().toMSecsSinceEpoch() : qint64( 0 ) },
                      { "counts", counts },
                      { "voterCount", poll.voterCount() },
                      { "votes", votes },
                      { "myAnswers", mine },
                      { "notVoted", not_voted },
                      { "recordKnown", !poll.isClosed() || poll.recordKnown() } };
}

QJsonObject ConsoleServer::chatMessageToJson( const ChatMessage& message ) const
{
  QJsonObject obj;
  obj["id"] = static_cast<VNumberToJson>( message.id() );
  obj["messageUuid"] = message.messageUuid().toString( QUuid::WithoutBraces );
  obj["groupId"] = static_cast<VNumberToJson>( message.groupId() );
  obj["senderId"] = static_cast<VNumberToJson>( message.senderId() );
  obj["text"] = message.text();
  obj["timestamp"] = message.timestamp().toMSecsSinceEpoch();
  obj["overallState"] = receiptStateToString( message.overallState() );
  obj["isAutoResponse"] = message.isAutoResponse();
  obj["isTemporary"] = message.isTemporary();

  if( message.hasAttachment() )
  {
    QJsonObject attachment_obj;
    attachment_obj["fileName"] = message.attachment().fileName;
    attachment_obj["fileSize"] = static_cast<double>( message.attachment().fileSize );
    attachment_obj["contentHash"] = QString::fromLatin1( message.attachment().contentHash.toHex() );
    attachment_obj["mimeType"] = message.attachment().mimeType;
    if( message.attachment().reducedForBluetooth )
      attachment_obj["reducedForBluetooth"] = true;
    if( message.attachment().isVoiceMessage )
    {
      attachment_obj["isVoiceMessage"] = true;
      attachment_obj["durationMs"] = message.attachment().durationMs;
      QJsonArray waveform_array;
      for( const char bar : message.attachment().waveform )
        waveform_array.append( static_cast<int>( static_cast<quint8>( bar ) ) );
      attachment_obj["waveform"] = waveform_array;
      obj["isVoicePlayed"] = message.isVoicePlayed();
    }
    obj["attachment"] = attachment_obj;
  }
  if( message.isForwarded() )
    obj["forwardedFromSenderName"] = message.forwardedFromSenderName();

  // Step 7: the invitation and the answer blocks, what the harness needs
  // to answer one or to see what an answer said.
  if( message.isInvitation() )
  {
    const GroupInvitation& invitation = message.invitation();
    obj["invitation"] = QJsonObject{ { "groupUuid", invitation.groupUuid.toString( QUuid::WithoutBraces ) },
                                     { "groupName", invitation.groupName },
                                     { "memberCount", static_cast<qint64>( invitation.memberCount ) },
                                     { "invitationId", invitation.invitationId.toString( QUuid::WithoutBraces ) },
                                     { "expiresAt", invitation.expiresAt.isValid() ? invitation.expiresAt.toMSecsSinceEpoch() : qint64( 0 ) } };
  }
  if( message.isInvitationAnswer() )
  {
    const GroupInvitationAnswer& answer = message.invitationAnswer();
    obj["invitationAnswer"] = QJsonObject{ { "groupUuid", answer.groupUuid.toString( QUuid::WithoutBraces ) },
                                           { "invitationId", answer.invitationId.toString( QUuid::WithoutBraces ) },
                                           { "answer", GroupInvitationAnswer::answerName( answer.answer ) } };
  }
  // The invitation to a plugin session and its answer.
  if( message.isPluginInvitation() )
    obj["pluginInvitation"] = message.pluginInvitation().toJsonObject();
  if( message.isPluginInvitationAnswer() )
  {
    const PluginInvitationAnswer& answer = message.pluginInvitationAnswer();
    obj["pluginInvitationAnswer"] = QJsonObject{ { "sessionId", answer.sessionId.toString( QUuid::WithoutBraces ) },
                                                 { "answer", PluginInvitationAnswer::answerName( answer.answer ) },
                                                 { "answeredAt", answer.answeredAt.isValid() ? answer.answeredAt.toMSecsSinceEpoch() : qint64( 0 ) } };
  }
  // A poll: the question is the text; the counts, every vote by local id, ours.
  if( message.isPoll() )
    obj["poll"] = pollToJson( message );

  // Code: the kind always (a script checks it), the language when told.
  obj["textKind"] = ChatTextFormat::kindName( message.textFormat().kind );
  if( message.isCode() && !message.textFormat().language.isEmpty() )
    obj["language"] = message.textFormat().language;

  // What BEEP does not take: its preview in the room, and the whole message's mark in the private chat.
  if( message.isDefaultChatPreview() )
    obj["defaultChatPreview"] = message.defaultChatPreview().toJsonObject();
  if( message.isSentToEveryone() )
    obj["sentToEveryone"] = true;

  // A missed attempt at a mode that rings, sent by its inviter or written here (writtenHere).
  if( message.isPluginMissedAttempt() )
  {
    QJsonObject attempt = message.pluginMissedAttempt().toJsonObject();
    attempt["reason"] = PluginMissedAttempt::reasonName( message.pluginMissedAttempt().reason() );
    attempt["writtenHere"] = message.isWrittenHere();
    obj["pluginMissedAttempt"] = attempt;
  }

  // Who the text calls, by local id (null for "@all"), and whether that is us.
  if( !message.mentions().isEmpty() )
  {
    QJsonArray mentions_array;
    for( const ChatMention& mention : message.mentions() )
    {
      const QJsonValue user_id = mention.isEveryone() ? QJsonValue( QJsonValue::Null )
                                                      : QJsonValue( static_cast<VNumberToJson>( m_core.userManager().findUserByUuid( mention.userUuid ).id() ) );
      mentions_array.append( QJsonObject{ { "userId", user_id }, { "start", static_cast<qint64>( mention.start ) }, { "length", static_cast<qint64>( mention.length ) } } );
    }
    obj["mentions"] = mentions_array;
  }
  obj["mentionsMe"] = message.mentionsMe();
  obj["editedAt"] = message.editedAt().isValid() ? message.editedAt().toMSecsSinceEpoch() : qint64( 0 );
  obj["changeShownAt"] = message.changeShownAt().isValid() ? message.changeShownAt().toMSecsSinceEpoch() : qint64( 0 );
  obj["deletedAt"] = message.deletedAt().isValid() ? message.deletedAt().toMSecsSinceEpoch() : qint64( 0 );
  if( message.isReply() )
    obj["replyToDeleted"] = message.isReplyToDeleted();

  QJsonArray reactions_array;
  const QHash<VNumber, ChatMessageReaction>& reactions = message.reactions();
  for( auto it = reactions.cbegin(); it != reactions.cend(); ++it )
  {
    reactions_array.append( QJsonObject{ { "reactorId", static_cast<VNumberToJson>( it.key() ) },
                                         { "emoji", it.value().emoji },
                                         { "timestamp", it.value().timestamp.toMSecsSinceEpoch() },
                                         { "pendingRecipientIds", static_cast<int>( it.value().pendingRecipientIds.size() ) } } );
  }
  obj["reactions"] = reactions_array;

  // Who and where, so a client (a bot) needs no second lookup: the sender's
  // display name, empty when unknown (never the uuid in its place), and the
  // kind of chat by Core's own rule (resolveChatParticipants()).
  // A stranger or a venue over Bluetooth (senderId ID_PUBLIC_SENDER): the name its packet carried, and its key as the
  // short fingerprint a person is shown, never the key itself.
  obj["senderName"] = message.hasPublicSender() ? message.publicSender().name : userNameOf( m_core, message.senderId() );
  if( message.hasPublicSender() )
    obj["publicSender"] = QJsonObject{ { "kind", ChatMessagePublicSender::kindName( message.publicSender().kind ) },
                                       { "name", message.publicSender().name },
                                       { "fingerprint", message.publicSender().shortFingerprint() } };
  if( message.isCallForHelp() )
    obj["callForHelp"] = true;
  obj["chatKind"] = chatKindOf( m_core, message.groupId() );

  return obj;
}

ConsoleServer::ConsoleServer( Core& core, const ConsoleServerConfig& config, QObject* parent )
  : QLocalServer( parent )
  , m_core( core )
  , m_config( config )
  , m_authPause( config.authPause )
{
  setObjectName( "ConsoleServer" );
  m_authClock.start();
  m_heldPasswordsTimer.setSingleShot( true );
  connect( &m_heldPasswordsTimer, &QTimer::timeout, this, &ConsoleServer::releaseHeldPasswords );
  m_fileTransferProgressTimer.setSingleShot( true );
  m_fileTransferProgressTimer.setInterval( c_fileTransferProgressIntervalMsecs );
  connect( &m_fileTransferProgressTimer, &QTimer::timeout, this, &ConsoleServer::flushFileTransferProgress );
  m_farewellTimer.setSingleShot( true );
  connect( &m_farewellTimer, &QTimer::timeout, this, &ConsoleServer::onFarewellBudgetSpent );
  connect( this, &QLocalServer::newConnection, this, &ConsoleServer::onNewConnection );
  wireToCore();
  m_commandManager.setScopeNames( ConsoleScopeWords::scopeWords() );
  registerCommands();
  // Without --console-debug the harness's own commands do not exist at all:
  // "unknown command", absent from help.
  if( !m_config.debug )
    m_commandManager.removeCommandsAbove( c_scopeAdmin );
  // Without a file root a path on this machine is admin's, so a user
  // connection -- a bot's -- cannot hand a peer ~/.ssh/id_ed25519; with one,
  // the guard admits a path inside it.
  if( m_config.fileRoot.isEmpty() )
    m_commandManager.raiseLocalPathArguments( c_scopeAdmin );
  m_commandManager.setGuard( [ this ]( const QString& name, QJsonObject& request, QLocalSocket* socket ) { return guard( name, request, socket ); } );
  m_commandManager.setResolver( [ this ]( const QString& name, QJsonObject& request, QLocalSocket* socket ) { return resolvePaths( name, request, socket ); } );
  mp_guiAnswerRoute = std::make_shared<ConsoleGuiAnswerRoute>( this );
}

ConsoleServer::~ConsoleServer()
{
  mp_guiAnswerRoute->close();
}

bool ConsoleServer::listen( const QString& name )
{
  setSocketOptions( QLocalServer::UserAccessOption );
  const bool listening = QLocalServer::listen( name );
  if( listening )
    qCDebug( lcApp ) << qPrintable( objectName() ) << "listening on local socket:" << LogText::ownPath( fullServerName() );
  else
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to bind local socket" << LogText::ownPath( name ) << "--" << errorString();

  return listening;
}

void ConsoleServer::onNewConnection()
{
  while( hasPendingConnections() )
  {
    QLocalSocket* socket = nextPendingConnection();
    if( socket == Q_NULLPTR )
      continue;

    m_clients.append( socket );
    connect( socket, &QLocalSocket::readyRead, this, [ this, socket ]() { onReadyRead( socket ); } );
    connect( socket, &QLocalSocket::disconnected, this, [ this, socket ]() { onDisconnected( socket ); } );

    // Every connection starts subscribed to the event channel (see this
    // class's own doc comment) -- broadcastEvent() itself still withholds
    // events from a socket that hasn't authenticated yet when a password is
    // configured, so this is never a wider leak than the old opt-in
    // "subscribe" command allowed.
    m_subscribedClients.insert( socket );
    m_clientScopes.insert( socket, initialScope() );
    sendBanner( socket );
  }
  reportConnectionChanges();
}

void ConsoleServer::sendBanner( QLocalSocket* socket ) const
{
  const QString version = QCoreApplication::applicationVersion();
  QJsonObject banner;
  banner["banner"] = QStringLiteral( "BeeBEEP version %1 - console mode" ).arg( version );
  banner["version"] = version;
  banner["scope"] = ConsoleScopeWords::scopeWord( scopeOf( socket ) );
  if( m_config.debug )
    banner["debug"] = true;
  socket->write( QJsonDocument( banner ).toJson( QJsonDocument::Compact ) );
  socket->write( "\n" );
}

void ConsoleServer::runOnCoreThread( const std::function<void()>& func ) const
{
  if( QThread::currentThread() == m_core.thread() )
    func();
  else
    QMetaObject::invokeMethod( &m_core, func, Qt::BlockingQueuedConnection );
}

void ConsoleServer::onDisconnected( QLocalSocket* socket )
{
  forgetClient( socket );
  releaseSocket( socket );
  reportConnectionChanges();
}

void ConsoleServer::forgetClient( QLocalSocket* socket )
{
  m_clients.removeAll( socket );
  m_subscribedClients.remove( socket );
  m_eventFilters.remove( socket );
  m_clientScopes.remove( socket );
  m_failedAuthAttempts.remove( socket );
  m_heldPasswords.removeIf( [ socket ]( const auto& held ) { return !held.first || held.first == socket; } );
  m_guiWaits.remove( socket ); // its window's answer, if it still comes, is late
}

void ConsoleServer::releaseSocket( QLocalSocket* socket )
{
  if( isRunningCommand() )
    m_parkedSockets.append( socket ); // see m_parkedSockets
  else
    socket->deleteLater();
}

void ConsoleServer::reportConnectionChanges()
{
  const int count = connectedCount();
  const ConsoleScope highest_scope = highestConnectedScope();
  const bool count_changed = count != m_reportedConnectedCount;
  const bool scope_changed = highest_scope != m_reportedHighestScope;
  m_reportedConnectedCount = count;
  m_reportedHighestScope = highest_scope;
  if( count_changed )
    emit connectedCountChanged( count );
  if( scope_changed )
    emit highestConnectedScopeChanged( highest_scope );
}

void ConsoleServer::onReadyRead( QLocalSocket* socket )
{
  // A connection waiting on the window reads nothing more until answerGui(),
  // and one whose password is held nothing more until it is answered: its
  // later lines stay in the socket, so its replies keep their order.
  const QPointer<QLocalSocket> alive_socket( socket );
  while( socket->canReadLine() && !m_guiWaits.contains( socket ) && !holdsPassword( socket ) )
  {
    if( !answerLine( socket, socket->readLine(), true ) )
      break;
  }
  if( !alive_socket || socket->state() != QLocalSocket::ConnectedState )
    return;

  // Held lines are not one oversized line: counted once the wait is over.
  if( !m_guiWaits.contains( socket ) && !holdsPassword( socket ) && socket->bytesAvailable() > c_maxBufferedLineBytes )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "client sent an oversized line without a newline -- disconnecting";
    socket->disconnectFromServer();
    return;
  }

  socket->flush();
}

bool ConsoleServer::holdsPassword( const QLocalSocket* socket ) const
{
  return std::any_of( m_heldPasswords.cbegin(), m_heldPasswords.cend(), [ socket ]( const auto& held ) { return held.first == socket; } );
}

bool ConsoleServer::answerLine( QLocalSocket* socket, const QByteArray& line, bool may_hold )
{
  // A handler may wait in a nested event loop (isRunningCommand()): the
  // program may go away meanwhile, or the console be switched off, and the
  // socket be deleted under this frame. Checked after every command.
  const QPointer<QLocalSocket> alive_socket( socket );

  QJsonParseError parse_error{};
  const QJsonDocument doc = QJsonDocument::fromJson( line, &parse_error );

  QJsonObject response;
  if( parse_error.error == QJsonParseError::NoError && doc.isObject() )
  {
    // A password during the pause after a wrong one waits for its end, whichever connection it comes from.
    const qint64 wait_ms = m_authPause.remainingMs( m_authClock.elapsed() );
    if( may_hold && wait_ms > 0 && doc.object().value( "cmd" ).toString() == QLatin1String( "auth" ) )
    {
      m_heldPasswords.append( { alive_socket, line } );
      if( !m_heldPasswordsTimer.isActive() )
        m_heldPasswordsTimer.start( static_cast<int>( wait_ms ) );
      return false;
    }
    ++m_commandsRunning;
    response = handleCommand( doc.object(), socket );
    if( --m_commandsRunning == 0 )
    {
      for( QLocalSocket* parked_socket : std::as_const( m_parkedSockets ) )
        parked_socket->deleteLater();
      m_parkedSockets.clear();
      emit commandsFinished();
    }
    if( !alive_socket || socket->state() != QLocalSocket::ConnectedState )
      return false; // nobody left to answer
    if( m_guiWaits.contains( socket ) )
      return false; // askGui(): the reply comes later
  }
  else if( scopeOf( socket ) == ConsoleScope::None )
    response = makeError( QStringLiteral( "not authenticated" ), CommandReplyCode::NotAuthenticated ); // nothing but "auth" is answered on its own terms before it
  else
    response = makeError( QStringLiteral( "malformed JSON" ), CommandReplyCode::MalformedJson );

  socket->write( QJsonDocument( response ).toJson( QJsonDocument::Compact ) );
  socket->write( "\n" );
  return true;
}

void ConsoleServer::releaseHeldPasswords()
{
  while( !m_heldPasswords.isEmpty() )
  {
    const qint64 wait_ms = m_authPause.remainingMs( m_authClock.elapsed() );
    if( wait_ms > 0 )
    {
      m_heldPasswordsTimer.start( static_cast<int>( wait_ms ) ); // a wrong one just answered: the next waits again
      return;
    }
    const auto [ socket, line ] = m_heldPasswords.takeFirst();
    if( !socket || socket->state() != QLocalSocket::ConnectedState )
      continue;
    if( answerLine( socket, line, false ) && socket )
    {
      socket->flush();
      // Its later lines, once this release is over: one may be a password that waits again.
      QMetaObject::invokeMethod( this, [ this, socket ]() { if( socket ) onReadyRead( socket ); }, Qt::QueuedConnection );
    }
  }
}

void ConsoleServer::wireToCore()
{
  connect( &m_core, &Core::userConnected, this, [ this ]( VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::UserConnected, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) } } );
  } );

  connect( &m_core, &Core::userDisconnected, this, [ this ]( VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::UserDisconnected, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) } } );
  } );

  // The lease: facts, never a status.
  connect( &m_core, &Core::leaseExpired, this, [ this ]( const QUuid& uuid, VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::LeaseExpired, QJsonObject{ { "uuid", uuid.toString( QUuid::WithoutBraces ) },
                                                                   { "userId", user_id == ID_INVALID ? QJsonValue() : QJsonValue( static_cast<VNumberToJson>( user_id ) ) } } );
  } );

  connect( &m_core, &Core::lanFromBluetoothReported, this, [ this ]( VNumber user_id, const NetworkAddress& address, LanFromBluetoothOutcome outcome )
  {
    const auto [word, reason] = lanFromBluetoothWords( outcome );
    broadcastEvent( ConsoleEvent::LanFromBluetooth, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) },
                                                                      { "address", address.hostAddress().toString() },
                                                                      { "port", address.hostPort() },
                                                                      { "outcome", word },
                                                                      { "reason", reason } } );
  } );

  // Each newer version once, when it becomes known; "Not now" changes nothing a program reads.
  connect( &m_core, &Core::newerVersionChanged, this, [ this ]()
  {
    if( m_core.newerVersion().isEmpty() || m_core.newerVersion() == m_lastAnnouncedNewerVersion )
      return;
    m_lastAnnouncedNewerVersion = m_core.newerVersion();
    broadcastEvent( ConsoleEvent::NewerVersionAvailable, QJsonObject{ { "version", m_core.newerVersion() }, { "page", m_core.newerVersionPage() } } );
  } );

  connect( &m_core.catalogueReader(), &CatalogueReader::readFinished, this, [ this ]( CatalogueReader::ReadOutcome outcome )
  {
    const char* word = "unreachable";
    switch( outcome )
    {
    case CatalogueReader::ReadOutcome::Accepted: word = "accepted"; break;
    case CatalogueReader::ReadOutcome::Unreachable: word = "unreachable"; break;
    case CatalogueReader::ReadOutcome::Untrusted: word = "untrusted"; break;
    case CatalogueReader::ReadOutcome::Off: word = "off"; break;
    }
    broadcastEvent( ConsoleEvent::CatalogueRead, QJsonObject{ { "outcome", QLatin1String( word ) } } );
  } );

  connect( &m_core, &Core::identityInUseElsewhere, this, [ this ]( const QString& where, IdentityInUseKind kind )
  {
    broadcastEvent( ConsoleEvent::IdentityInUse, QJsonObject{ { "transport", where == QLatin1String( "Bluetooth" ) ? QStringLiteral( "bluetooth" ) : QStringLiteral( "network" ) },
                                                                   { "address", where == QLatin1String( "Bluetooth" ) ? QString() : where },
                                                                   { "kind", kind == IdentityInUseKind::OtherRun ? QStringLiteral( "copy" ) : QStringLiteral( "otherKey" ) } } );
  } );

  connect( &m_core, &Core::nearbyHeard, this, [ this ]( const QUuid& uuid, VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::NearbyHeard, QJsonObject{ { "uuid", uuid.toString( QUuid::WithoutBraces ) },
                                                                 { "userId", static_cast<VNumberToJson>( user_id ) },
                                                                 { "source", LeaseClaim::sourceName( LeaseClaim::Source::Nearby ) } } );
  } );

  connect( &m_core, &Core::nearbyLost, this, [ this ]( const QUuid& uuid, VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::NearbyLost, QJsonObject{ { "uuid", uuid.toString( QUuid::WithoutBraces ) },
                                                                { "userId", user_id == ID_INVALID ? QJsonValue() : QJsonValue( static_cast<VNumberToJson>( user_id ) ) },
                                                                { "source", LeaseClaim::sourceName( LeaseClaim::Source::Nearby ) } } );
  } );

  connect( &m_core, &Core::peerPresenceStatusChanged, this, [ this ]( VNumber user_id )
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() )
      return;
    broadcastEvent( ConsoleEvent::PresenceStatusChanged, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) },
                                                                        { "uuid", user.privateUuid().toString( QUuid::WithoutBraces ) },
                                                                        { "presence", presenceWord( user.peerPresence().status ) } } );
  } );

  connect( &m_core, &Core::ownPresenceStatusChanged, this, [ this ]()
  {
    const QDateTime busy_ends = m_core.ownBusyEndsAtUtc();
    broadcastEvent( ConsoleEvent::OwnPresenceStatusChanged, QJsonObject{ { "presence", presenceWord( m_core.ownPresenceStatus() ) },
                                                                           { "busyEndsAt", busy_ends.isValid() ? busy_ends.toMSecsSinceEpoch() : 0 } } );
  } );

  connect( &m_core, &Core::meshHeard, this, [ this ]( const QUuid& uuid, VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::MeshHeard, QJsonObject{ { "uuid", uuid.toString( QUuid::WithoutBraces ) },
                                                               { "userId", static_cast<VNumberToJson>( user_id ) },
                                                               { "source", LeaseClaim::sourceName( LeaseClaim::Source::Mesh ) } } );
  } );

  connect( &m_core, &Core::meshLost, this, [ this ]( const QUuid& uuid, VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::MeshLost, QJsonObject{ { "uuid", uuid.toString( QUuid::WithoutBraces ) },
                                                              { "userId", user_id == ID_INVALID ? QJsonValue() : QJsonValue( static_cast<VNumberToJson>( user_id ) ) },
                                                              { "source", LeaseClaim::sourceName( LeaseClaim::Source::Mesh ) } } );
  } );

  connect( &m_core, &Core::meshDelivered, this, [ this ]( const QUuid& message_uuid, VNumber recipient_id )
  {
    broadcastEvent( ConsoleEvent::MeshDelivered, QJsonObject{ { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                                                   { "userId", static_cast<VNumberToJson>( recipient_id ) } } );
  } );

  connect( &m_core, &Core::byeReceived, this, [ this ]( const QUuid& uuid, VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::ByeReceived, QJsonObject{ { "uuid", uuid.toString( QUuid::WithoutBraces ) },
                                                                  { "userId", user_id == ID_INVALID ? QJsonValue() : QJsonValue( static_cast<VNumberToJson>( user_id ) ) } } );
  } );

  connect( &m_core, &Core::userNotRespondingChanged, this, [ this ]( VNumber user_id, bool is_not_responding )
  {
    broadcastEvent( is_not_responding ? ConsoleEvent::UserNotResponding : ConsoleEvent::UserRespondingAgain,
                     QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) } } );
  } );
  connect( &m_core, &Core::connectionProblemsChanged, this, [ this ]( const QString& interface_name, bool has_problems )
  {
    broadcastEvent( has_problems ? ConsoleEvent::ConnectionProblems : ConsoleEvent::ConnectionProblemsCleared,
                     QJsonObject{ { "interface", interface_name } } );
  } );
  connect( &m_core, &Core::peerCheckSent, this, [ this ]( VNumber user_id, VNumber group_id, int recipients )
  {
    broadcastEvent( ConsoleEvent::PeerCheckSent, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) },
                                                                    { "groupId", static_cast<VNumberToJson>( group_id ) },
                                                                    { "recipients", recipients } } );
  } );
  connect( &m_core, &Core::peerCheckReceived, this, [ this ]( VNumber from_user_id, VNumber user_id, VNumber group_id, bool acted, const QString& reason )
  {
    QJsonObject data{ { "fromUserId", static_cast<VNumberToJson>( from_user_id ) },
                      { "userId", static_cast<VNumberToJson>( user_id ) },
                      { "groupId", static_cast<VNumberToJson>( group_id ) },
                      { "acted", acted } };
    if( !reason.isEmpty() )
      data.insert( QStringLiteral( "reason" ), reason );
    broadcastEvent( ConsoleEvent::PeerCheckReceived, data );
  } );

  connect( &m_core, &Core::defaultChatSendingChanged, this, [ this ]( bool allowed, int online_users_peak, const QString& reason )
  {
    broadcastEvent( ConsoleEvent::DefaultChatSendingChanged,
                     QJsonObject{ { "allowed", allowed }, { "onlineUsersPeak", online_users_peak }, { "reason", reason } } );
  } );

  connect( &m_core, &Core::manualDialGaveUp, this, [ this ]( const NetworkAddress& network_address )
  {
    broadcastEvent( ConsoleEvent::DialGaveUp, QJsonObject{ { "address", network_address.toString() } } );
  } );

  connect( &m_core, &Core::hostNotFound, this, [ this ]( const QString& host_name )
  {
    broadcastEvent( ConsoleEvent::HostNotFound, QJsonObject{ { "host", host_name } } );
  } );

  connect( &m_core, &Core::manualDialRefused, this, [ this ]( const NetworkAddress& network_address )
  {
    broadcastEvent( ConsoleEvent::DialRefused, QJsonObject{ { "address", network_address.toString() } } );
  } );

  connect( &m_core, &Core::userUpdated, this, [ this ]( VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::UserUpdated, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) } } );
  } );

  connect( &m_core, &Core::userRemoved, this, [ this ]( VNumber user_id )
  {
    broadcastEvent( ConsoleEvent::UserRemoved, QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) } } );
  } );

  connect( &m_core, &Core::groupRulesApplied, this, [ this ]( VNumber group_id, const QList<VNumber>& invited_ids, const QList<VNumber>& removed_ids )
  {
    const auto ids_to_json = []( const QList<VNumber>& ids )
    {
      QJsonArray array;
      for( VNumber id : ids )
        array.append( static_cast<VNumberToJson>( id ) );
      return array;
    };
    broadcastEvent( ConsoleEvent::GroupRulesApplied,
                    QJsonObject{ { "groupId", static_cast<VNumberToJson>( group_id ) }, { "invitedIds", ids_to_json( invited_ids ) }, { "removedIds", ids_to_json( removed_ids ) } } );
  } );

  connect( &m_core, &Core::inactiveUsersSwept, this, [ this ]( const QList<VNumber>& hidden_ids, const QList<VNumber>& erased_ids, int days )
  {
    const auto ids_to_json = []( const QList<VNumber>& ids )
    {
      QJsonArray array;
      for( VNumber id : ids )
        array.append( static_cast<VNumberToJson>( id ) );
      return array;
    };
    broadcastEvent( ConsoleEvent::InactiveUsersRemoved,
                    QJsonObject{ { "hidden", static_cast<int>( hidden_ids.size() ) }, { "erased", static_cast<int>( erased_ids.size() ) },
                                 { "hiddenIds", ids_to_json( hidden_ids ) }, { "erasedIds", ids_to_json( erased_ids ) }, { "days", days } } );
  } );

  connect( &m_core, &Core::groupUpdated, this, [ this ]( VNumber group_id )
  {
    broadcastEvent( ConsoleEvent::GroupUpdated, QJsonObject{ { "groupId", static_cast<VNumberToJson>( group_id ) } } );
  } );

  connect( &m_core, &Core::groupInvitationReceived, this, [ this ]( const ChatMessage& message )
  {
    const GroupInvitation& invitation = message.invitation();
    broadcastEvent( ConsoleEvent::GroupInvitationReceived,
                    QJsonObject{ { "chatId", static_cast<VNumberToJson>( message.groupId() ) },
                                 { "messageUuid", message.messageUuid().toString( QUuid::WithoutBraces ) },
                                 { "inviterId", static_cast<VNumberToJson>( message.senderId() ) },
                                 { "groupUuid", invitation.groupUuid.toString( QUuid::WithoutBraces ) },
                                 { "groupName", invitation.groupName },
                                 { "memberCount", static_cast<qint64>( invitation.memberCount ) },
                                 { "invitationId", invitation.invitationId.toString( QUuid::WithoutBraces ) },
                                 { "expiresAt", invitation.expiresAt.isValid() ? invitation.expiresAt.toMSecsSinceEpoch() : qint64( 0 ) },
                                 { "text", message.text() } } );
  } );

  // Plugins: what the harness drives a session by.
  connect( &m_core.pluginHost(), &PluginHost::inviteReceived, this, [ this ]( const ChatMessage& message, const QString& auto_answer )
  {
    QJsonObject data = message.pluginInvitation().toJsonObject();
    data["chatId"] = static_cast<VNumberToJson>( message.groupId() );
    data["messageUuid"] = message.messageUuid().toString( QUuid::WithoutBraces );
    data["inviterId"] = static_cast<VNumberToJson>( message.senderId() );
    data["autoAnswer"] = auto_answer;
    broadcastEvent( ConsoleEvent::PluginInviteReceived, data );
  } );
  connect( &m_core.pluginHost(), &PluginHost::inviteAnswered, this, [ this ]( const QUuid& session_id, const QUuid& user_uuid, PluginInviteRecord::State state )
  {
    const User user = m_core.userManager().findUserByUuid( user_uuid );
    broadcastEvent( ConsoleEvent::PluginInviteAnswered,
                    QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) },
                                 { "userId", user.isValid() ? static_cast<VNumberToJson>( user.id() ) : QJsonValue() },
                                 { "userUuid", user_uuid.toString( QUuid::WithoutBraces ) },
                                 { "state", PluginInviteRecord::stateName( state ) } } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::sessionStarted, this, [ this ]( const PluginSession& session )
  {
    broadcastEvent( ConsoleEvent::PluginSessionStarted, pluginSessionToJson( session ) );
    // The test plugin's live probe: its reports become console events.
    runOnCoreThread( [ this, &session ]()
    {
      EchoTestLiveProbe* probe = qobject_cast<EchoTestLiveProbe*>( m_core.pluginHost().sessionStateObject( session.sessionId ) );
      if( probe == nullptr )
        return;
      connect( probe, &EchoTestLiveProbe::reportReady, this, [ this ]( const QJsonObject& report ) { broadcastEvent( ConsoleEvent::LiveChannelProbeReport, report ); } );
      connect( probe, &EchoTestLiveProbe::sendingFinished, this, [ this ]( const QJsonObject& summary ) { broadcastEvent( ConsoleEvent::LiveChannelProbeSent, summary ); } );
    } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::liveChannelPathChanged, this, [ this ]( const QUuid& session_id, const QUuid& participant, LiveChannelPath path )
  {
    broadcastEvent( ConsoleEvent::LiveChannelPathChanged,
                    QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) },
                                 { "userUuid", participant.toString( QUuid::WithoutBraces ) },
                                 { "path", liveChannelPathName( path ) } } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::sessionSuspended, this, [ this ]( const QUuid& session_id )
  {
    broadcastEvent( ConsoleEvent::PluginSessionSuspended, QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) } } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::dataReceived, this, [ this ]( const QUuid& session_id, const QUuid& from, quint32 sequence, const QByteArray& bytes )
  {
    const User user = m_core.userManager().findUserByUuid( from );
    QJsonObject data{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) },
                      { "fromId", user.isValid() ? static_cast<VNumberToJson>( user.id() ) : QJsonValue() },
                      { "fromUuid", from.toString( QUuid::WithoutBraces ) },
                      { "sequence", static_cast<qint64>( sequence ) },
                      { "byteCount", static_cast<qint64>( bytes.size() ) } };
    if( bytes.size() > c_maxPluginDataEventBytes )
    {
      data["bytesOmitted"] = true;
    }
    else
    {
      QStringDecoder decoder( QStringDecoder::Utf8 );
      const QString text = decoder( bytes );
      if( !decoder.hasError() )
        data["text"] = text;
      data["bytesBase64"] = QString::fromLatin1( bytes.toBase64() );
    }
    broadcastEvent( ConsoleEvent::PluginDataReceived, data );
  } );
  connect( &m_core.pluginHost(), &PluginHost::dataWaitingForSession, this, [ this ]( const QUuid& session_id, const QUuid& from )
  {
    broadcastEvent( ConsoleEvent::PluginDataWaiting, QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) }, { "fromUuid", from.toString( QUuid::WithoutBraces ) } } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::deliveryFailed, this, [ this ]( const QUuid& session_id, quint32 sequence )
  {
    broadcastEvent( ConsoleEvent::PluginDeliveryFailed, QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) }, { "sequence", static_cast<qint64>( sequence ) } } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::participantPresenceChanged, this, [ this ]( const QUuid& session_id, const QUuid& participant, bool online )
  {
    const User user = m_core.userManager().findUserByUuid( participant );
    broadcastEvent( ConsoleEvent::PluginParticipantChanged,
                    QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) },
                                 { "userId", user.isValid() ? static_cast<VNumberToJson>( user.id() ) : QJsonValue() },
                                 { "userUuid", participant.toString( QUuid::WithoutBraces ) },
                                 { "online", online } } );
  } );
  connect( &m_core.pluginHost(), &PluginHost::sessionEnded, this, [ this ]( const QUuid& session_id, PluginSessionControlPayload::Reason reason )
  {
    broadcastEvent( ConsoleEvent::PluginSessionEnded, QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) }, { "reason", PluginSessionControlPayload::reasonToString( reason ).toLower() } } );
  } );

  connect( &m_core, &Core::groupInvitationAnswered, this, [ this ]( const ChatMessage& message, Core::InvitationAnswerOutcome outcome )
  {
    const GroupInvitationAnswer& answer = message.invitationAnswer();
    const Group group = m_core.groupManager().findGroupByUuid( answer.groupUuid );
    broadcastEvent( ConsoleEvent::GroupInvitationAnswered,
                    QJsonObject{ { "chatId", static_cast<VNumberToJson>( message.groupId() ) },
                                 { "messageUuid", message.messageUuid().toString( QUuid::WithoutBraces ) },
                                 { "fromUserId", static_cast<VNumberToJson>( message.senderId() ) },
                                 { "groupUuid", answer.groupUuid.toString( QUuid::WithoutBraces ) },
                                 { "groupId", static_cast<VNumberToJson>( group.isValid() ? group.id() : ID_INVALID ) },
                                 { "invitationId", answer.invitationId.toString( QUuid::WithoutBraces ) },
                                 { "answer", GroupInvitationAnswer::answerName( answer.answer ) },
                                 { "outcome", invitationAnswerOutcomeName( outcome ) } } );
  } );

  connect( &m_core, &Core::groupJoined, this, [ this ]( VNumber group_id )
  {
    const Group group = m_core.groupManager().findGroup( group_id );
    broadcastEvent( ConsoleEvent::GroupJoined,
                    QJsonObject{ { "groupId", static_cast<VNumberToJson>( group_id ) },
                                 { "groupUuid", group.privateUuid().toString( QUuid::WithoutBraces ) },
                                 { "name", group.name() } } );
  } );

  connect( &m_core, &Core::chatMessageAdded, this, [ this ]( const ChatMessage& message )
  {
    broadcastEvent( ConsoleEvent::ChatMessageAdded, QJsonObject{ { "message", chatMessageToJson( message ) } } );
  } );

  // A copy's state as a reader acts on it: Sent (written to a socket,
  // nothing known yet) is no fact to act on, so it is never sent; the
  // message's whole standing comes with every event.
  connect( &m_core, &Core::chatMessageReceiptChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber recipient_id, ChatMessage::ReceiptState state, const QDateTime& at,
              ChatMessageReceiptReason reason, const ChatMessageReceiptSummary& summary )
  {
    if( state != ChatMessage::ReceiptState::Delivered && state != ChatMessage::ReceiptState::Read && state != ChatMessage::ReceiptState::Failed )
      return;

    QJsonObject data{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                      { "chatName", chatNameOf( m_core, chat_id ) },
                      { "chatKind", chatKindOf( m_core, chat_id ) },
                      { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                      { "recipientId", static_cast<VNumberToJson>( recipient_id ) },
                      { "recipientName", userNameOf( m_core, recipient_id ) },
                      { "state", receiptStateToString( state ) },
                      { "timestamp", at.isValid() ? at.toMSecsSinceEpoch() : qint64( 0 ) },
                      { "overallState", receiptStateToString( summary.overallState ) },
                      { "recipientCount", summary.recipientCount },
                      { "deliveredCount", summary.deliveredCount },
                      { "readCount", summary.readCount } };
    if( state == ChatMessage::ReceiptState::Failed && reason != ChatMessageReceiptReason::None )
      data["reason"] = receiptReasonToString( reason );
    broadcastEvent( ConsoleEvent::ChatMessageReceiptChanged, data );
  } );

  connect( &m_core, &Core::waitingMessagesChanged, this, [ this ]( VNumber chat_id )
  {
    broadcastEvent( ConsoleEvent::WaitingMessagesChanged,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "messageCount", m_core.waitingMessagesIn( chat_id ).messageCount } } );
  } );

  connect( &m_core, &Core::chatMessagesMarkedRead, this, [ this ]( VNumber chat_id, const QList<QUuid>& message_uuids, const QDateTime& )
  {
    QJsonArray uuids;
    for( const QUuid& message_uuid : message_uuids )
      uuids.append( message_uuid.toString( QUuid::WithoutBraces ) );
    broadcastEvent( ConsoleEvent::ChatMessagesMarkedRead,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "chatKind", chatKindOf( m_core, chat_id ) },
                                  { "messageUuids", uuids },
                                  { "count", static_cast<int>( message_uuids.size() ) } } );
  } );

  connect( &m_core, &Core::chatMessageRecipientsWithdrawn, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& recipient_ids, ChatMessageWithdrawalReason reason )
  {
    QJsonArray ids;
    QJsonArray names;
    for( VNumber recipient_id : recipient_ids )
    {
      ids.append( static_cast<VNumberToJson>( recipient_id ) );
      names.append( userNameOf( m_core, recipient_id ) );
    }
    broadcastEvent( ConsoleEvent::ChatMessageRecipientsWithdrawn,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "chatKind", chatKindOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "recipientIds", ids },
                                  { "recipientNames", names },
                                  { "reason", withdrawalReasonToString( reason ) } } );
  } );

  connect( &m_core, &Core::chatMessageEdited, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const QString& text, const QList<ChatMention>&, bool mentions_me, const QDateTime& edited_at,
              const QDateTime& change_shown_at )
  {
    broadcastEvent( ConsoleEvent::ChatMessageEdited,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "chatKind", chatKindOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "text", text },
                                  { "mentionsMe", mentions_me },
                                  { "editedAt", edited_at.isValid() ? edited_at.toMSecsSinceEpoch() : qint64( 0 ) },
                                  { "changeShownAt", change_shown_at.isValid() ? change_shown_at.toMSecsSinceEpoch() : qint64( 0 ) } } );
  } );

  connect( &m_core, &Core::chatMessageDeleted, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber sender_id, const QDateTime& deleted_at, const QDateTime& change_shown_at )
  {
    broadcastEvent( ConsoleEvent::ChatMessageDeleted,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "chatKind", chatKindOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "senderId", static_cast<VNumberToJson>( sender_id ) },
                                  { "senderName", userNameOf( m_core, sender_id ) },
                                  { "deletedAt", deleted_at.isValid() ? deleted_at.toMSecsSinceEpoch() : qint64( 0 ) },
                                  { "changeShownAt", change_shown_at.isValid() ? change_shown_at.toMSecsSinceEpoch() : qint64( 0 ) } } );
  } );

  connect( &m_core, &Core::chatMessageChangeRefused, this, [ this ]( const QUuid& message_uuid, bool is_delete, SmartMessageChange::Refusal refusal )
  {
    broadcastEvent( ConsoleEvent::ChatMessageChangeRefused,
                     QJsonObject{ { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "change", is_delete ? QStringLiteral( "delete" ) : QStringLiteral( "edit" ) },
                                  { "reason", SmartMessageChange::refusalWord( refusal ) } } );
  } );

  connect( &m_core, &Core::chatMessageChangeMissedLegacyPeers, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const VNumberSet& legacy_peer_ids, bool is_delete )
  {
    QJsonArray ids;
    QJsonArray names;
    for( VNumber peer_id : legacy_peer_ids )
    {
      ids.append( static_cast<VNumberToJson>( peer_id ) );
      names.append( userNameOf( m_core, peer_id ) );
    }
    broadcastEvent( ConsoleEvent::ChatMessageChangeMissedLegacyPeers,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "change", is_delete ? QStringLiteral( "delete" ) : QStringLiteral( "edit" ) },
                                  { "peerIds", ids },
                                  { "peerNames", names } } );
  } );

  connect( &m_core, &Core::chatPollVoteChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber voter_id, const QList<quint8>& answers, const QDateTime& at )
  {
    QJsonArray answer_array;
    for( quint8 index : answers )
      answer_array.append( static_cast<int>( index ) );
    broadcastEvent( ConsoleEvent::ChatPollVoteChanged,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "voterId", static_cast<VNumberToJson>( voter_id ) },
                                  { "voterName", userNameOf( m_core, voter_id ) },
                                  { "answers", answer_array },
                                  { "isTakenBack", answers.isEmpty() },
                                  { "timestamp", at.isValid() ? at.toMSecsSinceEpoch() : qint64( 0 ) } } );
  } );

  connect( &m_core, &Core::chatPollClosed, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, const QDateTime& closed_at, const QHash<VNumber, ChatPollVote>& final_votes,
              const QList<ChatPollElector>& absentees, bool record_known )
  {
    QJsonArray votes;
    for( const ChatPollVote& vote : final_votes )
    {
      QJsonArray answers;
      for( quint8 index : vote.answers )
        answers.append( static_cast<int>( index ) );
      const QString voter_name = record_known && !vote.name.isEmpty() ? vote.name : userNameOf( m_core, vote.voterId );
      votes.append( QJsonObject{ { "voterId", static_cast<VNumberToJson>( vote.voterId ) }, { "voterName", voter_name }, { "answers", answers } } );
    }
    QJsonArray not_voted;
    for( const ChatPollElector& absentee : absentees )
      not_voted.append( QJsonObject{ { "userName", absentee.name } } );
    broadcastEvent( ConsoleEvent::ChatPollClosed,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "closedAt", closed_at.isValid() ? closed_at.toMSecsSinceEpoch() : qint64( 0 ) },
                                  { "votes", votes },
                                  { "notVoted", not_voted } } );
  } );

  connect( &m_core, &Core::chatPollActRefused, this, [ this ]( const QUuid& message_uuid, bool is_close, SmartPollRules::Refusal refusal )
  {
    broadcastEvent( ConsoleEvent::ChatPollActRefused,
                     QJsonObject{ { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "act", is_close ? QStringLiteral( "close" ) : QStringLiteral( "vote" ) },
                                  { "reason", SmartPollRules::refusalWord( refusal ) } } );
  } );

  connect( &m_core, &Core::chatMessageReactionChanged, this,
    [ this ]( VNumber chat_id, const QUuid& message_uuid, VNumber, VNumber reactor_id, const QString& emoji, bool is_removal, const QDateTime& at )
  {
    broadcastEvent( ConsoleEvent::ChatMessageReactionChanged,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "chatName", chatNameOf( m_core, chat_id ) },
                                  { "chatKind", chatKindOf( m_core, chat_id ) },
                                  { "messageUuid", message_uuid.toString( QUuid::WithoutBraces ) },
                                  { "reactorId", static_cast<VNumberToJson>( reactor_id ) },
                                  { "reactorName", userNameOf( m_core, reactor_id ) },
                                  { "emoji", emoji },
                                  { "isRemoval", is_removal },
                                  { "timestamp", at.isValid() ? at.toMSecsSinceEpoch() : qint64( 0 ) } } );
  } );

  // The mentions' count is read when the event goes out: Core changes it
  // right before the unread count it belongs to.
  connect( &m_core, &Core::unreadCountChanged, this, [ this ]( VNumber chat_id, int unread_count )
  {
    int unread_mentions = 0;
    runOnCoreThread( [ this, chat_id, &unread_mentions ]() { unread_mentions = m_core.unreadMentionCounts().value( chat_id ); } );
    broadcastEvent( ConsoleEvent::UnreadCountChanged,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "unreadCount", unread_count }, { "unreadMentions", unread_mentions } } );
  } );

  connect( &m_core, &Core::typingStateChanged, this, [ this ]( VNumber chat_id, VNumber sender_id, ChatActivity activity )
  {
    broadcastEvent( ConsoleEvent::TypingStateChanged,
                     QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                  { "senderId", static_cast<VNumberToJson>( sender_id ) },
                                  { "isTyping", activity != ChatActivity::Idle },
                                  { "activity", chatActivityToString( activity ) } } );
  } );

  connect( &m_core, &Core::searchCompleted, this, [ this ]( bool )
  {
    broadcastEvent( ConsoleEvent::SearchCompleted, searchProgressToJson( m_core.searchProgress() ) );
  } );

  connect( &m_core, &Core::chatCleared, this, [ this ]( VNumber chat_id )
  {
    broadcastEvent( ConsoleEvent::ChatCleared, QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) } } );
  } );

  connect( &m_core, &Core::chatMessagesExpired, this, [ this ]( VNumber chat_id, const QList<QUuid>& message_uuids )
  {
    QJsonArray uuids;
    for( const QUuid& message_uuid : message_uuids )
      uuids.append( message_uuid.toString( QUuid::WithoutBraces ) );
    broadcastEvent( ConsoleEvent::ChatMessagesExpired, QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "messageUuids", uuids } } );
  } );

  connect( &m_core, &Core::connectionTestStepsChanged, this, &ConsoleServer::onConnectionTestStepsChanged );
  connect( &m_core, &Core::connectionTestFinished, this, [ this ]( const QUuid& )
  {
    broadcastEvent( ConsoleEvent::ConnectionTestFinished, connectionTestToJson() );
  } );

  connect( &m_core, &Core::clockStateChanged, this,
    [ this ]( bool looks_wrong, const QString& violated_floor, const QDateTime& system_clock_now, const QDateTime& floor_value )
  {
    broadcastEvent( ConsoleEvent::ClockStateChanged,
                     QJsonObject{ { "looksWrong", looks_wrong },
                                  { "violatedFloor", violated_floor },
                                  { "systemClock", system_clock_now.isValid() ? system_clock_now.toMSecsSinceEpoch() : 0 },
                                  { "floorValue", floor_value.isValid() ? floor_value.toMSecsSinceEpoch() : 0 } } );
  } );

  connect( &m_core, &Core::dataFolderAccessChanged, this, [ this ]()
  {
    const bool unwritable = m_core.isDataFolderUnwritable();
    broadcastEvent( unwritable ? ConsoleEvent::DataFolderUnwritable : ConsoleEvent::DataFolderWritableAgain,
                     QJsonObject{ { "folder", m_core.dataFolderChecked() } } );
  } );
  connect( &m_core, &Core::settingsFileAccessChanged, this, [ this ]()
  {
    broadcastEvent( m_core.isSettingsFileUnwritable() ? ConsoleEvent::SettingsFileUnwritable : ConsoleEvent::SettingsFileWritableAgain,
                    QJsonObject{ { "file", m_core.settingsFileChecked() } } );
  } );
  connect( &m_core, &Core::lowDiskSpaceChanged, this, [ this ]()
  {
    broadcastEvent( m_core.isLowDiskSpace() ? ConsoleEvent::LowDiskSpace : ConsoleEvent::DiskSpaceRecovered, QJsonObject{} );
  } );
  connect( &m_core.firewallWatcher(), &FirewallWatcher::verdictChanged, this, [ this ]()
  {
    const FirewallWatcher& firewall = m_core.firewallWatcher();
    broadcastEvent( ConsoleEvent::FirewallVerdictChanged,
                    QJsonObject{ { "firewall", SmartFirewallJudge::verdictName( firewall.verdict() ) },
                                 { "firewallReason", SmartFirewallJudge::reasonName( firewall.reason() ) },
                                 { "firewallCertain", firewall.isCertain() },
                                 { "firewallDisproved", firewall.isDisproved() } } );
  } );

  connect( &m_core.presetMessages(), &PresetMessageList::presetMessagesChanged, this, [ this ]()
  {
    broadcastEvent( ConsoleEvent::PresetMessagesChanged, QJsonObject{ { "presetMessages", presetMessagesToJson( m_core.presetMessages() ) } } );
  } );

  connect( &m_core, &Core::circlesChanged, this, [ this ]()
  {
    broadcastEvent( ConsoleEvent::CirclesChanged,
                    QJsonObject{ { "circles", QJsonArray::fromStringList( m_core.circleNames().texts() ) }, { "circlesLocked", m_core.isCirclesLocked() } } );
  } );

  connect( &m_core, &Core::notificationRaised, this, [ this ]( const Notification& notification )
  {
    QJsonObject notification_obj;
    notification_obj["type"] = QStringLiteral( "System" ); // only Notification::Type::System exists today
    notification_obj["text"] = notification.text().english();
    notification_obj["sourceId"] = static_cast<VNumberToJson>( notification.sourceId() );
    notification_obj["timestamp"] = notification.timestamp().toMSecsSinceEpoch();
    broadcastEvent( ConsoleEvent::NotificationRaised, QJsonObject{ { "notification", notification_obj } } );
  } );

  // A line BeeBEEP wrote into a chat: runtime only, never a chatMessageAdded.
  connect( &m_core, &Core::chatSystemLineAdded, this, [ this ]( const ChatMessage& line )
  {
    broadcastEvent( ConsoleEvent::ChatSystemLine, QJsonObject{ { "chatId", static_cast<VNumberToJson>( line.groupId() ) }, { "text", line.text() } } );
  } );

  connect( &m_core, &Core::fileTransferOfferReceived, this, [ this ]( const QUuid& message_id, VNumber sender_id, const ChatMessageAttachment& attachment )
  {
    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    data["senderId"] = static_cast<VNumberToJson>( sender_id );
    data["fileName"] = attachment.fileName;
    data["fileSize"] = static_cast<double>( attachment.fileSize );
    data["contentHash"] = QString::fromLatin1( attachment.contentHash.toHex() );
    data["mimeType"] = attachment.mimeType;
    broadcastEvent( ConsoleEvent::FileTransferOfferReceived, data );
  } );

  connect( &m_core, &Core::fileTransferWarning, this, [ this ]( VNumber chat_id, const TranslatableText& text )
  {
    broadcastEvent( ConsoleEvent::FileTransferWarning, QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "text", text.english() } } );
  } );

  connect( &m_core, &Core::fileTransferSameFileAsked, this, [ this ]( const QUuid& action_id, VNumber chat_id, const QString& chat_name, const QStringList& file_names )
  {
    broadcastEvent( ConsoleEvent::FileTransferSameFileAsked, QJsonObject{ { "actionId", action_id.toString( QUuid::WithoutBraces ) },
                                                                          { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                                                          { "chatName", chat_name },
                                                                          { "fileNames", QJsonArray::fromStringList( file_names ) } } );
  } );

  connect( &m_core, &Core::fileTransferError, this, [ this ]( const QUuid& message_id, VNumber chat_id, const TranslatableText& reason )
  {
    broadcastEvent( ConsoleEvent::FileTransferError,
      QJsonObject{ { "messageUuid", message_id.toString( QUuid::WithoutBraces ) }, { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "reason", reason.english() } } );
  } );

  connect( &m_core, &Core::fileTransferProgress, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileSizeType bytes_transferred, FileSizeType total_bytes )
  {
    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    data["peerUuid"] = peer_uuid.toString( QUuid::WithoutBraces );
    data["direction"] = fileTransferDirectionToString( direction );
    data["bytesTransferred"] = static_cast<double>( bytes_transferred );
    data["totalBytes"] = static_cast<double>( total_bytes );
    queueFileTransferProgress( data );
  } );

  connect( &m_core, &Core::fileTransferStateChanged, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction, FileTransferState state )
  {
    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    data["peerUuid"] = peer_uuid.toString( QUuid::WithoutBraces );
    data["direction"] = fileTransferDirectionToString( direction );
    data["state"] = fileTransferStateToString( state );
    broadcastEvent( ConsoleEvent::FileTransferStateChanged, data );
  } );

  connect( &m_core, &Core::fileTransferRejected, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferControlPayload::Reason reason )
  {
    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    data["peerUuid"] = peer_uuid.toString( QUuid::WithoutBraces );
    data["reason"] = fileTransferControlReasonToString( reason );
    broadcastEvent( ConsoleEvent::FileTransferRejected, data );
  } );

  connect( &m_core, &Core::fileTransferUnavailable, this, [ this ]( const QUuid& message_id, const QUuid& peer_uuid )
  {
    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    data["peerUuid"] = peer_uuid.toString( QUuid::WithoutBraces );
    broadcastEvent( ConsoleEvent::FileTransferUnavailable, data );
  } );

  connect( &m_core, &Core::fileTransferRecordRemoved, this,
    [ this ]( const QUuid& message_id, const QUuid& peer_uuid, FileTransferRecord::Direction direction )
  {
    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    data["peerUuid"] = peer_uuid.toString( QUuid::WithoutBraces );
    data["direction"] = fileTransferDirectionToString( direction );
    broadcastEvent( ConsoleEvent::FileTransferRecordRemoved, data );
  } );
}

void ConsoleServer::queueFileTransferProgress( const QJsonObject& data )
{
  const auto same_transfer = [ &data ]( const QJsonObject& pending )
  {
    return pending.value( "messageUuid" ) == data.value( "messageUuid" )
      && pending.value( "peerUuid" ) == data.value( "peerUuid" )
      && pending.value( "direction" ) == data.value( "direction" );
  };

  const auto it = std::find_if( m_pendingFileTransferProgress.begin(), m_pendingFileTransferProgress.end(), same_transfer );
  if( it != m_pendingFileTransferProgress.end() )
    *it = data;
  else
    m_pendingFileTransferProgress.append( data );

  if( !m_fileTransferProgressTimer.isActive() )
    m_fileTransferProgressTimer.start();
}

void ConsoleServer::flushFileTransferProgress()
{
  m_fileTransferProgressTimer.stop();
  // Taken first: broadcastEvent() flushes again, and must find nothing.
  const QList<QJsonObject> pending = std::exchange( m_pendingFileTransferProgress, {} );
  for( const QJsonObject& data : pending )
    broadcastEvent( ConsoleEvent::FileTransferProgress, data );
}

void ConsoleServer::broadcastEvent( ConsoleEvent console_event, const QJsonObject& data )
{
  if( !m_pendingFileTransferProgress.isEmpty() )
    flushFileTransferProgress();

  const ConsoleScope event_scope = ConsoleEventWords::eventScope( console_event );
  const std::size_t event_bit = static_cast<std::size_t>( console_event );
  QJsonObject event;
  event["event"] = ConsoleEventWords::eventWord( console_event );
  event["data"] = data;
  const QByteArray line = QJsonDocument( event ).toJson( QJsonDocument::Compact ) + '\n';

  // A copy: broadcastEvent() may remove from m_subscribedClients below
  // (disconnecting a too-slow client) while still iterating it.
  const QList<QLocalSocket*> subscribers = m_subscribedClients.values();
  for( QLocalSocket* socket : subscribers )
  {
    // Every connection is subscribed by default (onNewConnection()), so
    // this is the one place -- not the command path -- that withholds the
    // event feed from a socket below the event's scope: a `none` one hears
    // nothing at all. See this class's own doc comment.
    if( scopeOf( socket ) < event_scope )
      continue;

    const auto filter = m_eventFilters.constFind( socket );
    if( filter != m_eventFilters.constEnd() && !filter->test( event_bit ) )
      continue;

    if( socket->bytesToWrite() > c_maxBufferedWriteBytes )
    {
      qCWarning( lcApp ) << qPrintable( objectName() ) << "subscribed client too slow to keep up with events -- disconnecting";
      m_subscribedClients.remove( socket );
      m_eventFilters.remove( socket );
      socket->disconnectFromServer();
      continue;
    }
    socket->write( line );
  }
}

QJsonObject ConsoleServer::handleCommand( const QJsonObject& request, QLocalSocket* socket )
{
  const QJsonValue cmd_value = request.value( "cmd" );
  if( scopeOf( socket ) == ConsoleScope::None && !( cmd_value.isString() && cmd_value.toString() == QLatin1String( "auth" ) ) )
    return makeError( QStringLiteral( "not authenticated" ), CommandReplyCode::NotAuthenticated );

  if( !cmd_value.isString() )
    return makeError( QStringLiteral( "missing field: cmd" ), CommandReplyCode::MissingField );

  return m_commandManager.dispatch( cmd_value.toString(), request, socket );
}

QJsonObject ConsoleServer::guard( const QString& name, QJsonObject& request, QLocalSocket* socket ) const
{
  const ConsoleScope connection_scope = scopeOf( socket );
  const int held = static_cast<int>( connection_scope );
  const QString held_word = ConsoleScopeWords::scopeWord( connection_scope );
  if( m_commandManager.scopeOf( name ) > held )
    return makeError( QStringLiteral( "not allowed at scope %1" ).arg( held_word ), CommandReplyCode::ScopeTooLow );

  m_commandManager.removeUnregisteredFields( name, request, QStringLiteral( "cmd" ) );
  for( const CommandArgument& argument : m_commandManager.argumentsOf( name ) )
  {
    if( !request.contains( argument.name ) )
      continue;

    const QJsonValue value = request.value( argument.name );
    if( argument.scopeNeededBy( value ) > held )
    {
      // Named with its value when a value was the reason (set's param), else by its presence alone.
      const QString what = argument.valueScopes.isEmpty() ? argument.name : QStringLiteral( "%1=%2" ).arg( argument.name, value.toVariant().toString() );
      return makeError( QStringLiteral( "argument %1 not allowed at scope %2" ).arg( what, held_word ), CommandReplyCode::ScopeTooLow );
    }
  }

  return QJsonObject();
}

QJsonObject ConsoleServer::resolvePaths( const QString& name, QJsonObject& request, QLocalSocket* socket ) const
{
  // Below admin a path must lie inside the file root (without one the argument is admin's and never gets here).
  if( scopeOf( socket ) >= ConsoleScope::Admin )
    return QJsonObject();

  for( const CommandArgument& argument : m_commandManager.argumentsOf( name ) )
  {
    if( !argument.isLocalPath || !request.contains( argument.name ) )
      continue;

    QString refusal;
    const QString canonical_path = m_config.fileRoot.resolve( request.value( argument.name ).toString(), &refusal );
    if( canonical_path.isEmpty() )
      return makeError( refusal.isEmpty() ? QStringLiteral( "no such file under the console's file root" ) : refusal, CommandReplyCode::PathNotAllowed );
    request[ argument.name ] = canonical_path; // the handler opens exactly what was checked
  }

  return QJsonObject();
}

ConsoleScope ConsoleServer::initialScope() const noexcept
{
  if( m_config.debug )
    return ConsoleScope::Debug;
  if( !m_config.passwords.isEmpty() )
    return ConsoleScope::None;
  return std::min( ConsoleScope::User, m_config.maxScope );
}

ConsoleScope ConsoleServer::scopeOf( QLocalSocket* socket ) const
{
  return m_clientScopes.value( socket, ConsoleScope::None );
}

void ConsoleServer::closeAll( ConsoleCloseReason reason, FarewellWait wait )
{
  const QJsonObject data{ { "reason", ConsoleCloseReasonWords::closeReasonText( reason ) },
                          { "code", ConsoleCloseReasonWords::closeReasonWord( reason ) } };
  const QByteArray farewell = QJsonDocument( QJsonObject{ { "event", ConsoleEventWords::eventWord( ConsoleEvent::ConsoleClosing ) }, { "data", data } } )
                                .toJson( QJsonDocument::Compact ) + '\n';
  const int budget_msecs = wait == FarewellWait::NoWait ? 0 : m_core.consoleConfig().farewellBudgetMsecs;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "closing" << m_clients.size() << "connection(s):"
                   << ConsoleCloseReasonWords::closeReasonWord( reason ) << "-- the farewell may take" << budget_msecs << "ms"
                   << ( wait == FarewellWait::WaitAtMost ? "in all, waited for here" : "" );

  // A copy: forgetClient() edits m_clients.
  const QList<QLocalSocket*> clients = m_clients;
  for( QLocalSocket* socket : clients )
  {
    const bool says_goodbye = scopeOf( socket ) != ConsoleScope::None;
    // No longer a client from here, whatever becomes of its farewell: no command, no event, not counted.
    disconnect( socket, nullptr, this, nullptr );
    forgetClient( socket );
    if( says_goodbye )
    {
      socket->write( farewell );
      socket->flush();
    }
    if( budget_msecs == 0 )
    {
      socket->abort();
      releaseSocket( socket );
      continue;
    }
    m_farewellSockets.append( socket );
    connect( socket, &QLocalSocket::disconnected, this, [ this, socket ]() { onFarewellDone( socket ); } );
    // Closes at once when nothing is left to write (onFarewellDone() already ran), else once the program read it.
    socket->disconnectFromServer();
  }
  reportConnectionChanges();

  if( m_farewellSockets.isEmpty() )
    return;
  if( wait == FarewellWait::Linger )
  {
    if( !m_farewellTimer.isActive() )
      m_farewellTimer.start( budget_msecs );
    return;
  }

  // WaitAtMost: no event loop follows, so the wait is here -- one deadline for all of them, one after the other.
  // A write completes when the program reads it, and the close follows inside the same call (onFarewellDone()).
  // Each wait returns per write completed (the banner may still be ahead of the farewell): until closed, or the deadline.
  const QDeadlineTimer deadline( budget_msecs );
  const QList<QLocalSocket*> pending = m_farewellSockets;
  for( QLocalSocket* socket : pending )
  {
    while( m_farewellSockets.contains( socket ) && !deadline.hasExpired()
           && socket->waitForBytesWritten( static_cast<int>( deadline.remainingTime() ) ) )
    {
    }
  }
  onFarewellBudgetSpent();
}

void ConsoleServer::onFarewellDone( QLocalSocket* socket )
{
  if( !m_farewellSockets.removeOne( socket ) )
    return;
  releaseSocket( socket );
  if( !m_farewellSockets.isEmpty() )
    return;
  m_farewellTimer.stop();
  emit farewellsFinished();
}

void ConsoleServer::onFarewellBudgetSpent()
{
  if( m_farewellSockets.isEmpty() )
    return;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "cuts" << m_farewellSockets.size() << "connection(s) that did not read the farewell in time";
  // A copy: abort() emits disconnected(), and onFarewellDone() edits the list.
  const QList<QLocalSocket*> pending = m_farewellSockets;
  for( QLocalSocket* socket : pending )
  {
    socket->abort();
    onFarewellDone( socket ); // a no-op when abort() already announced it
  }
}

ConsoleScope ConsoleServer::highestConnectedScope() const noexcept
{
  ConsoleScope highest_scope = ConsoleScope::None;
  for( const ConsoleScope scope : m_clientScopes )
    highest_scope = std::max( highest_scope, scope );
  return highest_scope;
}

void ConsoleServer::registerCommands()
{
  m_commandManager.registerCommand( QStringLiteral( "auth" ), c_scopeNone, QStringLiteral( "Presents one role's password (read, user or admin): the connection gets that role's scope, capped by --console-max-scope." ),
    { { "password", "One role's password, as the console password file gives it.", true, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleAuth( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "status" ), c_scopeRead, QStringLiteral( "Returns a summary of the local user and how many remote users are currently online." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleStatus(); } );

  m_commandManager.registerCommand( QStringLiteral( "get_update_state" ), c_scopeRead,
    QStringLiteral( "Returns the check for a newer BeeBEEP: whether it runs, the highest serial read, the newer version known this run and its page, whether the bar on top shows it." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* )
  {
    QJsonObject data;
    runOnCoreThread( [ this, &data ]()
    {
      data[ "checking" ] = m_core.updateChecker().isRunning();
      data[ "serial" ] = m_core.updateChecker().highestSerial();
      data[ "newerVersion" ] = m_core.newerVersion();
      data[ "page" ] = m_core.newerVersionPage();
      data[ "bannerShown" ] = m_core.showsNewerVersionBanner();
    } );
    return makeOk( data );
  } );

  m_commandManager.registerCommand( QStringLiteral( "set_profile" ), c_scopeUser, QStringLiteral( "Updates one or more fields of the local user's own profile." ),
    {
      { "displayName", "New display name; a changed one must follow the name rules (a letter or a digit first, at most 50 characters).", false, ArgType::String },
      { "firstName", "New first name.", false, ArgType::String },
      { "lastName", "New last name.", false, ArgType::String },
      { "birthDate", "New birth date, YYYY-MM-DD, not in the future nor before 1900; \"\" clears it.", false, ArgType::String },
      { "email", "New email address.", false, ArgType::String },
      { "phoneNumber", "New phone number.", false, ArgType::String },
      { "location", "New location text.", false, ArgType::String },
      { "info", "New status/info text.", false, ArgType::String },
      { "color", "New UI accent color, hex (e.g. \"#FF5733\").", false, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetProfile( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_preferences" ), c_scopeUser, QStringLiteral( "Updates one or more of the local user's own declared preferences." ),
    {
      { "participatesInDefaultChat", "Whether to take part in BEEP, the room of whoever is online now (chat id 2).", false, ArgType::Bool },
      { "acceptsFileTransfers", "Whether to accept file transfer offers.", false, ArgType::Bool },
      { "acceptsVoiceMessages", "Whether to accept voice messages.", false, ArgType::Bool },
      { "relayMode", "Who to forward relay envelopes for: \"Off\", \"ContactsOnly\" or \"Everyone\".", false, ArgType::String, { "Off", "ContactsOnly", "Everyone" } }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetPreferences( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_circles" ), c_scopeRead, QStringLiteral( "The local user's circles, and whether the administrator's rc locks them." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGetCircles(); } );

  m_commandManager.registerCommand( QStringLiteral( "set_circles" ), c_scopeUser, QStringLiteral( "Replaces the local user's circles; nothing changes if one name is refused." ),
    { { "circles", "The whole list of circle names, in order; [] for none. Each name: letters and digits of any script, spaces and - _ @ [ ] { } ( ) % & . : # * ! ' / + and currency signs, at most 32 characters.", true, ArgType::Array } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetCircles( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_office" ), c_scopeRead, QStringLiteral( "Settings > Office: the master switch, the circles' pause, whether the network password applies, the administrator's lock, the evidence heard and the Users list's offer." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGetOffice(); } );

  m_commandManager.registerCommand( QStringLiteral( "set_office" ), c_scopeUser, QStringLiteral( "Turns Settings > Office on or off, or pauses the circles; refused while the administrator locks Office." ),
    { { "enabled", "The master switch: off, neither the network password nor the circles apply.", false, ArgType::Bool },
      { "circlesPaused", "True pauses the circles, their names kept.", false, ArgType::Bool } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetOffice( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_avatar" ), c_scopeUser, QStringLiteral( "Loads a local image file and sets it as the local user's own avatar, or removes it." ),
    { { .name = "filePath", .description = "Local path to an image file -- a PNG of at most 512x512 pixels unless this executable converts images (the GUI beebeep does). Needed unless remove is true.", .required = false, .type = ArgType::String, .isLocalPath = true },
      { "remove", "True takes the avatar away; not together with filePath.", false, ArgType::Bool } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetAvatar( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_beep_file" ), c_scopeUser, QStringLiteral( "Copies a local WAV file into the data folder as the sound of a new message, and chooses it (beepSound own). Another beepSound deletes the copy." ),
    { { .name = "filePath", .description = "Local path to a WAV file of up to 10 seconds and 2 MiB.", .required = true, .type = ArgType::String, .isLocalPath = true } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetBeepFile( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_network_password" ), c_scopeAdmin,
    QStringLiteral( "Updates the pre-shared network password and/or whether it's applied; an actual change live-restarts the network+Bluetooth threads." ),
    {
      { "useNetworkPassword", "Whether to apply the saved network password to new connections.", false, ArgType::Bool },
      { "password", "New pre-shared network password.", false, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetNetworkPassword( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_users" ), c_scopeRead, QStringLiteral( "Lists every known remote user (never the local user); a user hidden for inactivity only with includeHidden." ),
    { { .name = "includeHidden", .description = "Also the users the inactive-user sweep hid (kept for their messages), each with hidden=true -- for diagnosis.", .required = false, .type = ArgType::Bool, .scope = c_scopeAdmin } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleListUsers( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_user" ), c_scopeRead, QStringLiteral( "Looks up one user by id." ),
    { { "id", "The user's VNumber id.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetUser( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_groups" ), c_scopeRead, QStringLiteral( "Lists every group, including the Default group." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListGroups(); } );

  m_commandManager.registerCommand( QStringLiteral( "get_group" ), c_scopeRead, QStringLiteral( "Looks up one group by id." ),
    { { "id", "The group's VNumber id.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetGroup( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_chat_history" ), c_scopeRead, QStringLiteral( "Returns a page of persisted chat history for one chat, oldest first: the newest messages, or those just before oldestMessageId." ),
    {
      { "chatId", "The chat's id -- ID_DEFAULT_CHAT, a group id, or a peer's user id.", true, ArgType::Int },
      { "oldestMessageId", "For backward pagination: only messages older than this message, by its time then its id (its id from a previous page). A message not in this chat answers an empty page.", false, ArgType::Int },
      { .name = "limit", .description = "Maximum number of messages to return (default 50).", .required = false, .type = ArgType::Int, .limits = c_int32 }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetChatHistory( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_message" ), c_scopeUser, QStringLiteral( "Sends a chat message." ),
    {
      { "chatId", "The chat's id -- ID_DEFAULT_CHAT (BEEP, the room of whoever is online now: at most 1000 bytes of UTF-8, 200 while Bluetooth may carry it, one message every 2 s on average), a group id, or a peer's user id.", true, ArgType::Int },
      { .name = "text", .description = "The message text; must not be empty. In a group, \"@Name\" mentions a member and \"@all\" everyone.", .required = true, .type = ArgType::String, .limits = c_chatText },
      { .name = "mentionHints", .description = "Optional array of user ids: who an \"@Name\" the text spells means when two members share that name; the text decides who is mentioned.", .required = false, .type = ArgType::Array },
      { .name = "kind", .description = "Optional: \"text\" (the default) or \"code\" -- source code, shown as it is in a fixed-width font, its line endings sent as LF, never read for mentions; never to ID_DEFAULT_CHAT (defaultChatTextOnly).", .required = false, .type = ArgType::String, .enumValues = { "text", "code" } },
      { .name = "language", .description = "Optional, with kind \"code\": the code's language as its sender names it (\"Python\"), at most 32 characters; ignored for a text.", .required = false, .type = ArgType::String, .limits = c_codeLanguage },
      { .name = "timestamp", .description = "Testing only: an ISO-8601 date-time with its offset (e.g. \"2026-09-11T10:00:00Z\"; with none, local time) to stamp the message with instead of now -- see Core::sendChatMessage()'s own debug_timestamp_override doc comment. Omitted/unparsable falls back to the real current time.", .required = false, .type = ArgType::String, .scope = c_scopeDebug }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_message_to_users" ), c_scopeUser, QStringLiteral( "Sends one text to each of several people, each as their own private message." ),
    {
      { .name = "userIds", .description = "The people's user ids; one given twice is sent to once. A group's id or ID_DEFAULT_CHAT is no person: refused for that entry.", .required = true, .type = ArgType::Array },
      { .name = "text", .description = "The message text; must not be empty.", .required = true, .type = ArgType::String, .limits = c_chatText }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendMessageToUsers( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_file" ), c_scopeUser, QStringLiteral( "Offers a local file as a chat attachment. Never ID_DEFAULT_CHAT." ),
    {
      { "chatId", "The chat's id -- a group id, or a peer's user id. Never ID_DEFAULT_CHAT.", true, ArgType::Int },
      { .name = "filePath", .description = "Local path to the file to send; must exist and be readable.", .required = true, .type = ArgType::String, .isLocalPath = true }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendFile( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "answer_same_file_question" ), c_scopeUser, QStringLiteral( "Answers the question a fileTransferSameFileAsked event asked: cancels the earlier sends, or the files held." ),
    {
      { "actionId", "The event's actionId.", true, ArgType::String },
      { "chatId", "The event's chatId.", true, ArgType::Int },
      { "cancelPrevious", "True: the files held go and the earlier sends are cancelled. False: only the files held are dropped.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* )
    {
      const QUuid action_id = QUuid::fromString( request.value( "actionId" ).toString() );
      const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
      const bool cancel_previous = request.value( "cancelPrevious" ).toBool();
      runOnCoreThread( [ this, action_id, chat_id, cancel_previous ]() { m_core.answerSameFileQuestion( action_id, chat_id, cancel_previous ); } );
      return makeOk();
    } );

  m_commandManager.registerCommand( QStringLiteral( "forward_attachment" ), c_scopeUser, QStringLiteral( "Forwards a message's file or voice note to a chat." ),
    {
      { "chatId", "The chat forwarded to.", true, ArgType::Int },
      { "messageUuid", "The message whose attachment is forwarded.", true, ArgType::String },
      { "voice", "True for a voice note.", false, ArgType::Bool },
      { "senderName", "The original's sender, as the forward shows it.", false, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleForwardAttachment( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_voice_message" ), c_scopeUser, QStringLiteral( "Offers a local audio file as a voice note, as a recording would be. Never ID_DEFAULT_CHAT." ),
    {
      { "chatId", "The chat's id -- a group id, or a peer's user id. Never ID_DEFAULT_CHAT.", true, ArgType::Int },
      { .name = "filePath", .description = "Local path to the audio file; must exist and be readable.", .required = true, .type = ArgType::String, .isLocalPath = true },
      { "durationMs", "The note's duration in milliseconds, as the bubble shows it.", true, ArgType::Int },
      { "waveform", "Optional array of up to 64 bar amplitudes (0-255) the bubble draws; flat bars if omitted.", false, ArgType::Array }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendVoiceMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_preset_messages" ), c_scopeRead, QStringLiteral( "Lists the local user's preset messages, in the user's order: id, name (empty for none), text, and the label a list shows." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListPresetMessages(); } );

  m_commandManager.registerCommand( QStringLiteral( "add_preset_message" ), c_scopeUser, QStringLiteral( "Adds a preset message at the end of the list; answers its id." ),
    {
      { .name = "name", .description = "Optional short name, one line, at most 64 characters; the label is the text's first line without it.", .required = false, .type = ArgType::String },
      { .name = "text", .description = "What is sent, kept as written; must not be blank.", .required = true, .type = ArgType::String, .limits = c_chatText }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleAddPresetMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "update_preset_message" ), c_scopeUser, QStringLiteral( "Changes a preset message's name and/or text, in its place." ),
    {
      { "id", "The preset message's id.", true, ArgType::Int },
      { .name = "name", .description = "The new name; \"\" for none; omitted, unchanged.", .required = false, .type = ArgType::String },
      { .name = "text", .description = "The new text; omitted, unchanged.", .required = false, .type = ArgType::String, .limits = c_chatText }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleUpdatePresetMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "remove_preset_message" ), c_scopeUser, QStringLiteral( "Removes a preset message." ),
    { { "id", "The preset message's id.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRemovePresetMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "move_preset_message" ), c_scopeUser, QStringLiteral( "Moves a preset message to another place in the user's order, the others shifting to make room." ),
    {
      { "id", "The preset message's id.", true, ArgType::Int },
      { .name = "position", .description = "The new place, 0 first; past the end, the last.", .required = true, .type = ArgType::Int, .limits = c_int32 }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleMovePresetMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "sort_preset_messages" ), c_scopeUser, QStringLiteral( "Rewrites the user's order of the preset messages once, by name (the text's first line where there is none)." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleSortPresetMessages(); } );

  m_commandManager.registerCommand( QStringLiteral( "send_preset_message" ), c_scopeUser, QStringLiteral( "Sends a preset message's text to a chat as a message of its own, as a tap in the picker does; the composer's draft is untouched." ),
    {
      { "chatId", "The chat's id -- ID_DEFAULT_CHAT (BEEP: its limit and pace apply, as send_message), a group id, or a peer's user id.", true, ArgType::Int },
      { "id", "The preset message's id.", true, ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendPresetMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "accept_file_transfer" ), c_scopeUser, QStringLiteral( "Accepts a pending incoming file offer -- watch the fileTransferOfferReceived event for its messageUuid." ),
    { { .name = "messageUuid", .description = "The offer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleAcceptFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "reject_file_transfer" ), c_scopeUser, QStringLiteral( "Declines a pending incoming file offer." ),
    { { .name = "messageUuid", .description = "The offer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRejectFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "pause_file_transfer" ), c_scopeUser, QStringLiteral( "Pauses a currently-active file transfer, notifying the peer." ),
    { { .name = "messageUuid", .description = "The transfer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handlePauseFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "resume_file_transfer" ), c_scopeUser, QStringLiteral( "Resumes a previously-paused (or restart-survived) file transfer." ),
    { { .name = "messageUuid", .description = "The transfer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleResumeFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "retry_file_transfer" ), c_scopeUser,
    QStringLiteral( "Asks the sender again for a received file or voice note whose download failed; refused once the sender said it no longer has it." ),
    { { .name = "messageUuid", .description = "The transfer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRetryFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "cancel_file_transfer" ), c_scopeUser, QStringLiteral( "Abandons a file transfer outright, deleting the partial file; its record stays, state Canceled." ),
    { { .name = "messageUuid", .description = "The transfer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleCancelFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_file_transfers" ), c_scopeRead, QStringLiteral( "Returns every currently active file transfer (Requesting/Transferring/Paused, either direction)." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListFileTransfers(); } );

  m_commandManager.registerCommand( QStringLiteral( "get_file_transfer" ), c_scopeRead, QStringLiteral( "Returns every file_transfers row for one message id, in any state -- more than one in a group send." ),
    { { .name = "messageUuid", .description = "The transfer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetFileTransfer( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "create_group" ), c_scopeUser, QStringLiteral( "Creates a new custom group owned by the local user." ),
    {
      { "name", "The group's display name, following the name rules (not empty, a letter or a digit first, at most 50 characters).", true, ArgType::String },
      { "color", "Optional explicit hex color (e.g. \"#C08040\"); auto-assigned from the curated palette if omitted.", false, ArgType::String },
      { "inviteUserIds", "Optional array of user ids: each is invited (a 5.x peer added), the creator stays the only member until someone accepts.", false, ArgType::Array },
      { "text", "Optional short text the invitations carry.", false, ArgType::String },
      { .name = "addMode", .description = "Optional rule: whom the group invites by itself -- off (the default), contactsOnline or allContacts.", .required = false, .type = ArgType::String, .enumValues = { "off", "contactsOnline", "allContacts" } },
      { .name = "removeAfterDays", .description = "Optional rule: members not seen for this many active days are removed, 0 never; omitted, the Settings default (Cleanup/GroupMemberDays).", .required = false, .type = ArgType::Int, .limits = c_ruleDays }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleCreateGroup( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_group_rules" ), c_scopeUser, QStringLiteral( "Sets the rules of a group the local user administers: whom it invites by itself and after how many active days unseen a member is removed. Signed and sent to every member: the local user becomes the one whose contacts are invited." ),
    {
      { .name = "groupId", .description = "The group's id.", .required = true, .type = ArgType::Int },
      { .name = "addMode", .description = "off, contactsOnline or allContacts; omitted, unchanged.", .required = false, .type = ArgType::String, .enumValues = { "off", "contactsOnline", "allContacts" } },
      { .name = "removeAfterDays", .description = "Active days unseen before a member is removed, 0 never; omitted, unchanged.", .required = false, .type = ArgType::Int, .limits = c_ruleDays }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetGroupRules( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "invite_to_group" ), c_scopeUser, QStringLiteral( "Invites one of our Contacts to a group the local user administers, in their private chat." ),
    {
      { "groupId", "The group's id.", true, ArgType::Int },
      { "userId", "The Contact to invite.", true, ArgType::Int },
      { "text", "Optional short text shown with the invitation.", false, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleInviteToGroup( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_group_invitations" ), c_scopeRead, QStringLiteral( "Lists the invitations the local user sent for a group, with their state." ),
    {
      { "groupId", "The group's id.", true, ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleListGroupInvitations( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "withdraw_group_invitation" ), c_scopeUser, QStringLiteral( "Withdraws a pending invitation (local only: a late acceptance is answered \"no longer valid\")." ),
    {
      { "groupId", "The group's id.", true, ArgType::Int },
      { .name = "invitationId", .description = "The invitation's id, as list_group_invitations or invite_to_group gives it.", .required = true, .type = ArgType::String, .limits = c_uuid }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleWithdrawGroupInvitation( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "answer_group_invitation" ), c_scopeUser, QStringLiteral( "Accepts or declines an invitation received in the private chat with its inviter (the fields of groupInvitationReceived)." ),
    {
      { "inviterId", "The inviter's user id (the invitation's chatId).", true, ArgType::Int },
      { .name = "groupUuid", .description = "The group's uuid, as the invitation carries it.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { .name = "invitationId", .description = "The invitation's id.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "expiresAt", "Optional: the invitation's expiry, epoch ms (0 for none) -- an expired one is refused.", false, ArgType::Int },
      { "accept", "true to accept, false to decline.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleAnswerGroupInvitation( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_group_acceptances" ), c_scopeRead, QStringLiteral( "Lists the invitations the local user accepted whose group has not arrived yet (\"joining...\")." ),
    {},
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleListGroupAcceptances( request ); } );

  // Plugins.
  m_commandManager.registerCommand( QStringLiteral( "list_plugins" ), c_scopeRead, QStringLiteral( "Lists the registered plugins with their manifests (id, version, name, category, modes) and where each was loaded from, the rc policy on plugins and what the loader refused or skipped." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListPlugins(); } );

  m_commandManager.registerCommand( QStringLiteral( "invite_to_plugin_session" ), c_scopeUser, QStringLiteral( "Puts a plugin session together: an invitation in each user's private chat; the session starts on the last acceptance." ),
    {
      { "pluginId", "A registered plugin's id (list_plugins).", true, ArgType::String },
      { "modeId", "One of its modes.", true, ArgType::String },
      { "userIds", "The users to invite (array of ids); the local user is the inviter.", true, ArgType::Array }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleInviteToPluginSession( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "play_plugin_alone" ), c_scopeUser, QStringLiteral( "Starts a mode for one (maxPlayers 1) alone: a session with nobody else, nothing on the wire; the one already running for the plugin is answered instead of a second, one put aside is resumed." ),
    {
      { "pluginId", "A registered plugin's id (list_plugins).", true, ArgType::String },
      { "modeId", "One of its modes for one.", true, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handlePlayPluginAlone( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "answer_plugin_invite" ), c_scopeUser, QStringLiteral( "Accepts or declines an invitation to a plugin session received in the private chat with its inviter (the fields of pluginInviteReceived)." ),
    {
      { "inviterId", "The inviter's user id (the invitation's chatId).", true, ArgType::Int },
      { .name = "sessionId", .description = "The session's uuid, as the invitation carries it.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "pluginId", "The plugin's id, as the invitation carries it.", true, ArgType::String },
      { "modeId", "The mode's id, as the invitation carries it.", true, ArgType::String },
      { "expiresAt", "Optional: the invitation's expiry, epoch ms (0 for none) -- an expired one is refused.", false, ArgType::Int },
      { "accept", "true to accept, false to decline.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleAnswerPluginInvite( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "replace_plugin_participant" ), c_scopeUser, QStringLiteral( "Gives a refused or expired seat of a session being put together to another user (or the same one again)." ),
    {
      { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "userId", "The user whose seat is taken away.", true, ArgType::Int },
      { "newUserId", "The user invited to it.", true, ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleReplacePluginParticipant( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_plugin_data" ), c_scopeUser, QStringLiteral( "Sends bytes into an active plugin session as its plugin would (the test plugin echoes them back)." ),
    {
      { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "text", "The bytes as UTF-8 text (or bytesBase64).", false, ArgType::String },
      { "bytesBase64", "The bytes, base64.", false, ArgType::String },
      { "deliveryClass", "durable (default), fresh or bounded.", false, ArgType::String, deliveryClassWords() },
      { .name = "deadlineMsecs", .description = "bounded only: how long the bytes are worth delivering.", .required = false, .type = ArgType::Int, .limits = c_uint32 },
      { "toUserId", "Optional: one participant; every other participant when absent.", false, ArgType::Int },
      { "priority", "chat (default), control, media or bulk: media and bulk wait behind chat on the link.", false, ArgType::String, priorityWords() }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendPluginData( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_plugin_sessions" ), c_scopeRead, QStringLiteral( "Lists every plugin session this side knows: inviting, active, suspended, ended (until pruned)." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListPluginSessions(); } );

  m_commandManager.registerCommand( QStringLiteral( "end_plugin_session" ), c_scopeUser, QStringLiteral( "Ends a plugin session for everybody." ),
    { { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleEndPluginSession( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_plugin_session_option" ), c_scopeUser, QStringLiteral( "Turns one of a running session's options on or off, as the switch on BeeBEEP's bar does (list_plugin_sessions shows them)." ),
    {
      { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { .name = "optionId", .description = "One of the options its mode declares (list_plugins' sessionOptions).", .required = true, .type = ArgType::String },
      { .name = "on", .description = "true to turn it on, false to turn it off.", .required = true, .type = ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetPluginSessionOption( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "suspend_plugin_session" ), c_scopeUser, QStringLiteral( "Puts a persistent active plugin session aside on this side." ),
    { { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSuspendPluginSession( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "resume_plugin_session" ), c_scopeUser, QStringLiteral( "Runs a suspended plugin session again (after a restart, every persistent session is suspended)." ),
    { { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleResumePluginSession( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "start_plugin_session" ), c_scopeUser, QStringLiteral( "Starts a session being put together with whoever accepted so far, a refused seat left out (the inviter's explicit start)." ),
    { { .name = "sessionId", .description = "The session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleStartPluginSession( request ); } );

#if defined( BEEBEEP_USE_MINI_APPS )
  m_commandManager.registerCommand( QStringLiteral( "mini_app_session_url" ), c_scopeDebug, QStringLiteral( "A new launch of a mini-app session's page: its URL with a fresh one-time token, a page already open replaced." ),
    { { .name = "sessionId", .description = "The active mini-app session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleMiniAppSessionUrl( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "install_plugin_bundle" ), c_scopeUser, QStringLiteral( "Installs a Mini App from a `.beebundle` file: checked whole (framing, manifest, key, every file's hash) before anything is written, then registered; the highest version wins." ),
    { { .name = "filePath", .description = "Local path to the .beebundle file.", .required = true, .type = ArgType::String, .isLocalPath = true } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleInstallPluginBundle( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "uninstall_plugin_bundle" ), c_scopeUser, QStringLiteral( "Uninstalls a Mini App installed from a file (pluginId): its sessions under way ended, its folder removed, a copy it shadowed back; or removes a folder of the data folder's plugins/ the loader refused (path, list_plugins' loadNotices). Exactly one of the two." ),
    {
      { .name = "pluginId", .description = "A Mini App list_plugins says is uninstallable.", .required = false, .type = ArgType::String },
      { .name = "path", .description = "A loadNotices path list_plugins says is uninstallable.", .required = false, .type = ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleUninstallPluginBundle( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_catalogue" ), c_scopeRead, QStringLiteral( "The last good catalogue of Mini Apps: serial, last read, and each entry with the version installed here (0: none). Reads nothing from the network." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGetCatalogue(); } );

  m_commandManager.registerCommand( QStringLiteral( "refresh_catalogue" ), c_scopeUser, QStringLiteral( "Reads the catalogue now, as opening its screen does; the catalogueRead event says how it ended." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleRefreshCatalogue(); } );

  m_commandManager.registerCommand( QStringLiteral( "install_from_catalogue" ), c_scopeUser, QStringLiteral( "Downloads an entry of the catalogue and installs it; the catalogueInstalled event says how it ended." ),
    { { .name = "id", .description = "An entry's id (get_catalogue).", .required = true, .type = ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleInstallFromCatalogue( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_mini_apps" ), c_scopeRead, QStringLiteral( "Lists every installed Mini App, the ones turned off included (list_plugins lists only those turned on): id, name, version, sdk, origin (bundled with BeeBEEP or installed from a file), enabled, uninstallable and its sessions under way." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListMiniApps(); } );

  m_commandManager.registerCommand( QStringLiteral( "set_mini_app_enabled" ), c_scopeUser, QStringLiteral( "Turns a Mini App on or off, as the switch on its card does: off, it is as if not installed (not listed, not announced, an invitation to it answered unavailable) and its sessions under way end for everybody -- the answer says how many. Kept across restarts." ),
    {
      { .name = "pluginId", .description = "A Mini App's id (list_mini_apps).", .required = true, .type = ArgType::String },
      { .name = "enabled", .description = "true to turn it on, false to turn it off.", .required = true, .type = ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetMiniAppEnabled( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_games_enabled" ), c_scopeUser, QStringLiteral( "Turns all the games on or off, as the Games switch of the Apps tab does: off, each is as if not installed and the games under way end for everybody -- the answer says how many. A game turned off by itself stays off. Refused where the administrator or the domain decides. Kept across restarts." ),
    {
      { .name = "enabled", .description = "true to turn the games on, false to turn them off.", .required = true, .type = ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetGamesEnabled( request ); } );
#endif

  m_commandManager.registerCommand( QStringLiteral( "live_channel_probe" ), c_scopeDebug, QStringLiteral( "Sends synthetic frames on a live session's channel (--test-plugin's live mode): the receiver reports delay, loss and order as liveChannelProbeReport." ),
    {
      { .name = "sessionId", .description = "The live session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { .name = "frames", .description = "How many frames; default 500.", .required = false, .type = ArgType::Int, .limits = c_int32 },
      { .name = "rateHz", .description = "Frames a second; default 50.", .required = false, .type = ArgType::Int, .limits = c_int32 },
      { .name = "bytes", .description = "Bytes per frame, at least 16; default 60.", .required = false, .type = ArgType::Int, .limits = c_int32 }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleLiveChannelProbe( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_plugin_session_state" ), c_scopeDebug, QStringLiteral( "Every property of an active plugin session's state object, as the plugin exposes them: its counters and figures, for the scenarios." ),
    { { .name = "sessionId", .description = "The active session's uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetPluginSessionState( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "add_user_to_group" ), c_scopeUser, QStringLiteral( "Adds a user to a group the local user administers." ),
    {
      { "groupId", "The target group's id.", true, ArgType::Int },
      { "userId", "The user to add.", true, ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleAddUserToGroup( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_group_identity" ), c_scopeUser, QStringLiteral( "Renames and/or recolors a group the local user administers." ),
    {
      { "groupId", "The target group's id.", true, ArgType::Int },
      { "name", "The group's new display name; optional, keeps the current one if omitted; a changed one must follow the name rules.", false, ArgType::String },
      { "color", "The group's new display color; optional, keeps the current one if omitted.", false, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetGroupIdentity( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_group_avatar" ), c_scopeUser, QStringLiteral( "Sets the avatar of a group the local user administers." ),
    {
      { "groupId", "The target group's id.", true, ArgType::Int },
      { .name = "filePath", .description = "Local path to an image file -- a PNG of at most 512x512 pixels unless this executable converts images (the GUI beebeep does).", .required = true, .type = ArgType::String, .isLocalPath = true }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetGroupAvatar( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "leave_group" ), c_scopeUser, QStringLiteral( "Removes the local user from a group -- never admin-gated, leaving is always a member's own call." ),
    { { "groupId", "The target group's id.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleLeaveGroup( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "remove_user_from_group" ), c_scopeUser, QStringLiteral( "Removes a member from a group the local user administers." ),
    {
      { "groupId", "The target group's id.", true, ArgType::Int },
      { "userId", "The member to remove; must not be the local user's own id -- use leave_group for that.", true, ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRemoveUserFromGroup( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_group_admin" ), c_scopeUser, QStringLiteral( "Promotes or demotes a member as admin of a group the local user administers." ),
    {
      { "groupId", "The target group's id.", true, ArgType::Int },
      { "userId", "The member whose admin status changes; must already be a member.", true, ArgType::Int },
      { "isAdmin", "true to promote, false to demote.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetGroupAdmin( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "claim_group_admin" ), c_scopeUser, QStringLiteral( "Claims admin of a group the local user is a member of but that currently has no admin at all (e.g. its sole admin left)." ),
    { { "groupId", "The target group's id.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleClaimGroupAdmin( request ); } );

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
  m_commandManager.registerCommand( QStringLiteral( "import_legacy_installation" ), c_scopeAdmin,
    QStringLiteral( "Imports an old BeeBEEP 5.x installation's contacts, groups and missing profile fields, merging with what this installation already has, and its saved chats as archives (chatArchivesImported follows)." ),
    { { .name = "folder", .description = "The old executable's or data folder; omitted, the usual places on this machine are searched.", .required = false, .type = ArgType::String, .isLocalPath = true } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleImportLegacyInstallation( request ); } );
#endif

  m_commandManager.registerCommand( QStringLiteral( "list_archives" ), c_scopeRead,
    QStringLiteral( "Lists the archived chats (the history of a BeeBEEP 5.x installation, imported, read only), the most recent first." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListArchives(); } );

  m_commandManager.registerCommand( QStringLiteral( "get_archive" ), c_scopeRead,
    QStringLiteral( "Returns one archived chat and a page of its messages as plain text, oldest first." ),
    {
      { .name = "id", .description = "The archive's id, as list_archives shows it.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { .name = "offset", .description = "The first message to return, counted from the oldest (default 0).", .required = false, .type = ArgType::Int, .limits = c_int32 },
      { .name = "limit", .description = "Maximum number of messages to return (default 50).", .required = false, .type = ArgType::Int, .limits = c_int32 }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetArchive( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "delete_archive" ), c_scopeUser,
    QStringLiteral( "Deletes one archived chat from this device; importing the old installation again brings it back while its files are still there." ),
    { { .name = "id", .description = "The archive's id, as list_archives shows it.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleDeleteArchive( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_chat_muted" ), c_scopeUser,
    QStringLiteral( "Mutes or unmutes one chat's notifications; its unread count and its place in the list are unaffected." ),
    {
      { "chatId", "The chat: a peer's user id for the private chat, a group id, or the Default chat's id.", true, ArgType::Int },
      { "muted", "true to mute, false to unmute.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetChatMuted( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_chat_archived" ), c_scopeUser,
    QStringLiteral( "Archives or unarchives one chat: it leaves the chat list for Archive, its messages untouched; a hidden peer's chat stays archived until they come back." ),
    {
      { "chatId", "The chat: a peer's user id for the private chat or a group id; never the Default chat.", true, ArgType::Int },
      { "archived", "true to archive, false to unarchive.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetChatArchived( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_favorite" ), c_scopeUser,
    QStringLiteral( "Marks or unmarks a contact as a favorite -- it only orders the user list and grants no permission." ),
    {
      { "userId", "The contact to favorite/unfavorite.", true, ArgType::Int },
      { "favorite", "true to favorite, false to unfavorite.", true, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetFavorite( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_relationship" ), c_scopeUser,
    QStringLiteral( "Sets by hand what a peer is to the local user -- Discovered or Contact; only the person makes a contact." ),
    {
      { "userId", "The peer.", true, ArgType::Int },
      { .name = "relationship", .description = "Discovered or Contact (case-insensitive).", .required = true, .type = ArgType::String, .enumValues = { "Discovered", "Contact" }, .limits = c_anyCase }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetRelationship( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "remove_from_list" ), c_scopeUser,
    QStringLiteral( "Takes a person off the lists by hand, as the person's page does: Discovered by hand, then hidden while a message or a group names them (their chat under Archive) or erased otherwise; nothing is sent, and they come back by themselves if they link again. Refused online, blocked or hidden already." ),
    { { "userId", "The person.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRemoveFromList( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "request_profile_details" ), c_scopeUser, QStringLiteral( "Asks a peer for its extended profile fields and avatar, if currently online -- fire-and-forget, watch userUpdated/chatMessageAdded events." ),
    { { "userId", "The peer to ask.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRequestProfileDetails( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "mark_read" ), c_scopeUser, QStringLiteral( "Marks every unread message in a chat as Read." ),
    { { "chatId", "The chat's id; must not be the local user's own id.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleMarkRead( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_typing" ), c_scopeUser,
    QStringLiteral( "Announces this instance is/isn't typing (or recording a voice note) in a chat -- never ID_DEFAULT_CHAT. Watch the typingStateChanged event on the peer's own side." ),
    {
      { "chatId", "The chat's id -- a group id, or a peer's user id. Never ID_DEFAULT_CHAT.", true, ArgType::Int },
      { "isTyping", "True to announce the activity started (or is still ongoing); false for stopped.", true, ArgType::Bool },
      { "activity", "What is going on while isTyping is true: \"Typing\" (the default) or \"RecordingVoice\".", false, ArgType::String, { "Typing", "RecordingVoice" } }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendTyping( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_reaction" ), c_scopeUser,
    QStringLiteral( "Sets, replaces, or removes this instance's own emoji reaction on a message. Asking for the emoji already in place removes it. Watch the chatMessageReactionChanged event on every side." ),
    {
      { .name = "messageUuid", .description = "The message's uuid, as shown by get_chat_history.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "emoji", "The reaction string; omit or pass an empty string to remove this instance's own reaction.", false, ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendReaction( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "edit_message" ), c_scopeUser,
    QStringLiteral( "Replaces the text of one of this instance's own messages on every copy, within the edit window (messageEditWindowSecs, counted from the message's creation; none while no copy was delivered). Judged after a database look-up: watch chatMessageEdited, or chatMessageChangeRefused for why not." ),
    {
      { .name = "messageUuid", .description = "The own message's uuid, as shown by get_chat_history.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { .name = "text", .description = "The new text; must not be empty. In a group, \"@Name\" mentions a member and \"@all\" everyone.", .required = true, .type = ArgType::String, .limits = c_chatText },
      { .name = "mentionHints", .description = "Optional array of user ids, as for send_message.", .required = false, .type = ArgType::Array }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleEditMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_poll" ), c_scopeUser,
    QStringLiteral( "Sends a poll to a group or a private chat (never BEEP): the question is the message's text, the answers from 2 to 12, each at most 100 characters, all different. Everyone in the chat sees who voted for what. Refused at once with its reason (notHere, emptyQuestion, tooLong, tooFew, tooMany, sameAnswers)." ),
    {
      { "chatId", "The chat: a group id or a peer's user id.", true, ArgType::Int },
      { .name = "question", .description = "The question, at most 255 characters.", .required = true, .type = ArgType::String, .limits = c_chatText },
      { "answers", "The answers, in order: an array of strings, the empty ones left out.", true, ArgType::Array },
      { "multipleAnswers", "True when a voter may choose more than one answer; omitted, true.", false, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendPoll( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "vote_poll" ), c_scopeUser,
    QStringLiteral( "Votes on a poll, or changes or takes back this instance's vote: answers is the whole choice, by index; empty takes the vote back. Judged after a database look-up: watch chatPollVoteChanged, or chatPollActRefused for why not (closed, notMember, badAnswer, notPoll, notFound)." ),
    {
      { .name = "messageUuid", .description = "The poll's message uuid, as shown by get_chat_history.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "answers", "The indexes chosen, from 0; an empty array takes the vote back.", true, ArgType::Array }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleVotePoll( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "close_poll" ), c_scopeUser,
    QStringLiteral( "Closes one of this instance's own polls: no more votes, and every copy takes this instance's count as final. Watch chatPollClosed, or chatPollActRefused for why not (notAuthor, closed, notPoll, notFound)." ),
    { { .name = "messageUuid", .description = "The own poll's message uuid.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleClosePoll( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_waiting_messages" ), c_scopeRead,
    QStringLiteral( "Lists the chats with own messages still waiting to be sent: how many, and each recipient still owed one with why (leaving, offline since offlineSince, outOfSight, networkDown). The room never waits. Watch waitingMessagesChanged." ),
    { { "chatId", "Only this chat; omitted, every chat with something waiting.", false, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleGetWaitingMessages( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_message_again" ), c_scopeUser,
    QStringLiteral( "Sends again an own message not delivered: its recipients marked not delivered are owed it once more, the same message. Never in the room, nor for a message deleted for everyone -- watch chatMessageReceiptChanged." ),
    { { .name = "messageUuid", .description = "The message's uuid, as shown by get_chat_history.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendMessageAgain( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "delete_message" ), c_scopeUser,
    QStringLiteral( "Deletes one message. For this instance only (the default): the row is gone here, and a copy of ours not yet left never leaves. For everyone (forEveryone, own messages only, within messageDeleteWindowSecs once a copy may have arrived): every copy becomes the placeholder -- watch chatMessageDeleted, or chatMessageChangeRefused for why not." ),
    {
      { .name = "messageUuid", .description = "The message's uuid, as shown by get_chat_history.", .required = true, .type = ArgType::String, .limits = c_uuid },
      { "forEveryone", "True to delete one of this instance's own messages for everyone; omitted or false deletes it here only.", false, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleDeleteMessage( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "clear_chat" ), c_scopeUser,
    QStringLiteral( "Deletes every message of one chat from this instance, as the chat's details do: the others keep theirs, nothing is sent, a copy of ours not yet left never leaves; the chat itself stays, empty -- watch chatCleared." ),
    { { "chatId", "The chat: a peer's user id for the private chat, a group id, or 2 for BEEP.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleClearChat( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_keep_messages" ), c_scopeRead,
    QStringLiteral( "Returns how long the messages are kept here: the general rule, the chats with their own, whether today's date may make messages old, and the administrator's rule when beebeep.rc sets one." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGetKeepMessages(); } );

  m_commandManager.registerCommand( QStringLiteral( "set_keep_messages" ), c_scopeUser,
    QStringLiteral( "Sets how long the messages are kept on this device alone, and deletes at once those past it; never one not read, not delivered, important or pinned. On the first day after a restore a rule longer than the one in force waits for the next day -- ask count_due_messages first, watch chatMessagesExpired." ),
    {
      { .name = "rule", .description = "The rule; AsInSettings only with chatId, to take the chat's own away.", .required = true, .type = ArgType::String, .enumValues = c_keepMessagesWords },
      { .name = "chatId", .description = "The chat the rule is for; omitted, the general rule, which never touches a chat with its own.", .required = false, .type = ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetKeepMessages( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "count_due_messages" ), c_scopeRead,
    QStringLiteral( "Counts the messages a rule would delete now, by the predicate that deletes them; deletes nothing." ),
    {
      { .name = "rule", .description = "The rule being chosen; AsInSettings, with chatId, for the general one.", .required = true, .type = ArgType::String, .enumValues = c_keepMessagesWords },
      { .name = "chatId", .description = "The chat the rule would be for; omitted, every chat without its own.", .required = false, .type = ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleCountDueMessages( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "run_keep_messages_sweep" ), c_scopeDebug,
    QStringLiteral( "Runs the sweep of the messages past their time at once, as if daysLater days of use had passed, whatever the clock's guard says -- watch chatMessagesExpired." ),
    { { "daysLater", "Days added to now and to today's active day, 0 or more; omitted, 0.", false, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRunKeepMessagesSweep( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "get_unread_counts" ), c_scopeRead, QStringLiteral( "Returns every chat's current unread-message count." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGetUnreadCounts(); } );

  m_commandManager.registerCommand( QStringLiteral( "go_offline" ), c_scopeDebug,
    QStringLiteral( "Disconnects every connected peer without sending Bye, simulating this instance going offline (same path a real OS sleep triggers) -- watch userDisconnected events." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGoOffline(); } );

  m_commandManager.registerCommand( QStringLiteral( "go_online" ), c_scopeDebug,
    QStringLiteral( "Re-announces this instance's presence if the network is available, simulating coming back online after go_offline -- watch userConnected events as peers reconnect." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleGoOnline(); } );

  // The window, for the screenshots (ConsoleGuiInterface): a start with none answers noWindow.
  m_commandManager.registerCommand( QStringLiteral( "gui_set_menu_bar" ), c_scopeDebug,
    QStringLiteral( "Shows or hides the desktop window's menu bar, as --hide-menu-bar does at start -- for the screenshots of a phone taken on a computer." ),
    { { "visible", "True to show the menu bar, false to hide it.", true, ArgType::Bool } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleGuiSetMenuBar( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "gui_set_console_banner" ), c_scopeDebug,
    QStringLiteral( "Shows or hides the window's two warnings that a program is on the console -- the banner over every screen and the notice on the Console page -- for this run only, for the screenshots, which the program itself takes. A Debug build's only: a released build refuses it, its warnings always shown." ),
    { { "visible", "True to show the warnings (as always), false to hide them.", true, ArgType::Bool } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleGuiSetConsoleBanner( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "gui_set_theme" ), c_scopeDebug,
    QStringLiteral( "Puts the window in a theme, as Settings > Appearance does: light, dark or system." ),
    { { "mode", "light, dark or system.", true, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleGuiSetTheme( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "gui_set_text_size" ), c_scopeDebug,
    QStringLiteral( "Puts the window's text at a size, as Settings > Appearance does: small, default, large, larger or largest." ),
    { { "size", "small, default, large, larger or largest.", true, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleGuiSetTextSize( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "gui_show" ), c_scopeDebug,
    QStringLiteral( "Opens a screen of the window by name, as a person reaching it would (e.g. settings/privacy); an unknown name is refused with the known ones." ),
    { { "screen", "The screen's name, e.g. \"users\", \"settings/privacy\", \"chat\".", true, ArgType::String },
      { "chatId", "For \"chat\": the chat to open.", false, ArgType::Any },
      { "userId", "For \"user\": whose details to open.", false, ArgType::Any },
      { "properties", "Set on the screen opened, e.g. {\"typedName\": \"Doctors\"} on settings/office/add-circle, {\"removalAsked\": \"Doctors\"} on settings/office.", false, ArgType::Object } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleGuiShow( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "run_inactive_user_cleanup" ), c_scopeDebug,
    QStringLiteral( "Runs the inactive-user cleanup sweep immediately, instead of waiting for its own hourly schedule -- watch userRemoved/groupUpdated events." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleRunInactiveUserCleanup(); } );

  m_commandManager.registerCommand( QStringLiteral( "run_group_rules" ), c_scopeDebug,
    QStringLiteral( "Applies every group's rules immediately, instead of waiting for their hourly pass -- watch groupRulesApplied events." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleRunGroupRules(); } );

  m_commandManager.registerCommand( QStringLiteral( "clock_status" ), c_scopeRead,
    QStringLiteral( "Reports what this instance thinks the time is, what the machine's own clock says, and which of ClockGuard's floors (if any) it is below." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleClockStatus(); } );

  m_commandManager.registerCommand( QStringLiteral( "set_clock_time" ), c_scopeAdmin,
    QStringLiteral( "Gives this instance the real time, as the wrong-clock page's \"Use this time\" does -- refused below this build's own commit date. Never touches the system clock." ),
    { { "timestamp", "The real time, as an ISO-8601 date-time (e.g. \"2026-09-21T10:00:00Z\") or epoch milliseconds.", true, ArgType::Any } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetClockTime( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "confirm_system_clock" ), c_scopeAdmin,
    QStringLiteral( "Says the machine's own clock is right, as the wrong-clock page's \"The clock is right\" does: what this instance stored was stamped while it was ahead, and stays out of the next start's floor. Refused below this build's own commit date." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleConfirmSystemClock(); } );

  m_commandManager.registerCommand( QStringLiteral( "run_file_offer_sweep" ), c_scopeDebug,
    QStringLiteral( "Runs the file-offer expiry sweep immediately, instead of waiting for its own hourly schedule -- watch fileTransferStateChanged events." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleRunFileOfferSweep(); } );

  m_commandManager.registerCommand( QStringLiteral( "run_waiting_copies_sweep" ), c_scopeDebug,
    QStringLiteral( "Runs the waiting term's sweep at once, as if activeDaysLater more active days had passed: a copy waiting past the term is given up (not delivered) -- watch chatMessageReceiptChanged with reason waitedTooLong." ),
    { { "activeDaysLater", "Active days added to today's, 0 or more; omitted, 0 (today's own sweep, which stamps new copies).", false, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRunWaitingCopiesSweep( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "start_bluetooth_search" ), c_scopeUser,
    QStringLiteral( "Starts advertising and scanning for nearby Bluetooth peers -- watch userConnected events as peers are found." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleStartBluetoothSearch(); } );

  m_commandManager.registerCommand( QStringLiteral( "block_address" ), c_scopeDebug,
    QStringLiteral( "Permanently refuses both dialing out to and accepting from a host, for the rest of this run. Repeatable: call again to block more than one host." ),
    {
      { "host", "The peer address to refuse, e.g. \"192.168.1.42\".", true, ArgType::String },
      { .name = "port", .description = "Narrows the block to this exact port only, instead of the whole host -- e.g. for several instances under test sharing one real host address.", .required = false, .type = ArgType::Int, .limits = c_port }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleBlockAddress( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "unblock_address" ), c_scopeDebug,
    QStringLiteral( "Reverses a previous block_address for the same host (and port, if one was given)." ),
    {
      { "host", "The same host previously passed to block_address.", true, ArgType::String },
      { .name = "port", .description = "The same port previously passed to block_address, if any.", .required = false, .type = ArgType::Int, .limits = c_port }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleUnblockAddress( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "connect_to_address" ), c_scopeAdmin,
    QStringLiteral( "Dials a peer at host:port, the way the manual \"+\" flow does -- watch userConnected, or list_links for a second link to a known peer; a host name that resolves to nothing comes back as hostNotFound, an address the administrator's list leaves out as dialRefused." ),
    {
      { "host", "The peer's address, IPv4 or IPv6, e.g. \"127.0.0.1\" or \"::1\" (a link-local IPv6 address with its scope, \"fe80::1%en0\"), or a host name, e.g. \"office-pc.example.com\".", true, ArgType::String },
      { .name = "port", .description = "The peer's TCP listening port (its status command reports it).", .required = true, .type = ArgType::Int, .limits = c_port }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleConnectToAddress( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "add_address" ), c_scopeAdmin,
    QStringLiteral( "Adds a computer or a network to the added addresses, as the Add users page does: kept, tried at every start, change of network and search, and looked for now. One already there is tried again." ),
    {
      { "address", "A computer (\"192.168.205.32\", \"office-pc.example.com:6480\") or a network (\"192.168.205.0/24\").", true, ArgType::String },
      { "network", "True: the network that holds the address is searched. Defaults to true only for what can be nothing else (a prefix, an address ending in .0 or .255 with no port).", false, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleAddAddress( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "remove_address" ), c_scopeAdmin,
    QStringLiteral( "Takes an address off the added ones; the addresses remembered for that computer are forgotten too. A line of beehosts.ini is never removed." ),
    { { "line", "The address as list_addresses writes it in its line field.", true, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleRemoveAddress( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_addresses" ), c_scopeRead,
    QStringLiteral( "Lists who is looked for and who answers there: the added addresses, then the lines of beehosts.ini, then the administrator's." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListAddresses(); } );

  m_commandManager.registerCommand( QStringLiteral( "test_connection" ), c_scopeUser,
    QStringLiteral( "Tests the connection to host:port, as the \"+\" screen's Test connection does: answers the test's id at once; each step comes as connectionTestStep, the end as connectionTestFinished (connection_test_status reads it any time). One test at a time: connectionTestRunning." ),
    {
      { "host", "The address or host name to test, e.g. \"192.168.1.37\" or \"office-pc.example.com\".", true, ArgType::String },
      { .name = "port", .description = "The TCP listening port to test; the default listening port when absent.", .required = false, .type = ArgType::Int, .limits = c_port }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleTestConnection( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "connection_test_status" ), c_scopeRead,
    QStringLiteral( "Reports the running connection test, or the last one: its id, host, port, whether it runs, its cause and every step (step, verdict, code, details)." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleConnectionTestStatus(); } );

  m_commandManager.registerCommand( QStringLiteral( "list_links" ), c_scopeRead,
    QStringLiteral( "Lists a peer's live links, TCP or Bluetooth: id, class, local interface, both addresses, and which one is primary." ),
    { { "userId", "The peer, as currently listed.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleListLinks( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_leases" ), c_scopeRead,
    QStringLiteral( "Lists the lease's claims per uuid: source, address, interface or link, seconds left, the last counter; a contact nearby over Bluetooth with the id it was heard by and its signal; one heard over the Bluetooth mesh with its hops. Never a status." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListLeases(); } );

  m_commandManager.registerCommand( QStringLiteral( "network_stats" ), c_scopeRead,
    QStringLiteral( "Reports what the network has cost so far: bytes and frames per message type, connections, dials, handshakes, worst tick lateness." ),
    { { .name = "reset", .description = "Optional bool: zero every counter after this reply, starting a new measurement window.", .required = false, .type = ArgType::Bool, .scope = c_scopeAdmin } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleNetworkStats( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "mesh_stats" ), c_scopeRead,
    QStringLiteral( "Reports what the Bluetooth mesh has carried so far: frames, bytes and writes each way, frames refused, subscriptions confirmed, what the router did with the frames (delivered, relayed, dropped, stored, pushed), the links up by kind, the private texts sent, given up, delivered and received in the compact form, and the beeps sent, held back and received." ),
    { { .name = "reset", .description = "Optional bool: zero every counter after this reply, starting a new measurement window.", .required = false, .type = ArgType::Bool, .scope = c_scopeAdmin } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleMeshStats( request ); } );

  // Admin's: the file holds the logs and the settings, and lands where received files go -- outside BeeBEEP's own folders.
  m_commandManager.registerCommand( QStringLiteral( "make_support_file" ), c_scopeAdmin,
    QStringLiteral( "Writes the file a person attaches to ask for help -- the version, the system, the network's state and numbers, the peers seen, the settings without any secret, the logs of the last days -- where received files go, and returns its path. Nothing is sent." ),
    {},
    [ this ]( const QJsonObject&, QLocalSocket* ) { return handleMakeSupportFile(); } );

  m_commandManager.registerCommand( QStringLiteral( "set_parameter" ), c_scopeAdmin,
    QStringLiteral( "Sets one named runtime scaling parameter, live -- the same names --param= and beebeep.rc's [Scaling] section take; network_stats reports the values in force." ),
    {
      { "param", "The parameter name, e.g. \"gossipQuietMsecs\" or \"keepaliveProbeSilenceMsecs\" -- network_stats' own parameters object lists every one.", true, ArgType::String },
      { "value", "The new value, a whole number as a JSON number or as text.", true, ArgType::Any }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetParameter( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "close_link" ), c_scopeDebug,
    QStringLiteral( "Closes one link to a peer at once, without a Bye, as if its path had died -- for testing failover." ),
    {
      { "userId", "The peer, as currently listed.", true, ArgType::Int },
      { .name = "linkId", .description = "The link, as a decimal string returned by list_links.", .required = true, .type = ArgType::String, .limits = c_decimalText }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleCloseLink( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_peer_check" ), c_scopeDebug,
    QStringLiteral( "Sends one \"please check X\" hint at once, with none of its guards -- for testing how a receiver treats one. A Debug build's only: a released build refuses it." ),
    {
      { "toUserId", "The peer that receives the hint, as currently listed.", true, ArgType::Int },
      { "userId", "The suspect the hint names, as currently listed.", true, ArgType::Int },
      { .name = "groupUuid", .description = "The group the hint names, as a uuid string (create_group returns it).", .required = true, .type = ArgType::String, .limits = c_uuid }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendPeerCheck( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_unknown_type" ), c_scopeDebug,
    QStringLiteral( "Posts a peer an empty message of a type this build does not know, as a newer 6.x would -- for testing the unknown-type notice. A Debug build's only: a released build refuses it." ),
    {
      { "userId", "The peer that receives it, as currently listed.", true, ArgType::Int },
      { .name = "type", .description = "The raw type value, at least the number of types this build knows.", .required = true, .type = ArgType::Int, .limits = c_int32 }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendUnknownType( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "note_nearby" ), c_scopeDebug,
    QStringLiteral( "Notes one Bluetooth hearing of a user, as if their beacon id had been recognised: a Nearby claim for the lease's own time, renewed by each call -- for the screenshots and tests with no radio. A Debug build's only: a released build refuses it." ),
    { { "userId", "The user heard, as currently listed.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleNoteNearby( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "chat_draft" ), c_scopeDebug,
    QStringLiteral( "Types a draft into a chat's composer, as a person who has not sent it yet, and answers the draft the chat holds -- for the tests with no window. A Debug build's only: a released build refuses it." ),
    { { "chatId", "The chat: a user's id, a group's id, or the chat with everyone.", true, ArgType::Int },
      { "text", "The draft's text; empty clears it. Left out, the draft is only read.", false, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleChatDraft( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "note_newer_version" ), c_scopeDebug,
    QStringLiteral( "Notes a newer BeeBEEP as if the signed file had named it: the bar on top and Settings > About say it, newerVersionAvailable follows -- for the screenshots and tests with no server. A version not newer than this build's is dropped. A Debug build's only: a released build refuses it." ),
    { { "version", "The version, e.g. \"6.0.1\".", true, ArgType::String },
      { "page", "The download page, https on beebeep.net.", true, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleNoteNewerVersion( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "note_data_folder_not_private" ), c_scopeDebug,
    QStringLiteral( "Notes the data folder as one other users of the computer may read, as a start on FAT, exFAT or a network share finds it: the notice on top and dataFolderNotPrivate follow -- for the screenshots and tests with no such disk. A Debug build's only: a released build refuses it." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleNoteDataFolderNotPrivate(); } );

  m_commandManager.registerCommand( QStringLiteral( "note_master_without_keyring" ), c_scopeDebug,
    QStringLiteral( "Notes this run's master secret as kept in the settings file for want of a keyring, as a start on a computer with none finds it: the notice on top, Settings > Security's row and masterWithoutKeyring follow -- for the screenshots and tests on a computer with a keyring. A Debug build's only: a released build refuses it." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleNoteMasterWithoutKeyring(); } );

  m_commandManager.registerCommand( QStringLiteral( "check_updates_now" ), c_scopeDebug,
    QStringLiteral( "Reads the signed file of the newest BeeBEEP at once, the period's timer left as it is; nothing while the check is off (beebeep.rc, a phone). A Debug build's only: a released build refuses it and checks on its own time." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleCheckUpdatesNow(); } );

  m_commandManager.registerCommand( QStringLiteral( "note_bluetooth_link" ), c_scopeDebug,
    QStringLiteral( "Notes a Bluetooth link of a user that no radio opened, proving its pinned key: the user is online over Bluetooth, \"Online via Bluetooth\" with the avatar's badge -- for the screenshots with no radio. Nothing sent on it arrives anywhere. A Debug build's only: a released build refuses it." ),
    { { "userId", "The user linked, as currently listed.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleNoteBluetoothLink( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_mesh_text" ), c_scopeDebug,
    QStringLiteral( "Sends a private text as send_message does, and in the compact form over the Bluetooth mesh too, whatever link the contact has -- the two copies are one message to them. A Debug build's only: a released build refuses it." ),
    {
      { "userId", "The contact, as currently listed, with a pinned key.", true, ArgType::Int },
      { .name = "text", .description = "The text: at most 1362 bytes of UTF-8, what the mesh carries.", .required = true, .type = ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendMeshText( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_mesh_frame" ), c_scopeDebug,
    QStringLiteral( "Writes one mesh frame of the size asked (a hop byte of 0, so nobody relays it, then random bytes) on the mesh pair of a peer's Bluetooth link, cut to its MTU -- counted by mesh_stats on both sides. A Debug build's only: a released build refuses it." ),
    {
      { "userId", "The peer, as currently listed, with a Bluetooth link up.", true, ArgType::Int },
      { .name = "bytes", .description = "The whole frame's size.", .required = true, .type = ArgType::Int, .limits = c_meshFrameBytes }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendMeshFrame( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "force_mesh_order" ), c_scopeDebug,
    QStringLiteral( "Forces this device's place in the Bluetooth mesh's order, whatever its beacon id: below every neighbour it dials them and keeps its reads for the mesh, above every one it never does and hangs up its reads; auto, the beacon ids decide again. For a measurement that needs a given side to hold a pair's mesh link. A Debug build's only: a released build refuses it." ),
    { { .name = "order", .description = "below, above or auto.", .required = true, .type = ArgType::String, .enumValues = { "below", "above", "auto" } } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleForceMeshOrder( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_public_announcement" ), c_scopeDebug,
    QStringLiteral( "Sends a venue's announcement to whoever is near over the Bluetooth mesh, authorised by a Debug build's test announcer for 30 days, at meshPublicHopLimit -- for the tests: a released BeeBEEP sends none. A Debug build's only: a released build refuses it." ),
    {
      { .name = "name", .description = "The venue's name: at most 40 bytes of UTF-8.", .required = true, .type = ArgType::String },
      { .name = "text", .description = "The announcement: at most 269 bytes of UTF-8, not empty.", .required = true, .type = ArgType::String },
      { .name = "validSecs", .description = "How long it stands from its sending; 3600 when absent.", .required = false, .type = ArgType::Int, .limits = c_announcementValidSecs },
      { .name = "venueSeed", .description = "The venue key's 32-byte seed in hex; absent: this run's own venue, the same at every send.", .required = false, .type = ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendPublicAnnouncement( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "note_public_row" ), c_scopeDebug,
    QStringLiteral( "Notes a row of BEEP from the square with no radio: a stranger's BEEP, a call for help or a venue's announcement, made here and received as it would arrive -- the switches, the pace and the marks as for a real one. For the screenshots. A Debug build's only: a released build refuses it." ),
    {
      { .name = "kind", .description = "What arrives: person, sos or venue.", .required = true, .type = ArgType::String, .enumValues = { "person", "sos", "venue" } },
      { .name = "name", .description = "The name the packet carries.", .required = true, .type = ArgType::String },
      { .name = "text", .description = "The text.", .required = true, .type = ArgType::String },
      { .name = "keySeed", .description = "The writer key's 32-byte seed in hex, the same writer across rows; absent: a fresh key.", .required = false, .type = ArgType::String }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleNotePublicRow( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "send_sos" ), c_scopeDebug,
    QStringLiteral( "Sends a call for help to whoever is near over the Bluetooth mesh: a PublicUrgent beep under this device's session key, its contacts' slots in it, at meshSosHopLimit -- no row here, no copy on the LAN. A Debug build's only: a released build refuses it." ),
    { { .name = "text", .description = "The call: at most 200 bytes of UTF-8, not empty.", .required = true, .type = ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSendSos( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "crash_now" ), c_scopeDebug,
    QStringLiteral( "Ends this process, just after answering, by one of the real ways a process dies, to prove what the system records of it. A Debug build's only: a released build refuses it." ),
    { { .name = "kind", .description = "accessViolation, stackOverflow, failFast, abort or pureCall.", .required = true, .type = ArgType::String,
        .enumValues = DeliberateCrash::kindWords() } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleCrashNow( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "make_crash_file" ), c_scopeDebug,
    QStringLiteral( "Writes the file Send makes from one crash report -- the report and the logs of that run -- where received files go, and returns its path; never with a memory snapshot. A Debug build's only: a released build refuses it." ),
    { { "report", "The report's file name, as status' lastRunReport names it (crash-<date>-<time>.json).", true, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleMakeCrashFile( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "die_after_receive_checkpoint" ), c_scopeDebug,
    QStringLiteral( "Arms, once, a crash of this process right after the next receive checkpoint of one transfer is saved, that chunk left unacked. A Debug build's only: a released build refuses it." ),
    { { .name = "messageUuid", .description = "The receive transfer's own message id.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleDieAfterReceiveCheckpoint( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "confirm_key_change" ), c_scopeUser,
    QStringLiteral( "Confirms a user's new security key (keyChangeUnconfirmed in list_users): what was held for it -- messages, reactions, file requests, Mini App moves -- leaves now, and calls and screen shares with it may start again." ),
    { { "userId", "The user whose key changed, as currently listed.", true, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleConfirmKeyChange( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "block_user" ), c_scopeAdmin,
    QStringLiteral( "Blocks a contact by identity: persisted, and refuses that peer's connections (in or out) from now on, closing its current one immediately if it has one." ),
    {
      { "userId", "The contact to block, as currently listed.", true, ArgType::Int },
      { "emptyData", "Whether to delete what is kept of them too: the private chat's messages, the photo, the profile's details (default false). Deleted messages cannot be recovered.", false, ArgType::Bool },
      { "removeFromGroups", "Whether to take them out of every group you administer too (default false).", false, ArgType::Bool }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleBlockUser( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "unblock_user" ), c_scopeAdmin,
    QStringLiteral( "Reverses a previous block_user -- this peer may connect again from now on." ),
    { { .name = "userUuid", .description = "The peer's own persistent identity, as returned by list_blocked_users.", .required = true, .type = ArgType::String, .limits = c_uuid } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleUnblockUser( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "list_blocked_users" ), c_scopeRead,
    QStringLiteral( "Lists every currently blocked peer." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleListBlockedUsers(); } );

  m_commandManager.registerCommand( QStringLiteral( "stop_bluetooth_search" ), c_scopeUser,
    QStringLiteral( "Stops advertising/scanning for nearby Bluetooth peers. Already-established links are unaffected." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleStopBluetoothSearch(); } );

  m_commandManager.registerCommand( QStringLiteral( "search_network_users" ), c_scopeUser,
    QStringLiteral( "Sends a fresh presence announcement over the local LAN subnet broadcast, and by unicast to the addresses around ours -- watch userConnected events as peers are found." ),
    { { "distance", "How far the unicast run looks: 0 near (our own /24), 1 medium, 2 far. Defaults to the user's last choice.", false, ArgType::Int } },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSearchNetworkUsers( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "start_multicast_search" ), c_scopeUser,
    QStringLiteral( "Joins the well-known multicast group and sends one announcement -- watch userConnected events as peers are found." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleStartMulticastSearch(); } );

  m_commandManager.registerCommand( QStringLiteral( "stop_multicast_search" ), c_scopeUser,
    QStringLiteral( "Leaves the multicast group. Already-established links are unaffected." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleStopMulticastSearch(); } );

  m_commandManager.registerCommand( QStringLiteral( "search_users" ), c_scopeUser,
    QStringLiteral( "Starts one search by every way requested, each stopped when its own time is over -- watch userConnected events as peers are found, the status command's search field for how far it is, and the searchCompleted event at its end." ),
    {
      { "byNetwork", "Whether to fire one LAN subnet broadcast re-announcement. Defaults to true.", false, ArgType::Bool },
      { "byBluetooth", "Whether to start advertising/scanning; stopped after the bluetoothSearchMsecs parameter. Defaults to false.", false, ArgType::Bool },
      { "byMulticast", "Whether to join the multicast group and announce; stopped after 8 seconds. Defaults to false.", false, ArgType::Bool },
      { "distance", "How far the network search's unicast run looks: 0 near (our own /24), 1 medium, 2 far. Defaults to the user's last choice.", false, ArgType::Int }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSearchUsers( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "stop_search" ), c_scopeUser,
    QStringLiteral( "Stops the running search, whoever asked for it: no other address is asked, Bluetooth and multicast stop. Does nothing when none runs." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleStopSearch(); } );

  m_commandManager.registerCommand( QStringLiteral( "help" ), c_scopeRead, QStringLiteral( "Lists every command, or describes one named command." ),
    { { "command", "The command name to describe; omit to list every command.", false, ArgType::String } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleHelp( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "set" ), c_scopeRead, QStringLiteral( "Sets a runtime parameter: param=beepSound (value=beebeep|beebeep5|system; a sound of one's own: set_beep_file), param=textSize (value=Small|Default|Large|Larger|Largest; with a window only, as alwaysShowSearch, compactList and showDeviceNames), param=notifications|notificationsEnabled|notificationSound|flashWindow|showWindow|newMessagesBar|alwaysShowSearch|compactList|showDeviceNames|autoAcceptKeyChanges|dropGroupInvitationsFromNonContacts|acceptGroupInvitationsFromContacts|bonjour|useBluetooth|preferIPv6|hearPeopleNearbyOverBluetooth|showBusinessesAnnouncements|alwaysDeleteSecurely (value=on|off), param=shareProfileWith (value=everyone|contactsonly), param=shareStatusWith (value=contacts|nobody), param=autoAcceptMaxSizeMiB (value=0 for no limit, or a size in MiB), param=inactiveUserDays (value=0 for never, or a number of active days)." ),
    {
      { .name = "param", .description = "The parameter name; each one needs its own scope (valueScopes).", .required = true, .type = ArgType::String, .enumValues = { "notifications", "notificationsEnabled", "notificationSound", "beepSound", "flashWindow", "showWindow", "newMessagesBar", "textSize", "alwaysShowSearch", "compactList", "showDeviceNames", "shareProfileWith", "shareStatusWith", "dropGroupInvitationsFromNonContacts", "acceptGroupInvitationsFromContacts", "autoAcceptKeyChanges", "autoAcceptMaxSizeMiB", "inactiveUserDays", "bonjour", "useBluetooth", "preferIPv6", "hearPeopleNearbyOverBluetooth", "showBusinessesAnnouncements", "earlierBeepsOverBluetooth", "alwaysDeleteSecurely", "awayAfterMinutes" },
        .valueScopes = { { "notifications", c_scopeRead }, { "notificationsEnabled", c_scopeUser }, { "notificationSound", c_scopeUser }, { "beepSound", c_scopeUser }, { "flashWindow", c_scopeUser }, { "showWindow", c_scopeUser }, { "newMessagesBar", c_scopeUser }, { "textSize", c_scopeUser }, { "alwaysShowSearch", c_scopeUser }, { "compactList", c_scopeUser }, { "showDeviceNames", c_scopeUser }, { "shareProfileWith", c_scopeUser }, { "shareStatusWith", c_scopeUser }, { "dropGroupInvitationsFromNonContacts", c_scopeUser }, { "acceptGroupInvitationsFromContacts", c_scopeUser }, { "autoAcceptKeyChanges", c_scopeAdmin }, { "autoAcceptMaxSizeMiB", c_scopeAdmin }, { "inactiveUserDays", c_scopeUser }, { "bonjour", c_scopeUser }, { "useBluetooth", c_scopeUser }, { "preferIPv6", c_scopeUser }, { "hearPeopleNearbyOverBluetooth", c_scopeUser }, { "showBusinessesAnnouncements", c_scopeUser }, { "earlierBeepsOverBluetooth", c_scopeUser }, { "alwaysDeleteSecurely", c_scopeAdmin }, { "awayAfterMinutes", c_scopeUser } } },
      { .name = "value", .description = "\"on\"/\"off\", \"everyone\"/\"contactsonly\", \"contacts\"/\"nobody\" (case-insensitive), or a whole number of MiB -- as the param needs (valuesBy).", .required = true, .type = ArgType::Any,
        .valuesDependOn = "param",
        .valuesBy = { { "notifications", c_onOff }, { "notificationsEnabled", c_onOff }, { "notificationSound", c_onOff }, { "beepSound", c_beepSounds }, { "flashWindow", c_onOff }, { "showWindow", c_onOff }, { "newMessagesBar", c_onOff }, { "textSize", c_textSizes }, { "alwaysShowSearch", c_onOff }, { "compactList", c_onOff }, { "showDeviceNames", c_onOff }, { "shareProfileWith", c_everyoneOrContactsOnly }, { "shareStatusWith", c_contactsOrNobody },
                      { "dropGroupInvitationsFromNonContacts", c_onOff }, { "acceptGroupInvitationsFromContacts", c_onOff }, { "autoAcceptKeyChanges", c_onOff },
                      { "autoAcceptMaxSizeMiB", CommandValueShape{ .type = ArgType::Int, .minimum = 0, .maximum = Core::c_maxAutoAcceptMaxSizeMiB, .description = QStringLiteral( "MiB, 0 for no limit" ) } },
                      { "inactiveUserDays", CommandValueShape{ .type = ArgType::Int, .minimum = 0, .maximum = Core::c_maxInactiveUserDays, .description = QStringLiteral( "active days, 0 for never" ) } },
                      { "bonjour", c_onOff }, { "useBluetooth", c_onOff }, { "preferIPv6", c_onOff }, { "hearPeopleNearbyOverBluetooth", c_onOff }, { "showBusinessesAnnouncements", c_onOff }, { "earlierBeepsOverBluetooth", c_earlierBeeps }, { "alwaysDeleteSecurely", c_onOff },
                      { "awayAfterMinutes", CommandValueShape{ .type = ArgType::Int, .minimum = 0, .maximum = 30, .description = QStringLiteral( "minutes without input before Away, 0 never" ) } } } }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleSet( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "set_status" ), c_scopeUser, QStringLiteral( "Sets the local user's presence status: available, busy for some minutes, or away (what a computer's idle watcher says)." ),
    {
      { .name = "status", .description = "available (Busy ends and the computer is in use again), busy (needs minutes) or away (this computer is left alone; ended by available or by its idle watcher).", .required = true, .type = ArgType::String, .enumValues = { "available", "busy", "away" } },
      { .name = "minutes", .description = "For busy: how long, 1 to 1440; never \"until changed\".", .required = false, .type = ArgType::Int, .limits = CommandValueShape{ .minimum = 1, .maximum = 1440 } }
    },
    [ this ]( const QJsonObject& request, QLocalSocket* ) { return handleSetStatus( request ); } );

  m_commandManager.registerCommand( QStringLiteral( "subscribe" ), c_scopeRead, QStringLiteral( "Starts the event channel on this connection (already on by default): every event, or only the ones named." ),
    { { .name = "events", .description = "Only these events, by name (help lists them); omit for every event.", .required = false, .type = ArgType::Array, .limits = c_notEmpty } },
    [ this ]( const QJsonObject& request, QLocalSocket* socket ) { return handleSubscribe( request, socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "unsubscribe" ), c_scopeRead, QStringLiteral( "Stops the event channel on this connection." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* socket ) { return handleUnsubscribe( socket ); } );

  m_commandManager.registerCommand( QStringLiteral( "quit" ), c_scopeAdmin, QStringLiteral( "Shuts the whole BeeBEEP process down cleanly." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* ) { return handleQuit(); } );

  m_commandManager.registerCommand( QStringLiteral( "disconnect" ), c_scopeRead, QStringLiteral( "Closes only the calling connection; BeeBEEP keeps running." ),
    {}, [ this ]( const QJsonObject&, QLocalSocket* socket ) { return handleDisconnect( socket ); } );
}

QJsonObject ConsoleServer::handleStatus() const
{
  QJsonObject data;
  runOnCoreThread( [ this, &data ]()
  {
    const User& local = m_core.userManager().localUser();

    data["localUserId"] = static_cast<VNumberToJson>( local.id() );
    data["localUuid"] = local.privateUuid().toString( QUuid::WithoutBraces );
    data["displayName"] = local.profile().displayName();
    data["e2ePublicKey"] = m_core.e2eIdentity() ? QString::fromLatin1( m_core.e2eIdentity()->publicKey().toHex() ) : QString();
    data["signingPublicKey"] = m_core.signingIdentity() ? QString::fromLatin1( m_core.signingIdentity()->publicKey().toHex() ) : QString();
    data["onlineUserCount"] = m_core.userManager().countOnlineUsers();
    data["shareProfileWith"] = m_core.isProfileShareContactsOnly() ? QStringLiteral( "contactsonly" ) : QStringLiteral( "everyone" );
    data["shareStatusWith"] = m_core.isStatusSharedWithContacts() ? QStringLiteral( "contacts" ) : QStringLiteral( "nobody" );
    data["ownPresence"] = presenceWord( m_core.ownPresenceStatus() );
    const QDateTime busy_ends = m_core.ownBusyEndsAtUtc();
    data["ownBusyEndsAt"] = busy_ends.isValid() ? busy_ends.toMSecsSinceEpoch() : 0;
    data["awayAfterMinutes"] = m_core.awayAfterMinutes();
    data["relayMode"] = UserPreferences::relayModeToString( local.preferences().relayMode() );
    data["autoAcceptKeyChanges"] = m_core.autoAcceptsE2EKeyChanges();
    data["autoAcceptKeyChangesLocked"] = m_core.isAutoAcceptKeyChangesLocked();
    data["alwaysDeleteSecurely"] = m_core.deletesSecurely();
    data["alwaysDeleteSecurelyLocked"] = m_core.isSecureDeleteLocked();
    data["acceptsVoiceMessagesLocked"] = m_core.isVoiceMessagesLocked();
    data["beepSend"] = m_core.mayBeepSend();
    data["displayNameLocked"] = m_core.isDisplayNameLocked();
    data["dropGroupInvitationsFromNonContacts"] = m_core.dropsGroupInvitationsFromNonContacts();
    data["acceptGroupInvitationsFromContacts"] = m_core.acceptsGroupInvitationsFromContacts();
    data["inactiveUserDays"] = m_core.inactiveUserDays();
    data["notificationsEnabled"] = m_core.notificationsEnabled();
    data["notificationSound"] = m_core.notificationSoundEnabled();
    data["beepSound"] = m_core.beepSound();
    data["flashWindow"] = m_core.windowAlertEnabled();
    data["showWindow"] = m_core.windowShownOnMessage();
    data["newMessagesBar"] = m_core.newMessagesBarEnabled();
    QJsonArray muted_chat_ids;
    for( const VNumber chat_id : m_core.mutedChatIds() )
      muted_chat_ids.append( static_cast<VNumberToJson>( chat_id ) );
    data["mutedChatIds"] = muted_chat_ids;
    QJsonArray archived_chat_ids; // archived by hand; a hidden peer's chat is archived by rule, list_users' chatArchived
    for( const VNumber chat_id : m_core.archivedChatIds() )
      archived_chat_ids.append( static_cast<VNumberToJson>( chat_id ) );
    data["archivedChatIds"] = archived_chat_ids;
    data["autoAcceptMaxSizeMiB"] = m_core.autoAcceptMaxSizeMiB();
    data["listenPort"] = m_core.localListenPort();
    data["powerSaving"] = m_core.isPowerSaving();
    data["bonjour"] = m_core.useBonjour();
    data["useBluetooth"] = !m_core.isBluetoothTurnedOff();
    data["useBluetoothLocked"] = m_core.isBluetoothUseLocked();
    data["preferIPv6"] = m_core.preferIPv6();
    data["hearPeopleNearbyOverBluetooth"] = m_core.hearsPeopleNearbyOverBluetooth();
    data["hearPeopleNearbyOverBluetoothLocked"] = m_core.isHearPeopleNearbyLocked();
    data["showBusinessesAnnouncements"] = m_core.showsBusinessesAnnouncements();
    data["showBusinessesAnnouncementsLocked"] = m_core.isShowBusinessesLocked();
    data["earlierBeepsOverBluetooth"] = m_core.earlierBeepsOverBluetooth();
    data["earlierBeepsOverBluetoothLocked"] = m_core.isEarlierBeepsLocked();
    data["hearSosOverBluetooth"] = m_core.hearsSosOverBluetooth();
    data["databaseOpenFailure"] = DatabaseOpenFailureWords::failureWord( m_core.databaseOpenFailure() );
    data["identityUnavailable"] = m_core.isIdentityUnavailable();
    data["identityInUsePlace"] = m_core.identityInUsePlace();
    data["identityInUseIsCopy"] = m_core.isIdentityInUseCopy();
    data["dataFolderUnwritable"] = m_core.isDataFolderUnwritable();
    data["settingsFileUnwritable"] = m_core.isSettingsFileUnwritable();
    data["settingsFile"] = m_core.isSettingsFileUnwritable() ? m_core.settingsFileChecked() : QString();
    data["dataFolderNotPrivate"] = m_core.isDataFolderNotPrivate();
    data["masterWithoutKeyring"] = m_core.isMasterWithoutKeyring();
    data["otherPasswordHosts"] = QJsonArray::fromStringList( m_core.otherPasswordHosts() );
    data["localNetworkUnreachable"] = m_core.isLocalNetworkUnreachable();
    data["networkStartProblem"] = NetworkStartProblemWords::problemWord( m_core.networkStartProblem() );
    data["bluetoothSearchProblem"] = BluetoothSearchProblemWords::problemWord( m_core.bluetoothSearchProblem() );
    data["search"] = searchProgressToJson( m_core.searchProgress() );
    data["lowDiskSpace"] = m_core.isLowDiskSpace();
    data["cacheUnavailable"] = m_core.isCacheUnavailable();
    data["firewall"] = SmartFirewallJudge::verdictName( m_core.firewallWatcher().verdict() );
    data["firewallReason"] = SmartFirewallJudge::reasonName( m_core.firewallWatcher().reason() );
    data["firewallCertain"] = m_core.firewallWatcher().isCertain();
    data["firewallDisproved"] = m_core.firewallWatcher().isDisproved();
    data["lastRunReport"] = m_core.lastRunReportFile();
    data["lastRunKind"] = m_core.lastRunReportKind();
  } );
  // The window's own settings, absent without one. Read, not asked: the answer never waits on a busy window.
  if( mp_gui && mp_guiContext )
  {
    const QJsonObject view = mp_gui->viewSettings();
    for( auto it = view.constBegin(); it != view.constEnd(); ++it )
      data.insert( it.key(), it.value() );
  }
  return makeOk( data );
}

QJsonObject ConsoleServer::handleSetProfile( const QJsonObject& request )
{
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    UserProfile profile = m_core.userManager().localUser().profile();
    // **Refused, not ignored**: the rc's name stays whatever a caller sends; the same name passes, a script sending its whole profile works.
    if( request.contains( "displayName" ) && m_core.isDisplayNameLocked() && request.value( "displayName" ).toString() != profile.displayName() )
    {
      response = makeError( QStringLiteral( "displayName is set by the administrator's beebeep.rc" ), CommandReplyCode::DisplayNameLocked );
      return;
    }
    if( request.contains( "displayName" ) )
    {
      response = nameRefusal( request.value( "displayName" ).toString(), profile.displayName() );
      if( !response.isEmpty() )
        return;
      profile.setDisplayName( request.value( "displayName" ).toString() );
    }
    if( request.contains( "firstName" ) ) profile.setFirstName( request.value( "firstName" ).toString() );
    if( request.contains( "lastName" ) ) profile.setLastName( request.value( "lastName" ).toString() );
    if( request.contains( "birthDate" ) )
    {
      bool readable = false;
      const QDate birth_date = BirthDateRules::fromIsoText( request.value( "birthDate" ).toString(), &readable );
      const QString problem = readable ? birthDateProblemToString( BirthDateRules::birthDateProblem( birth_date, m_core.clockGuard().now().date() ) )
                                       : QStringLiteral( "birthDate must be a date as YYYY-MM-DD, or \"\" to clear it" );
      if( !problem.isEmpty() )
      {
        response = makeError( problem, CommandReplyCode::InvalidValue );
        return;
      }
      profile.setBirthDate( birth_date );
    }
    if( request.contains( "email" ) ) profile.setEmail( request.value( "email" ).toString() );
    if( request.contains( "phoneNumber" ) ) profile.setPhoneNumber( request.value( "phoneNumber" ).toString() );
    if( request.contains( "location" ) ) profile.setLocation( request.value( "location" ).toString() );
    if( request.contains( "info" ) ) profile.setInfo( request.value( "info" ).toString() );
    if( request.contains( "color" ) ) profile.setColor( request.value( "color" ).toString() );

    response = makeOk( QJsonObject{ { "changed", m_core.updateLocalProfile( profile ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetPreferences( const QJsonObject& request )
{
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    // **Refused, not ignored**: Core keeps a locked value whatever a caller sends; a script is told why.
    if( request.contains( "acceptsVoiceMessages" ) && m_core.isVoiceMessagesLocked() )
    {
      response = makeError( QStringLiteral( "acceptsVoiceMessages is set by the administrator's beebeep.rc" ), CommandReplyCode::VoiceMessagesLocked );
      return;
    }
    UserPreferences preferences = m_core.userManager().localUser().preferences();
    if( request.contains( "participatesInDefaultChat" ) ) preferences.setParticipatesInDefaultChat( request.value( "participatesInDefaultChat" ).toBool() );
    if( request.contains( "acceptsFileTransfers" ) ) preferences.setAcceptsFileTransfers( request.value( "acceptsFileTransfers" ).toBool() );
    if( request.contains( "acceptsVoiceMessages" ) ) preferences.setAcceptsVoiceMessages( request.value( "acceptsVoiceMessages" ).toBool() );
    if( request.contains( "relayMode" ) ) preferences.setRelayMode( UserPreferences::relayModeFromString( request.value( "relayMode" ).toString() ) ); // one of the enum's spellings, admitted by dispatch()

    response = makeOk( QJsonObject{ { "changed", m_core.updateLocalPreferences( preferences ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleGetCircles()
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    response = makeOk( QJsonObject{
      { "circles", QJsonArray::fromStringList( m_core.circleNames().texts() ) },
      { "circlesLocked", m_core.isCirclesLocked() } } );
  } );
  return response;
}

QString ConsoleServer::officeOfferWord( OfficeOffer::Offer offer )
{
  switch( offer )
  {
  case OfficeOffer::TurnOfficeOff: return QStringLiteral( "off" );
  case OfficeOffer::TurnOfficeOn: return QStringLiteral( "on" );
  case OfficeOffer::UseCirclesAgain: return QStringLiteral( "circles" );
  case OfficeOffer::None: case OfficeOffer::NumOffers: break;
  }
  return QString();
}

QJsonObject ConsoleServer::handleGetOffice()
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    response = makeOk( QJsonObject{ { "enabled", m_core.isOfficeEnabled() }, { "circlesPaused", m_core.areCirclesPaused() },
                                    { "circlesInUse", !m_core.circles().isEmpty() }, { "networkPasswordApplied", m_core.isNetworkPasswordApplied() },
                                    { "locked", m_core.isOfficeLocked() },
                                    { "otherPasswordHostCount", static_cast<int>( m_core.otherPasswordHosts().size() ) },
                                    { "ownPasswordHeard", !m_core.ownPasswordHosts().isEmpty() },
                                    { "outOfSightCount", m_core.peersOutOfSightCount() },
                                    { "offer", officeOfferWord( m_core.officeOffer() ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetOffice( const QJsonObject& request )
{
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    // **Never a way round the lock**, in a Debug build too.
    if( m_core.isOfficeLocked() )
    {
      response = makeError( QStringLiteral( "the administrator locks Office on" ), CommandReplyCode::OfficeLocked );
      return;
    }
    if( request.contains( "circlesPaused" ) && m_core.isCirclesLocked() )
    {
      response = makeError( CircleRefusal::Locked, QString() );
      return;
    }
    bool changed = false;
    if( request.contains( "enabled" ) )
      changed = m_core.setOfficeEnabled( request.value( "enabled" ).toBool() ) || changed;
    if( request.contains( "circlesPaused" ) )
      changed = m_core.setCirclesPaused( request.value( "circlesPaused" ).toBool() ) || changed;
    response = makeOk( QJsonObject{ { "changed", changed } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetCircles( const QJsonObject& request )
{
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    if( m_core.isCirclesLocked() )
    {
      response = makeError( CircleRefusal::Locked, QString() );
      return;
    }

    // Every name checked first: one refused leaves the list as it was.
    CircleList circles;
    for( const QJsonValue& value : request.value( "circles" ).toArray() )
    {
      const QString name = value.toString();
      const CircleRefusal refusal = circles.add( name );
      if( refusal != CircleRefusal::None )
      {
        response = makeError( refusal, name );
        return;
      }
    }

    // Past the most a person may join only a list already that long, never longer: a profile from before the bound keeps its circles.
    const CircleList circles_before = m_core.circleNames();
    if( circles.size() > CircleList::c_maxCount && circles.size() > circles_before.size() )
    {
      response = makeError( CircleRefusal::ListFull, QString() );
      return;
    }
    static_cast<void>( m_core.setCircles( circles ) ); // the lock was checked above
    response = makeOk( QJsonObject{ { "changed", !( m_core.circleNames() == circles_before ) } } );
  } );
  return response;
}

QByteArray ConsoleServer::avatarPngFromFile( const QString& file_path ) const
{
  if( m_avatarPreparer )
    return m_avatarPreparer( file_path );

  QFile file( file_path );
  if( !file.open( QIODevice::ReadOnly ) )
    return QByteArray();
  return file.read( PngImage::c_maxAvatarBytes + 1 ); // one byte over the cap is enough for Core to refuse it
}

QJsonObject ConsoleServer::handleSetAvatar( const QJsonObject& request )
{
  const QString file_path = request.value( "filePath" ).toString();
  const bool removes = request.value( "remove" ).toBool();
  if( removes == request.contains( "filePath" ) )
    return makeError( QStringLiteral( "set_avatar takes either filePath or remove: true" ) );

  QJsonObject response;
  runOnCoreThread( [ this, &file_path, removes, &response ]()
  {
    if( removes )
    {
      response = makeOk( QJsonObject{ { "changed", m_core.removeLocalAvatar() } } );
      return;
    }
    if( !m_core.updateLocalAvatar( avatarPngFromFile( file_path ) ) )
    {
      response = makeError( QStringLiteral( "avatar unchanged (file could not be loaded as an image, or is identical to the current avatar)" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "changed", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetBeepFile( const QJsonObject& request )
{
  const QString file_path = request.value( "filePath" ).toString();
  QJsonObject response;
  runOnCoreThread( [ this, &file_path, &response ]()
  {
    QString reason;
    response = m_core.setOwnBeepFile( file_path, &reason ) ? makeOk() : makeError( QStringLiteral( "not taken as the sound of a new message: %1" ).arg( reason ) );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetNetworkPassword( const QJsonObject& request )
{
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    const bool use_network_password = request.contains( "useNetworkPassword" )
      ? request.value( "useNetworkPassword" ).toBool() : m_core.useNetworkPassword();
    const QString password = request.contains( "password" )
      ? request.value( "password" ).toString() : QString::fromUtf8( m_core.networkPassword() );

    if( m_core.isNetworkPasswordBelowMinimum( use_network_password, password ) )
    {
      response = makeError( QStringLiteral( "the administrator asks for a stronger password on this network ([Network] MinimumPasswordProtection)" ) );
      return;
    }
    bool not_saved = false;
    const bool changed = m_core.updateNetworkPassword( use_network_password, password, &not_saved );
    if( not_saved )
    {
      response = makeError( QStringLiteral( "the secret store refused the network password -- nothing changed" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "changed", changed } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListUsers( const QJsonObject& request ) const
{
  const bool include_hidden = request.value( "includeHidden" ).toBool( false );
  QJsonArray users;
  runOnCoreThread( [ this, &users, include_hidden ]()
  {
    for( const User& user : m_core.userManager().remoteUsers() )
    {
      if( user.isHidden() && !include_hidden )
        continue; // as the user list: hidden for inactivity until they come back
      if( !m_core.isHiddenUntilJudged( user.id() ) ) // as the user list: no row before its circles are judged
        users.append( userToJson( user, m_core ) );
    }
  } );

  QJsonObject data;
  data["users"] = users;
  return makeOk( data );
}

QJsonObject ConsoleServer::handleGetUser( const QJsonObject& request ) const
{
  // "id" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    const User user = m_core.userManager().findUser( jsonToVNumber( request.value( "id" ) ) );
    response = user.isValid() ? makeOk( userToJson( user, m_core ) ) : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListGroups() const
{
  QJsonArray groups;
  runOnCoreThread( [ this, &groups ]()
  {
    const auto withMute = [ this ]( const Group& group )
    {
      QJsonObject group_json = groupToJson( group );
      group_json["muted"] = m_core.isChatMuted( group.id() );
      group_json["archived"] = m_core.isChatArchived( group.id() );
      group_json["unreadMentions"] = m_core.unreadMentionCounts().value( group.id() );
      return group_json;
    };
    groups.append( withMute( m_core.groupManager().defaultGroup() ) );
    for( const Group& group : m_core.groupManager().customGroups() )
      groups.append( withMute( group ) );
  } );

  QJsonObject data;
  data["groups"] = groups;
  return makeOk( data );
}

QJsonObject ConsoleServer::handleGetGroup( const QJsonObject& request ) const
{
  // "id" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  QJsonObject response;
  runOnCoreThread( [ this, &request, &response ]()
  {
    const Group group = m_core.groupManager().findGroup( jsonToVNumber( request.value( "id" ) ) );
    response = group.isValid() ? makeOk( groupToJson( group ) ) : makeError( GroupRefusal::GroupNotFound );
  } );
  return response;
}

QJsonObject ConsoleServer::handleGetChatHistory( const QJsonObject& request ) const
{
  // "chatId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const VNumber oldest_message_id = request.contains( "oldestMessageId" ) ? jsonToVNumber( request.value( "oldestMessageId" ) ) : ID_INVALID;
  const int limit = request.contains( "limit" ) ? request.value( "limit" ).toInt() : 50;

  // Only the (quick) request-minting half goes through runOnCoreThread() --
  // the actual database round trip is genuinely asynchronous and waited
  // for below, deliberately on this thread rather than Core's, see this
  // method's own doc comment.
  QUuid request_id;
  runOnCoreThread( [ this, chat_id, oldest_message_id, limit, &request_id ]()
  {
    request_id = m_core.requestChatHistory( chat_id, oldest_message_id, limit );
  } );

  if( request_id.isNull() )
    return makeError( QStringLiteral( "invalid chat id" ), CommandReplyCode::InvalidValue ); // e.g. chat_id == ID_LOCAL_USER -- see Core::requestChatHistory()'s own doc comment

  QEventLoop loop;
  QList<ChatMessage> messages;
  bool received = false;
  QMetaObject::Connection connection = connect( &m_core, &Core::chatHistoryLoaded, &loop,
    [ request_id, &messages, &received, &loop ]( const QUuid& reply_id, const QList<ChatMessage>& loaded )
  {
    if( reply_id != request_id )
      return; // some other in-flight request's reply -- not ours, keep waiting

    messages = loaded;
    received = true;
    loop.quit();
  } );

  QTimer::singleShot( c_databaseQueryTimeoutMs, &loop, &QEventLoop::quit );
  loop.exec();
  disconnect( connection );

  if( !received )
    return makeError( QStringLiteral( "timed out waiting for chat history" ) );

  QJsonArray array;
  runOnCoreThread( [ this, &messages, &array ]()
  {
    for( const ChatMessage& message : std::as_const( messages ) )
    {
      QJsonObject message_obj = chatMessageToJson( message );
      message_obj["recipients"] = chatMessageRecipientsToJson( message );
      array.append( message_obj );
    }
  } );

  QJsonObject data;
  data["messages"] = array;
  return makeOk( data );
}

QJsonObject ConsoleServer::waitForFileTransfers( const QUuid& message_id_filter ) const
{
  // Same request-minting/nested-QEventLoop-wait shape as handleGetChatHistory()
  // -- see that method's own doc comment -- shared here by both
  // handleListFileTransfers() and handleGetFileTransfer() since they
  // differ only in what message_id_filter they pass to
  // Core::requestFileTransfers().
  QUuid request_id;
  runOnCoreThread( [ this, message_id_filter, &request_id ]()
  {
    request_id = m_core.requestFileTransfers( message_id_filter );
  } );

  QEventLoop loop;
  QList<FileTransferRecord> records;
  bool received = false;
  QMetaObject::Connection connection = connect( &m_core, &Core::fileTransferListLoaded, &loop,
    [ request_id, &records, &received, &loop ]( const QUuid& reply_id, const QList<FileTransferRecord>& loaded )
  {
    if( reply_id != request_id )
      return; // some other in-flight request's reply -- not ours, keep waiting

    records = loaded;
    received = true;
    loop.quit();
  } );

  QTimer::singleShot( c_databaseQueryTimeoutMs, &loop, &QEventLoop::quit );
  loop.exec();
  disconnect( connection );

  if( !received )
    return makeError( QStringLiteral( "timed out waiting for file transfer list" ) );

  QJsonArray array;
  for( const FileTransferRecord& record : std::as_const( records ) )
    array.append( fileTransferRecordToJson( record ) );

  QJsonObject data;
  data["transfers"] = array;
  return makeOk( data );
}

QJsonObject ConsoleServer::handleListFileTransfers() const
{
  return waitForFileTransfers( QUuid() );
}

QJsonObject ConsoleServer::handleGetFileTransfer( const QJsonObject& request ) const
{
  // "messageUuid" admitted as a non-null uuid by ConsoleCommandManager::dispatch(): a malformed one never falls back to "list every active row".
  return waitForFileTransfers( QUuid( request.value( "messageUuid" ).toString() ) );
}

QJsonObject ConsoleServer::handleSendMessage( const QJsonObject& request )
{
  // "chatId"/"text" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const QString text = request.value( "text" ).toString(); // held to TextRules' length by its registration

  // Testing only -- see Core::sendChatMessage()'s own debug_timestamp_override
  // doc comment. QDateTime::fromString() silently yields an invalid
  // QDateTime for a missing/unparsable "timestamp", which sendChatMessage()
  // itself already treats as "use the real current time".
  const QDateTime debug_timestamp_override = QDateTime::fromString( request.value( "timestamp" ).toString(), Qt::ISODate );
  QList<VNumber> hint_ids;
  for( const QJsonValue& value : request.value( "mentionHints" ).toArray() )
    hint_ids.append( jsonToVNumber( value ) );
  const bool is_code = request.value( "kind" ).toString() == ChatTextFormat::kindName( ChatTextFormat::Kind::Code );
  const QString language = request.value( "language" ).toString();

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, &text, debug_timestamp_override, &hint_ids, is_code, &language, &response ]()
  {
    QList<QUuid> mention_hints;
    for( const VNumber hint_id : std::as_const( hint_ids ) )
      mention_hints.append( m_core.userManager().findUser( hint_id ).privateUuid() );
    const ChatMessage message = is_code ? m_core.sendCode( chat_id, text, language )
                                        : m_core.sendChatMessage( chat_id, text, QUuid(), ID_INVALID, QString(), ChatMessageAttachment(), debug_timestamp_override, mention_hints );
    if( !message.isValid() )
    {
      response = makeSendRefusal( m_core, QStringLiteral( "failed to send: invalid chat id or empty text" ) );
      return;
    }

    QJsonObject data;
    data["messageUuid"] = message.messageUuid().toString( QUuid::WithoutBraces );
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSendMessageToUsers( const QJsonObject& request )
{
  // "userIds"/"text" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  QList<VNumber> user_ids;
  for( const QJsonValue& value : request.value( "userIds" ).toArray() )
    user_ids.append( jsonToVNumber( value ) );
  const QString text = request.value( "text" ).toString(); // held to TextRules' length by its registration

  QJsonObject response;
  runOnCoreThread( [ this, &user_ids, &text, &response ]()
  {
    // One call: Core keeps every recipient's next id with one write.
    const QList<ChatMessage> messages = m_core.sendChatMessageToUsers( user_ids, text );
    QList<VNumber> kept;
    for( const VNumber user_id : std::as_const( user_ids ) )
    {
      if( !kept.contains( user_id ) )
        kept.append( user_id );
    }

    QJsonArray results;
    int sent = 0;
    for( qsizetype i = 0; i < kept.size() && i < messages.size(); ++i )
    {
      QJsonObject result;
      result["userId"] = static_cast<qint64>( kept.at( i ) );
      if( messages.at( i ).isValid() )
      {
        result["messageUuid"] = messages.at( i ).messageUuid().toString( QUuid::WithoutBraces );
        ++sent;
      }
      else
      {
        result["error"] = QStringLiteral( "failed to send: not a known person, or empty text" );
      }
      results.append( result );
    }

    QJsonObject data;
    data["results"] = results;
    data["sent"] = sent;
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSendFile( const QJsonObject& request )
{
  // "chatId"/"filePath" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const QString file_path = request.value( "filePath" ).toString();

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, &file_path, &response ]()
  {
    const QUuid message_id = m_core.sendFile( chat_id, file_path );
    if( message_id.isNull() )
    {
      response = makeError( QStringLiteral( "failed to offer file: invalid chat id (never ID_DEFAULT_CHAT), or file does not exist/is not readable" ) );
      return;
    }

    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleForwardAttachment( const QJsonObject& request )
{
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const QUuid source_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  const QString sender_name = request.value( "senderName" ).toString();
  const bool is_voice = request.value( "voice" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, source_uuid, sender_name, is_voice, &response ]()
  {
    if( is_voice )
    {
      const QUuid message_id = m_core.forwardVaultAttachment( chat_id, source_uuid, ID_LOCAL_USER, sender_name, true );
      response = message_id.isNull() ? makeError( QStringLiteral( "failed to forward: the chat takes no voice message" ) )
                                     : makeOk( QJsonObject{ { "messageUuid", message_id.toString( QUuid::WithoutBraces ) } } );
      return;
    }
    auto connection = std::make_shared<QMetaObject::Connection>();
    *connection = connect( &m_core, &Core::attachmentForwardSourceAnswered, this, [ this, connection, chat_id, source_uuid, sender_name ]( VNumber answered_chat, const AttachmentForwardSource& source )
    {
      if( answered_chat != chat_id || source.sourceMessageUuid != source_uuid )
        return;
      disconnect( *connection );
      if( source.outcome != AttachmentForwardSource::Outcome::Found )
        return; // Core has said why, as a fileTransferWarning event
      ForwardedAttachmentOrigin origin;
      origin.senderId = ID_LOCAL_USER;
      origin.senderName = sender_name;
      origin.fileName = source.fileName;
      origin.mimeType = source.mimeType;
      origin.expectedContentHash = source.contentHash;
      (void)m_core.sendFile( chat_id, source.path, false, origin );
    } );
    m_core.findAttachmentForwardSource( chat_id, source_uuid );
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleListPresetMessages() const
{
  QJsonArray presets;
  runOnCoreThread( [ this, &presets ]() { presets = presetMessagesToJson( m_core.presetMessages() ); } );
  return makeOk( QJsonObject{ { "presetMessages", presets } } );
}

QJsonObject ConsoleServer::handleAddPresetMessage( const QJsonObject& request )
{
  const QString name = request.value( "name" ).toString();
  const QString text = request.value( "text" ).toString();
  QJsonObject response;
  runOnCoreThread( [ this, &name, &text, &response ]()
  {
    VNumber new_id = ID_INVALID;
    const PresetMessageRefusal refusal = m_core.presetMessages().add( name, text, &new_id );
    response = refusal == PresetMessageRefusal::None ? makeOk( QJsonObject{ { "id", static_cast<VNumberToJson>( new_id ) } } ) : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleUpdatePresetMessage( const QJsonObject& request )
{
  const VNumber id = jsonToVNumber( request.value( "id" ) );
  QJsonObject response;
  runOnCoreThread( [ this, id, &request, &response ]()
  {
    // An omitted field keeps its value: read the preset first, on the core thread.
    const PresetMessage current = m_core.presetMessages().find( id );
    if( current.id == ID_INVALID )
    {
      response = makeError( PresetMessageRefusal::UnknownId );
      return;
    }
    const QString name = request.contains( "name" ) ? request.value( "name" ).toString() : current.name;
    const QString text = request.contains( "text" ) ? request.value( "text" ).toString() : current.text;
    const PresetMessageRefusal refusal = m_core.presetMessages().update( id, name, text );
    response = refusal == PresetMessageRefusal::None ? makeOk() : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleRemovePresetMessage( const QJsonObject& request )
{
  const VNumber id = jsonToVNumber( request.value( "id" ) );
  QJsonObject response;
  runOnCoreThread( [ this, id, &response ]()
  {
    const PresetMessageRefusal refusal = m_core.presetMessages().remove( id );
    response = refusal == PresetMessageRefusal::None ? makeOk() : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleMovePresetMessage( const QJsonObject& request )
{
  const VNumber id = jsonToVNumber( request.value( "id" ) );
  const int position = request.value( "position" ).toInt();
  QJsonObject response;
  runOnCoreThread( [ this, id, position, &response ]()
  {
    const PresetMessageRefusal refusal = m_core.presetMessages().move( id, position );
    response = refusal == PresetMessageRefusal::None ? makeOk() : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSortPresetMessages()
{
  bool changed = false;
  runOnCoreThread( [ this, &changed ]() { changed = m_core.presetMessages().sortByName(); } );
  return makeOk( QJsonObject{ { "changed", changed } } );
}

QJsonObject ConsoleServer::handleSendPresetMessage( const QJsonObject& request )
{
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const VNumber id = jsonToVNumber( request.value( "id" ) );
  QJsonObject response;
  runOnCoreThread( [ this, chat_id, id, &response ]()
  {
    if( m_core.presetMessages().indexOf( id ) < 0 )
    {
      response = makeError( PresetMessageRefusal::UnknownId );
      return;
    }
    const ChatMessage message = m_core.sendPresetMessage( chat_id, id );
    if( !message.isValid() )
    {
      response = makeSendRefusal( m_core, QStringLiteral( "failed to send: invalid chat id" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "messageUuid", message.messageUuid().toString( QUuid::WithoutBraces ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSendVoiceMessage( const QJsonObject& request )
{
  // "chatId"/"filePath"/"durationMs" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const QString file_path = request.value( "filePath" ).toString();
  const qint64 duration_ms = request.value( "durationMs" ).toInteger();

  // Out-of-range bars are clamped rather than rejected -- a waveform is
  // purely cosmetic; Core itself truncates anything past the bar cap.
  QByteArray waveform;
  const QJsonArray waveform_array = request.value( "waveform" ).toArray();
  for( const QJsonValue& bar : waveform_array )
    waveform.append( static_cast<char>( static_cast<quint8>( std::clamp( bar.toInt(), 0, 255 ) ) ) );

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, &file_path, duration_ms, &waveform, &response ]()
  {
    const QUuid message_id = m_core.sendVoiceMessage( chat_id, file_path, duration_ms, waveform );
    if( message_id.isNull() )
    {
      response = makeError( QStringLiteral( "failed to offer voice message: invalid chat id (never ID_DEFAULT_CHAT), no recipient accepts voice messages, or file does not exist/is not readable" ) );
      return;
    }

    QJsonObject data;
    data["messageUuid"] = message_id.toString( QUuid::WithoutBraces );
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleAcceptFileTransfer( const QJsonObject& request )
{
  // "messageUuid" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_id = QUuid( request.value( "messageUuid" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, message_id, &response ]()
  {
    // A file that cannot be saved refuses too, and says so by changing the
    // offer's record before the call returns: an offer it knows nothing of
    // changes none.
    FileTransferState refused_state = FileTransferState::None;
    const QMetaObject::Connection refusal = connect( &m_core, &Core::fileTransferRecordChanged, this, [ message_id, &refused_state ]( const FileTransferRecord& record )
    {
      if( record.messageId == message_id && record.direction == FileTransferRecord::Direction::Receive )
        refused_state = record.state;
    }, Qt::DirectConnection );
    const bool accepted = m_core.acceptFileTransfer( message_id );
    disconnect( refusal );
    if( !accepted )
    {
      response = makeError( refused_state == FileTransferState::Failed     ? QStringLiteral( "the file cannot be saved: its folder cannot be written, or has no room left" )
                            : refused_state == FileTransferState::Rejected ? QStringLiteral( "not enough free disk space to receive the file" )
                                                                           : QStringLiteral( "no such pending file offer" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "accepted", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleRejectFileTransfer( const QJsonObject& request )
{
  // "messageUuid" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_id = QUuid( request.value( "messageUuid" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, message_id, &response ]()
  {
    if( !m_core.rejectFileTransfer( message_id ) )
    {
      response = makeError( QStringLiteral( "no such pending file offer" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "rejected", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handlePauseFileTransfer( const QJsonObject& request )
{
  // "messageUuid" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_id = QUuid( request.value( "messageUuid" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, message_id, &response ]()
  {
    if( !m_core.pauseFileTransfer( message_id ) )
    {
      response = makeError( QStringLiteral( "no such active file transfer" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "paused", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleResumeFileTransfer( const QJsonObject& request )
{
  // "messageUuid" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_id = QUuid( request.value( "messageUuid" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, message_id, &response ]()
  {
    if( !m_core.resumeFileTransfer( message_id ) )
    {
      response = makeError( QStringLiteral( "no such paused file transfer" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "resumed", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleRetryFileTransfer( const QJsonObject& request )
{
  // "messageUuid" admitted as a non-null uuid by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_id = QUuid( request.value( "messageUuid" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, message_id, &response ]()
  {
    if( !m_core.retryFileTransfer( message_id ) )
    {
      response = makeError( QStringLiteral( "the file transfer is running" ) );
      return;
    }
    // Accepted, not yet done: a row that may not be retried (not Failed, or no longer available) is only logged.
    response = makeOk( QJsonObject{ { "asked", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleCancelFileTransfer( const QJsonObject& request )
{
  // "messageUuid" admitted as a non-null uuid by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_id = QUuid( request.value( "messageUuid" ).toString() );

  // Core cancels an offer of ours from the database without knowing
  // beforehand whether one exists: the reply's error for "nothing to
  // cancel" is decided here, from the same rows get_file_transfer reads.
  const QJsonObject rows = waitForFileTransfers( message_id );
  if( !rows.value( "ok" ).toBool() )
    return rows;
  const QJsonArray transfers = rows.value( "data" ).toObject().value( "transfers" ).toArray();
  const bool cancelable = std::ranges::any_of( transfers, []( const QJsonValue& transfer )
  {
    const QString state = transfer.toObject().value( "state" ).toString();
    return state != QStringLiteral( "Completed" ) && state != QStringLiteral( "Rejected" ) && state != QStringLiteral( "Canceled" ) && state != QStringLiteral( "Failed" );
  } );
  if( !cancelable )
    return makeError( QStringLiteral( "no such tracked file transfer" ) );

  QJsonObject response;
  runOnCoreThread( [ this, message_id, &response ]()
  {
    if( !m_core.cancelFileTransfer( message_id ) )
    {
      response = makeError( QStringLiteral( "no such tracked file transfer" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "canceled", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleCreateGroup( const QJsonObject& request )
{
  // "name" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs -- emptiness (after trimming) is a semantic check, still done here.
  const QString name = request.value( "name" ).toString().trimmed();
  const QJsonObject name_refusal = nameRefusal( name, QString() );
  if( !name_refusal.isEmpty() )
    return name_refusal;

  // Optional -- an empty string here means "auto-assign", same default Core::createCustomGroup()/GroupManager::createCustomGroup() already fall back to.
  const QString color = request.value( "color" ).toString();

  QList<VNumber> invitee_ids;
  for( const QJsonValue& value : request.value( "inviteUserIds" ).toArray() )
    invitee_ids.append( jsonToVNumber( value ) );
  const QString text = request.value( "text" ).toString();

  QJsonObject response;
  runOnCoreThread( [ this, &name, &color, &invitee_ids, &text, &request, &response ]()
  {
    Group group = invitee_ids.isEmpty() ? m_core.createCustomGroup( name, color ) : m_core.createCustomGroup( name, color, invitee_ids, text );
    if( group.isValid() && ( request.contains( "addMode" ) || request.contains( "removeAfterDays" ) ) )
    {
      GroupRules rules = group.rules();
      if( request.contains( "addMode" ) )
        rules.addMode = GroupRules::addModeFromName( request.value( "addMode" ).toString() );
      if( request.contains( "removeAfterDays" ) )
        rules.removeAfterDays = static_cast<int>( request.value( "removeAfterDays" ).toInteger() );
      m_core.setGroupRules( group.id(), rules );
      group = m_core.groupManager().findGroup( group.id() );
    }

    QJsonObject data;
    data["id"] = static_cast<VNumberToJson>( group.id() );
    data["uuid"] = group.privateUuid().toString( QUuid::WithoutBraces );
    if( !invitee_ids.isEmpty() )
    {
      // Who was invited (or, a 5.x peer, added) and who was refused -- not
      // a Contact, unknown, or the text too long: never silently dropped.
      QJsonArray invited;
      QJsonArray refused;
      for( VNumber invitee_id : invitee_ids )
      {
        const QUuid invitee_uuid = m_core.userManager().findUser( invitee_id ).privateUuid();
        const bool is_invited = !invitee_uuid.isNull()
          && ( group.hasUser( invitee_id )
               || std::ranges::any_of( group.pendingInvitations(), [ &invitee_uuid ]( const GroupInvitationRecord& record ) { return record.isPending() && record.inviteeUuid == invitee_uuid; } ) );
        ( is_invited ? invited : refused ).append( static_cast<VNumberToJson>( invitee_id ) );
      }
      data["invited"] = invited;
      data["refused"] = refused;
    }
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleInviteToGroup( const QJsonObject& request )
{
  // "groupId"/"userId" presence already validated by ConsoleCommandManager::dispatch().
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const QString text = request.value( "text" ).toString();

  QJsonObject response;
  runOnCoreThread( [ this, group_id, user_id, &text, &response ]()
  {
    GroupRefusal refusal = GroupRefusal::None;
    const ChatMessage message = m_core.inviteToGroup( group_id, user_id, text, &refusal );
    if( !message.isInvitation() )
    {
      response = makeError( refusal );
      return;
    }
    QJsonObject data;
    data["messageUuid"] = message.messageUuid().toString( QUuid::WithoutBraces );
    data["invitationId"] = message.invitation().invitationId.toString( QUuid::WithoutBraces );
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListGroupInvitations( const QJsonObject& request )
{
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &response ]()
  {
    const Group group = m_core.groupManager().findGroup( group_id );
    if( !group.isValid() )
    {
      response = makeError( GroupRefusal::GroupNotFound );
      return;
    }
    QJsonArray invitations;
    for( const GroupInvitationRecord& record : group.pendingInvitations() )
    {
      const User invitee = m_core.userManager().findUserByUuid( record.inviteeUuid );
      invitations.append( QJsonObject{ { "invitationId", record.invitationId.toString( QUuid::WithoutBraces ) },
                                       { "inviteeUuid", record.inviteeUuid.toString( QUuid::WithoutBraces ) },
                                       { "inviteeId", static_cast<VNumberToJson>( invitee.isValid() ? invitee.id() : ID_INVALID ) },
                                       { "sentAt", record.sentAt.isValid() ? record.sentAt.toMSecsSinceEpoch() : qint64( 0 ) },
                                       { "expiresAt", record.expiresAt.isValid() ? record.expiresAt.toMSecsSinceEpoch() : qint64( 0 ) },
                                       { "state", GroupInvitationRecord::stateName( record.state ) } } );
    }
    response = makeOk( QJsonObject{ { "invitations", invitations } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleWithdrawGroupInvitation( const QJsonObject& request )
{
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );
  const QUuid invitation_id = QUuid::fromString( request.value( "invitationId" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &invitation_id, &response ]()
  {
    response = m_core.withdrawGroupInvitation( group_id, invitation_id ) ? makeOk() : makeError( QStringLiteral( "no such pending invitation" ) );
  } );
  return response;
}

QJsonObject ConsoleServer::handleAnswerGroupInvitation( const QJsonObject& request )
{
  const VNumber inviter_id = jsonToVNumber( request.value( "inviterId" ) );
  GroupInvitation invitation;
  invitation.groupUuid = QUuid::fromString( request.value( "groupUuid" ).toString() );
  invitation.invitationId = QUuid::fromString( request.value( "invitationId" ).toString() );
  const qint64 expires_msecs = request.value( "expiresAt" ).toVariant().toLongLong();
  if( expires_msecs != 0 )
    invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( expires_msecs );
  const bool accept = request.value( "accept" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, inviter_id, &invitation, accept, &response ]()
  {
    if( !m_core.userManager().findUser( inviter_id ).isValid() )
    {
      response = makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    const ChatMessage message = m_core.answerGroupInvitation( inviter_id, invitation, accept );
    if( !message.isInvitationAnswer() )
    {
      response = makeError( QStringLiteral( "not answered (expired, already a member, or no signing identity to accept with)" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "messageUuid", message.messageUuid().toString( QUuid::WithoutBraces ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListGroupAcceptances( const QJsonObject& /*request*/ )
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    QJsonArray acceptances;
    for( const GroupAcceptance& acceptance : m_core.groupAcceptances() )
    {
      acceptances.append( QJsonObject{ { "groupUuid", acceptance.groupUuid.toString( QUuid::WithoutBraces ) },
                                       { "invitationId", acceptance.invitationId.toString( QUuid::WithoutBraces ) },
                                       { "inviterUuid", acceptance.inviterUuid.toString( QUuid::WithoutBraces ) },
                                       { "answeredAt", acceptance.answeredAt.isValid() ? acceptance.answeredAt.toMSecsSinceEpoch() : qint64( 0 ) },
                                       { "expiresAt", acceptance.expiresAt.isValid() ? acceptance.expiresAt.toMSecsSinceEpoch() : qint64( 0 ) } } );
    }
    response = makeOk( QJsonObject{ { "acceptances", acceptances } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListPlugins()
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    QJsonArray plugins;
    for( const PluginInterface* plugin : m_core.pluginHost().plugins() )
    {
      const PluginManifest manifest = plugin->manifest();
      QJsonArray modes;
      for( const PluginMode& mode : manifest.modes )
      {
        modes.append( QJsonObject{ { "id", mode.id }, { "name", mode.name }, { "pace", static_cast<int>( mode.pace ) },
                                   { "minPlayers", mode.minPlayers }, { "maxPlayers", mode.maxPlayers },
                                   { "requiredPath", static_cast<int>( mode.requiredPath ) }, { "persistent", mode.persistent }, { "resumable", mode.resumable },
                                   { "needsLiveChannel", mode.needsLiveChannel }, { "rings", mode.rings }, { "headerAction", mode.headerAction }, { "inChatMenu", mode.inChatMenu },
                                   { "iconName", mode.iconName }, { "needsMicrophone", mode.needsMicrophone }, { "offeredHere", mode.offeredHere }, { "relayAllowed", mode.relayAllowed }, { "capturesScreen", mode.capturesScreen },
                                   { "sessionOptions", sessionOptionsToJson( mode.sessionOptions ) },
                                   { "allowed", m_core.pluginHost().policy().allowsMode( mode ) } } );
      }
      plugins.append( QJsonObject{ { "id", manifest.id }, { "version", static_cast<qint64>( manifest.version ) }, { "name", manifest.name },
                                   { "category", PluginManifestFile::categoryName( manifest.category ) }, { "storeUrl", manifest.storeUrl }, { "modes", modes },
                                   { "external", dynamic_cast<const ExternalPlugin*>( plugin ) != nullptr },
#if defined( BEEBEEP_USE_MINI_APPS )
                                   { "bundle", dynamic_cast<const MiniAppPlugin*>( plugin ) != nullptr },
                                   { "uninstallable", mp_bundleInstaller != nullptr && mp_bundleInstaller->canUninstall( manifest.id ) },
#endif
                                   { "origin", m_core.pluginHost().pluginOrigin( manifest.id ) } } );
    }
    const PluginPolicy& policy = m_core.pluginHost().policy();
    QJsonArray disabled_categories;
    for( quint8 value = 0; value < static_cast<quint8>( PluginManifest::Category::NumCategories ); ++value )
    {
      const auto category = static_cast<PluginManifest::Category>( value );
      if( policy.disabledCategories.contains( category ) )
        disabled_categories.append( PluginManifestFile::categoryName( category ) );
    }
    QJsonArray load_notices;
    for( const PluginLoadNotice& notice : m_core.pluginHost().loadNotices() )
    {
      QJsonObject entry{ { "path", notice.path }, { "reason", static_cast<int>( notice.reason ) }, { "text", notice.text.english() } };
#if defined( BEEBEEP_USE_MINI_APPS )
      entry.insert( "uninstallable", mp_bundleInstaller != nullptr && mp_bundleInstaller->canUninstallFolder( notice.path ) );
#endif
      load_notices.append( entry );
    }
    QJsonArray skipped;
    for( const PluginLoadNotice& entry : m_core.pluginHost().skippedPlugins() )
      skipped.append( QJsonObject{ { "path", entry.path }, { "reason", static_cast<int>( entry.reason ) }, { "text", entry.text.english() } } );
    response = makeOk( QJsonObject{ { "plugins", plugins },
                                    { "policy", QJsonObject{ { "enabled", policy.enabled }, { "disabledCategories", disabled_categories }, { "allowUnsigned", policy.allowUnsigned },
                                                             { "allowExternal", policy.allowExternal }, { "dataFolderFirst", policy.dataFolderFirst },
                                                             { "allowScreenCapture", policy.allowScreenCapture } } },
                                    { "loadNotices", load_notices },
                                    { "skipped", skipped } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleInviteToPluginSession( const QJsonObject& request )
{
  const QString plugin_id = request.value( "pluginId" ).toString();
  const QString mode_id = request.value( "modeId" ).toString();
  const QJsonArray user_ids = request.value( "userIds" ).toArray();

  QJsonObject response;
  runOnCoreThread( [ this, &plugin_id, &mode_id, &user_ids, &response ]()
  {
    QList<QUuid> invitees;
    for( const QJsonValue& value : user_ids )
    {
      const User user = m_core.userManager().findUser( jsonToVNumber( value ) );
      if( !user.isValid() )
      {
        response = makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
        return;
      }
      invitees.append( user.privateUuid() );
    }
    const PluginInviteOutcome outcome = m_core.pluginHost().startInviting( plugin_id, mode_id, invitees );
    QJsonArray invited;
    for( const QUuid& user_uuid : outcome.invited )
      invited.append( static_cast<VNumberToJson>( m_core.userManager().findUserByUuid( user_uuid ).id() ) );
    QJsonArray refused;
    for( const PluginInviteCandidate& candidate : outcome.refused )
      refused.append( QJsonObject{ { "userId", static_cast<VNumberToJson>( m_core.userManager().findUserByUuid( candidate.userId ).id() ) }, { "reason", SmartPluginInvitePolicy::verdictName( candidate.verdict ) } } );
    if( !outcome.isValid() )
    {
      QJsonObject error = makeError( QStringLiteral( "nobody invited (unknown plugin or mode, a count outside the mode's minPlayers to maxPlayers, a live session active here, or every user refused by the policy)" ) );
      error["refused"] = refused;
      response = error;
      return;
    }
    QJsonArray sent_as_missed;
    for( const QUuid& user_uuid : outcome.sentAsMissed )
      sent_as_missed.append( static_cast<VNumberToJson>( m_core.userManager().findUserByUuid( user_uuid ).id() ) );
    response = makeOk( QJsonObject{ { "sessionId", outcome.sessionId.toString( QUuid::WithoutBraces ) }, { "invited", invited },
                                    { "sentAsMissed", sent_as_missed }, { "refused", refused } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleAnswerPluginInvite( const QJsonObject& request )
{
  const VNumber inviter_id = jsonToVNumber( request.value( "inviterId" ) );
  PluginInvitation invitation;
  invitation.sessionId = QUuid::fromString( request.value( "sessionId" ).toString() );
  invitation.pluginId = request.value( "pluginId" ).toString();
  invitation.modeId = request.value( "modeId" ).toString();
  const qint64 expires_msecs = request.value( "expiresAt" ).toVariant().toLongLong();
  if( expires_msecs != 0 )
    invitation.expiresAt = QDateTime::fromMSecsSinceEpoch( expires_msecs );
  const bool accept = request.value( "accept" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, inviter_id, &invitation, accept, &response ]()
  {
    const User inviter = m_core.userManager().findUser( inviter_id );
    if( !inviter.isValid() )
    {
      response = makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    if( !invitation.isValid() ) // sessionId is admitted as a uuid by dispatch(): an empty pluginId is what is left
    {
      response = makeError( QStringLiteral( "pluginId must not be empty" ), CommandReplyCode::InvalidValue );
      return;
    }
    if( !m_core.pluginHost().answerInvitation( inviter.privateUuid(), invitation, accept ) )
    {
      response = makeError( QStringLiteral( "not answered (expired, not pending here, the plugin or mode missing, or a live session active here)" ) );
      return;
    }
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleReplacePluginParticipant( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const VNumber new_user_id = jsonToVNumber( request.value( "newUserId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, &session_id, user_id, new_user_id, &response ]()
  {
    const User old_user = m_core.userManager().findUser( user_id );
    const User new_user = m_core.userManager().findUser( new_user_id );
    if( !old_user.isValid() || !new_user.isValid() )
    {
      response = makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    const PluginInviteOutcome outcome = m_core.pluginHost().replaceParticipant( session_id, old_user.privateUuid(), new_user.privateUuid() );
    if( !outcome.isValid() )
    {
      const QString reason = outcome.refused.isEmpty() ? QStringLiteral( "the seat is not free, or the session is not being put together here" ) : SmartPluginInvitePolicy::verdictName( outcome.refused.first().verdict );
      response = makeError( QStringLiteral( "not replaced: " ) + reason );
      return;
    }
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleSendPluginData( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  const QByteArray bytes = request.contains( "bytesBase64" ) ? QByteArray::fromBase64( request.value( "bytesBase64" ).toString().toLatin1() ) : request.value( "text" ).toString().toUtf8();
  const QString class_name = request.value( "deliveryClass" ).toString( QStringLiteral( "durable" ) );
  const quint32 deadline_msecs = static_cast<quint32>( request.value( "deadlineMsecs" ).toInteger() ); // admitted from 0 to quint32's maximum
  const VNumber to_user_id = request.contains( "toUserId" ) ? jsonToVNumber( request.value( "toUserId" ) ) : ID_INVALID;

  DeliveryClass delivery_class = DeliveryClass::Durable;
  // One table of the words, the bridge's, which the registration's enum is built from: dispatch() admitted one of them.
  [[maybe_unused]] const bool known_class = PluginBridgeWords::deliveryClassFromWord( class_name, &delivery_class );
  SendPriority priority = SendPriority::Chat;
  [[maybe_unused]] const bool known_priority = PluginBridgeWords::priorityFromWord( request.value( "priority" ).toString( QStringLiteral( "chat" ) ), &priority );

  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &bytes, delivery_class, deadline_msecs, to_user_id, priority, &response ]()
  {
    QUuid recipient;
    if( to_user_id != ID_INVALID )
    {
      const User user = m_core.userManager().findUser( to_user_id );
      if( !user.isValid() )
      {
        response = makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
        return;
      }
      recipient = user.privateUuid();
    }
    const quint32 sequence = m_core.pluginHost().sendFromSession( session_id, recipient, bytes, delivery_class, deadline_msecs, priority );
    if( sequence == 0 )
    {
      response = makeError( QStringLiteral( "not sent (no active session with that uuid here, or the recipient is not a participant)" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "sequence", static_cast<qint64>( sequence ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListPluginSessions()
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    QJsonArray sessions;
    for( const PluginSession& session : m_core.pluginHost().sessions() )
    {
      QJsonObject entry = pluginSessionToJson( session );
      entry.insert( "capturingScreen", m_core.pluginHost().isCapturingScreen( session.sessionId ) ); // this side shares its screen in it now
      QJsonArray options; // only while it runs here: the switches and how they stand
      for( const PluginSessionOption& option : m_core.pluginHost().sessionOptions( session.sessionId ) )
        options.append( QJsonObject{ { "id", option.id }, { "on", m_core.pluginHost().isSessionOptionOn( session.sessionId, option.id ) } } );
      entry.insert( "options", options );
      QJsonArray data_waiting_from; // the state behind pluginDataWaiting, for a client that was not listening when it went out
      for( const QUuid& sender : m_core.pluginHost().dataWaitingFrom( session.sessionId ) )
        data_waiting_from.append( sender.toString( QUuid::WithoutBraces ) );
      entry.insert( "dataWaitingFrom", data_waiting_from );
      QJsonArray resume_offered_to; // the host's side of a resumable session: the guests back without it, their answer awaited
      for( const QUuid& guest : m_core.pluginHost().resumeOfferedTo( session.sessionId ) )
        resume_offered_to.append( guest.toString( QUuid::WithoutBraces ) );
      entry.insert( "resumeOfferedTo", resume_offered_to );
      sessions.append( entry );
    }
    response = makeOk( QJsonObject{ { "sessions", sessions } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handlePlayPluginAlone( const QJsonObject& request )
{
  const QString plugin_id = request.value( "pluginId" ).toString();
  const QString mode_id = request.value( "modeId" ).toString();
  QJsonObject response;
  runOnCoreThread( [ this, &plugin_id, &mode_id, &response ]()
  {
    bool already_open = false;
    const QUuid session_id = m_core.pluginHost().playAlone( plugin_id, mode_id, &already_open );
    if( session_id.isNull() )
    {
      response = makeError( QStringLiteral( "not opened (unknown plugin or mode, a mode played with others, or the plugin refused it)" ) );
      return;
    }
    QJsonObject data;
    data["sessionId"] = session_id.toString( QUuid::WithoutBraces );
    data["alreadyOpen"] = already_open;
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetPluginSessionOption( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  const QString option_id = request.value( "optionId" ).toString();
  const bool on = request.value( "on" ).toBool();
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &option_id, on, &response ]()
  {
    if( !m_core.pluginHost().setSessionOption( session_id, option_id, on ) )
    {
      response = makeError( QStringLiteral( "no such option in a session running here" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) }, { "optionId", option_id },
                                    { "on", m_core.pluginHost().isSessionOptionOn( session_id, option_id ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleEndPluginSession( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &response ]()
  {
    response = m_core.pluginHost().endSession( session_id, PluginSessionControlPayload::Reason::Ended ) ? makeOk() : makeError( QStringLiteral( "no such open session" ) );
  } );
  return response;
}

#if defined( BEEBEEP_USE_MINI_APPS )
QJsonObject ConsoleServer::handleMiniAppSessionUrl( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &response ]()
  {
    // A mini-app session is its own state object (MiniAppSession::stateObject()): what the session screen mirrors, and this.
    auto* session = qobject_cast<MiniAppSession*>( m_core.pluginHost().sessionStateObject( session_id ) );
    const QUrl url = session != nullptr ? session->relaunch() : QUrl();
    response = url.isEmpty() ? makeError( QStringLiteral( "no active mini-app session with that id" ) )
                             : makeOk( QJsonObject{ { "url", url.toString( QUrl::FullyEncoded ) } } );
  } );
  return response;
}
#endif

#if defined( BEEBEEP_USE_MINI_APPS )
QJsonObject ConsoleServer::handleInstallPluginBundle( const QJsonObject& request )
{
  if( mp_bundleInstaller == nullptr )
    return makeError( QStringLiteral( "this executable installs no Mini App" ) );
  QFile file( request.value( "filePath" ).toString() );
  // A bundle file is bounded by the host's own limit; one far over it is never read whole.
  qint64 max_bytes = 0;
  runOnCoreThread( [ this, &max_bytes ]() { max_bytes = m_core.pluginHost().config().bundleMaxBytes; } );
  if( !file.open( QIODevice::ReadOnly ) || file.size() > max_bytes + 4 * 1024 * 1024 )
    return makeError( QStringLiteral( "the file cannot be read, or is far over the bundle size limit" ) );
  const QByteArray bytes = file.readAll();
  MiniAppInstaller::Result result;
  runOnCoreThread( [ this, &bytes, &result ]() { result = mp_bundleInstaller->install( bytes ); } );
  if( result.status == MiniAppInstaller::Status::Refused )
    return makeError( result.message.english() );
  return makeOk( QJsonObject{ { "status", static_cast<int>( result.status ) }, { "pluginId", result.pluginId }, { "name", result.name },
                              { "version", static_cast<qint64>( result.version ) }, { "message", result.message.english() } } );
}

QJsonObject ConsoleServer::handleUninstallPluginBundle( const QJsonObject& request )
{
  if( mp_bundleInstaller == nullptr )
    return makeError( QStringLiteral( "this executable installs no Mini App" ) );
  const QString plugin_id = request.value( "pluginId" ).toString();
  const QString path = request.value( "path" ).toString();
  if( plugin_id.isEmpty() == path.isEmpty() )
    return makeError( QStringLiteral( "give exactly one of pluginId and path" ) );
  MiniAppInstaller::Result result;
  runOnCoreThread( [ this, &plugin_id, &path, &result ]()
  {
    result = plugin_id.isEmpty() ? mp_bundleInstaller->uninstallFolder( path ) : mp_bundleInstaller->uninstall( plugin_id );
  } );
  if( result.status != MiniAppInstaller::Status::Uninstalled )
    return makeError( result.message.english() );
  return makeOk( QJsonObject{ { "status", static_cast<int>( result.status ) }, { "pluginId", result.pluginId }, { "name", result.name },
                              { "sessionsEnded", result.sessionsEnded }, { "message", result.message.english() } } );
}

void ConsoleServer::setBundleInstaller( MiniAppInstaller* installer, CatalogueInstaller* catalogue_installer )
{
  mp_bundleInstaller = installer;
  if( mp_catalogueInstaller == catalogue_installer )
    return;
  if( mp_catalogueInstaller != nullptr )
    mp_catalogueInstaller->disconnect( this );
  mp_catalogueInstaller = catalogue_installer;
  if( mp_catalogueInstaller == nullptr )
    return;
  connect( mp_catalogueInstaller, &CatalogueInstaller::finished, this, [ this ]( const QString& id, const MiniAppInstaller::Result& result )
  {
    broadcastEvent( ConsoleEvent::CatalogueInstalled, QJsonObject{ { "id", id }, { "status", static_cast<int>( result.status ) }, { "version", static_cast<qint64>( result.version ) },
                                                                   { "message", result.message.english() } } );
  } );
}

QJsonObject ConsoleServer::handleGetCatalogue()
{
  QJsonObject data;
  runOnCoreThread( [ this, &data ]()
  {
    CatalogueReader& reader = m_core.catalogueReader();
    const PluginHost& host = m_core.pluginHost();
    data[ "serial" ] = reader.highestSerial();
    data[ "lastRead" ] = reader.lastRead().isValid() ? reader.lastRead().toString( Qt::ISODate ) : QString();
    data[ "reading" ] = reader.isReading();
    QJsonArray entries;
    for( const CatalogueEntry& entry : reader.entries() )
    {
      const qint64 installed = host.miniAppVersion( entry.id );
      entries.append( QJsonObject{ { "id", entry.id }, { "name", entry.names.value( QStringLiteral( "en" ) ) }, { "version", static_cast<qint64>( entry.version ) },
                                   { "installedVersion", installed }, { "size", entry.size }, { "sdk", entry.sdk }, { "author", entry.authorName }, { "license", entry.license } } );
    }
    data[ "entries" ] = entries;
  } );
  return makeOk( data );
}

QJsonObject ConsoleServer::handleRefreshCatalogue()
{
  runOnCoreThread( [ this ]() { m_core.catalogueReader().refresh(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleInstallFromCatalogue( const QJsonObject& request )
{
  if( mp_catalogueInstaller == nullptr )
    return makeError( QStringLiteral( "this executable installs no Mini App" ) );
  const QString id = request.value( "id" ).toString();
  runOnCoreThread( [ this, &id ]() { mp_catalogueInstaller->install( id ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleListMiniApps()
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    const PluginHost& host = m_core.pluginHost();
    // The ones turned on first, in registration order, then the ones turned off: the Apps tab's order.
    QList<PluginInterface*> registered = host.registeredPlugins();
    std::ranges::stable_partition( registered, [ &host ]( const PluginInterface* plugin ) { return !host.isPluginTurnedOff( plugin->manifest().id ); } );
    QJsonArray mini_apps;
    for( const PluginInterface* plugin : std::as_const( registered ) )
    {
      const auto* bundle = dynamic_cast<const MiniAppPlugin*>( plugin );
      if( bundle == nullptr )
        continue; // a plugin built into BeeBEEP (the call) has no switch: not a Mini App
      const PluginManifest manifest = plugin->manifest();
      const bool enabled = !host.isPluginTurnedOff( manifest.id );
      mini_apps.append( QJsonObject{ { "id", manifest.id }, { "name", manifest.name }, { "version", static_cast<qint64>( manifest.version ) },
                                     { "sdk", bundle->info().sdk },
                                     { "origin", host.isInstalledFromFile( manifest.id ) ? QStringLiteral( "file" ) : QStringLiteral( "bundled" ) },
                                     { "folder", host.pluginOrigin( manifest.id ) },
                                     { "enabled", enabled },
                                     // The card's rule: one turned off is turned on before it is uninstalled.
                                     { "uninstallable", enabled && mp_bundleInstaller != nullptr && mp_bundleInstaller->canUninstall( manifest.id ) },
                                     { "sessionsUnderWay", host.sessionsUnderWay( manifest.id ) } } );
    }
    const PluginPolicy& policy = host.policy();
    const bool games_on = policy.allows( PluginManifest::Category::Game ) && !host.areGamesTurnedOff();
    response = makeOk( QJsonObject{ { "miniApps", mini_apps }, { "gamesEnabled", games_on },
                                    { "gamesDecidedBy", policy.gamesDecider == PluginPolicy::GamesDecider::Person ? QStringLiteral( "person" )
                                                        : policy.gamesDecider == PluginPolicy::GamesDecider::Domain ? QStringLiteral( "domain" )
                                                        : QStringLiteral( "administrator" ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetMiniAppEnabled( const QJsonObject& request )
{
  const QString plugin_id = request.value( "pluginId" ).toString();
  const bool enabled = request.value( "enabled" ).toBool();
  QJsonObject response;
  runOnCoreThread( [ this, &plugin_id, enabled, &response ]()
  {
    PluginHost& host = m_core.pluginHost();
    const PluginInterface* plugin = host.findRegisteredPlugin( plugin_id );
    if( plugin == nullptr )
    {
      response = makeError( QStringLiteral( "This Mini App is not installed." ) );
      return;
    }
    const QString name = plugin->manifest().name;
    if( dynamic_cast<const MiniAppPlugin*>( plugin ) == nullptr )
    {
      response = makeError( QStringLiteral( "%1 is part of BeeBEEP and cannot be turned off." ).arg( name ) );
      return;
    }
    if( enabled && host.areGamesTurnedOff() && plugin->manifest().category == PluginManifest::Category::Game )
    {
      response = makeError( QStringLiteral( "The games are turned off: set_games_enabled turns them on." ) );
      return;
    }
    // Asked nothing first, unlike the card: the caller already chose. Kept in the person's settings by the host's signal.
    int sessions_ended = 0;
    const bool changed = host.setPluginTurnedOff( plugin_id, !enabled, &sessions_ended );
    response = makeOk( QJsonObject{ { "pluginId", plugin_id }, { "name", name }, { "enabled", enabled }, { "changed", changed },
                                    { "sessionsEnded", sessions_ended } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetGamesEnabled( const QJsonObject& request )
{
  const bool enabled = request.value( "enabled" ).toBool();
  QJsonObject response;
  runOnCoreThread( [ this, enabled, &response ]()
  {
    PluginHost& host = m_core.pluginHost();
    if( !host.policy().enabled || host.policy().gamesDecider != PluginPolicy::GamesDecider::Person )
    {
      response = makeError( QStringLiteral( "Only the administrator turns the games on or off here." ) );
      return;
    }
    int sessions_ended = 0;
    const bool changed = host.setGamesTurnedOff( !enabled, &sessions_ended );
    response = makeOk( QJsonObject{ { "enabled", enabled }, { "changed", changed }, { "sessionsEnded", sessions_ended } } );
  } );
  return response;
}
#endif

QJsonObject ConsoleServer::handleGetPluginSessionState( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &response ]()
  {
    const QObject* state = m_core.pluginHost().sessionStateObject( session_id );
    if( state == nullptr )
    {
      response = makeError( QStringLiteral( "no active session with a state object" ) );
      return;
    }
    // The plugin's own properties: QObject's objectName is not one of them.
    QJsonObject properties;
    const QMetaObject* meta = state->metaObject();
    for( int i = QObject::staticMetaObject.propertyCount(); i < meta->propertyCount(); ++i )
    {
      const QMetaProperty property = meta->property( i );
      if( property.isReadable() )
        properties.insert( QString::fromLatin1( property.name() ), QJsonValue::fromVariant( property.read( state ) ) );
    }
    response = makeOk( QJsonObject{ { "sessionId", session_id.toString( QUuid::WithoutBraces ) },
                                    { "type", QString::fromLatin1( meta->className() ) },
                                    { "properties", properties } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSuspendPluginSession( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &response ]()
  {
    response = m_core.pluginHost().suspendSession( session_id ) ? makeOk() : makeError( QStringLiteral( "not suspended (not active here, or not a persistent mode)" ) );
  } );
  return response;
}

QJsonObject ConsoleServer::handleResumePluginSession( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &response ]()
  {
    response = m_core.pluginHost().resumeSession( session_id ) ? makeOk() : makeError( QStringLiteral( "not resumed (not suspended, the plugin missing, or a live session active here)" ) );
  } );
  return response;
}

QJsonObject ConsoleServer::handleStartPluginSession( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, &response ]()
  {
    response = m_core.pluginHost().startWithAccepted( session_id ) ? makeOk() : makeError( QStringLiteral( "cannot start (not inviting here, a seat still pending, or too few accepted)" ) );
  } );
  return response;
}

QJsonObject ConsoleServer::handleLiveChannelProbe( const QJsonObject& request )
{
  const QUuid session_id = QUuid::fromString( request.value( "sessionId" ).toString() );
  const int frames = request.value( "frames" ).toInt( 500 );
  const int rate_hz = request.value( "rateHz" ).toInt( 50 );
  const int bytes = request.value( "bytes" ).toInt( 60 );
  QJsonObject response;
  runOnCoreThread( [ this, &session_id, frames, rate_hz, bytes, &response ]()
  {
    EchoTestLiveProbe* probe = qobject_cast<EchoTestLiveProbe*>( m_core.pluginHost().sessionStateObject( session_id ) );
    if( probe == nullptr )
      response = makeError( QStringLiteral( "no such active session with a live probe (--test-plugin's live mode)" ) );
    else if( !probe->start( frames, rate_hz, bytes ) )
      response = makeError( QStringLiteral( "cannot probe (no live channel yet, a probe running, or a bad argument)" ) );
    else
      response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleAddUserToGroup( const QJsonObject& request )
{
  // "groupId"/"userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, user_id, &response ]()
  {
    GroupRefusal refusal = GroupRefusal::None;
    response = m_core.addUserToGroup( group_id, user_id, &refusal ) ? makeOk() : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetGroupIdentity( const QJsonObject& request )
{
  // "groupId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &request, &response ]()
  {
    const Group group = m_core.groupManager().findGroup( group_id );
    if( !group.isValid() || group.groupType() != Group::CustomGroup )
    {
      response = makeError( GroupRefusal::GroupNotFound );
      return;
    }

    // Partial-update UX at the console layer, over Core::updateGroupIdentity()'s
    // own whole-field signature -- same split handleSetProfile() already
    // uses for the local user's own profile.
    const QString name = request.contains( "name" ) ? request.value( "name" ).toString() : group.name();
    const QString color = request.contains( "color" ) ? request.value( "color" ).toString() : group.color();

    response = nameRefusal( name, group.name() ); // an absent name is the saved one: nothing to judge
    if( !response.isEmpty() )
      return;

    if( !m_core.updateGroupIdentity( group_id, name, color ) )
    {
      response = makeError( QStringLiteral( "not changed (local user is not an admin of this group, or nothing actually differs)" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "changed", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetGroupAvatar( const QJsonObject& request )
{
  // "groupId"/"filePath" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );
  const QString file_path = request.value( "filePath" ).toString();

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &file_path, &response ]()
  {
    if( !m_core.updateGroupAvatar( group_id, avatarPngFromFile( file_path ) ) )
    {
      response = makeError( QStringLiteral( "avatar unchanged (group not found, local user is not an admin, file could not be loaded as an image, or is identical to the current avatar)" ) );
      return;
    }
    response = makeOk( QJsonObject{ { "changed", true } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleLeaveGroup( const QJsonObject& request )
{
  // "groupId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &response ]()
  {
    const Group group = m_core.groupManager().findGroup( group_id );
    if( !group.isValid() || group.groupType() != Group::CustomGroup )
    {
      response = makeError( GroupRefusal::GroupNotFound );
      return;
    }
    if( !group.hasUser( ID_LOCAL_USER ) )
    {
      response = makeError( GroupRefusal::NotAMember );
      return;
    }

    m_core.leaveGroup( group_id );
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetGroupRules( const QJsonObject& request )
{
  // "groupId" presence, and the two rules' values, already validated by ConsoleCommandManager::dispatch().
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &request, &response ]()
  {
    GroupRules rules = m_core.groupManager().findGroup( group_id ).rules();
    if( request.contains( "addMode" ) )
      rules.addMode = GroupRules::addModeFromName( request.value( "addMode" ).toString() );
    if( request.contains( "removeAfterDays" ) )
      rules.removeAfterDays = static_cast<int>( request.value( "removeAfterDays" ).toInteger() );
    GroupRefusal refusal = GroupRefusal::None;
    response = m_core.setGroupRules( group_id, rules, &refusal ) ? makeOk( groupToJson( m_core.groupManager().findGroup( group_id ) ) ) : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleRunGroupRules()
{
  runOnCoreThread( [ this ]() { m_core.applyGroupRules(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleRemoveUserFromGroup( const QJsonObject& request )
{
  // "groupId"/"userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, user_id, &response ]()
  {
    GroupRefusal refusal = GroupRefusal::None;
    response = m_core.removeUserFromGroup( group_id, user_id, &refusal ) ? makeOk() : makeError( refusal );
    // What to do instead, where there is one: a refusal says why and never a wrong way out.
    if( refusal == GroupRefusal::LocalUser )
      response["error"] = QStringLiteral( "%1 -- leave_group leaves a group" ).arg( response.value( "error" ).toString() );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetGroupAdmin( const QJsonObject& request )
{
  // "groupId"/"userId"/"isAdmin" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const bool is_admin = request.value( "isAdmin" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, group_id, user_id, is_admin, &response ]()
  {
    GroupRefusal refusal = GroupRefusal::None;
    response = m_core.setGroupAdmin( group_id, user_id, is_admin, &refusal ) ? makeOk() : makeError( refusal );
  } );
  return response;
}

#ifdef BEEBEEP_USE_LEGACY_BRIDGE
QJsonObject ConsoleServer::handleImportLegacyInstallation( const QJsonObject& request )
{
  if( !m_legacyInstallationImporter )
    return makeError( QStringLiteral( "importing an old installation is not available in this run" ) );

  const QString folder = request.value( "folder" ).toString();
  QJsonObject response;
  runOnCoreThread( [ this, &folder, &response ]()
  {
    const LegacyImportReport report = m_legacyInstallationImporter( folder );
    if( !report.found )
    {
      response = makeError( report.error );
      return;
    }
    response = makeOk( QJsonObject{
      { "settingsFilePath", report.settingsFilePath },
      { "programVersion", report.programVersion },
      { "usersAdded", report.usersAdded },
      { "usersAlreadyKnown", report.usersAlreadyKnown },
      { "contactsMerged", QJsonArray::fromStringList( report.contactsMerged ) },
      { "groupsAdded", report.groupsAdded },
      { "groupsAlreadyKnown", report.groupsAlreadyKnown },
      { "refusedGroups", report.refusedGroups },
      { "profileUpdated", report.profileUpdated },
      { "beehostsCopied", report.beehostsCopied },
      { "downloadFolderImported", report.downloadFolderImported },
      { "presetMessagesAdded", report.presetMessagesAdded },
      { "presetMessagesAlreadyKnown", report.presetMessagesAlreadyKnown },
      { "presetMessagesLeftOut", report.presetMessagesLeftOut },
      { "circlesImported", QJsonArray::fromStringList( report.circlesImported ) },
      { "workgroupsLeftOut", QJsonArray::fromStringList( report.workgroupsLeftOut ) },
      { "circlesShortened", QJsonArray::fromStringList( report.circlesShortened ) },
      { "circlesRefused", QJsonArray::fromStringList( report.circlesRefused ) },
      { "groupUsersByCircle", report.groupUsersByCircle },
      { "chatHistoryFilePath", report.chatHistoryFilePath } } );
  } );
  return response;
}
#endif

void ConsoleServer::setChatArchiveService( ChatArchiveService* service )
{
  if( mp_chatArchiveService )
    disconnect( mp_chatArchiveService, nullptr, this, nullptr );
  mp_chatArchiveService = service;
  if( mp_chatArchiveService )
    connect( mp_chatArchiveService, &ChatArchiveService::importFinished, this, &ConsoleServer::onChatArchivesImported );
}

void ConsoleServer::setGuiStallWatchdog( GuiStallWatchdog* watchdog )
{
  disconnect( m_guiStallConnection );
  m_guiStallConnection = {};
  if( watchdog )
    m_guiStallConnection = connect( watchdog, &GuiStallWatchdog::stallEnded, this, &ConsoleServer::onGuiStallEnded );
}

void ConsoleServer::onGuiStallEnded( qint64 duration_msecs )
{
  broadcastEvent( ConsoleEvent::GuiStall, QJsonObject{ { "durationMs", duration_msecs }, { "endedAtMs", QDateTime::currentMSecsSinceEpoch() } } );
}

void ConsoleServer::reportSessionActivity( bool active, const QString& reason )
{
  broadcastEvent( ConsoleEvent::SessionActivityChanged, QJsonObject{ { "active", active }, { "reason", reason } } );
}

void ConsoleServer::onChatArchivesImported( const ChatArchiveImportResult& result )
{
  broadcastEvent( ConsoleEvent::ChatArchivesImported,
                  QJsonObject{ { "sourceFilePath", result.sourceFilePath },
                               { "programVersion", result.programVersion },
                               { "error", result.error },
                               { "chatsRead", result.chatsRead },
                               { "added", result.added },
                               { "alreadyHere", result.alreadyHere },
                               { "declined", result.declined },
                               { "linked", result.linked },
                               { "mediaCopied", result.mediaCopied },
                               { "mediaMissing", result.mediaMissing } } );
}

QString ConsoleServer::archivesUnavailable() const
{
  if( !mp_chatArchiveService )
    return QStringLiteral( "the archives are not available in this run" );
  bool loaded = false;
  runOnThreadOf( mp_chatArchiveService, [ this, &loaded ]() { loaded = mp_chatArchiveService->isLoaded(); } );
  return loaded ? QString() : QStringLiteral( "the archives are not read yet: the database is not open" );
}

QJsonObject ConsoleServer::archiveToJson( const ChatArchive& archive ) const
{
  VNumber chat_id = ID_INVALID;
  runOnCoreThread( [ this, &archive, &chat_id ]() { chat_id = ChatArchiveLinkedChat::chatId( archive, m_core.userManager(), m_core.groupManager() ); } );
  return QJsonObject{ { "id", archive.id.toString( QUuid::WithoutBraces ) },
                      { "title", archive.title },
                      { "originFolder", archive.originFolder },
                      { "importedAt", archive.importedAt.isValid() ? archive.importedAt.toMSecsSinceEpoch() : 0 },
                      { "firstAt", archive.firstAt.isValid() ? archive.firstAt.toMSecsSinceEpoch() : 0 },
                      { "lastAt", archive.lastAt.isValid() ? archive.lastAt.toMSecsSinceEpoch() : 0 },
                      { "entryCount", archive.entryCount },
                      { "link", archiveLinkWord( archive.linkKind ) },
                      { "linkedUuid", archive.linkedUuid.isNull() ? QString() : archive.linkedUuid.toString( QUuid::WithoutBraces ) },
                      { "chatId", static_cast<VNumberToJson>( chat_id ) } };
}

QJsonObject ConsoleServer::handleListArchives() const
{
  if( const QString unavailable = archivesUnavailable(); !unavailable.isEmpty() )
    return makeError( unavailable );

  QList<ChatArchive> archives;
  runOnThreadOf( mp_chatArchiveService, [ this, &archives ]() { archives = mp_chatArchiveService->archives(); } );
  QJsonArray list;
  for( const ChatArchive& archive : std::as_const( archives ) )
    list.append( archiveToJson( archive ) );
  return makeOk( QJsonObject{ { "archives", list } } );
}

QJsonObject ConsoleServer::handleGetArchive( const QJsonObject& request ) const
{
  if( const QString unavailable = archivesUnavailable(); !unavailable.isEmpty() )
    return makeError( unavailable );

  // "id" already validated as a uuid by ConsoleCommandManager::dispatch().
  const QUuid archive_id( request.value( "id" ).toString() );
  const int offset = std::max( 0, request.value( "offset" ).toInt( 0 ) );
  const int limit = request.contains( "limit" ) ? std::max( 0, request.value( "limit" ).toInt() ) : c_defaultArchivePageEntries;

  ChatArchive archive;
  runOnThreadOf( mp_chatArchiveService, [ this, &archive, &archive_id ]() { archive = mp_chatArchiveService->archive( archive_id ); } );
  if( !archive.isValid() )
    return makeError( QStringLiteral( "archive not found" ), CommandReplyCode::InvalidValue );

  QEventLoop loop;
  ChatArchiveContent content;
  int thumbnail_count = 0;
  bool received = false;
  bool loaded_ok = false;
  const QMetaObject::Connection connection = connect( mp_chatArchiveService, &ChatArchiveService::contentLoaded, &loop,
    [ &archive_id, &content, &thumbnail_count, &received, &loaded_ok, &loop ]( const QUuid& loaded_id, const ChatArchiveContent& loaded, const QHash<QByteArray, QByteArray>& thumbnails, bool ok )
  {
    if( loaded_id != archive_id )
      return; // another load's answer (a viewer open on another archive): keep waiting
    content = loaded;
    thumbnail_count = static_cast<int>( thumbnails.size() );
    loaded_ok = ok;
    received = true;
    loop.quit();
  } );
  runOnThreadOf( mp_chatArchiveService, [ this, &archive_id ]() { mp_chatArchiveService->loadContent( archive_id ); } );
  if( !received ) // answered at once when the database is not there
  {
    QTimer::singleShot( c_databaseQueryTimeoutMs, &loop, &QEventLoop::quit );
    loop.exec();
  }
  disconnect( connection );

  if( !received )
    return makeError( QStringLiteral( "timed out waiting for the archive" ) );
  if( !loaded_ok )
    return makeError( QStringLiteral( "the archive could not be read" ) );

  const QStringList& entries = content.entries();
  QJsonArray page;
  for( qsizetype index = offset; index < entries.size() && page.size() < limit; ++index )
    page.append( ChatArchiveContent::plainText( entries.at( index ) ) );

  QJsonObject data = archiveToJson( archive );
  data["offset"] = offset;
  data["total"] = static_cast<int>( entries.size() );
  data["thumbnails"] = thumbnail_count;
  data["entries"] = page;
  return makeOk( data );
}

QJsonObject ConsoleServer::handleDeleteArchive( const QJsonObject& request ) const
{
  if( const QString unavailable = archivesUnavailable(); !unavailable.isEmpty() )
    return makeError( unavailable );

  const QUuid archive_id( request.value( "id" ).toString() );
  bool known = false;
  runOnThreadOf( mp_chatArchiveService, [ this, &known, &archive_id ]() { known = mp_chatArchiveService->archive( archive_id ).isValid(); } );
  if( !known )
    return makeError( QStringLiteral( "archive not found" ), CommandReplyCode::InvalidValue );

  QEventLoop loop;
  bool received = false;
  bool removed_ok = false;
  const QMetaObject::Connection connection = connect( mp_chatArchiveService, &ChatArchiveService::removed, &loop,
    [ &archive_id, &received, &removed_ok, &loop ]( const QUuid& removed_id, bool ok )
  {
    if( removed_id != archive_id )
      return;
    removed_ok = ok;
    received = true;
    loop.quit();
  } );
  runOnThreadOf( mp_chatArchiveService, [ this, &archive_id ]() { mp_chatArchiveService->remove( archive_id ); } );
  if( !received )
  {
    QTimer::singleShot( c_databaseQueryTimeoutMs, &loop, &QEventLoop::quit );
    loop.exec();
  }
  disconnect( connection );

  if( !received )
    return makeError( QStringLiteral( "timed out waiting for the archive to be deleted" ) );
  if( !removed_ok )
    return makeError( QStringLiteral( "the archive could not be deleted" ) );
  return makeOk();
}

QJsonObject ConsoleServer::handleClaimGroupAdmin( const QJsonObject& request )
{
  // "groupId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber group_id = jsonToVNumber( request.value( "groupId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, group_id, &response ]()
  {
    GroupRefusal refusal = GroupRefusal::None;
    response = m_core.claimGroupAdmin( group_id, &refusal ) ? makeOk() : makeError( refusal );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetRelationship( const QJsonObject& request )
{
  // "relationship" admitted by ConsoleCommandManager::dispatch() in its registered spelling, whatever case was sent.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const User::Relationship relationship = request.value( "relationship" ).toString() == QLatin1String( "Contact" ) ? User::Contact : User::Discovered;
  QJsonObject response;
  runOnCoreThread( [ this, user_id, relationship, &response ]()
  {
    if( !m_core.setUserRelationship( user_id, relationship ) )
    {
      response = makeError( QStringLiteral( "not changed (user not found, is the local user, or already set by hand to that relationship)" ) );
      return;
    }
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleRemoveFromList( const QJsonObject& request )
{
  // "userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  RemovalFromList removal = RemovalFromList::UnknownUser;
  runOnCoreThread( [ this, user_id, &removal ]() { removal = m_core.removeFromList( user_id ); } );
  switch( removal )
  {
  case RemovalFromList::Hidden:
  case RemovalFromList::Erased:
    return makeOk( QJsonObject{ { "userId", static_cast<VNumberToJson>( user_id ) }, { "hidden", removal == RemovalFromList::Hidden },
                                { "erased", removal == RemovalFromList::Erased } } );
  case RemovalFromList::LocalUser:
    return makeError( QStringLiteral( "the local user is never off its own list" ), CommandReplyCode::LocalUser );
  case RemovalFromList::DefaultChat:
    return makeError( QStringLiteral( "the default chat is not a person" ), CommandReplyCode::DefaultChat );
  case RemovalFromList::AlreadyHidden:
    return makeError( QStringLiteral( "hidden already: shown again only when they come back" ), CommandReplyCode::AlreadyHidden );
  case RemovalFromList::UserOnline:
    return makeError( QStringLiteral( "online now: removable once offline" ), CommandReplyCode::UserOnline );
  case RemovalFromList::Blocked:
    return makeError( QStringLiteral( "blocked: unblock first, the Blocked list keeps them" ), CommandReplyCode::Blocked );
  case RemovalFromList::UnknownUser:
  case RemovalFromList::NumRemovalsFromList:
    break;
  }
  return makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
}

QJsonObject ConsoleServer::handleSetChatMuted( const QJsonObject& request )
{
  // "chatId"/"muted" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const bool muted = request.value( "muted" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, muted, &response ]()
  {
    const bool is_chat = chat_id == ID_DEFAULT_CHAT || m_core.groupManager().findGroup( chat_id ).isValid()
                         || ( chat_id != ID_LOCAL_USER && m_core.userManager().findUser( chat_id ).isValid() );
    if( !is_chat )
    {
      response = makeError( QStringLiteral( "chat not found" ) );
      return;
    }
    m_core.setChatMuted( chat_id, muted );
    response = makeOk( QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "muted", m_core.isChatMuted( chat_id ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleClearChat( const QJsonObject& request )
{
  // "chatId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  bool cleared = false;
  runOnCoreThread( [ this, chat_id, &cleared ]() { cleared = m_core.clearChat( chat_id ); } );
  if( !cleared )
    return makeError( QStringLiteral( "chat not found" ) );
  return makeOk( QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) } } );
}

QJsonObject ConsoleServer::handleGetKeepMessages() const
{
  QJsonObject data;
  runOnCoreThread( [ this, &data ]()
  {
    QJsonArray chats;
    QList<VNumber> chat_ids = m_core.chatKeepMessagesRules().keys();
    std::ranges::sort( chat_ids );
    for( const VNumber chat_id : std::as_const( chat_ids ) )
      chats.append( QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) }, { "rule", MessageRetention::wordOf( m_core.chatKeepMessagesRules().value( chat_id ) ) } } );
    data = QJsonObject{ { "rule", MessageRetention::wordOf( m_core.keepMessagesRule() ) },
                        { "chats", chats },
                        { "dateTrusted", m_core.messageRetentionClock().isTrusted() && !m_core.clockLooksWrong() },
                        { "datesStillNeeded", m_core.messageRetentionClock().datesStillNeeded() } };
    if( m_core.isKeepMessagesLocked() )
      data["administratorRule"] = MessageRetention::wordOf( m_core.keepMessagesRule() );
    if( !m_core.keepMessagesPolicyWarning().isEmpty() )
      data["administratorWarning"] = m_core.keepMessagesPolicyWarning();
  } );
  return makeOk( data );
}

QJsonObject ConsoleServer::handleSetKeepMessages( const QJsonObject& request )
{
  const QString word = request.value( "rule" ).toString(); // one of c_keepMessagesWords: ConsoleCommandManager::dispatch() refused any other
  const bool is_for_chat = request.contains( "chatId" );
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const bool as_in_settings = word == QLatin1String( c_asInSettingsWord );
  if( as_in_settings && !is_for_chat )
    return makeError( QStringLiteral( "AsInSettings is a chat's, with chatId" ), CommandReplyCode::InvalidValue );

  bool known = true;
  bool locked = false;
  runOnCoreThread( [ this, &known, &locked, &word, is_for_chat, chat_id, as_in_settings ]()
  {
    locked = m_core.isKeepMessagesLocked();
    if( locked )
      return;
    known = !is_for_chat || isKnownChat( m_core, chat_id );
    if( !known )
      return;
    const MessageRetention::Rule rule = MessageRetention::ruleFromWord( word );
    if( !is_for_chat )
      m_core.setKeepMessagesRule( rule );
    else
      m_core.setChatKeepMessagesRule( chat_id, as_in_settings ? std::nullopt : std::optional( rule ) );
  } );
  if( locked )
    return makeError( QStringLiteral( "set by the administrator's beebeep.rc" ), CommandReplyCode::KeepMessagesLocked );
  return known ? handleGetKeepMessages() : makeError( QStringLiteral( "chat not found" ) );
}

QJsonObject ConsoleServer::handleCountDueMessages( const QJsonObject& request )
{
  const QString word = request.value( "rule" ).toString();
  const bool is_for_chat = request.contains( "chatId" );
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const bool as_in_settings = word == QLatin1String( c_asInSettingsWord );
  if( as_in_settings && !is_for_chat )
    return makeError( QStringLiteral( "AsInSettings is a chat's, with chatId" ), CommandReplyCode::InvalidValue );

  // Connected before it is asked: the answer comes from another thread.
  QEventLoop loop;
  QUuid request_id;
  std::optional<qint64> counted;
  const QMetaObject::Connection connection = connect( &m_core, &Core::dueMessagesCounted, &loop, [ &request_id, &counted, &loop ]( const QUuid& reply_id, qint64 count )
  {
    if( reply_id != request_id )
      return;
    counted = count;
    loop.quit();
  }, Qt::QueuedConnection );

  bool known = true;
  runOnCoreThread( [ this, &known, &request_id, &word, is_for_chat, chat_id, as_in_settings ]()
  {
    known = !is_for_chat || isKnownChat( m_core, chat_id );
    if( known )
      request_id = m_core.requestDueMessagesCount( is_for_chat ? chat_id : ID_INVALID, as_in_settings ? m_core.keepMessagesRule() : MessageRetention::ruleFromWord( word ) );
  } );
  if( known )
  {
    QTimer::singleShot( c_countQueryTimeoutMs, &loop, &QEventLoop::quit );
    loop.exec();
  }
  disconnect( connection );
  if( !known )
    return makeError( QStringLiteral( "chat not found" ) );
  if( !counted.has_value() || *counted < 0 )
    return makeError( QStringLiteral( "the database did not say how many" ) );
  return makeOk( QJsonObject{ { "count", *counted } } );
}

QJsonObject ConsoleServer::handleRunKeepMessagesSweep( const QJsonObject& request )
{
  const int days_later = request.value( "daysLater" ).toInt( 0 );
  runOnCoreThread( [ this, days_later ]() { m_core.runDueMessagesSweepForTest( days_later ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleSetChatArchived( const QJsonObject& request )
{
  // "chatId"/"archived" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const bool archived = request.value( "archived" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, archived, &response ]()
  {
    const bool is_chat = m_core.groupManager().findGroup( chat_id ).isValid()
                         || ( chat_id != ID_LOCAL_USER && m_core.userManager().findUser( chat_id ).isValid() );
    if( !is_chat || chat_id == ID_DEFAULT_CHAT )
    {
      response = makeError( chat_id == ID_DEFAULT_CHAT ? QStringLiteral( "the Default chat cannot be archived" ) : QStringLiteral( "chat not found" ) );
      return;
    }
    m_core.setChatArchived( chat_id, archived );
    response = makeOk( QJsonObject{ { "chatId", static_cast<VNumberToJson>( chat_id ) },
                                    { "archived", m_core.isChatArchived( chat_id ) },
                                    { "archivedByHand", m_core.isChatArchivedByHand( chat_id ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetFavorite( const QJsonObject& request )
{
  // "userId"/"favorite" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const bool favorite = request.value( "favorite" ).toBool();

  QJsonObject response;
  runOnCoreThread( [ this, user_id, favorite, &response ]()
  {
    if( !m_core.setUserFavorite( user_id, favorite ) )
    {
      response = makeError( QStringLiteral( "not changed (user not found, is the local user, or already in the requested state)" ) );
      return;
    }
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleRequestProfileDetails( const QJsonObject& request )
{
  // "userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  runOnCoreThread( [ this, user_id ]() { m_core.requestUserProfileDetails( user_id ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleMarkRead( const QJsonObject& request )
{
  // "chatId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  if( chat_id == ID_LOCAL_USER )
    return makeError( QStringLiteral( "invalid chat id" ), CommandReplyCode::InvalidValue ); // Core::markChatRead() itself silently no-ops here; validated here so the caller learns why, same reasoning as handleAddUserToGroup()

  runOnCoreThread( [ this, chat_id ]() { m_core.markChatRead( chat_id ); } );

  // Fire-and-forget: the real effect (which messages flipped, the
  // resulting unreadCountChanged()/chatMessageAdded() events, the ReadAck(s)
  // sent) happens asynchronously on the database thread -- see
  // handleMarkRead()'s own doc comment.
  return makeOk();
}

QJsonObject ConsoleServer::handleSendTyping( const QJsonObject& request )
{
  // "chatId"/"isTyping" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const bool is_typing = request.value( "isTyping" ).toBool();
  const QString activity_name = request.value( "activity" ).toString( QStringLiteral( "Typing" ) );

  if( chat_id == ID_LOCAL_USER || chat_id == ID_DEFAULT_CHAT )
    return makeError( QStringLiteral( "invalid chat id -- never the local user or the Default chat" ), CommandReplyCode::InvalidValue ); // Core::sendTypingIndicator() itself silently no-ops here; validated here so the caller learns why, same reasoning as handleMarkRead()

  // activity_name is one of the enum's two spellings, admitted by ConsoleCommandManager::dispatch().
  ChatActivity activity = ChatActivity::Idle;
  if( is_typing )
    activity = activity_name == chatActivityToString( ChatActivity::RecordingVoice ) ? ChatActivity::RecordingVoice : ChatActivity::Typing;

  runOnCoreThread( [ this, chat_id, activity ]() { m_core.sendTypingIndicator( chat_id, activity ); } );

  // Fire-and-forget, same shape as handleMarkRead() -- the real effect
  // (the peer's own typingStateChanged event) happens asynchronously once
  // the wire message is actually drained from the outbox.
  return makeOk();
}

QJsonObject ConsoleServer::handleSendReaction( const QJsonObject& request )
{
  // "messageUuid" admitted as a non-null uuid by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid message_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  const QString emoji = request.value( "emoji" ).toString();

  if( !emoji.isEmpty() && !ChatMessageReaction::isValidEmoji( emoji ) )
    return makeError( QStringLiteral( "invalid emoji -- empty to remove, otherwise a short emoji string with no whitespace" ), CommandReplyCode::InvalidValue ); // Core::sendChatMessageReaction() itself only logs here; validated here so the caller learns why, same reasoning as handleSendTyping()

  // A row this device wrote in another's name (a missed attempt) was never sent: no reaction may name it. Core refuses it too.
  bool written_here = false;
  runOnCoreThread( [ this, &written_here, message_uuid ]() { written_here = m_core.isWrittenHereMessage( message_uuid ); } );
  if( written_here )
    return makeError( QStringLiteral( "that row was written here, never sent: it takes no reaction" ), CommandReplyCode::InvalidValue );

  runOnCoreThread( [ this, message_uuid, emoji ]() { m_core.sendChatMessageReaction( message_uuid, emoji ); } );

  // Fire-and-forget, same shape as handleSendTyping() -- the real effect
  // (the local chatMessageReactionChanged event once the database lookup
  // completes, then the peer's own once the wire message is drained)
  // happens asynchronously.
  return makeOk();
}

QJsonObject ConsoleServer::handleEditMessage( const QJsonObject& request )
{
  const QUuid message_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  const QString text = request.value( "text" ).toString();
  if( text.trimmed().isEmpty() )
    return makeError( QStringLiteral( "text must not be empty -- delete the message instead" ), CommandReplyCode::InvalidValue );

  QList<VNumber> hint_ids;
  for( const QJsonValue& value : request.value( "mentionHints" ).toArray() )
    hint_ids.append( jsonToVNumber( value ) );

  runOnCoreThread( [ this, message_uuid, text, hint_ids ]()
  {
    QList<QUuid> mention_hints;
    for( const VNumber hint_id : hint_ids )
      mention_hints.append( m_core.userManager().findUser( hint_id ).privateUuid() );
    m_core.editChatMessage( message_uuid, text, mention_hints );
  } );

  // The window and the kind of message are judged against the stored
  // message, after a look-up: the outcome is an event, as for send_reaction.
  return makeOk();
}

QJsonObject ConsoleServer::handleSendPoll( const QJsonObject& request )
{
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  const QString question = request.value( "question" ).toString();
  QStringList answers;
  for( const QJsonValue& value : request.value( "answers" ).toArray() )
    answers.append( value.toString() );
  const bool multiple_answers = request.value( "multipleAnswers" ).toBool( true );

  QJsonObject response;
  runOnCoreThread( [ this, chat_id, &question, &answers, multiple_answers, &response ]()
  {
    SmartPollRules::Refusal refusal = SmartPollRules::Refusal::None;
    const ChatMessage message = m_core.sendPoll( chat_id, question, answers, multiple_answers, &refusal );
    if( !message.isValid() )
    {
      response = makeError( QStringLiteral( "the poll was not sent: %1" ).arg( SmartPollRules::refusalWord( refusal ) ), CommandReplyCode::InvalidValue );
      return;
    }
    response = makeOk( QJsonObject{ { "messageUuid", message.messageUuid().toString( QUuid::WithoutBraces ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleVotePoll( const QJsonObject& request )
{
  const QUuid message_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  QList<quint8> answers;
  for( const QJsonValue& value : request.value( "answers" ).toArray() )
  {
    const int index = value.toInt( -1 );
    if( index < 0 || index > 255 )
      return makeError( QStringLiteral( "answers must be indexes from 0 to 255" ), CommandReplyCode::InvalidValue );
    answers.append( static_cast<quint8>( index ) );
  }
  runOnCoreThread( [ this, message_uuid, answers ]() { m_core.votePoll( message_uuid, answers ); } );
  return makeOk(); // judged after a look-up: the outcome is an event, as for send_reaction
}

QJsonObject ConsoleServer::handleClosePoll( const QJsonObject& request )
{
  const QUuid message_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  runOnCoreThread( [ this, message_uuid ]() { m_core.closePoll( message_uuid ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleDeleteMessage( const QJsonObject& request )
{
  const QUuid message_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  const bool for_everyone = request.value( "forEveryone" ).toBool( false );
  runOnCoreThread( [ this, message_uuid, for_everyone ]()
  {
    if( for_everyone )
      m_core.deleteChatMessageForEveryone( message_uuid );
    else
      m_core.deleteMessageForMe( message_uuid );
  } );
  return makeOk();
}

QJsonObject ConsoleServer::handleGetWaitingMessages( const QJsonObject& request ) const
{
  const bool one_chat = request.contains( "chatId" );
  const VNumber wanted = static_cast<VNumber>( request.value( "chatId" ).toVariant().toULongLong() );
  QJsonArray chats;
  runOnCoreThread( [ this, one_chat, wanted, &chats ]()
  {
    const QList<VNumber> chat_ids = one_chat ? QList<VNumber>{ wanted } : m_core.chatsWithWaitingMessages();
    for( VNumber chat_id : chat_ids )
    {
      const WaitingMessages waiting = m_core.waitingMessagesIn( chat_id );
      if( waiting.messageCount > 0 || one_chat )
        chats.append( waitingMessagesToJson( chat_id, waiting ) );
    }
  } );
  return makeOk( QJsonObject{ { "chats", chats } } );
}

QJsonObject ConsoleServer::handleSendMessageAgain( const QJsonObject& request )
{
  const QUuid message_uuid = QUuid::fromString( request.value( "messageUuid" ).toString() );
  runOnCoreThread( [ this, message_uuid ]() { m_core.sendChatMessageAgain( message_uuid ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleGetUnreadCounts() const
{
  QJsonArray unread;
  runOnCoreThread( [ this, &unread ]()
  {
    const QHash<VNumber, int>& counts = m_core.unreadCounts();
    for( auto it = counts.cbegin(); it != counts.cend(); ++it )
      unread.append( QJsonObject{ { "chatId", static_cast<VNumberToJson>( it.key() ) }, { "count", it.value() },
                                  { "unreadMentions", m_core.unreadMentionCounts().value( it.key() ) } } );
  } );

  QJsonObject data;
  data["unreadCounts"] = unread;
  return makeOk( data );
}

QJsonObject ConsoleServer::handleGoOffline()
{
  runOnCoreThread( [ this ]() { m_core.onSystemSuspending(); } );
  return makeOk();
}

QJsonObject ConsoleServer::askGui( QLocalSocket* socket, std::function<QJsonObject( ConsoleGuiInterface& gui )> ask )
{
  if( !mp_gui || !mp_guiContext )
    return makeError( QStringLiteral( "this start has no window" ), CommandReplyCode::NoWindow );

  const quint64 serial = ++m_lastGuiAskSerial;
  m_guiWaits.insert( socket, serial );
  const int timeout_msecs = m_core.consoleConfig().guiTimeoutMsecs;
  QTimer::singleShot( timeout_msecs, this, [ this, socket, serial, timeout_msecs ]()
  {
    if( m_guiWaits.value( socket ) != serial )
      return; // answered, or the program went away
    qCWarning( lcApp ) << qPrintable( objectName() ) << "the window did not answer within" << timeout_msecs << "ms -- the command is refused";
    answerGui( socket, serial, makeError( QStringLiteral( "the interface is not answering" ), CommandReplyCode::InterfaceNotAnswering ) );
  } );
  // **Deliberately by value only**: the call may run after this server is
  // gone, and its answer then goes nowhere (ConsoleGuiAnswerRoute).
  QMetaObject::invokeMethod( mp_guiContext.data(), [ this, gui = mp_gui, ask = std::move( ask ), route = mp_guiAnswerRoute, socket, serial ]()
  {
    const QJsonObject reply = ask( *gui );
    route->post( [ this, socket, serial, reply ]() { answerGui( socket, serial, reply ); } );
  }, Qt::QueuedConnection );
  return QJsonObject();
}

void ConsoleServer::answerGui( QLocalSocket* socket, quint64 serial, const QJsonObject& reply )
{
  const auto waiting = m_guiWaits.constFind( socket );
  if( waiting == m_guiWaits.cend() || waiting.value() != serial )
    return; // late: the timeout answered first, or the program went away
  m_guiWaits.erase( waiting );

  socket->write( QJsonDocument( reply ).toJson( QJsonDocument::Compact ) );
  socket->write( "\n" );
  onReadyRead( socket ); // the lines it held meanwhile; flushes
}

QJsonObject ConsoleServer::handleGuiSetMenuBar( const QJsonObject& request, QLocalSocket* socket )
{
  const bool visible = request.value( QStringLiteral( "visible" ) ).toBool();
  return askGui( socket, [ visible ]( ConsoleGuiInterface& gui )
  {
    gui.setMenuBarVisible( visible );
    return makeOk();
  } );
}

QJsonObject ConsoleServer::handleGuiSetConsoleBanner( const QJsonObject& request, QLocalSocket* socket )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**: a released BeeBEEP always says that
  // a program is on its console -- even under --console-debug, which a
  // changed shortcut could add -- and the program asking learns why.
  Q_UNUSED( request )
  Q_UNUSED( socket )
  return makeError( QStringLiteral( "hiding the console's warnings is a Debug build's only: a released BeeBEEP always shows them" ), CommandReplyCode::DebugBuildOnly );
#else
  const bool visible = request.value( QStringLiteral( "visible" ) ).toBool();
  return askGui( socket, [ visible ]( ConsoleGuiInterface& gui )
  {
    gui.setConsoleBannerVisible( visible );
    return makeOk();
  } );
#endif
}

QJsonObject ConsoleServer::handleGuiSetTheme( const QJsonObject& request, QLocalSocket* socket )
{
  const QString mode = request.value( QStringLiteral( "mode" ) ).toString();
  return askGui( socket, [ mode ]( ConsoleGuiInterface& gui )
  {
    if( !gui.setThemeMode( mode ) )
      return makeError( QStringLiteral( "unknown theme mode \"%1\": %2" ).arg( mode, gui.themeModes().join( QStringLiteral( ", " ) ) ), CommandReplyCode::InvalidValue );
    return makeOk();
  } );
}

QJsonObject ConsoleServer::handleGuiSetTextSize( const QJsonObject& request, QLocalSocket* socket )
{
  const QString size = request.value( QStringLiteral( "size" ) ).toString();
  return askGui( socket, [ size ]( ConsoleGuiInterface& gui )
  {
    if( !gui.setTextSize( size ) )
      return makeError( QStringLiteral( "unknown text size \"%1\": %2" ).arg( size, gui.textSizes().join( QStringLiteral( ", " ) ) ), CommandReplyCode::InvalidValue );
    return makeOk();
  } );
}

QJsonObject ConsoleServer::handleGuiShow( const QJsonObject& request, QLocalSocket* socket )
{
  return askGui( socket, [ request ]( ConsoleGuiInterface& gui )
  {
    const QString screen = request.value( QStringLiteral( "screen" ) ).toString();
    if( !gui.screens().contains( screen ) )
      return makeError( QStringLiteral( "unknown screen \"%1\": %2" ).arg( screen, gui.screens().join( QStringLiteral( ", " ) ) ), CommandReplyCode::InvalidValue );
#if defined( QT_NO_DEBUG )
    // **Deliberately refused, not absent**, as gui_set_console_banner: these screens' properties start a backup, try a
    // password or show a progress made up -- never in a released BeeBEEP, whoever is on its console.
    if( gui.debugBuildScreens().contains( screen ) )
      return makeError( QStringLiteral( "the screen \"%1\" is a Debug build's only: its properties act or show what is not so" ).arg( screen ),
                        CommandReplyCode::DebugBuildOnly );
#endif
    if( !gui.showScreen( screen, request ) )
      return makeError( QStringLiteral( "the screen \"%1\" could not open: its chatId or userId names nothing, a property is not one it takes, or the window cannot reach it now" ).arg( screen ), CommandReplyCode::InvalidValue );
    return makeOk();
  } );
}

QJsonObject ConsoleServer::handleGoOnline()
{
  runOnCoreThread( [ this ]() { m_core.onSystemResumed(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleRunInactiveUserCleanup()
{
  runOnCoreThread( [ this ]() { m_core.removeInactiveUsers(); m_core.sweepUnmetCardRows(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleClockStatus() const
{
  QJsonObject data;
  runOnCoreThread( [ this, &data ]()
  {
    const ClockGuard& guard = m_core.clockGuard();
    data["now"] = guard.nowUtc().toMSecsSinceEpoch();
    data["systemClock"] = guard.systemClockNow().toMSecsSinceEpoch();
    data["clamped"] = guard.isClamped();
    data["looksWrong"] = guard.looksWrong();
    data["violatedFloor"] = ClockGuard::floorToString( guard.violatedFloor() );
    data["floorValue"] = guard.violatedFloorValue().isValid() ? guard.violatedFloorValue().toMSecsSinceEpoch() : 0;
    data["buildFloor"] = guard.buildFloor().isValid() ? guard.buildFloor().toMSecsSinceEpoch() : 0;
    data["storedFloor"] = guard.storedFloor().isValid() ? guard.storedFloor().toMSecsSinceEpoch() : 0;
    data["confirmedUpTo"] = guard.confirmedUpTo().isValid() ? guard.confirmedUpTo().toMSecsSinceEpoch() : 0;
  } );
  return makeOk( data );
}

QJsonObject ConsoleServer::handleSetClockTime( const QJsonObject& request )
{
  // "timestamp" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QJsonValue raw = request.value( "timestamp" );
  QDateTime stated_now = raw.isString()
    ? QDateTime::fromString( raw.toString(), Qt::ISODateWithMs )
    : QDateTime::fromMSecsSinceEpoch( raw.toVariant().toLongLong(), QTimeZone::UTC );
  if( raw.isString() && !stated_now.isValid() )
    stated_now = QDateTime::fromString( raw.toString(), Qt::ISODate );

  if( !stated_now.isValid() )
    return makeError( QStringLiteral( "invalid timestamp -- an ISO-8601 date-time or epoch milliseconds" ), CommandReplyCode::InvalidValue );

  bool accepted = false;
  runOnCoreThread( [ this, stated_now, &accepted ]() { accepted = m_core.acceptUserClockTime( stated_now ); } );
  if( !accepted )
    return makeError( QStringLiteral( "refused -- the time given is below this build's own commit date, the one floor that is certain" ) );

  return handleClockStatus();
}

QJsonObject ConsoleServer::handleConfirmSystemClock()
{
  bool accepted = false;
  runOnCoreThread( [ this, &accepted ]() { accepted = m_core.confirmSystemClock(); } );
  if( !accepted )
    return makeError( QStringLiteral( "refused -- the machine's clock is below this build's own commit date: certainly wrong, nothing to confirm" ) );

  return handleClockStatus();
}

QJsonObject ConsoleServer::handleRunFileOfferSweep()
{
  runOnCoreThread( [ this ]() { m_core.sweepExpiredFileTransferOffers(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleRunWaitingCopiesSweep( const QJsonObject& request )
{
  const int active_days_later = request.value( "activeDaysLater" ).toInt( 0 );
  runOnCoreThread( [ this, active_days_later ]() { m_core.runWaitingCopiesSweepForTest( active_days_later ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleStartBluetoothSearch()
{
  runOnCoreThread( [ this ]() { m_core.startBluetoothSearch( SearchAskedBy::Console ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleStopBluetoothSearch()
{
  runOnCoreThread( [ this ]() { m_core.stopBluetoothSearch(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleSearchNetworkUsers( const QJsonObject& request )
{
  std::optional<SearchDistance> distance;
  if( !readSearchDistance( request, &distance ) )
    return makeError( QStringLiteral( "distance must be 0, 1 or 2" ), CommandReplyCode::InvalidValue );

  runOnCoreThread( [ this, distance ]() { m_core.searchNetworkUsers( distance ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleStartMulticastSearch()
{
  runOnCoreThread( [ this ]() { m_core.startMulticastSearch(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleStopMulticastSearch()
{
  runOnCoreThread( [ this ]() { m_core.stopMulticastSearch(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleSearchUsers( const QJsonObject& request )
{
  const bool by_network = request.value( "byNetwork" ).toBool( true );
  const bool by_bluetooth = request.value( "byBluetooth" ).toBool( false );
  const bool by_multicast = request.value( "byMulticast" ).toBool( false );
  std::optional<SearchDistance> distance;
  if( !readSearchDistance( request, &distance ) )
    return makeError( QStringLiteral( "distance must be 0, 1 or 2" ), CommandReplyCode::InvalidValue );

  runOnCoreThread( [ this, by_network, by_bluetooth, by_multicast, distance ]()
  {
    m_core.searchUsers( SearchAskedBy::Console, by_network, by_bluetooth, by_multicast, distance );
  } );
  return makeOk();
}

QJsonObject ConsoleServer::handleStopSearch()
{
  runOnCoreThread( [ this ]() { m_core.stopSearch(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleBlockAddress( const QJsonObject& request )
{
  // "host" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QString host_string = request.value( "host" ).toString();
  const QHostAddress host_address = WrittenAddress::read( host_string );

  if( host_address.isNull() )
    return makeError( QStringLiteral( "host is not a valid address" ), CommandReplyCode::InvalidValue );

  // Omitted "port" (0, NetworkAddress::isHostPortValid()'s own "not set"
  // convention) blocks the whole host, any port; a real port narrows the
  // block to that exact host:port pair -- see NetworkManager::blockAddress()'s
  // own doc comment for why.
  const quint16 port = request.contains( "port" ) ? static_cast<quint16>( request.value( "port" ).toInt() ) : 0;
  const NetworkAddress blocked_address( host_address, port );

  runOnCoreThread( [ this, blocked_address ]() { m_core.blockNetworkAddress( blocked_address ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleUnblockAddress( const QJsonObject& request )
{
  // "host" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QString host_string = request.value( "host" ).toString();
  const QHostAddress host_address = WrittenAddress::read( host_string );

  if( host_address.isNull() )
    return makeError( QStringLiteral( "host is not a valid address" ), CommandReplyCode::InvalidValue );

  const quint16 port = request.contains( "port" ) ? static_cast<quint16>( request.value( "port" ).toInt() ) : 0;
  const NetworkAddress blocked_address( host_address, port );

  runOnCoreThread( [ this, blocked_address ]() { m_core.unblockNetworkAddress( blocked_address ); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleTestConnection( const QJsonObject& request )
{
  bool parsed = false;
  HostEndpoint endpoint = HostEndpoint::fromString( request.value( "host" ).toString(), &parsed );
  if( !parsed || endpoint.port != 0 )
    return makeError( QStringLiteral( "host is neither an address nor a host name" ), CommandReplyCode::InvalidValue );
  endpoint.port = static_cast<quint16>( request.value( "port" ).toInt( 0 ) );

  QUuid test_id;
  QString refusal;
  runOnCoreThread( [ this, endpoint, &test_id, &refusal ]() { test_id = m_core.startConnectionTest( endpoint, &refusal ); } );
  if( refusal == QLatin1String( "networkNotStarted" ) )
    return makeError( QStringLiteral( "network not started" ), CommandReplyCode::NetworkNotStarted );
  if( refusal == QLatin1String( "connectionTestRunning" ) )
    return makeError( QStringLiteral( "another connection test is running" ), CommandReplyCode::ConnectionTestRunning );
  if( test_id.isNull() )
    return makeError( QStringLiteral( "host is neither an address nor a host name" ), CommandReplyCode::InvalidValue );
  return makeOk( QJsonObject{ { "testId", test_id.toString( QUuid::WithoutBraces ) } } );
}

QJsonObject ConsoleServer::handleConnectionTestStatus()
{
  QJsonObject status;
  runOnCoreThread( [ this, &status ]() { status = connectionTestToJson(); } );
  return makeOk( status );
}

QJsonObject ConsoleServer::connectionTestToJson() const
{
  const ConnectionTestRunner& runner = m_core.connectionTestRunner();
  QJsonArray steps;
  for( const ConnectionTestStep& step : runner.steps() )
  {
    steps.append( QJsonObject{ { "step", ConnectionTestStep::stepName( step.step ) },
                               { "verdict", ConnectionTestStep::verdictName( step.verdict ) },
                               { "code", step.code },
                               { "details", QJsonObject::fromVariantMap( step.details ) } } );
  }
  return QJsonObject{ { "testId", runner.testId().isNull() ? QString() : runner.testId().toString( QUuid::WithoutBraces ) },
                      { "host", runner.host() },
                      { "port", runner.port() },
                      { "running", runner.isRunning() },
                      { "cause", runner.cause() },
                      { "steps", steps } };
}

void ConsoleServer::onConnectionTestStepsChanged( const QUuid& test_id )
{
  if( test_id != m_saidConnectionTestId )
  {
    m_saidConnectionTestId = test_id;
    m_saidConnectionTestSteps.clear();
  }

  // One event per step that learned something since the last one said:
  // a script follows the test as the screen does, step by step.
  for( const ConnectionTestStep& step : m_core.connectionTestRunner().steps() )
  {
    if( step.verdict == ConnectionTestStep::Verdict::Pending )
      continue;
    const QString said = ConnectionTestStep::verdictName( step.verdict ) + QLatin1Char( '/' ) + step.code;
    const int key = static_cast<int>( step.step );
    if( m_saidConnectionTestSteps.value( key ) == said )
      continue;
    m_saidConnectionTestSteps.insert( key, said );
    broadcastEvent( ConsoleEvent::ConnectionTestStep,
                    QJsonObject{ { "testId", test_id.toString( QUuid::WithoutBraces ) },
                                 { "step", ConnectionTestStep::stepName( step.step ) },
                                 { "verdict", ConnectionTestStep::verdictName( step.verdict ) },
                                 { "code", step.code },
                                 { "details", QJsonObject::fromVariantMap( step.details ) } } );
  }
}

QJsonObject ConsoleServer::handleConnectToAddress( const QJsonObject& request )
{
  // "port" admitted from 1 to 65535 by ConsoleCommandManager::dispatch() before this handler ever runs.
  // The host alone: a port is the "port" argument's, never written into host.
  bool parsed = false;
  HostEndpoint endpoint = HostEndpoint::fromString( request.value( "host" ).toString(), &parsed );
  if( !parsed || endpoint.port != 0 )
    return makeError( QStringLiteral( "host is neither an address nor a host name" ), CommandReplyCode::InvalidValue );
  endpoint.port = static_cast<quint16>( request.value( "port" ).toInt() );

  bool asked = false;
  runOnCoreThread( [ this, endpoint, &asked ]() { asked = m_core.connectToHost( endpoint ); } );
  if( !asked )
    return makeError( QStringLiteral( "network not started" ), CommandReplyCode::NetworkNotStarted );
  return makeOk();
}

QJsonObject ConsoleServer::handleAddAddress( const QJsonObject& request )
{
  const QString address = request.value( "address" ).toString();
  const bool is_network = request.value( "network" ).toBool( AddressFieldReader::isOnlyNetwork( address ) );
  AddressFieldReader::Refusal refusal = AddressFieldReader::Refusal::None;
  runOnCoreThread( [ this, &address, is_network, &refusal ]()
  {
    refusal = m_core.addAddress( is_network ? AddressFieldReader::Kind::Network : AddressFieldReader::Kind::User, address, SearchAskedBy::Console );
  } );
  if( refusal != AddressFieldReader::Refusal::None )
    return makeError( QStringLiteral( "not added: %1" ).arg( AddressFieldReader::refusalName( refusal ) ), CommandReplyCode::InvalidValue );
  return makeOk();
}

QJsonObject ConsoleServer::handleRemoveAddress( const QJsonObject& request )
{
  QString refusal;
  const HostToContact host = HostToContact::fromLine( request.value( "line" ).toString(), &refusal );
  bool removed = false;
  if( refusal.isEmpty() )
    runOnCoreThread( [ this, &host, &removed ]() { removed = m_core.removeAddedAddress( host ); } );
  if( !removed )
    return makeError( QStringLiteral( "no added address is written so" ), CommandReplyCode::InvalidValue );
  return makeOk();
}

QJsonObject ConsoleServer::handleListAddresses() const
{
  QList<AddedAddressRow> rows;
  runOnCoreThread( [ this, &rows ]() { rows = m_core.addedAddressRows(); } );
  QJsonArray addresses;
  for( const AddedAddressRow& row : std::as_const( rows ) )
  {
    QJsonObject address{ { "line", row.host.toLine() }, { "origin", AddedAddressRow::originName( row.origin ) }, { "state", AddedAddressRow::stateName( row.state ) } };
    if( row.userId != ID_INVALID )
      address.insert( "userId", static_cast<VNumberToJson>( row.userId ) );
    if( row.state == AddedAddressRow::State::Network )
      address.insert( "onlineUsers", row.onlineUsers );
    addresses.append( address );
  }
  QJsonObject response = makeOk();
  response.insert( "data", QJsonObject{ { "addresses", addresses } } );
  return response;
}

QJsonObject ConsoleServer::handleListLinks( const QJsonObject& request ) const
{
  // "userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, &response ]()
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
    {
      response = user.isLocal() ? makeError( QStringLiteral( "the user is the local user" ), CommandReplyCode::LocalUser )
                                : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }

    const quint64 primary_link_id = m_core.primaryLinkId( user_id );
    QJsonArray links;
    for( const PeerLink& link : m_core.peerLinks( user_id ) )
    {
      QJsonObject obj;
      obj["linkId"] = QString::number( link.linkId );
      obj["class"] = PeerLink::className( link.linkClass );
      obj["interface"] = link.interfaceName;
      obj["localAddress"] = link.localAddress.toString();
      obj["remoteAddress"] = link.remoteAddress.toString();
      obj["family"] = link.isBluetooth() ? QJsonValue() : QJsonValue( link.remoteAddress.isIPv6Address() ? QStringLiteral( "IPv6" ) : QStringLiteral( "IPv4" ) );
      obj["primary"] = link.linkId == primary_link_id;
      obj["rttMs"] = link.rttMsecs < 0.0 ? QJsonValue() : QJsonValue( qRound( link.rttMsecs * 10.0 ) / 10.0 );
      links.append( obj );
    }

    QJsonObject data;
    data["links"] = links;
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleListLeases() const
{
  QJsonObject response;
  runOnCoreThread( [ this, &response ]()
  {
    const ReachabilityLeaseTable& leases = m_core.leases();
    const qint64 now_msecs = m_core.leaseClockMsecs();
    QJsonArray entries;
    for( const QUuid& uuid : leases.uuids() )
    {
      QJsonArray claims;
      for( const LeaseClaim& claim : leases.claims( uuid ) )
      {
        QJsonObject obj;
        obj["source"] = LeaseClaim::sourceName( claim.source );
        obj["address"] = claim.address.toString();
        if( claim.source == LeaseClaim::Source::Broadcast )
        {
          obj["interfaceIndex"] = claim.interfaceIndex;
          obj["expiresInSecs"] = static_cast<double>( claim.expiresAtMsecs - now_msecs ) / 1000.0;
          obj["stretchPercent"] = claim.stretchPercent;
        }
        else if( claim.source == LeaseClaim::Source::Nearby )
        {
          // A device that puts no beacon id on the air is known by its address instead.
          if( BluetoothBeaconMap::isDeviceKey( claim.beaconKey ) )
            obj["deviceKey"] = QString::fromUtf8( claim.beaconKey );
          else
            obj["beaconId"] = QString::fromLatin1( claim.beaconKey.toHex() );
          obj["rssi"] = claim.rssi;
          obj["expiresInSecs"] = static_cast<double>( claim.expiresAtMsecs - now_msecs ) / 1000.0;
        }
        else if( claim.source == LeaseClaim::Source::Mesh )
        {
          obj["hops"] = claim.meshHops;
          obj["expiresInSecs"] = static_cast<double>( claim.expiresAtMsecs - now_msecs ) / 1000.0;
        }
        else
        {
          obj["linkId"] = QString::number( claim.linkId );
        }
        claims.append( obj );
      }

      const User user = m_core.userManager().findUserByUuid( uuid );
      QJsonObject entry;
      entry["uuid"] = uuid.toString( QUuid::WithoutBraces );
      entry["userId"] = user.isValid() ? QJsonValue( static_cast<VNumberToJson>( user.id() ) ) : QJsonValue();
      // The versions its binding told on a link: an Announce carries none.
      const AnnounceBindingTable& bindings = m_core.announceBindings();
      entry["announceIds"] = static_cast<int>( bindings.idsOf( uuid ).size() );
      const QDateTime profile_version = bindings.profileVersion( uuid );
      entry["profileVersion"] = profile_version.isValid() ? QJsonValue( profile_version.toMSecsSinceEpoch() ) : QJsonValue();
      const QDateTime avatar_version = bindings.avatarVersion( uuid );
      entry["avatarVersion"] = avatar_version.isValid() ? QJsonValue( avatar_version.toMSecsSinceEpoch() ) : QJsonValue();
      entry["claims"] = claims;
      entries.append( entry );
    }

    QJsonObject data;
    data["leases"] = entries;
    response = makeOk( data );
  } );
  return response;
}

QJsonObject ConsoleServer::handleNetworkStats( const QJsonObject& request ) const
{
  QJsonObject data;
  const bool reset_after = request.value( "reset" ).toBool( false );

  runOnCoreThread( [ this, reset_after, &data ]()
  {
    data = NetworkStatsJson::of( m_core );
    if( reset_after )
      m_core.networkStats().reset();
  } );

  return makeOk( data );
}

QJsonObject ConsoleServer::handleMeshStats( const QJsonObject& request ) const
{
  const bool reset_after = request.value( "reset" ).toBool( false );
  // Atomic counters, written on the Bluetooth thread: read here directly.
  MeshStats& stats = m_core.meshStats();
  const QJsonObject data = MeshStatsJson::of( stats );
  if( reset_after )
    stats.reset();
  return makeOk( data );
}

QJsonObject ConsoleServer::handleMakeSupportFile() const
{
  SupportFacts facts;
  runOnCoreThread( [ this, &facts ]() { facts = SupportFacts::fromCore( m_core ); } );
  // The files are read and the zip written on the console's thread, not inside Core's turn: a week of logs takes a while.
  QString error_text;
  const QString path = SupportFile::write( facts, &error_text );
  if( path.isEmpty() )
    return makeError( QStringLiteral( "the support file could not be written: %1" ).arg( error_text ) );
  return makeOk( QJsonObject{ { "path", path } } );
}

QJsonObject ConsoleServer::handleCloseLink( const QJsonObject& request )
{
  // "linkId" admitted as decimal digits by ConsoleCommandManager::dispatch(): only a value past quint64 is left to refuse.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  bool ok = false;
  const quint64 link_id = request.value( "linkId" ).toString().toULongLong( &ok );
  if( !ok )
    return makeError( QStringLiteral( "linkId must be a decimal string, as returned by list_links" ), CommandReplyCode::InvalidValue );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, link_id, &response ]()
  {
    const QList<PeerLink> links = m_core.peerLinks( user_id );
    if( std::ranges::none_of( links, [ link_id ]( const PeerLink& link ) { return link.linkId == link_id; } ) )
    {
      response = makeError( QStringLiteral( "no such link to that user" ) );
      return;
    }

    m_core.closePeerLink( user_id, link_id );
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleSendPeerCheck( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as send_mesh_frame: a hint with none
  // of its guards names a silence this node never saw -- a released BeeBEEP
  // asks a peer to check another only when its own probe found one silent.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "sending a check hint on request is a Debug build's only: a released BeeBEEP asks a peer to check another only after its own probe found it silent" ), CommandReplyCode::DebugBuildOnly );
#else
  // Presence of all three already validated by ConsoleCommandManager::dispatch().
  const VNumber recipient_id = jsonToVNumber( request.value( "toUserId" ) );
  const VNumber suspect_id = jsonToVNumber( request.value( "userId" ) );
  const QUuid group_uuid = QUuid::fromString( request.value( "groupUuid" ).toString() ); // admitted as a non-null uuid by dispatch()

  QJsonObject response;
  runOnCoreThread( [ this, recipient_id, suspect_id, &group_uuid, &response ]()
  {
    response = m_core.sendPeerCheck( recipient_id, suspect_id, group_uuid ) ? makeOk()
                                                                          : makeError( QStringLiteral( "unknown suspect, or the recipient is not online over a native link" ) );
  } );
  return response;
#endif
}

QJsonObject ConsoleServer::handleSendUnknownType( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as send_mesh_frame: a released
  // BeeBEEP puts on the wire only the types it knows.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "sending an unknown type on request is a Debug build's only: a released BeeBEEP sends only the types it knows" ), CommandReplyCode::DebugBuildOnly );
#else
  // Presence of both already validated by ConsoleCommandManager::dispatch().
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const qint32 raw_type = request.value( "type" ).toInt( -1 );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, raw_type, &response ]()
  {
    response = m_core.sendUnknownTypeForTest( user_id, raw_type ) ? makeOk()
                                                                   : makeError( QStringLiteral( "unknown userId, or a type this build knows" ) );
  } );
  return response;
#endif
}

QJsonObject ConsoleServer::handleNoteNearby( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**: a released BeeBEEP says "nearby"
  // only for what its radio heard, and the program asking learns why.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "noting a Bluetooth hearing is a Debug build's only: a released BeeBEEP marks nearby only who its radio heard" ), CommandReplyCode::DebugBuildOnly );
#else
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, &response ]()
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
    {
      response = user.isLocal() ? makeError( QStringLiteral( "the user is the local user" ), CommandReplyCode::LocalUser )
                                : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    m_core.onBluetoothNearbyHeard( user.privateUuid(), QByteArrayLiteral( "console" ), 0 );
    response = makeOk();
  } );
  return response;
#endif
}

QJsonObject ConsoleServer::handleChatDraft( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: what a person is
  // still writing is theirs, and a released BeeBEEP never tells it.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "a chat's draft is a Debug build's only: a released BeeBEEP never tells what is still being written" ), CommandReplyCode::DebugBuildOnly );
#else
  const VNumber chat_id = jsonToVNumber( request.value( "chatId" ) );
  QString text;
  runOnCoreThread( [ this, chat_id, &request, &text ]()
  {
    if( request.contains( "text" ) )
      m_core.setChatDraft( chat_id, request.value( "text" ).toString(), QUuid() );
    text = m_core.chatDraft( chat_id ).text;
  } );
  QJsonObject data;
  data["text"] = text;
  return makeOk( data );
#endif
}

QJsonObject ConsoleServer::handleNoteDataFolderNotPrivate()
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP says its folder is not private only when the start found it so.
  return makeError( QStringLiteral( "noting the data folder as not private is a Debug build's only: a released BeeBEEP says it only when its start found it so" ), CommandReplyCode::DebugBuildOnly );
#else
  runOnCoreThread( [ this ]() { m_core.reportDataFolderPrivate( false ); } );
  return makeOk();
#endif
}

QJsonObject ConsoleServer::handleNoteMasterWithoutKeyring()
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP says it has no keyring only when its start found none.
  return makeError( QStringLiteral( "noting the master secret as kept without a keyring is a Debug build's only: a released BeeBEEP says it only when its start found no keyring" ), CommandReplyCode::DebugBuildOnly );
#else
  runOnCoreThread( [ this ]() { m_core.reportMasterWithoutKeyring( true ); } );
  return makeOk();
#endif
}

QJsonObject ConsoleServer::handleNoteNewerVersion( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP hears of a newer version only from the signed file.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "noting a newer version is a Debug build's only: a released BeeBEEP hears of one only from the signed file" ), CommandReplyCode::DebugBuildOnly );
#else
  const QString version = request.value( "version" ).toString();
  const QString page = request.value( "page" ).toString();
  runOnCoreThread( [ this, version, page ]() { m_core.noteNewerVersion( version, page ); } );
  return makeOk();
#endif
}

QJsonObject ConsoleServer::handleCheckUpdatesNow()
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP reaches the site on its own time only.
  return makeError( QStringLiteral( "checking now is a Debug build's only: a released BeeBEEP checks on its own time" ), CommandReplyCode::DebugBuildOnly );
#else
  runOnCoreThread( [ this ]() { m_core.updateChecker().checkNow(); } );
  return makeOk();
#endif
}

QJsonObject ConsoleServer::handleNoteBluetoothLink( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP is online over Bluetooth only through a link its radio opened.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "noting a Bluetooth link is a Debug build's only: a released BeeBEEP links over Bluetooth only through its radio" ), CommandReplyCode::DebugBuildOnly );
#else
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, &response ]()
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
    {
      response = user.isLocal() ? makeError( QStringLiteral( "the user is the local user" ), CommandReplyCode::LocalUser )
                                : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    // An id no manager mints (they count up from 1), one per user: a second call finds it.
    PeerLink link;
    link.linkId = c_consoleBluetoothLinkIdBase + user_id;
    link.linkClass = PeerLink::Class::Bluetooth;
    link.staticKey = user.e2ePublicKey();
    if( std::ranges::none_of( m_core.peerLinks( user_id ), [ &link ]( const PeerLink& known ) { return known.linkId == link.linkId; } ) )
    {
      m_core.onPeerLinkUp( user_id, link );
      m_core.onBluetoothPeerConnected( user_id );
    }
    response = makeOk();
  } );
  return response;
#endif
}

QJsonObject ConsoleServer::handleSendMeshText( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP chooses the mesh only when nothing else reaches the contact.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "forcing the Bluetooth mesh is a Debug build's only: a released BeeBEEP takes it only when nothing else reaches the contact" ), CommandReplyCode::DebugBuildOnly );
#else
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const QString text = request.value( "text" ).toString();

  QJsonObject response;
  runOnCoreThread( [ this, user_id, &text, &response ]()
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
    {
      response = user.isLocal() ? makeError( QStringLiteral( "the user is the local user" ), CommandReplyCode::LocalUser )
                                : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    const ChatMessage message = m_core.sendChatMessageOverMesh( user_id, text );
    response = message.isValid() ? makeOk( QJsonObject{ { "messageUuid", message.messageUuid().toString( QUuid::WithoutBraces ) } } )
                                 : makeError( QStringLiteral( "the mesh cannot carry it: no pinned key of theirs, no compact id, an empty text or one over 1362 bytes" ) );
  } );
  return response;
#endif
}

QJsonObject ConsoleServer::handleSendPublicAnnouncement( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**: who may announce to strangers is
  // decided later (authorised venues); a released BeeBEEP sends none.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "sending a venue's announcement is a Debug build's only: a released BeeBEEP sends none" ), CommandReplyCode::DebugBuildOnly );
#else
  const QString venue_name = request.value( "name" ).toString();
  const QString text = request.value( "text" ).toString();
  const quint16 valid_secs = static_cast<quint16>( request.contains( "validSecs" ) ? request.value( "validSecs" ).toInt() : 3600 );
  const QString seed_hex = request.value( "venueSeed" ).toString();
  const QByteArray venue_seed = QByteArray::fromHex( seed_hex.toLatin1() );
  if( !seed_hex.isEmpty() && venue_seed.size() != 32 )
    return makeError( QStringLiteral( "venueSeed must be 32 bytes in hex" ), CommandReplyCode::InvalidValue );

  QUuid uuid;
  runOnCoreThread( [ this, &venue_name, &text, valid_secs, &venue_seed, &uuid ]() { uuid = m_core.sendDebugPublicAnnouncement( venue_name, text, valid_secs, venue_seed ); } );
  return uuid.isNull() ? makeError( QStringLiteral( "not sent: an empty text or one over 269 bytes, a name over 40 bytes" ), CommandReplyCode::InvalidValue )
                       : makeOk( QJsonObject{ { "messageUuid", uuid.toString( QUuid::WithoutBraces ) } } );
#endif
}

QJsonObject ConsoleServer::handleNotePublicRow( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP shows only what came over its own radio.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "noting a row of the square is a Debug build's only: a released BeeBEEP shows only what its radio heard" ), CommandReplyCode::DebugBuildOnly );
#else
  const QString kind = request.value( "kind" ).toString();
  const QString name = request.value( "name" ).toString();
  const QString text = request.value( "text" ).toString();
  const QString seed_hex = request.value( "keySeed" ).toString();
  const QByteArray key_seed = QByteArray::fromHex( seed_hex.toLatin1() );
  if( !seed_hex.isEmpty() && key_seed.size() != 32 )
    return makeError( QStringLiteral( "keySeed must be 32 bytes in hex" ), CommandReplyCode::InvalidValue );
  QUuid uuid;
  runOnCoreThread( [ this, &kind, &name, &text, &key_seed, &uuid ]() { uuid = m_core.noteDebugPublicRow( kind, name, text, key_seed ); } );
  return uuid.isNull() ? makeError( QStringLiteral( "not noted: the packet could not be made" ), CommandReplyCode::InvalidValue )
                       : makeOk( QJsonObject{ { "messageUuid", uuid.toString( QUuid::WithoutBraces ) } } );
#endif
}

QJsonObject ConsoleServer::handleSendSos( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**: the "Ask for help" button, with
  // its repeats and its cancel, is what sends one, and it is designed later.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "sending a call for help on request is a Debug build's only: a released BeeBEEP will send one from its own button" ), CommandReplyCode::DebugBuildOnly );
#else
  const QString text = request.value( "text" ).toString();
  QUuid uuid;
  runOnCoreThread( [ this, &text, &uuid ]() { uuid = m_core.sendDebugCallForHelp( text ); } );
  return uuid.isNull() ? makeError( QStringLiteral( "not sent: an empty text or one over 200 bytes" ), CommandReplyCode::InvalidValue )
                       : makeOk( QJsonObject{ { "messageUuid", uuid.toString( QUuid::WithoutBraces ) } } );
#endif
}

QJsonObject ConsoleServer::handleSendMeshFrame( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released
  // BeeBEEP puts on the mesh only what its own traffic needs.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "sending a mesh frame on request is a Debug build's only: a released BeeBEEP puts on the mesh only its own traffic" ), CommandReplyCode::DebugBuildOnly );
#else
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  const int frame_bytes = request.value( "bytes" ).toInt();

  QJsonObject response;
  runOnCoreThread( [ this, user_id, frame_bytes, &response ]()
  {
    response = m_core.sendMeshFrameForTest( user_id, frame_bytes ) ? makeOk()
                                                                    : makeError( QStringLiteral( "userId has no Bluetooth link up" ) );
  } );
  return response;
#endif
}

QJsonObject ConsoleServer::handleForceMeshOrder( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**: a released BeeBEEP's mesh follows its beacon ids alone.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "forcing the mesh's order is a Debug build's only: a released BeeBEEP follows its beacon ids" ), CommandReplyCode::DebugBuildOnly );
#else
  const QString order = request.value( "order" ).toString();
  const int value = order == QLatin1String( "below" ) ? -1 : order == QLatin1String( "above" ) ? 1 : 0;
  runOnCoreThread( [ this, value ]() { m_core.forceBluetoothMeshOrderForTest( value ); } );
  return makeOk( QJsonObject{ { "order", order } } );
#endif
}

QJsonObject ConsoleServer::handleCrashNow( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as note_nearby: a released BeeBEEP never ends itself on request.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "crashing on request is a Debug build's only: a released BeeBEEP never ends itself on request" ), CommandReplyCode::DebugBuildOnly );
#else
  // After the answer: the caller must learn the command was taken before the pipe breaks. The line first: a death
  // on request must read as one in the log, never as a crash nobody asked for.
  const QString kind = request.value( "kind" ).toString();
  qCWarning( lcApp ).noquote() << objectName() << QStringLiteral( "crash_now %1: ending this process in %2 ms" ).arg( kind ).arg( c_crashNowDelayMsecs );
  QTimer::singleShot( c_crashNowDelayMsecs, this, [ kind ]() { DeliberateCrash::now( kind ); } );
  return makeOk();
#endif
}

QJsonObject ConsoleServer::handleMakeCrashFile( const QJsonObject& request ) const
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as crash_now: in a released BeeBEEP this file is made by Send alone, when the
  // person asks for it.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "making a crash file on request is a Debug build's only: in a released BeeBEEP Send makes it" ), CommandReplyCode::DebugBuildOnly );
#else
  SupportFacts facts;
  runOnCoreThread( [ this, &facts ]() { facts = SupportFacts::fromCore( m_core ); } );
  QString error_text;
  const QString path = SupportFile::writeCrashFile( facts, request.value( "report" ).toString(), &error_text );
  if( path.isEmpty() )
    return makeError( QStringLiteral( "the crash file could not be written: %1" ).arg( error_text ) );
  return makeOk( QJsonObject{ { "path", path } } );
#endif
}

QJsonObject ConsoleServer::handleDieAfterReceiveCheckpoint( const QJsonObject& request )
{
#if defined( QT_NO_DEBUG )
  // **Deliberately refused, not absent**, as crash_now: a released BeeBEEP never ends itself on request, not even under --console-debug.
  Q_UNUSED( request )
  return makeError( QStringLiteral( "crashing on request is a Debug build's only: a released BeeBEEP never ends itself on request" ), CommandReplyCode::DebugBuildOnly );
#else
  const QUuid message_id = QUuid::fromString( request.value( "messageUuid" ).toString() );
  runOnCoreThread( [ this, &message_id ]() { m_core.dieAfterReceiveCheckpointForTest( message_id ); } );
  return makeOk();
#endif
}

QJsonObject ConsoleServer::handleConfirmKeyChange( const QJsonObject& request )
{
  // "userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, &response ]()
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
    {
      response = user.isLocal() ? makeError( QStringLiteral( "the user is the local user" ), CommandReplyCode::LocalUser )
                                : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }
    response = makeOk( QJsonObject{ { "changed", m_core.confirmE2EKeyChange( user_id ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleBlockUser( const QJsonObject& request )
{
  // "userId" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const VNumber user_id = jsonToVNumber( request.value( "userId" ) );
  Core::BlockOptions options;
  options.setFlag( Core::BlockOption::EmptyKeptData, request.value( "emptyData" ).toBool() );
  options.setFlag( Core::BlockOption::RemoveFromGroups, request.value( "removeFromGroups" ).toBool() );

  QJsonObject response;
  runOnCoreThread( [ this, user_id, options, &response ]()
  {
    const User user = m_core.userManager().findUser( user_id );
    if( !user.isValid() || user.isLocal() )
    {
      response = user.isLocal() ? makeError( QStringLiteral( "the user is the local user" ), CommandReplyCode::LocalUser )
                                : makeError( QStringLiteral( "user not found" ), CommandReplyCode::UserNotFound );
      return;
    }

    m_core.blockUser( user_id, options );
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleUnblockUser( const QJsonObject& request )
{
  // "userUuid" admitted as a non-null uuid by ConsoleCommandManager::dispatch() before this handler ever runs.
  const QUuid user_uuid( request.value( "userUuid" ).toString() );

  QJsonObject response;
  runOnCoreThread( [ this, user_uuid, &response ]()
  {
    if( !m_core.isUserBlocked( user_uuid ) )
    {
      response = makeError( QStringLiteral( "userUuid does not name a currently blocked peer" ) );
      return;
    }

    m_core.unblockUser( user_uuid );
    response = makeOk();
  } );
  return response;
}

QJsonObject ConsoleServer::handleListBlockedUsers() const
{
  QJsonArray blocked_users;
  runOnCoreThread( [ this, &blocked_users ]()
  {
    for( const BlockedUser& blocked_user : m_core.blockedUsers() )
      blocked_users.append( blockedUserToJson( blocked_user ) );
  } );

  QJsonObject data;
  data["blockedUsers"] = blocked_users;
  return makeOk( data );
}

QJsonObject ConsoleServer::handleHelp( const QJsonObject& request, QLocalSocket* socket ) const
{
  const int held = static_cast<int>( scopeOf( socket ) );
  if( !request.contains( "command" ) )
  {
    QJsonObject data = m_commandManager.describeAll( held );
    // The events this connection can hear, from the one table (ConsoleEventWords).
    QJsonArray events;
    for( int value = 0; value < static_cast<int>( ConsoleEvent::NumConsoleEvents ); ++value )
    {
      const ConsoleEvent console_event = static_cast<ConsoleEvent>( value );
      const ConsoleScope event_scope = ConsoleEventWords::eventScope( console_event );
      if( static_cast<int>( event_scope ) <= held )
        events.append( QJsonObject{ { "name", ConsoleEventWords::eventWord( console_event ) }, { "scope", ConsoleScopeWords::scopeWord( event_scope ) } } );
    }
    data["events"] = events;
    data["codes"] = QJsonArray::fromStringList( CommandReplyCodeWords::allCodeWords() ); // every code a reply may carry, at every scope
    return makeOk( data );
  }

  const QString command = request.value( "command" ).toString();
  const QJsonObject descriptor = m_commandManager.describe( command, held );
  return descriptor.contains( "error" ) ? descriptor : makeOk( descriptor );
}

QJsonObject ConsoleServer::handleSetParameter( const QJsonObject& request )
{
  // "param"/"value" presence already validated by ConsoleCommandManager::dispatch().
  const QString param = request.value( "param" ).toString();
  const QJsonValue raw_value = request.value( "value" );
  // A JSON number and its own text form are both accepted: a shell caller
  // types text, a script sends a number, and neither should have to know.
  const QString value = raw_value.isDouble() ? QString::number( static_cast<qint64>( raw_value.toDouble() ) ) : raw_value.toString();

  QJsonObject response;
  runOnCoreThread( [ this, &param, &value, &response ]()
  {
    QString error;
    if( !m_core.setNamedParameter( param, value, &error ) )
    {
      response = makeError( error );
      return;
    }

    response = makeOk( QJsonObject{ { "parameters", NetworkStatsJson::scalingParameters( m_core ) } } );
  } );
  return response;
}

QJsonObject ConsoleServer::handleSetStatus( const QJsonObject& request )
{
  const QString status = request.value( "status" ).toString();
  if( status == QLatin1String( "busy" ) )
  {
    if( !request.contains( "minutes" ) )
      return makeError( QStringLiteral( "busy needs minutes" ), CommandReplyCode::InvalidValue );
    const qint64 secs = static_cast<qint64>( request.value( "minutes" ).toInt() ) * 60;
    runOnCoreThread( [ this, secs ]() { m_core.setOwnPresence( PresenceStatus::Busy, secs ); } );
  }
  else if( status == QLatin1String( "away" ) )
    runOnCoreThread( [ this ]() { m_core.setOwnIdle( true ); } );
  else
    runOnCoreThread( [ this ]()
    {
      m_core.setOwnIdle( false );
      m_core.setOwnPresence( PresenceStatus::Available );
    } );
  return makeOk();
}

QJsonObject ConsoleServer::handleSet( const QJsonObject& request, QLocalSocket* socket )
{
  // "param"/"value" presence checked, and value admitted in its canonical
  // form ("on"/"off", "everyone"/"contactsonly", a JSON number) by
  // ConsoleCommandManager::dispatch() from set's own valuesBy: nothing is
  // left here but applying it.
  const QString param = request.value( "param" ).toString();
  const QJsonValue value = request.value( "value" );
  const bool on = value.toString() == QLatin1String( "on" );

  if( param == QLatin1String( "notifications" ) )
    return on ? handleSubscribe( QJsonObject(), socket ) : handleUnsubscribe( socket );

  if( param == QLatin1String( "shareProfileWith" ) )
  {
    const bool contacts_only = value.toString() == QLatin1String( "contactsonly" );
    runOnCoreThread( [ this, contacts_only ]() { m_core.setProfileShareContactsOnly( contacts_only ); } );
    return makeOk();
  }

  if( param == QLatin1String( "shareStatusWith" ) )
  {
    const bool contacts = value.toString() == QLatin1String( "contacts" );
    runOnCoreThread( [ this, contacts ]() { m_core.setStatusSharedWithContacts( contacts ); } );
    return makeOk();
  }

  if( param == QLatin1String( "awayAfterMinutes" ) )
  {
    const int minutes = value.toInt();
    runOnCoreThread( [ this, minutes ]() { m_core.setAwayAfterMinutes( minutes ); } );
    return makeOk();
  }

  if( param == QLatin1String( "bonjour" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setUseBonjour( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "useBluetooth" ) )
  {
    // Turned off by the administrator's rc, or on this system: refused, the person's choice left as it is.
    bool taken = false;
    runOnCoreThread( [ this, on, &taken ]() { taken = m_core.setBluetoothUsed( on ); } );
    return taken ? makeOk() : makeError( QStringLiteral( "Bluetooth is turned off by the administrator's beebeep.rc, or on this system" ), CommandReplyCode::BluetoothUseLocked );
  }

  if( param == QLatin1String( "preferIPv6" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setPreferIPv6( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "autoAcceptKeyChanges" ) )
  {
    // The administrator's rc may make every change wait: refused, the value left as it is.
    bool taken = false;
    runOnCoreThread( [ this, on, &taken ]() { taken = m_core.setAutoAcceptE2EKeyChanges( on ); } );
    if( taken )
      return makeOk();
    return makeError( QStringLiteral( "set by the administrator's beebeep.rc" ), CommandReplyCode::AutoAcceptKeyChangesLocked );
  }

  if( param == QLatin1String( "alwaysDeleteSecurely" ) )
  {
    // The administrator's rc may hold it: refused, the value left as it is.
    bool taken = false;
    runOnCoreThread( [ this, on, &taken ]() { taken = m_core.setDeletesSecurely( on ); } );
    if( taken )
      return makeOk();
    return makeError( QStringLiteral( "set by the administrator's beebeep.rc" ), CommandReplyCode::SecureDeleteLocked );
  }

  if( param == QLatin1String( "notificationsEnabled" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setNotificationsEnabled( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "notificationSound" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setNotificationSoundEnabled( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "beepSound" ) )
  {
    const QString sound = value.toString();
    runOnCoreThread( [ this, sound ]() { static_cast<void>( m_core.setBeepSound( sound ) ); } );
    return makeOk();
  }

  if( param == QLatin1String( "hearPeopleNearbyOverBluetooth" ) || param == QLatin1String( "showBusinessesAnnouncements" ) )
  {
    // The administrator's rc may hold it: refused, the value left as it is.
    const bool people = param == QLatin1String( "hearPeopleNearbyOverBluetooth" );
    bool taken = false;
    runOnCoreThread( [ this, on, people, &taken ]() { taken = people ? m_core.setHearsPeopleNearbyOverBluetooth( on ) : m_core.setShowsBusinessesAnnouncements( on ); } );
    if( taken )
      return makeOk();
    return makeError( QStringLiteral( "set by the administrator's beebeep.rc" ), CommandReplyCode::PublicAnnouncementsLocked );
  }

  if( param == QLatin1String( "earlierBeepsOverBluetooth" ) )
  {
    const int beeps = value.toVariant().toInt();
    if( beeps != 0 && beeps != 5 && beeps != 10 && beeps != 20 )
      return makeError( QStringLiteral( "earlierBeepsOverBluetooth is 0, 5, 10 or 20" ), CommandReplyCode::InvalidValue );
    // The administrator's rc may hold it: refused, the value left as it is.
    bool taken = false;
    runOnCoreThread( [ this, beeps, &taken ]() { taken = m_core.setEarlierBeepsOverBluetooth( beeps ); } );
    if( taken )
      return makeOk();
    return makeError( QStringLiteral( "set by the administrator's beebeep.rc" ), CommandReplyCode::PublicAnnouncementsLocked );
  }

  if( param == QLatin1String( "newMessagesBar" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setNewMessagesBarEnabled( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "showWindow" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setWindowShownOnMessage( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "textSize" ) || param == QLatin1String( "alwaysShowSearch" ) || param == QLatin1String( "compactList" ) || param == QLatin1String( "showDeviceNames" ) )
    return setViewSetting( param, value.toString(), socket );

  if( param == QLatin1String( "flashWindow" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setWindowAlertEnabled( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "dropGroupInvitationsFromNonContacts" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setDropGroupInvitationsFromNonContacts( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "acceptGroupInvitationsFromContacts" ) )
  {
    runOnCoreThread( [ this, on ]() { m_core.setAcceptGroupInvitationsFromContacts( on ); } );
    return makeOk();
  }

  if( param == QLatin1String( "inactiveUserDays" ) )
  {
    const int days = static_cast<int>( value.toInteger() );
    runOnCoreThread( [ this, days ]() { m_core.setInactiveUserDays( days ); } );
    return makeOk();
  }

  if( param == QLatin1String( "autoAcceptMaxSizeMiB" ) )
  {
    const int size_mib = static_cast<int>( value.toInteger() );
    runOnCoreThread( [ this, size_mib ]() { m_core.setAutoAcceptMaxSizeMiB( size_mib ); } );
    return makeOk();
  }

  // Unreachable: param's own enum admitted it, and a unit test keeps that enum,
  // valueScopes and valuesBy equal -- a param added to the enum without a branch
  // here is that test's failure. Never an abort: a live debug build keeps running.
  qCWarning( lcApp ) << qPrintable( objectName() ) << "has no set branch for param" << param << "-- its enum and handleSet() disagree";
  return makeError( QStringLiteral( "internal error: set has no branch for %1" ).arg( param ) );
}

QJsonObject ConsoleServer::setViewSetting( const QString& param, const QString& value, QLocalSocket* socket )
{
  return askGui( socket, [ param, value ]( ConsoleGuiInterface& gui )
  {
    const bool on = value == QLatin1String( "on" );
    if( param == QLatin1String( "textSize" ) )
    {
      if( !gui.setTextSize( value.toLower() ) ) // gui_set_text_size's spelling
        return makeError( QStringLiteral( "unknown text size \"%1\": %2" ).arg( value, gui.textSizes().join( QStringLiteral( ", " ) ) ), CommandReplyCode::InvalidValue );
    }
    else if( param == QLatin1String( "alwaysShowSearch" ) )
      gui.setAlwaysShowSearch( on );
    else if( param == QLatin1String( "compactList" ) )
      gui.setCompactList( on );
    else
      gui.setShowDeviceNames( on );
    return makeOk();
  } );
}

QJsonObject ConsoleServer::handleAuth( const QJsonObject& request, QLocalSocket* socket )
{
  if( m_config.passwords.isEmpty() )
    return makeError( QStringLiteral( "no password configured" ), CommandReplyCode::NoPasswordConfigured );

  // "password" presence already validated by ConsoleCommandManager::dispatch() before this handler ever runs.
  const ConsoleScope role = m_config.passwords.scopeFor( request.value( "password" ).toString() );
  if( role != ConsoleScope::None )
  {
    const ConsoleScope granted = std::min( role, m_config.maxScope );
    m_clientScopes.insert( socket, granted );
    m_failedAuthAttempts.remove( socket );
    m_authPause.succeeded();
    reportConnectionChanges();
    return makeOk( QJsonObject{ { "scope", ConsoleScopeWords::scopeWord( granted ) }, { "capped", granted != role } } );
  }

  if( m_authPause.missed( m_authClock.elapsed() ) )
    qCWarning( lcApp ) << qPrintable( objectName() ) << "a wrong password -- every connection's next one waits, from" << m_authPause.firstPauseMs()
                       << "ms doubling up to" << m_authPause.maxPauseMs() << "ms, until a right one";
  const int attempts = ++m_failedAuthAttempts[ socket ];
  if( attempts >= c_maxFailedAuthAttempts )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "client exceeded the maximum number of failed authentication attempts -- disconnecting";
    QTimer::singleShot( 0, socket, [ socket ]() { socket->disconnectFromServer(); } );
  }

  return makeError( QStringLiteral( "invalid password" ), CommandReplyCode::InvalidPassword );
}

QJsonObject ConsoleServer::handleSubscribe( const QJsonObject& request, QLocalSocket* socket )
{
  if( !request.contains( "events" ) )
  {
    m_eventFilters.remove( socket );
    m_subscribedClients.insert( socket );
    return makeOk();
  }

  const QJsonValue events_value = request.value( "events" ); // an array of at least one item, admitted by dispatch()

  const ConsoleScope held = scopeOf( socket );
  std::bitset<static_cast<std::size_t>( ConsoleEvent::NumConsoleEvents )> filter;
  for( const QJsonValue& name_value : events_value.toArray() )
  {
    const QString name = name_value.toString();
    ConsoleEvent console_event = ConsoleEvent::NumConsoleEvents;
    // Above the connection's scope reads as unknown, as help leaves it out.
    if( !ConsoleEventWords::eventFromWord( name, &console_event ) || ConsoleEventWords::eventScope( console_event ) > held )
      return makeError( QStringLiteral( "unknown event: %1" ).arg( name_value.isString() ? name : name_value.toVariant().toString() ), CommandReplyCode::UnknownEvent );
    filter.set( static_cast<std::size_t>( console_event ) );
  }

  m_eventFilters.insert( socket, filter );
  m_subscribedClients.insert( socket );
  return makeOk();
}

QJsonObject ConsoleServer::handleUnsubscribe( QLocalSocket* socket )
{
  m_subscribedClients.remove( socket );
  m_eventFilters.remove( socket );
  return makeOk();
}

QJsonObject ConsoleServer::handleQuit()
{
  QTimer::singleShot( 0, this, [ this ]() { emit quitRequested(); } );
  return makeOk();
}

QJsonObject ConsoleServer::handleDisconnect( QLocalSocket* socket )
{
  // socket as the receiver (not `this`) means this silently no-ops if the
  // client is already gone by the time the deferred call runs.
  QTimer::singleShot( 0, socket, [ socket ]() { socket->disconnectFromServer(); } );
  return makeOk();
}
