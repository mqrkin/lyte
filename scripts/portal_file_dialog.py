#!/usr/bin/env python3
"""Asks xdg-desktop-portal's FileChooser for a path; prints OK<TAB>path, CANCEL or ERROR<TAB>msg."""
import os
import sys
import time
from urllib.parse import unquote, urlparse

import gi
gi.require_version("Gio", "2.0")
from gi.repository import Gio, GLib


def fail(msg):
    print("ERROR\t" + str(msg).replace("\t", " ").replace("\n", " "))
    sys.exit(0)


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("open", "save"):
        fail("usage: portal_file_dialog.py open|save [dir] [name]")
    mode = sys.argv[1]
    cur_dir = sys.argv[2] if len(sys.argv) > 2 else ""
    cur_name = sys.argv[3] if len(sys.argv) > 3 else ""
    try:
        conn = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    except Exception as e:
        fail(e)
    token = "lyte_%d_%d" % (os.getpid(), time.time_ns())
    sender = conn.get_unique_name().lstrip(":").replace(".", "_")
    req_path = "/org/freedesktop/portal/desktop/request/%s/%s" % (sender, token)
    loop = GLib.MainLoop()
    outcome = {"text": "ERROR\tportal returned no response"}

    def finish(text):
        outcome["text"] = text
        loop.quit()

    def on_response(_conn, _sender, _path, _iface, _signal, params):
        try:
            code, results = params.unpack()
        except Exception:
            finish("ERROR\tmalformed portal response")
            return
        if code != 0:
            finish("CANCEL")
            return
        uris = results.get("uris")
        if not uris:
            finish("CANCEL")
            return
        path = unquote(urlparse(str(uris[0])).path)
        if not path:
            finish("CANCEL")
            return
        finish("OK\t" + path)

    sub = conn.signal_subscribe(
        "org.freedesktop.portal.Desktop",
        "org.freedesktop.portal.Request",
        "Response",
        req_path,
        None,
        Gio.DBusSignalFlags.NONE,
        on_response,
    )

    def on_call(proxy, res):
        try:
            returned = proxy.call_finish(res).unpack()[0]
            if returned and returned != req_path:
                conn.signal_subscribe(
                    "org.freedesktop.portal.Desktop",
                    "org.freedesktop.portal.Request",
                    "Response",
                    returned,
                    None,
                    Gio.DBusSignalFlags.NONE,
                    on_response,
                )
        except GLib.Error as e:
            finish("ERROR\t" + e.message)

    options = {"handle_token": GLib.Variant("s", token)}
    if cur_dir:
        options["current_folder"] = GLib.Variant("ay", cur_dir.encode("utf-8") + b"\0")
    if mode == "save" and cur_name:
        options["current_name"] = GLib.Variant("s", cur_name)
    try:
        proxy = Gio.DBusProxy.new_sync(
            conn,
            Gio.DBusProxyFlags.NONE,
            None,
            "org.freedesktop.portal.Desktop",
            "/org/freedesktop/portal/desktop",
            "org.freedesktop.portal.FileChooser",
            None,
        )
    except Exception as e:
        fail(e)
    method = "OpenFile" if mode == "open" else "SaveFile"
    title = "Open File" if mode == "open" else "Save File As"
    proxy.call(method, GLib.Variant("(ssa{sv})", ("", title, options)), Gio.DBusCallFlags.NONE, -1, None, on_call)
    loop.run()
    conn.signal_unsubscribe(sub)
    print(outcome["text"])


if __name__ == "__main__":
    main()
