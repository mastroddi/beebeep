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

#ifndef MM_NETWORKCONTROLLER_H
#define MM_NETWORKCONTROLLER_H

#include "NetworkCategory.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

class CoreClient;
class QSettings;
struct JoinedNetwork;

/**
 * @class NetworkController
 * @brief The networks this installation knows, for the Networks screens, the question about a new one, and the two network bars at the top of Chats.
 *
 * A thin QML face over Core::networkClassifier() and Core's network
 * promotion API. **Deliberately no pending state of its own beyond this
 * run**: the question "where are you using BeeBEEP?" is simply about the
 * joined networks nobody classified (and that the system does not decide),
 * recomputed whenever the networks change, so answering it from anywhere
 * (the page, the Networks screen, the console) makes it disappear. Only
 * "a network stopped being private while N contacts it made are still
 * contacts" is remembered, from Core::networkPromotionsRevocable(), until
 * the user keeps or removes them; nothing is written to disk.
 *
 * Categories cross into QML as the console's words ("Unclassified",
 * "Public", "Private"); the screens translate them.
 *
 * **The question is a screen, never a bar**: the welcome's second step
 * answers it for the networks the first look finds (answerFirstRun():
 * the database, and with it the classifier, opens only once the welcome
 * is done, so the answer waits for them), a network joined later is asked
 * by a page when the window comes to the front, one page per network,
 * counted ("Network 2 of 3"). **"Later" is for this run**:
 * the networks put off are kept in memory only, so a Wi-Fi
 * dropping for a moment is not asked again while the application runs,
 * and the next start asks once more; no dot and no row lead back, Settings
 * > Networks shows a joined network nobody answered as "Not set". The rc
 * key earlier builds kept them in (`[Networks] QuestionPutOff`) is removed
 * at construction: nothing is kept that cannot be removed.
 */
class NetworkController : public QObject
{
  Q_OBJECT
  /** @brief Every known network: `{networkId, name, title, kind, range, category, decidedBySystem, decidedByRule, joined, lastSeen}` -- title, kind and range as the question shows them, for a joined one (title is the name otherwise) -- the joined ones first, then the most recently seen. */
  Q_PROPERTY( QVariantList networks READ networks NOTIFY networksChanged )
  /** @brief The joined network to ask about when the window comes to the front, `{networkId, name}`: unanswered and not put off; empty when there is none, or while the console holds the window (closeAsked()). */
  Q_PROPERTY( QVariantMap pendingQuestion READ pendingQuestion NOTIFY networksChanged )
  /** @brief The network the question page asks about now (askNext()); empty while the page is closed. */
  Q_PROPERTY( QString askedNetworkId READ askedNetworkId NOTIFY askedNetworkChanged )
  /** @brief askedNetworkId()'s name for the page: the kind's word, translated ("Wi-Fi", "Network cable"), or the system's name for another kind. */
  Q_PROPERTY( QString askedNetworkName READ askedNetworkName NOTIFY askedNetworkChanged )
  /** @brief askedNetworkId()'s kind, for its icon: "wifi", "cable" or "other". */
  Q_PROPERTY( QString askedNetworkKind READ askedNetworkKind NOTIFY askedNetworkChanged )
  /** @brief askedNetworkId()'s address range, as "192.168.1.0/24"; empty if it has none. */
  Q_PROPERTY( QString askedNetworkRange READ askedNetworkRange NOTIFY askedNetworkChanged )
  /** @brief The asked network's place in this round of questions, from 0: "Network askedIndex + 1 of askedCount". */
  Q_PROPERTY( int askedIndex READ askedIndex NOTIFY askedNetworkChanged )
  /** @brief How many networks this round asks: the unanswered ones when the page opened, plus those joined since; one answered elsewhere still counts, done. */
  Q_PROPERTY( int askedCount READ askedCount NOTIFY askedNetworkChanged )
  /** @brief For each network of the round, in order, whether it is answered: the counter's filled hexagons. */
  Q_PROPERTY( QVariantList askedDone READ askedDone NOTIFY askedNetworkChanged )
  /** @brief Whether this platform recognises the network it is on: false where the probe sees none (iOS, for now), so the welcome does not ask; on Android a Wi-Fi is recognised by its name (WifiNameAccess). */
  Q_PROPERTY( bool recognisesNetworks READ recognisesNetworks CONSTANT )
  /** @brief The firewall was read before the listen and Windows will ask about this program: the welcome says so first. */
  Q_PROPERTY( bool firewallPromptComes READ firewallPromptComes NOTIFY firewallPromptComesChanged )
  /** @brief macOS asks before an app reaches the local network (macOS 15 and later): the welcome says what to answer first. */
  Q_PROPERTY( bool localNetworkPromptComes READ localNetworkPromptComes CONSTANT )
  /** @brief A network that stopped being private with contacts it made, `{networkId, name, userCount}`; empty when there is none. */
  Q_PROPERTY( QVariantMap revocableNotice READ revocableNotice NOTIFY revocableNoticeChanged )

public:
  /**
   * @brief Constructs the controller and subscribes to Core's network signals.
   * @param core_client The published state to read and the door to act through; must outlive this controller.
   * @param settings Where earlier builds kept the networks put off, a key removed here; may be null.
   * @param parent Optional QObject parent.
   */
  explicit NetworkController( CoreClient& core_client, QSettings* settings = nullptr, QObject* parent = nullptr );

