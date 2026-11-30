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


#ifndef MM_SAMPLEPLUGIN_H
#define MM_SAMPLEPLUGIN_H

#include "PluginInterface.h"

#include <QObject>

/**
 * @class SamplePlugin
 * @brief The template plugin: the smallest complete BeeBEEP plugin library, and the one the loader's tests load.
 *
 * What every native plugin repeats: a QObject that implements
 * PluginInterface, `Q_PLUGIN_METADATA` with BeeBEEP's IID and the
 * `manifest.json` beside the sources compiled in, `Q_INTERFACES` so that
 * the loader's qobject_cast finds the interface. It links Qt Core only:
 * the headers it includes are the plugin SDK, never the `core` library.
 * Its sessions echo what they receive, as the `--test-plugin` one does.
 */
class SamplePlugin : public QObject, public PluginInterface
{
  Q_OBJECT
  Q_PLUGIN_METADATA( IID BEEBEEP_PLUGIN_IID FILE "manifest.json" )
  Q_INTERFACES( PluginInterface )
public:
  SamplePlugin();
  ~SamplePlugin() override = default;

  [[nodiscard]] PluginManifest manifest() const override;
  [[nodiscard]] PluginSessionInterface* createSession( const QUuid& session_id, const QString& mode_id, PluginHostInterface* host ) override;

private:
  PluginManifest m_manifest;
};

#endif // MM_SAMPLEPLUGIN_H
