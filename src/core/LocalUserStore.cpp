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

#include "LocalUserStore.h"
#include "CircleRefusalWords.h"
#include "ColorPalette.h"
#include "LocalIdentityStore.h"
#include "Log.h"
#include "PngImage.h"
#include "TextRules.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>

namespace
{
constexpr auto c_displayNameKey = "Identity/LocalDisplayName";
constexpr auto c_proposedDisplayNameKey = "Identity/ProposedDisplayName";
constexpr auto c_directoryNameKey = "Identity/DirectoryDisplayName";
constexpr auto c_directoryNameAccountKey = "Identity/DirectoryDisplayNameAccount";
constexpr auto c_firstNameKey = "Identity/LocalFirstName";
constexpr auto c_lastNameKey = "Identity/LocalLastName";
constexpr auto c_birthDateKey = "Identity/LocalBirthDate";
constexpr auto c_emailKey = "Identity/LocalEmail";
constexpr auto c_phoneNumberKey = "Identity/LocalPhoneNumber";
constexpr auto c_locationKey = "Identity/LocalLocation";
constexpr auto c_infoKey = "Identity/LocalInfo";
constexpr auto c_colorKey = "Identity/LocalColor";
constexpr auto c_profileLastModifiedKey = "Identity/LocalProfileLastModified";
constexpr auto c_participatesInDefaultChatKey = "Identity/LocalParticipatesInDefaultChat";
constexpr auto c_acceptsFileTransfersKey = "Identity/LocalAcceptsFileTransfers";
constexpr auto c_acceptsVoiceMessagesKey = "Identity/LocalAcceptsVoiceMessages";
constexpr auto c_relayModeKey = "Identity/LocalRelayMode";
constexpr auto c_circlesNamesKey = "Circles/Names";
constexpr auto c_avatarLastModifiedKey = "Identity/LocalAvatarLastModified";
constexpr auto c_firstRunConfirmedKey = "Identity/LocalProfileConfirmed";
constexpr auto c_legacyImportToOfferKey = "Identity/LegacyImportToOffer";
constexpr auto c_avatarFileName = "avatar.png";

}

namespace LocalUserStore
{

QString avatarFilePath( const QSettings& settings )
{
  // The one folder every per-installation file this namespace touches lives in.
  return QFileInfo( settings.fileName() ).absolutePath() + QLatin1Char( '/' ) + QLatin1String( c_avatarFileName );
}

UserPreferences::RelayMode defaultLocalRelayMode() noexcept
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return UserPreferences::RelayMode::ContactsOnly;
#else
  return UserPreferences::RelayMode::Everyone;
#endif
}

