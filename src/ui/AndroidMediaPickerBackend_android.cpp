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


#include "AndroidMediaPickerBackend.h"
#include "Log.h"
#include "MediaPicker.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

#include <atomic>
#include <utility>

namespace
{
  constexpr const char* c_mediaPickerClass = "net/beebeep/beebeep/BeeMediaPicker";

  /** The one instance, for the native methods: set and cleared by its constructor and destructor. */
  std::atomic<AndroidMediaPickerBackend*> s_instance{ nullptr };

  [[nodiscard]] QString stringAt( JNIEnv* env, jobjectArray array, jsize index )
  {
    jobject element = env->GetObjectArrayElement( array, index );
    const QString text = QJniObject( element ).toString();
    env->DeleteLocalRef( element );
    return text;
  }

  /** BeeMediaPicker.nativeFreePath(), on its copying thread: the name a copy takes in folder. */
  jstring JNICALL nativeFreePath( JNIEnv* env, jclass, jstring folder, jstring file_name )
  {
    const QString path = MediaPicker::freePathFor( QJniObject( folder ).toString(), QJniObject( file_name ).toString() );
    return env->NewString( reinterpret_cast<const jchar*>( path.utf16() ), static_cast<jsize>( path.size() ) );
  }

  /** BeeMediaPicker.nativeFinished(), on its copying thread or Android's main one: queued to Qt's. */
  void JNICALL nativeFinished( JNIEnv* env, jclass, jobjectArray paths, jobjectArray thumbnails, jbooleanArray videos, jstring error )
  {
    QList<PickedMedia> items;
    const jsize count = env->GetArrayLength( paths );
    QList<jboolean> video_flags( count );
    if( count > 0 )
      env->GetBooleanArrayRegion( videos, 0, count, video_flags.data() );
    for( jsize index = 0; index < count; ++index )
      items.append( PickedMedia { stringAt( env, paths, index ), stringAt( env, thumbnails, index ), video_flags.at( index ) == JNI_TRUE } );
    const QString reason = QJniObject( error ).toString();
    QMetaObject::invokeMethod( QCoreApplication::instance(), [ items, reason ]()
    {
      if( AndroidMediaPickerBackend* p_backend = s_instance.load() )
        p_backend->finish( items, reason );
    }, Qt::QueuedConnection );
  }
}

AndroidMediaPickerBackend::AndroidMediaPickerBackend()
{
  static const JNINativeMethod c_methods[] = {
    { "nativeFreePath", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;", reinterpret_cast<void*>( nativeFreePath ) },
    { "nativeFinished", "([Ljava/lang/String;[Ljava/lang/String;[ZLjava/lang/String;)V", reinterpret_cast<void*>( nativeFinished ) } };
  QJniEnvironment env;
  if( !env.registerNativeMethods( c_mediaPickerClass, c_methods, 2 ) )
    qCWarning( lcUi ) << "AndroidMediaPickerBackend could not register the native methods of" << c_mediaPickerClass;
  s_instance.store( this );
}

AndroidMediaPickerBackend::~AndroidMediaPickerBackend()
{
  s_instance.store( nullptr );
}

void AndroidMediaPickerBackend::pick( Kind kind, int max_items, const QString& folder, Done done )
{
  m_done = std::move( done );
  QJniObject::callStaticMethod<void>( c_mediaPickerClass, "pick", "(Landroid/content/Context;ZILjava/lang/String;)V",
                                      QNativeInterface::QAndroidApplication::context().object<jobject>(),
                                      static_cast<jboolean>( kind == Kind::Photos ), static_cast<jint>( max_items ),
                                      QJniObject::fromString( folder ).object<jstring>() );
}

void AndroidMediaPickerBackend::finish( const QList<PickedMedia>& items, const QString& error )
{
  const Done done = std::exchange( m_done, nullptr );
  if( done )
    done( items, error );
}