  /** @brief The networks as the system classifies them, asked by the welcome only; a test hands its own. */
  using SystemNetworkLister = std::function<QList<JoinedNetwork>()>;
  /** @brief Asks lister instead of the platform's probe (Windows' LocalNetworkProbe; none elsewhere); null: none. */
  void setSystemNetworkLister( SystemNetworkLister lister ) { m_systemNetworkLister = std::move( lister ); }

  [[nodiscard]] QVariantList networks() const;
  [[nodiscard]] QVariantMap pendingQuestion() const;
  [[nodiscard]] static bool recognisesNetworks() noexcept;
  [[nodiscard]] bool firewallPromptComes() const;
  /**
   * @brief Whether this system asks the person before an app reaches the local network: macOS 15 and later.
   *
   * **Deliberately not whether it will ask this time**: an app already
   * answered is never asked again, and no call tells the answer without
   * making the system ask -- so the welcome's line says "if".
   */
  [[nodiscard]] static bool localNetworkPromptComes() noexcept;
  [[nodiscard]] const QString& askedNetworkId() const noexcept { return m_askedNetworkId; }
  [[nodiscard]] QString askedNetworkName() const;
  [[nodiscard]] QString askedNetworkKind() const;
  [[nodiscard]] QString askedNetworkRange() const;
  [[nodiscard]] int askedIndex() const;
  [[nodiscard]] int askedCount() const noexcept { return static_cast<int>( m_round.size() ); }
  [[nodiscard]] QVariantList askedDone() const;
  [[nodiscard]] QVariantMap revocableNotice() const;

  /** @brief Returns one network in networks()'s shape; empty if network_id is unknown. */
  [[nodiscard]] Q_INVOKABLE QVariantMap network( const QString& network_id ) const;

  /**
   * @brief The networks the welcome's second step shows, `{name, kind, range, count, answeredBySystem}`: firstLookOf() on this machine's interfaces now.
   *
   * `answeredBySystem` is answeredBySystem() on the system's own list
   * (setSystemNetworkLister()): true, the welcome has no second step.
   *
   * **Deliberately read here, from the interfaces**: the classifier waits
   * for the database, which opens only once the welcome is done, so it
   * has seen no network yet. What is shown is only a name for the place;
   * the answer goes to the networks the classifier's first look finds
   * (answerFirstRun()).
   */
  [[nodiscard]] Q_INVOKABLE QVariantMap firstLook() const;

  /**
   * @brief What the welcome says about networks: one name for them all, the first one's kind, its range when it is the only one, how many.
   *
   * Link-local-only networks are left out (never asked). A Wi-Fi and a
   * cable read "Wi-Fi and network cable"; two of a kind are named once;
   * more kinds, "Wi-Fi and 2 more". An empty name for none.
   */
  [[nodiscard]] static QVariantMap firstLookOf( const QList<JoinedNetwork>& networks );

  /**
   * @brief Whether the system answered for every network the welcome would ask about: each one it calls Private (or a domain's).
   *
   * Link-local-only networks are left out, as firstLookOf() leaves them.
   * A network the system is still identifying (no networkId yet) is no
   * answer, nor is its Public, nor no network at all: then the welcome asks.
   */
  [[nodiscard]] static bool answeredBySystem( const QList<JoinedNetwork>& networks );

  /**
   * @brief Classifies network_id as "Private" or "Public" -- NetworkClassifier::setCategory(), asked of Core.
   *
   * Judged on the published rows as the classifier judges, then asked:
   * the change itself, never a row rebuilt here. Until Core's change is
   * published the network is not asked about again.
   * @return False for another word, an unknown network or one Public by rule (nothing asked).
   */
  Q_INVOKABLE bool setCategory( const QString& network_id, const QString& category );

  /** @brief The peers network_id made contacts on its own, `[{userId, displayName}]`, by name then id -- Core::usersPromotedByNetwork()'s rule on the published users. */
  [[nodiscard]] Q_INVOKABLE QVariantList promotedUsers( const QString& network_id ) const;

  /**
   * @brief Demotes the peers network_id made contacts on its own -- Core::revertNetworkPromotions() -- and clears a notice about that network.
   * networksChanged() follows once Core has demoted them.
   */
  Q_INVOKABLE void revertPromotions( const QString& network_id );

