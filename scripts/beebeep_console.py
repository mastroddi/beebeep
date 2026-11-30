#!/usr/bin/env python3
# ######################################################################
#
# BeeBEEP
#
# Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
#
# Copyright (C) 2010-2026 Marco Mastroddi
# SPDX-License-Identifier: GPL-3.0-only
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
# General Public License for more details. You should have received a
# copy of it along with this program (LICENSE); if not, see
# <https://www.gnu.org/licenses/>.
#
# Author: Marco Mastroddi <https://www.marcomastroddi.com>
#
# ######################################################################
"""
Interactive client for BeeBEEP's ConsoleServer.

By default this script does everything needed for a quick manual test on
its own: finds the most recently built "beebeep" executable under this
repo's build*/ directories, generates a random one-off password for one
role of the console's role file (--role, admin by default), launches BeeBEEP
headless with it, connects, authenticates, and drops you into an interactive
prompt. Just run it:

  ./scripts/beebeep_console.py
  ./scripts/beebeep_console.py --role user    # see the console as a bot on a user password would
  ./scripts/beebeep_console.py --debug        # --console-debug: every command, no password

Point it at an already-running instance instead with --attach (a role file
given with --password-file is read at the line of --role):

  ./scripts/beebeep_console.py --attach --socket my-bot --password-file roles.txt --role read

(a plain name is looked for where BeeBEEP puts it, the private runtime
folder -- /run/user/<uid>/beebeep/my-bot on Linux; a path is taken as given;
on Windows the console is the named pipe \\\\.\\pipe\\my-bot, and the name
or the whole address the GUI's Settings show are both taken)

The banner and the "auth" reply both say the scope the connection holds.

Inside the prompt:
  status                              -> {"cmd":"status"}
  get_user id=1001                    -> {"cmd":"get_user","id":1001}
  send_message chatId=2 text="hi there"
  send_message chatId=2 text=42       -> "text":"42" (each key=value typed from help, asked at connect)
  subscribe events=userConnected,userDisconnected
  {"cmd":"list_groups"}               -> raw JSON is sent as-is
  /help                               -> local help
  /close                              -> close *this script's* connection only (BeeBEEP keeps running)
  /connect                            -> (re)open the connection (and re-authenticate, if a password is known)
  /exit                               -> leave this script

There is no server-side "connect" command in ConsoleServer's own wire
protocol -- opening the socket *is* the connect action, nothing to
request. "/close" above is a purely local, client-side action (this
script drops its own end of the socket) -- different from the real
"disconnect" command (asks the SERVER to close your connection) and from
"quit" (asks the server to shut BeeBEEP down entirely). Both "quit" and
"disconnect" are real ConsoleServer commands: type them (no leading "/")
and they are sent to the server exactly like any other command.

Replies and events are printed as soon as they arrive on a background
thread, independently of whatever you're typing -- this is deliberate:
ConsoleServer can interleave an event with a command's own reply (e.g. a
"send_message" that triggers "chatMessageAdded" on this same, subscribed
connection may print the event before the reply), so this tool does not
pretend to match a reply to "the command you just sent" -- read the
[REPLY]/[EVENT] tag on each line instead.
"""

import argparse
import json
import os
import re
import secrets
import shlex
import socket
import subprocess
import sys
import tempfile
import threading
import time
import uuid
from pathlib import Path

if sys.platform == "win32":
    import _winapi  # overlapped pipe I/O, as the standard library's multiprocessing does
    import ctypes  # the pipe's owner: _winapi has no call for it

PIPE_PREFIX = "\\\\.\\pipe\\"


print_lock = threading.Lock()


def log(prefix, message):
    with print_lock:
        print(f"{prefix} {message}")
        sys.stdout.flush()


# ---------------------------------------------------------------------------
# Executable auto-discovery
# ---------------------------------------------------------------------------

def repo_root():
    return Path(__file__).resolve().parent.parent


def scratch_root():
    """The system's temporary folder: where the password file of a launched
    instance is written (and removed when this client exits)."""
    return Path(tempfile.gettempdir())