User loadOrCreate( QSettings& settings, const QDateTime& now, const std::function<User()>& suggest, const std::function<QUuid()>& try_os_account,
                   bool may_write )
{
  User user = suggest ? suggest() : LocalIdentity::suggestLocalUser();
  user.setPrivateUuid( LocalIdentityStore::loadOrCreate( settings, try_os_account ) );

  UserProfile& profile = user.profile();

  // Checked *after* cleaning, like CoreServices does for --display-name:
  // a settings file that was hand-edited, half-written or produced by an
  // older build can hold a name that is non-empty as stored and empty once
  // cleaned ("   ", or nothing but formatting characters). Applying that
  // would throw away the OS-account suggestion just built above and leave
  // the profile nameless, so a bad stored name is ignored rather than
  // obeyed. Core::initializeLocalUser() is still the last net underneath,
  // for when there was no suggestion to keep either.
  const QString saved_display_name = TextRules::cleanName( settings.value( QLatin1String( c_displayNameKey ) ).toString() );
  if( !saved_display_name.isEmpty() )
    profile.setDisplayName( saved_display_name );

  const QString saved_first_name = settings.value( QLatin1String( c_firstNameKey ) ).toString();
  if( !saved_first_name.isEmpty() )
    profile.setFirstName( saved_first_name );

  const QString saved_last_name = settings.value( QLatin1String( c_lastNameKey ) ).toString();
  if( !saved_last_name.isEmpty() )
    profile.setLastName( saved_last_name );

  const QString saved_birth_date = settings.value( QLatin1String( c_birthDateKey ) ).toString();
  if( !saved_birth_date.isEmpty() )
    profile.setBirthDate( QDate::fromString( saved_birth_date, Qt::ISODate ) );

  const QString saved_email = settings.value( QLatin1String( c_emailKey ) ).toString();
  if( !saved_email.isEmpty() )
    profile.setEmail( saved_email );

  const QString saved_phone_number = settings.value( QLatin1String( c_phoneNumberKey ) ).toString();
  if( !saved_phone_number.isEmpty() )
    profile.setPhoneNumber( saved_phone_number );

  const QString saved_location = settings.value( QLatin1String( c_locationKey ) ).toString();
  if( !saved_location.isEmpty() )
    profile.setLocation( saved_location );

  const QString saved_info = settings.value( QLatin1String( c_infoKey ) ).toString();
  if( !saved_info.isEmpty() )
    profile.setInfo( saved_info );

  const QString saved_color = settings.value( QLatin1String( c_colorKey ) ).toString();
  if( !saved_color.isEmpty() )
  {
    profile.setColor( saved_color );
  }
  else
  {
    // First time this installation has ever had a local profile: pick and
    // persist a color right away, the same "generate once, persist right
    // away" idiom used below for lastModified() (and by
    // LocalIdentityStore::loadOrCreate() for the uuid) -- never
    // recomputed on an ordinary load, which would otherwise make the
    // local user's avatar change color on every restart. An empty
    // QString, not a magic sentinel hex value (the legacy codebase used
    // "#000000"), is this field's own null marker, the same convention
    // UserProfile::isValid() already applies to displayName(). One of the
    // welcome's swatches, so the welcome rings the colour it shows.
    const QString color = ColorPalette::pickSwatch();
    profile.setColor( color );
    if( may_write )
    {
      settings.setValue( QLatin1String( c_colorKey ), color );
      settings.sync();
    }
  }

  const QVariant saved_last_modified = settings.value( QLatin1String( c_profileLastModifiedKey ) );
  if( saved_last_modified.isValid() )
  {
    profile.setLastModified( QDateTime::fromMSecsSinceEpoch( saved_last_modified.toLongLong() ) );
  }
  else
  {
    // First time this installation has ever had a local profile: stamp
    // and persist it right away, the same "generate once, persist
    // immediately" idiom LocalIdentityStore::loadOrCreate() already uses
    // for a freshly-minted uuid -- see this namespace's own class
    // comment for why recomputing this fresh on every run instead would
    // be wrong. The caller's own instant (ClockGuard::now()), so a first
    // run on a machine whose clock is below its floors does not stamp
    // the profile decades in the past; a caller with no Core still gets
    // the system clock.
    const QDateTime first_stamp = now.isValid() ? now : QDateTime::currentDateTime();
    profile.setLastModified( first_stamp );
    if( may_write )
    {
      settings.setValue( QLatin1String( c_profileLastModifiedKey ), first_stamp.toMSecsSinceEpoch() );
      settings.sync();
    }
  }

  UserPreferences& preferences = user.preferences();
  if( settings.contains( QLatin1String( c_participatesInDefaultChatKey ) ) )
    preferences.setParticipatesInDefaultChat( settings.value( QLatin1String( c_participatesInDefaultChatKey ) ).toBool() );
  if( settings.contains( QLatin1String( c_acceptsFileTransfersKey ) ) )
    preferences.setAcceptsFileTransfers( settings.value( QLatin1String( c_acceptsFileTransfersKey ) ).toBool() );
  if( settings.contains( QLatin1String( c_acceptsVoiceMessagesKey ) ) )
    preferences.setAcceptsVoiceMessages( settings.value( QLatin1String( c_acceptsVoiceMessagesKey ) ).toBool() );

  // A missing or hand-edited, unparsable value both fall back to the
  // platform default -- never persisted on its own, so a later change of that
  // default reaches every installation whose user never picked a mode.
  bool relay_mode_ok = false;
  const UserPreferences::RelayMode saved_relay_mode = UserPreferences::relayModeFromString( settings.value( QLatin1String( c_relayModeKey ) ).toString(), &relay_mode_ok );
  preferences.setRelayMode( relay_mode_ok ? saved_relay_mode : defaultLocalRelayMode() );

  // The user's own circles; the administrator's rc, when it sets them, is
  // applied over these by Core and never written here. A name the rules
  // refuse (a hand-edited file) is left out.
  CircleList circles;
  for( const QString& name : settings.value( QLatin1String( c_circlesNamesKey ) ).toStringList() )
  {
    const CircleRefusal refusal = circles.add( name );
    if( refusal != CircleRefusal::None )
      qCWarning( lcCore ) << "LocalUserStore leaves out the saved circle" << name << "--" << qPrintable( CircleRefusalWords::refusalText( refusal ) );
  }
  preferences.setCircles( circles );

  const QVariant saved_avatar_last_modified = settings.value( QLatin1String( c_avatarLastModifiedKey ) );
  const QString avatar_path = avatarFilePath( settings );
  QFile avatar_file( avatar_path );
  if( !avatar_file.exists() )
  {
    // Removed: the date says when, and a peer still holding the picture hears of it (save()).
    if( saved_avatar_last_modified.isValid() )
      user.avatar().setLastModified( QDateTime::fromMSecsSinceEpoch( saved_avatar_last_modified.toLongLong() ) );
  }
  else if( avatar_file.size() <= PngImage::c_maxAvatarBytes && avatar_file.open( QIODevice::ReadOnly ) )
  {
    // The bytes as they were saved, never decoded: an unacceptable file
    // (hand-replaced, truncated) is ignored, as a broken one always was.
    const QByteArray saved_avatar_png = avatar_file.readAll();
    if( PngImage::isAcceptableAvatar( saved_avatar_png ) )
    {
      UserAvatar& avatar = user.avatar();
      avatar.setAvatarPng( saved_avatar_png );
      if( saved_avatar_last_modified.isValid() )
        avatar.setLastModified( QDateTime::fromMSecsSinceEpoch( saved_avatar_last_modified.toLongLong() ) );
    }
  }

  return user;
}