  /** @brief The translated word for a category as networks() spells it: "Private", "Public", or "Not set" for "Unclassified". */
  [[nodiscard]] Q_INVOKABLE QString categoryTitle( const QString& category ) const;

  /** @brief Hides revocableNotice() for this session: the user keeps those contacts. */
  Q_INVOKABLE void dismissRevocableNotice();

  /**
   * @brief The welcome's answer, "Private" or "Public", or "Later": applied to every unanswered network the first look of this run finds, at once if it already has.
   *
   * "Later" puts them off for this run (putOff()). Only the first look
   * that finds a network: one joined later is asked on its own.
   * @return False for another word.
   */
  Q_INVOKABLE bool answerFirstRun( const QString& category );

  /** @brief Reads the firewall once though nothing listens yet (CoreClient::readFirewallBeforeListening()), for firewallPromptComes. */
  Q_INVOKABLE void readFirewallBeforeListening();

  /** @brief "Later" for network_id: no longer asked for the rest of this run, unless answered meanwhile. */
  Q_INVOKABLE void putOff( const QString& network_id );

  /**
   * @brief Opens the question page on the next network to ask about, or closes it when there is none.
   *
   * Opening starts a round: the unanswered joined networks not put off, in
   * the order the system lists them, counted by askedIndex()/askedCount().
   * Each answer moves on to the next of the round (one joined meanwhile
   * joins it at the end); after the last the page closes and
   * questionsAnswered() says how many the page set.
   */
  Q_INVOKABLE void askNext();

  /** @brief The page's answer, "Private" or "Public", for askedNetworkId(); then the next network, or the page closes. */
  Q_INVOKABLE void answerAsked( const QString& category );

  /** @brief The page's "Later" -- its Back too: every network of the round still unanswered put off for this run, and the page closes. */
  Q_INVOKABLE void putOffAsked();

  /**
   * @brief Closes the page with nothing decided: another screen asked for by name (the console's gui_show).
   *
   * **And the window come to the front no longer asks, for the rest of the
   * run** (pendingQuestion() stays empty): the console drives the screens
   * one after the other, and the page would come back over the next one at
   * each activation. Only the console calls this; its "network-question"
   * still opens the page (askNext()).
   */
  Q_INVOKABLE void closeAsked();

signals:
  void networksChanged();
  void firewallPromptComesChanged();
  void revocableNoticeChanged();
  void askedNetworkChanged();
  /** @brief The welcome answered, "Private", "Public" or "Later" (answerFirstRun()): never when it went on with no answer. */
  void firstRunAnswered( const QString& category );

  /** @brief The page closed after its last network, count of them answered on it: the moment for "%n network(s) set". */
  void questionsAnswered( int count );

private:
  void onPromotionsRevocable( const QString& network_id, int user_count );
  /** @brief The joined networks changed: the welcome's answer applied if it waits, the round kept up to date, then networksChanged(). */
  void onJoinedNetworksChanged();
  /** @brief Whether network_id is joined, has no answer and is not being answered here: a network the question is about. */
  [[nodiscard]] bool isUnanswered( const QString& network_id ) const;
  /** @brief The joined networks with no answer, in the system's order, skipping the ones put off. */
  [[nodiscard]] QStringList unansweredNetworkIds() const;
  /** @brief The joined network network_id, or null if it is not joined. */
  [[nodiscard]] const JoinedNetwork* joinedNetwork( const QString& network_id ) const;
  /** @brief The page's name for network_id: the kind's word, translated, or the stored name for another kind. */
  [[nodiscard]] QString titleOf( const QString& network_id ) const;
  /** @brief Brings the round up to date and asks its first unanswered network; closes the page, with questionsAnswered(), when there is none. */
  void moveOn();
  /** @brief Sets askedNetworkId(), notifying on a change. */
  void setAskedNetworkId( const QString& network_id );
  void onCategoryChanged( const QString& network_id, NetworkCategory previous_category, NetworkCategory category );

  [[nodiscard]] QVariantMap networkToMap( const QString& network_id ) const;

  CoreClient& m_coreClient;
  SystemNetworkLister m_systemNetworkLister;
  QVariantMap m_revocableNotice;
  QString m_firstRunAnswer; /**< "Private" or "Public" waiting for the first look; empty once applied or when none was given. */
  QSet<QString> m_putOff;   /**< See putOff(); for this run only. */
  QSet<QString> m_answering; /**< Classified here and asked of Core, its change not published yet: never asked again meanwhile. */
  QString m_askedNetworkId; /**< See askedNetworkId(). */
  QStringList m_round;      /**< The networks of the page's round, in order: see askNext(). */
  int m_roundAnswered = 0;  /**< How many of the round the page answered: see questionsAnswered(). */
  bool m_askingSuspended = false; /**< See closeAsked(). */
};

#endif // MM_NETWORKCONTROLLER_H
