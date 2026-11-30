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


/**
 * @brief The echo test bundle: connects through beebeep.js, shows the
 * participants, and answers every datum with "echo:" + its bytes, `fresh` --
 * unless the bytes already start with "echo:" -- as EchoTestPlugin does in
 * process. `window.__echo` is the test scenario's window into it (state, the
 * log, a send) through the DevTools protocol.
 */

import { beebeep } from './beebeep.js';

const c_echoPrefix = 'echo:';
const encoder = new TextEncoder();
const decoder = new TextDecoder();

const probe = { state: 'connecting', session: null, log: [], events: [], closes: [], error: null };
probe.send = ( text, options ) => beebeep.send( encoder.encode( text ), options );
probe.sendTo = ( participant, text, options ) => beebeep.sendTo( participant, encoder.encode( text ), options );
probe.end = ( reason ) => beebeep.end( reason );
probe.suspend = () => beebeep.suspend();
window.__echo = probe;

function show( id, text )
{
  document.getElementById( id ).textContent = text;
}

for( const name of [ 'started', 'path', 'presence', 'deliveryFailed', 'suspended', 'ended' ] )
{
  beebeep.on( name, ( data ) =>
  {
    probe.events.push( { name, data } );
    if( name === 'ended' || name === 'suspended' )
    {
      probe.state = name;
      show( 'status', name );
    }
  } );
}

beebeep.on( 'closed', ( { code, reason, replaced } ) => probe.closes.push( { code, reason, replaced } ) );

beebeep.on( 'data', ( { from, sequence, bytes } ) =>
{
  const text = decoder.decode( bytes );
  probe.log.push( { from, sequence, text } );
  const item = document.createElement( 'li' );
  item.textContent = `${ sequence }: ${ text }`;
  document.getElementById( 'log' ).appendChild( item );
  if( !text.startsWith( c_echoPrefix ) )
    beebeep.send( encoder.encode( c_echoPrefix + text ), { deliveryClass: 'fresh' } ).catch( ( error ) => { probe.error = String( error ); } );
} );

beebeep.connect().then( ( session ) =>
{
  probe.session = session;
  probe.state = 'connected';
  show( 'status', `Connected as ${ session.localUserId }` );
  const list = document.getElementById( 'participants' );
  for( const participant of session.participants )
  {
    const item = document.createElement( 'li' );
    item.textContent = participant.displayName;
    list.appendChild( item );
  }
} ).catch( ( error ) =>
{
  probe.state = 'failed';
  probe.error = String( error );
  show( 'status', `Not connected: ${ error.message }` );
} );