def target_name_from_cmake(root):
    """Reads the real executable target name out of CMakeLists.txt, in case
    it's ever renamed -- falls back to "beebeep" if it can't be found."""
    cmake_file = root / "CMakeLists.txt"
    try:
        text = cmake_file.read_text(encoding="utf-8")
    except OSError:
        return "beebeep"

    match = re.search(r"add_executable\s*\(\s*([A-Za-z0-9_]+)", text)
    return match.group(1) if match else "beebeep"


def build_roots(root):
    """root, then every folder above it up to the top of the git checkout
    holding it: the source tree may be a subfolder of a larger checkout,
    whose build folders sit at its top. Just root outside git."""
    roots = [root]
    folder = root
    while not (folder / ".git").exists() and folder.parent != folder:
        folder = folder.parent
        roots.append(folder)
    return roots if (roots[-1] / ".git").exists() else [root]


def find_executable(root):
    """Searches every build*/ directory of build_roots(root) (Qt Creator names these per-kit,
    after the kit and the build type -- not something worth hardcoding)
    for the most recently built copy of the target CMakeLists.txt names
    (<name>.exe on Windows)."""
    name = target_name_from_cmake(root)
    if sys.platform == "win32":
        name += ".exe"
    candidates = []
    for build_dir in (d for folder in build_roots(root) for d in folder.glob("build*")):
        if not build_dir.is_dir():
            continue
        for candidate in build_dir.rglob(name):
            if "CMakeFiles" in candidate.parts:
                continue
            if candidate.is_file() and os.access(candidate, os.X_OK):
                candidates.append(candidate)

    if not candidates:
        sys.exit(
            f'error: no built "{name}" executable found under {root}/build* -- '
            "build it first, or pass --executable explicitly"
        )

    candidates.sort(key=lambda p: p.stat().st_mtime, reverse=True)
    return candidates[0]


# ---------------------------------------------------------------------------
# Ephemeral socket path / password file generation
# ---------------------------------------------------------------------------

def generate_console_name(console_name):
    """A plain --console-name unique to this run: BeeBEEP puts its socket in
    the private runtime folder, and console_socket_for() says where."""
    return f"{console_name}-{uuid.uuid4().hex[:6]}"


def runtime_folder():
    """The private runtime folder a plain --console-name lands under: what
    Qt's QStandardPaths::RuntimeLocation gives BeeBEEP
    (LocalSocketPath::runtimeFolder()) -- Linux $XDG_RUNTIME_DIR, or Qt's own
    <temp>/runtime-<user> when it is unset ($TMPDIR, else /tmp); macOS
    ~/Library/Application Support."""
    if sys.platform == "darwin":
        return str(Path.home() / "Library" / "Application Support")
    if os.environ.get("XDG_RUNTIME_DIR"):
        return os.environ["XDG_RUNTIME_DIR"]
    import pwd  # Unix only
    return str(Path(os.environ.get("TMPDIR") or "/tmp") / f"runtime-{pwd.getpwuid(os.geteuid()).pw_name}")


def console_socket_for(console_name_value):
    """Where BeeBEEP listens for --console-name=<console_name_value>
    (ConsoleSocketPlace): a path as given, a plain name in
    <runtime folder>/beebeep/<name>; on Windows the pipe's name as given."""
    if sys.platform == "win32" or "/" in console_name_value:
        return console_name_value
    return str(Path(runtime_folder()) / "beebeep" / console_name_value)