void save( QSettings& settings, const User& local_user )
{
  const UserProfile& profile = local_user.profile();
  // Never writes an empty name over a stored one -- same shape as color()
  // and lastModified() below. Nothing should be able to reach this with a
  // nameless profile (Core::initializeLocalUser() gives every local user a
  // TextRules::fallbackName()), so this only keeps a future caller, or a
  // half-built User in a test, from leaving "LocalDisplayName=" behind for
  // the next run to load.
  if( !profile.displayName().isEmpty() )
    settings.setValue( QLatin1String( c_displayNameKey ), profile.displayName() );
  settings.setValue( QLatin1String( c_firstNameKey ), profile.firstName() );
  settings.setValue( QLatin1String( c_lastNameKey ), profile.lastName() );
  // A stored birth date this build cannot read (another form, a later
  // build's) is kept while the profile has none: written back empty, it
  // would be lost for the build that wrote it.
  const QString stored_birth_date = settings.value( QLatin1String( c_birthDateKey ) ).toString();
  const bool keeps_unread_birth_date = !profile.birthDate().isValid() && !stored_birth_date.trimmed().isEmpty()
                                       && !QDate::fromString( stored_birth_date, Qt::ISODate ).isValid();
  if( !keeps_unread_birth_date )
    settings.setValue( QLatin1String( c_birthDateKey ), profile.birthDate().toString( Qt::ISODate ) );
  settings.setValue( QLatin1String( c_emailKey ), profile.email() );
  settings.setValue( QLatin1String( c_phoneNumberKey ), profile.phoneNumber() );
  settings.setValue( QLatin1String( c_locationKey ), profile.location() );
  settings.setValue( QLatin1String( c_infoKey ), profile.info() );
  if( !profile.color().isEmpty() )
    settings.setValue( QLatin1String( c_colorKey ), profile.color() );
  if( profile.lastModified().isValid() )
    settings.setValue( QLatin1String( c_profileLastModifiedKey ), profile.lastModified().toMSecsSinceEpoch() );

  const UserPreferences& preferences = local_user.preferences();
  settings.setValue( QLatin1String( c_participatesInDefaultChatKey ), preferences.participatesInDefaultChat() );
  settings.setValue( QLatin1String( c_acceptsFileTransfersKey ), preferences.acceptsFileTransfers() );
  settings.setValue( QLatin1String( c_acceptsVoiceMessagesKey ), preferences.acceptsVoiceMessages() );
  // A word this build does not know (a later build's mode) read as the platform default: kept while the mode is still
  // that default, so a 6.0 that only saved the profile gives the later build its own choice back.
  bool stored_relay_mode_ok = false;
  const QString stored_relay_mode = settings.value( QLatin1String( c_relayModeKey ) ).toString();
  (void)UserPreferences::relayModeFromString( stored_relay_mode, &stored_relay_mode_ok );
  const bool keeps_later_word = !stored_relay_mode_ok && !stored_relay_mode.isEmpty() && preferences.relayMode() == defaultLocalRelayMode();
  if( !keeps_later_word )
    settings.setValue( QLatin1String( c_relayModeKey ), UserPreferences::relayModeToString( preferences.relayMode() ) );

  // Only a Photo can ever be sent over the wire (see UserAvatarPayload's
  // own doc comment) -- the same constraint applies here, to the one local
  // file this namespace ever writes.
  const UserAvatar& avatar = local_user.avatar();
  if( avatar.avatar().isValid() && avatar.avatar().isPhoto() )
  {
    QSaveFile avatar_file( avatarFilePath( settings ) );
    if( avatar_file.open( QIODevice::WriteOnly ) )
    {
      avatar_file.write( std::get<PhotoPayload>( avatar.avatar().payload() ).png );
      avatar_file.commit();
    }
    if( avatar.lastModified().isValid() )
      settings.setValue( QLatin1String( c_avatarLastModifiedKey ), avatar.lastModified().toMSecsSinceEpoch() );
  }
  else if( !avatar.avatar().isValid() && avatar.lastModified().isValid() )
  {
    // Removed: the date alone stays, which loadOrCreate() reads back as a
    // removal. On disk before the file goes: the old date without the file
    // would be a removal no peer holding the picture hears of.
    settings.setValue( QLatin1String( c_avatarLastModifiedKey ), avatar.lastModified().toMSecsSinceEpoch() );
    QFile avatar_file( avatarFilePath( settings ) );
    if( avatar_file.exists() )
    {
      settings.sync();
      if( !avatar_file.remove() )
        qCWarning( lcCore ) << "LocalUserStore cannot delete the removed avatar's file, which comes back at the next start:" << avatar_file.errorString();
    }
  }
}

void saveCircles( QSettings& settings, const CircleList& circles )
{
  if( circles.isEmpty() )
    settings.remove( QLatin1String( c_circlesNamesKey ) ); // an empty QStringList would be written as "@Invalid()"
  else
    settings.setValue( QLatin1String( c_circlesNamesKey ), circles.texts() );
}

bool hasDisplayName( const QSettings& settings )
{
  return !TextRules::cleanName( settings.value( QLatin1String( c_displayNameKey ) ).toString() ).isEmpty(); // as loadOrCreate() reads it
}

QString proposedDisplayName( const QSettings& settings )
{
  return TextRules::cleanName( settings.value( QLatin1String( c_proposedDisplayNameKey ) ).toString() );
}

void saveProposedDisplayName( QSettings& settings, const QString& name )
{
  if( name.isEmpty() )
    settings.remove( QLatin1String( c_proposedDisplayNameKey ) );
  else
    settings.setValue( QLatin1String( c_proposedDisplayNameKey ), name );
}

QString lastDirectoryName( const QSettings& settings, const QString& account_name )
{
  if( account_name.isEmpty() || settings.value( QLatin1String( c_directoryNameAccountKey ) ).toString().compare( account_name, Qt::CaseInsensitive ) != 0 )
    return QString();
  return settings.value( QLatin1String( c_directoryNameKey ) ).toString();
}

void saveDirectoryName( QSettings& settings, const QString& account_name, const QString& directory_name )
{
  settings.setValue( QLatin1String( c_directoryNameKey ), directory_name );
  settings.setValue( QLatin1String( c_directoryNameAccountKey ), account_name );
}

void forgetDirectoryName( QSettings& settings )
{
  settings.remove( QLatin1String( c_directoryNameKey ) );
  settings.remove( QLatin1String( c_directoryNameAccountKey ) );
}

bool hasBeenConfigured( const QSettings& settings )
{
  return settings.value( QLatin1String( c_firstRunConfirmedKey ), false ).toBool();
}

void markConfigured( QSettings& settings )
{
  settings.setValue( QLatin1String( c_firstRunConfirmedKey ), true );
  settings.sync();
}

bool isLegacyImportToOffer( const QSettings& settings )
{
  return settings.value( QLatin1String( c_legacyImportToOfferKey ), false ).toBool();
}

void setLegacyImportToOffer( QSettings& settings, bool to_offer )
{
  if( to_offer )
    settings.setValue( QLatin1String( c_legacyImportToOfferKey ), true );
  else
    settings.remove( QLatin1String( c_legacyImportToOfferKey ) );
}

} // namespace LocalUserStore