def write_password_file(password):
    fd, path = tempfile.mkstemp(prefix="beebeep-console-pw-", suffix=".txt", dir=scratch_root())
    os.chmod(path, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8") as f:
        f.write(password)
    return path


def password_from_role_file(path, role):
    """The password of role in a console role file (one role:password line per
    role); exits when the file has none."""
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        name, colon, password = line.partition(":")
        if colon and name == role and password.strip():
            return password.strip()
    sys.exit(f"error: {path} has no {role}: line")


def resolve_password_for_attach(args):
    """--attach mode: only ever need the password string itself, for our
    own "auth" command -- no file to hand to anyone."""
    if args.password_file:
        return password_from_role_file(args.password_file, args.role)
    return args.password


def resolve_password_for_launch(args):
    """The password to authenticate with, the role file to launch with, and
    whether this script wrote (and so removes) that file. --debug launches
    with no file at all."""
    if args.debug:
        return None, None, False
    if args.password_file:
        return password_from_role_file(args.password_file, args.role), args.password_file, False

    password = args.password if args.password else secrets.token_urlsafe(24)
    path = write_password_file(f"{args.role}:{password}\n")
    return password, path, True


# ---------------------------------------------------------------------------
# Launching BeeBEEP
# ---------------------------------------------------------------------------

def wait_for_socket(path, timeout_s):
    """Until the console listens: a Unix socket that takes a connection, or a
    named pipe the system lists (listed, not opened: a connection of its own
    would be one more for BeeBEEP to serve)."""
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        if sys.platform == "win32":
            if pipe_name(path) in os.listdir(PIPE_PREFIX):
                return True
            time.sleep(0.1)
            continue
        try:
            probe = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            probe.connect(path)
            probe.close()
            return True
        except OSError:
            time.sleep(0.1)
    return False


def launch_beebeep(executable, console_name_value, socket_path, password_file, display_name, identity_seed, extra_args):
    cmd = [
        str(executable),
        "--no-gui",
        f"--console-name={console_name_value}",
        f"--console-password-file={password_file}" if password_file else "--console-debug",
    ]
    if display_name:
        cmd.append(f"--display-name={display_name}")
    if identity_seed:
        cmd.append(f"--identity-seed={identity_seed}")
    if extra_args:
        # Windows' own rules there: a POSIX split takes the backslashes of every path for escapes.
        cmd.extend(shlex.split(extra_args, posix=sys.platform != "win32"))

    log("[INFO]", f"launching: {' '.join(cmd)}")
    process = subprocess.Popen(cmd)

    if not wait_for_socket(socket_path, timeout_s=10):
        process.terminate()
        sys.exit(f"error: BeeBEEP never opened the console socket at {socket_path}")

    log("[INFO]", f"BeeBEEP is up (pid {process.pid})")
    return process


def stop_beebeep(process):
    if process.poll() is not None:
        return
    log("[INFO]", f"stopping BeeBEEP (pid {process.pid})...")
    # SIGTERM elsewhere -- BeeBEEP's own ShutdownSignalHandler runs a clean shutdown for this; on
    # Windows TerminateProcess(), at once: type "quit" first for a clean end there.
    process.terminate()
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        log("[INFO]", "BeeBEEP did not exit in time -- killing it")
        process.kill()
        process.wait()


# ---------------------------------------------------------------------------
# REPL input parsing
# ---------------------------------------------------------------------------

def guessed_value(token):
    """A token's JSON value guessed from its look -- only where help gives no type (an "any" argument, or no help yet)."""
    lowered = token.lower()
    if lowered == "true":
        return True
    if lowered == "false":
        return False
    if lowered == "null":
        return None
    try:
        return int(token)
    except ValueError:
        pass
    try:
        return float(token)
    except ValueError:
        pass
    return token


def typed_value(token, argument_type):
    """A token as the JSON type help declares for its argument.

    Typed, never guessed: text=42 stays the text "42" for a string argument,
    and a token that does not fit its type is sent as the text typed, so the
    server's own refusal (invalidType/invalidValue) says what it takes.
    """
    if argument_type == "string":
        return token
    if argument_type == "int":
        return int(token) if re.fullmatch(r"-?[0-9]+", token) else token
    if argument_type == "bool":
        return {"true": True, "false": False}.get(token.lower(), token)
    if argument_type in ("array", "object"):
        try:
            return json.loads(token)
        except json.JSONDecodeError:
            pass
        if argument_type == "array":
            return [guessed_value(item) for item in token.split(",") if item]  # events=userConnected,userDisconnected: the shell ate the JSON's quotes
        return token
    return guessed_value(token)


def parse_input_line(line, argument_types=None):
    """One typed line as the command it sends; argument_types maps a command to {argument: help's type}."""
    stripped = line.strip()
    if stripped.startswith("{"):
        return json.loads(stripped)

    tokens = shlex.split(stripped)
    command = {"cmd": tokens[0]}
    types = (argument_types or {}).get(tokens[0], {})
    for token in tokens[1:]:
        if "=" not in token:
            raise ValueError(f'expected key=value, got "{token}"')
        key, _, value = token.partition("=")
        command[key] = typed_value(value, types.get(key))
    return command


def argument_types_from_help(data):
    """{command: {argument: type}} from a help reply's data (an argument help prints no type for is left out)."""
    return {command["name"]: {argument["name"]: argument["type"] for argument in command.get("arguments", []) if "type" in argument}
            for command in data.get("commands", [])}


# ---------------------------------------------------------------------------
# The connection itself
# ---------------------------------------------------------------------------

def pipe_name(name):
    """A console's pipe name on Windows: the name as given, or the GUI's whole address without its prefix."""
    return name[len(PIPE_PREFIX):] if name.lower().startswith(PIPE_PREFIX) else name


class _UnixSocketTransport:
    """The console over a Unix domain socket (Linux, macOS)."""

    def __init__(self, path):
        self._sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            self._sock.connect(path)
        except OSError:
            self._sock.close()
            raise
        self._rfile = self._sock.makefile("r", encoding="utf-8", newline="\n")

    def send(self, data):
        self._sock.sendall(data)

    def lines(self):
        yield from self._rfile

    def close(self):
        try:
            self._sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self._sock.close()


def _pipe_belongs_to_this_user(handle):
    """True when the pipe behind handle has this process's user as owner.

    **Deliberately asked before a word is sent**: pipe names are one namespace
    for every account of the computer, so while BeeBEEP is not running anyone
    can make a pipe of this name and read the password sent to it. BeeBEEP
    refuses a name somebody else holds, and its own pipe is always its user's."""
    token_query, token_user, se_kernel_object, owner_security_information = 0x0008, 1, 6, 0x00000001
    pointer, dword = ctypes.c_void_p, ctypes.c_ulong
    kernel32 = ctypes.WinDLL("kernel32")
    advapi32 = ctypes.WinDLL("advapi32")
    kernel32.GetCurrentProcess.restype = pointer
    kernel32.CloseHandle.argtypes = [pointer]
    kernel32.LocalFree.argtypes = [pointer]
    kernel32.LocalFree.restype = pointer
    advapi32.OpenProcessToken.argtypes = [pointer, dword, ctypes.POINTER(pointer)]
    advapi32.GetTokenInformation.argtypes = [pointer, ctypes.c_int, pointer, dword, ctypes.POINTER(dword)]
    advapi32.GetSecurityInfo.argtypes = [pointer, ctypes.c_int, dword, ctypes.POINTER(pointer), pointer, pointer, pointer, ctypes.POINTER(pointer)]
    advapi32.GetSecurityInfo.restype = dword
    advapi32.EqualSid.argtypes = [pointer, pointer]

    token = pointer()
    if not advapi32.OpenProcessToken(kernel32.GetCurrentProcess(), token_query, ctypes.byref(token)):
        return False
    try:
        needed = dword()
        advapi32.GetTokenInformation(token, token_user, None, 0, ctypes.byref(needed))
        user = ctypes.create_string_buffer(needed.value)
        if not advapi32.GetTokenInformation(token, token_user, user, needed, ctypes.byref(needed)):
            return False
    finally:
        kernel32.CloseHandle(token)

    owner, descriptor = pointer(), pointer()
    if advapi32.GetSecurityInfo(handle, se_kernel_object, owner_security_information, ctypes.byref(owner),
                                None, None, None, ctypes.byref(descriptor)) != 0:
        return False
    try:
        # A TOKEN_USER starts with the pointer to the user's SID.
        return bool(advapi32.EqualSid(ctypes.cast(user, ctypes.POINTER(pointer))[0], owner))
    finally:
        kernel32.LocalFree(descriptor)


class _NamedPipeTransport:
    """The console over a named pipe (Windows), opened for overlapped I/O.

    **Deliberately not a plain open() of the pipe**: a read pending in the
    reader thread would hold every write behind it, and a command typed
    while nothing arrives would wait for the next event. **The handle is
    closed by whoever touches it last**: close() runs on the prompt's thread
    while lines() runs on the reader's, and a handle closed under a read
    about to be issued could already be another object's (Windows reuses
    handle values); so close() only cancels while lines() runs, and lines()
    closes the handle as it ends. The lock orders the check and the issue of
    every read and write."""

    _READ_CHUNK_BYTES = 65536
    _SEND_TIMEOUT_MS = 10000

    def __init__(self, name):
        self._handle = _winapi.CreateFile(PIPE_PREFIX + pipe_name(name), _winapi.GENERIC_READ | _winapi.GENERIC_WRITE, 0,
                                          _winapi.NULL, _winapi.OPEN_EXISTING, _winapi.FILE_FLAG_OVERLAPPED, _winapi.NULL)
        if not _pipe_belongs_to_this_user(self._handle):
            _winapi.CloseHandle(self._handle)
            self._handle = None
            raise OSError(f"the pipe {PIPE_PREFIX + pipe_name(name)} belongs to another account: nothing was sent to it")
        self._lock = threading.Lock()
        self._pending_read = None
        self._reading = False
        self._closed = False

    def send(self, data):
        """Writes data, failing after _SEND_TIMEOUT_MS rather than waiting forever on a BeeBEEP that stopped reading."""
        with self._lock:
            if self._closed:
                raise OSError("the console's pipe is closed")
            overlapped, _ = _winapi.WriteFile(self._handle, data, overlapped=True)
        if _winapi.WaitForSingleObject(overlapped.event, self._SEND_TIMEOUT_MS) != _winapi.WAIT_OBJECT_0:
            overlapped.cancel()
            raise OSError(f"the console did not take the line within {self._SEND_TIMEOUT_MS} ms")
        written, error = overlapped.GetOverlappedResult(True)
        if error != 0 or written != len(data):
            raise OSError(f"the write failed: error {error}, {written} of {len(data)} bytes")

    def lines(self):
        """Every line BeeBEEP writes, until the pipe breaks or close() cancels the read."""
        with self._lock:
            if self._closed:
                return
            self._reading = True
        pending = bytearray()
        try:
            while True:
                with self._lock:
                    if self._closed:
                        return
                    try:
                        read, _ = _winapi.ReadFile(self._handle, self._READ_CHUNK_BYTES, overlapped=True)
                    except OSError:
                        return  # BeeBEEP went (ERROR_BROKEN_PIPE)
                    self._pending_read = read
                try:
                    count, error = read.GetOverlappedResult(True)
                except OSError:
                    return  # BeeBEEP went, or close() cancelled the read
                if count == 0 or error not in (0, _winapi.ERROR_MORE_DATA):
                    return
                pending += read.getbuffer()[:count]
                while (end := pending.find(b"\n")) >= 0:
                    line = bytes(pending[:end])
                    del pending[:end + 1]
                    yield line.decode("utf-8")
        finally:
            with self._lock:
                self._reading = False
                self._pending_read = None
                self._closed = True
                self._release_handle()

    def close(self):
        with self._lock:
            self._closed = True
            if self._reading:
                if self._pending_read is not None:
                    try:
                        self._pending_read.cancel()
                    except OSError:
                        pass
                return  # lines() closes the handle as it ends
            self._release_handle()

    def _release_handle(self):
        if self._handle is not None:
            _winapi.CloseHandle(self._handle)
            self._handle = None


def open_transport(path):
    """The console's stream, whichever transport BeeBEEP's platform listens on."""
    return _NamedPipeTransport(path) if sys.platform == "win32" else _UnixSocketTransport(path)


class ConsoleSession:
    def __init__(self, socket_path, password, auto_auth, display_name=None):
        self.socket_path = socket_path
        self.password = password
        self.auto_auth = auto_auth
        self.display_name = display_name
        self.transport = None
        self._generation = 0
        self.argument_types = {}
        self._quiet_help = False
        self._send_lock = threading.Lock()  # the reader thread asks for help too

    @property
    def connected(self):
        return self.transport is not None

    def connect(self):
        if self.connected:
            self._teardown()

        try:
            transport = open_transport(self.socket_path)
        except OSError as e:
            log("[LOCAL ERROR]", f"could not connect to {self.socket_path}: {e}")
            return

        self._generation += 1
        my_generation = self._generation
        self.argument_types = {}  # another instance or scope: typed again from this connection's own help
        self._quiet_help = False
        self.transport = transport
        threading.Thread(target=self._reader_loop, args=(transport, my_generation), daemon=True).start()
        log("[INFO]", f"connected to {self.socket_path}")

        if self.password and self.auto_auth:
            log("[INFO]", "authenticating...")
            auth_cmd = {"cmd": "auth", "password": self.password}
            if self.display_name:
                auth_cmd["displayName"] = self.display_name
            self.send(auth_cmd)  # its reply asks for help (_reader_loop)
        else:
            if not self.password:
                log("[INFO]", "no password known -- assuming this console has none configured")
            self._ask_help_quietly()

    def _ask_help_quietly(self):
        """Every key=value is typed from help's own declaration: asked at connect and after each auth, so the listing is the scope the connection holds."""
        self._quiet_help = True
        self.send({"cmd": "help"})

    def close(self):
        if not self.connected:
            log("[LOCAL ERROR]", "not connected")
            return
        self._teardown()
        log("[INFO]", "connection closed locally (/close) -- BeeBEEP is untouched; /connect to reopen")

    def _teardown(self):
        if self.transport is None:
            return
        self._generation += 1
        self.transport.close()
        self.transport = None

    def send(self, command):
        if not self.connected:
            log("[LOCAL ERROR]", "not connected -- try /connect")
            return
        try:
            with self._send_lock:
                self.transport.send((json.dumps(command) + "\n").encode("utf-8"))
        except OSError as e:
            log("[LOCAL ERROR]", f"send failed: {e}")

    def _reader_loop(self, transport, my_generation):
        for line in transport.lines():
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                log("[RAW]", line)
                continue

            if "banner" in obj:
                log("[BANNER]", json.dumps(obj, ensure_ascii=False))
            elif obj.get("event") == "consoleClosing":
                # The farewell: the end-of-file follows.
                data = obj.get("data", {})
                log("[INFO]", f"console closing: {data.get('reason')} ({data.get('code')})")
            elif "event" in obj:
                log("[EVENT]", json.dumps(obj, ensure_ascii=False))
            elif "ok" in obj and isinstance(obj.get("data"), dict) and "commands" in obj["data"]:
                self.argument_types = argument_types_from_help(obj["data"])
                if self._quiet_help:
                    self._quiet_help = False
                    log("[INFO]", f"help read: {len(self.argument_types)} commands, each key=value typed from it")
                else:
                    log("[REPLY OK]", json.dumps(obj, ensure_ascii=False))
            elif "ok" in obj and not obj["ok"] and self._quiet_help and obj.get("code") == "notAuthenticated":
                self._quiet_help = False
                log("[INFO]", f"help not read ({obj.get('error')}): key=value guessed until an auth succeeds")
            elif "ok" in obj:
                tag = "[REPLY OK]" if obj["ok"] else "[REPLY ERROR]"
                log(tag, json.dumps(obj, ensure_ascii=False))
                data = obj.get("data")
                if obj["ok"] and isinstance(data, dict) and "scope" in data and "capped" in data:
                    self._ask_help_quietly()  # an auth reply: the scope, so the listing, may have changed
            else:
                log("[?]", json.dumps(obj, ensure_ascii=False))

        if my_generation == self._generation:
            log("[INFO]", "connection closed by the server -- /connect to reopen")
            self.transport = None


HELP_TEXT = """\
Local commands (never sent to the server):
  /help              show this text
  /close             close *this script's* connection only -- BeeBEEP keeps running
  /connect           (re)open the connection, re-authenticating if a password is known
  /exit              leave this script

Anything else is sent to ConsoleServer as one command:
  status
  help
  help command=send_message
  get_user id=1001
  send_message chatId=2 text="hi there"
  set param=notifications value=off
  {"cmd":"list_groups"}

Every connection is subscribed to the event feed by default now -- no
"subscribe" needed. "set param=notifications value=off" (or the older
"unsubscribe") opts back out; "value=on" (or "subscribe") opts back in.

"quit" and "disconnect" (no leading "/") are REAL server commands. "quit"
shuts the connected BeeBEEP instance down."""


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--attach", action="store_true", help="Connect to an already-running BeeBEEP instead of launching one (requires --socket)")
    parser.add_argument("--socket", help="ConsoleServer socket: an absolute path, or (launch mode) a plain name, which BeeBEEP puts in the private runtime folder. Launch mode: a plain name is generated if omitted. --attach: required, a plain name or a path")
    parser.add_argument("--executable", help="Path to the beebeep binary to launch (launch mode only); auto-detected under build*/ if omitted")
    parser.add_argument("--password", help="Console password of --role. Launch mode: a random one is generated if omitted")
    parser.add_argument("--password-file", help="The console's role file (role:password lines); the line of --role is used")
    parser.add_argument("--role", choices=["read", "user", "admin"], default="admin",
                        help="The role to authenticate as (launch mode: the one role the generated file gives)")
    parser.add_argument("--debug", action="store_true", help="Launch mode: start with --console-debug (every command, no password) instead of a role file")
    parser.add_argument("--no-auto-auth", action="store_true", help="Don't send \"auth\" automatically")
    parser.add_argument("--launch-args", help="Extra arguments forwarded to the launched beebeep")
    parser.add_argument("--keep-running", action="store_true", help="Launch mode: don't stop BeeBEEP on exit")

    # The launched instance's name, identity and console. A seed of its own
    # keeps it from taking the identity BeeBEEP derives from the OS account,
    # which the user's own BeeBEEP on this machine already has.
    parser.add_argument("--display-name", default="BeeBEEP console", help="Display name passed to BeeBEEP binary and auth payload")
    parser.add_argument("--identity-seed", default="beebeep-console", help="Identity seed passed to BeeBEEP binary")
    parser.add_argument("--console-name", default="beebeep-console", help="Console name for BeeBEEP")

    args = parser.parse_args()

    if args.attach and not args.socket:
        parser.error("--attach requires --socket")
    if args.debug and (args.attach or args.password or args.password_file):
        parser.error("--debug launches with no password: not with --attach, --password or --password-file")
    if not args.attach and args.executable and not Path(args.executable).is_file():
        parser.error(f"--executable {args.executable} is not a file")

    beebeep_process = None
    owned_password_file = None

    if args.attach:
        socket_path = console_socket_for(args.socket)
        password = resolve_password_for_attach(args)
    else:
        root = repo_root()
        executable = Path(args.executable) if args.executable else find_executable(root)
        console_name_value = args.socket or generate_console_name(args.console_name)
        socket_path = console_socket_for(console_name_value)
        password, password_file, owns_file = resolve_password_for_launch(args)
        if owns_file:
            owned_password_file = password_file

        log("[INFO]", f"executable:    {executable}")
        log("[INFO]", f"socket:        {socket_path}")
        log("[INFO]", f"display-name:  {args.display_name}")
        log("[INFO]", f"identity-seed: {args.identity_seed}")
        if args.debug:
            log("[INFO]", "console:       --console-debug (no password)")
        else:
            log("[INFO]", f"password:      {args.role}:{password}  (file: {password_file})")

        beebeep_process = launch_beebeep(
            executable,
            console_name_value,
            socket_path,
            password_file,
            args.display_name,
            args.identity_seed,
            args.launch_args
        )

    session = ConsoleSession(
        socket_path,
        password,
        auto_auth=not args.no_auto_auth,
        display_name=args.display_name
    )
    session.connect()

    print(HELP_TEXT)

    try:
        while True:
            try:
                line = input("> ")
            except EOFError:
                break

            stripped = line.strip()
            if not stripped:
                continue
            if stripped == "/exit":
                break
            if stripped == "/help":
                print(HELP_TEXT)
                continue
            if stripped == "/close":
                session.close()
                continue
            if stripped == "/connect":
                session.connect()
                continue

            try:
                command = parse_input_line(line, session.argument_types)
            except ValueError as e:
                log("[LOCAL ERROR]", str(e))
                continue

            session.send(command)
    except KeyboardInterrupt:
        pass
    finally:
        if session.connected:
            session.close()
        if beebeep_process is not None:
            if args.keep_running:
                log("[INFO]", f"leaving BeeBEEP (pid {beebeep_process.pid}) running -- --keep-running was given")
            else:
                stop_beebeep(beebeep_process)
        if owned_password_file:
            try:
                os.remove(owned_password_file)
            except OSError:
                pass


if __name__ == "__main__":
    main()
    
