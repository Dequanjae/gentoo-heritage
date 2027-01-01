#!/usr/bin/env python3
"""Heritage: lightweight X11 application menu for sxwm."""
from pathlib import Path
import configparser
import fcntl
import os
import pwd
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
HOME = Path.home()
CANDIDATES = {
    "network": ("nm-connection-editor", "connman-gtk"),
    "sound": ("pavucontrol", "pavucontrol-qt", "alsamixergui"),
    "display": ("arandr", "lxrandr"),
    "appearance": ("lxappearance",),
}
FAVORITES = tuple((name, icon, (cmd,)) for name,icon,cmd in [
 ('XFE','system-file-manager','xfe'),('Browser','chromium','heritage-browser'),('GIMP','gimp','gimp'),('Terminal','utilities-terminal','heritage-terminal'),('Ark','ark','ark'),('Steam','steam','steam'),('X File Image','image-x-generic','xfi'),('X File Write','accessories-text-editor','xfw')])
FAVORITES=tuple((title,icon,('xfw','xfwrite') if title=='X File Write' else ('xfi','xfimage') if title=='X File Image' else names) for title,icon,names in FAVORITES)
def profile():
    cfg = configparser.ConfigParser(interpolation=None)
    cfg.read(HOME / ".config/heritage/profile.ini", encoding="utf-8")
    pw = pwd.getpwuid(os.getuid())
    name = cfg.get("Profile", "name", fallback="").strip() or pw.pw_gecos.split(",")[0] or pw.pw_name
    avatar = cfg.get("Profile", "avatar", fallback="").strip()
    image = Path(os.path.expanduser(avatar)) if avatar else HOME / ".face"
    return name, image

def executable(names):
    return next((path for name in names if (path := shutil.which(name))), None)

def launch(args):
    subprocess.Popen(args, stdin=subprocess.DEVNULL, start_new_session=True)

def main():
    import gi
    gi.require_version("Gtk", "3.0")
    from gi.repository import Gtk, Gdk, Gio, GLib, GdkPixbuf, Pango
    # Single instance per DISPLAY; do not kill another user's/menu's process.
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR") or (HOME / ".cache" / "heritage"))
    runtime.mkdir(parents=True, exist_ok=True)
    key = "".join(c if c.isalnum() else "_" for c in os.environ.get("DISPLAY", "X11"))
    lock = (runtime / ("heritage-menu-" + key + ".lock")).open("w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        return
    css = Gtk.CssProvider()
    css.load_from_path(str(HERE / "menu.css"))
    Gtk.StyleContext.add_provider_for_screen(
        Gdk.Screen.get_default(), css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
    )
    win = Gtk.Window(type=Gtk.WindowType.POPUP)
    win.set_wmclass("heritage-menu","HeritageMenu")
    win.set_name("heritage")
    win.set_default_size(520, 480)
    win.set_resizable(False)
    win.set_accept_focus(True)
    win.set_app_paintable(True)
    screen = win.get_screen()
    if screen.get_rgba_visual():
        win.set_visual(screen.get_rgba_visual())
    seat = Gdk.Display.get_default().get_default_seat()
    grabbed = False
    closing = False

    def dismiss(*_):
        nonlocal closing
        if closing:
            return
        closing = True
        if grabbed:
            seat.ungrab()
        win.destroy()
        Gtk.main_quit()

    def show_error(message):
        # Keep errors within the popup so an active seat grab cannot block a dialog.
        status.set_text(message)
        status.show()

    def run_command(cmd):
        try:
            launch(cmd)
        except OSError as err:
            show_error(str(err))
            return
        dismiss()

    def command(names, *args):
        path = executable(names)
        if path:
            run_command([path, *args])
        else:
            show_error("Not installed: " + " / ".join(names))

    def open_folder(path):
        if not path.is_dir():
            show_error("Folder not found: " + path.name)
            return
        command(("xfe",), str(path))

    def folder_path(kind, fallback):
        path = GLib.get_user_special_dir(kind)
        return Path(path) if path else HOME / fallback

    outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
    outer.set_name("shell")
    overlay = Gtk.Overlay()
    win.add(overlay)
    outer.set_margin_top(38)
    overlay.add(outer)
    body = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
    outer.pack_start(body, True, True, 0)
    left = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=5)
    left.set_name("applications")
    left.set_size_request(282, -1)
    body.pack_start(left, True, True, 0)
    heading = Gtk.Label(label="Favorites", xalign=0)
    heading.set_name("section")
    left.pack_start(heading, False, False, 0)
    scroller = Gtk.ScrolledWindow()
    scroller.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
    scroller.set_size_request(-1, 306)
    listing = Gtk.ListBox()
    listing.set_selection_mode(Gtk.SelectionMode.SINGLE)
    listing.set_activate_on_single_click(True)
    scroller.add(listing)
    left.pack_start(scroller, True, True, 0)
    all_button = Gtk.Button(label="All applications  ›")
    all_button.set_name("allapps")
    left.pack_start(all_button, False, False, 0)
    search = Gtk.SearchEntry()
    search.set_placeholder_text("Search installed apps")
    left.pack_start(search, False, False, 0)
    right = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=5)
    right.set_name("places")
    right.set_size_request(192, -1)
    body.pack_start(right, False, False, 0)

    name, avatar = profile()
    tile = Gtk.Box()
    tile.set_halign(Gtk.Align.END)
    tile.set_valign(Gtk.Align.START)
    tile.set_margin_end(72)
    tile.set_margin_top(2)
    tile.set_name("profile")
    photo = Gtk.Image.new_from_icon_name("avatar-default", Gtk.IconSize.DIALOG)
    if not avatar.is_file(): avatar=HERE.parent/"icons/gentoo.png"
    if avatar.is_file():
        try:
            photo.set_from_pixbuf(GdkPixbuf.Pixbuf.new_from_file_at_scale(str(avatar), 64, 64, True))
        except GLib.Error:
            pass
    photo.set_size_request(64,64)
    tile.add(photo)
    overlay.add_overlay(tile)
    userlabel = Gtk.Label(label=name, xalign=0.5)
    userlabel.set_name("username")
    userlabel.set_max_width_chars(17)
    userlabel.set_ellipsize(Pango.EllipsizeMode.END)
    userlabel.set_margin_top(36)
    right.pack_start(userlabel, False, False, 0)

    def button(box, title, icon, action):
        b = Gtk.Button()
        b.set_name("shortcut")
        row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        key={'Home':'home','File system':'root','Network':'network','System Settings':'settings','Ask Larry':'larry-face'}.get(title,title)
        file=HERE.parent/'icons'/(key+'.png')
        img=(Gtk.Image.new_from_pixbuf(GdkPixbuf.Pixbuf.new_from_file_at_scale(str(file),20,20,True))
             if file.exists() else Gtk.Image.new_from_icon_name(icon,Gtk.IconSize.MENU))
        row.pack_start(img,False,False,0)
        row.pack_start(Gtk.Label(label=title, xalign=0), True, True, 0)
        b.add(row)
        b.connect("clicked", lambda *_: action())
        box.pack_start(b, False, False, 0)
        return b

    button(right, "Home", "user-home", lambda: open_folder(HOME))
    for title, icon, enum, fallback in (
        ("Documents", "folder-documents", GLib.UserDirectory.DIRECTORY_DOCUMENTS, "Documents"),
        ("Downloads", "folder-download", GLib.UserDirectory.DIRECTORY_DOWNLOAD, "Downloads"),
        ("Pictures", "folder-pictures", GLib.UserDirectory.DIRECTORY_PICTURES, "Pictures"),
    ):
        button(right, title, icon, lambda e=enum,f=fallback: open_folder(folder_path(e,f)))
    button(right, "File system", "drive-harddisk", lambda: open_folder(Path("/")))
    right.pack_start(Gtk.Separator(), False, False, 2)
    quick = Gtk.Label(label="Quick settings", xalign=0)
    quick.set_name("quick")
    right.pack_start(quick, False, False, 0)
    button(right, "Network", "network-wireless", lambda: command(CANDIDATES["network"]))
    button(right, "Sound", "audio-volume-high", lambda: command(CANDIDATES["sound"]))
    button(right, "Display", "video-display", lambda: command(CANDIDATES["display"]))
    button(right, "Appearance", "preferences-desktop-theme", lambda: command(CANDIDATES["appearance"]))

    button(right, "System Settings", "preferences-system", lambda: run_command([sys.executable,str(HERE/'control.py')]))
    button(right, "Ask Larry", "help-browser", lambda: run_command([sys.executable,str(HERE/'larry.py'),'help']))
    button(right, "Power", "system-shutdown", lambda: run_command([sys.executable,str(HERE/'control.py'),'power']))
    # Installed applications come from freedesktop desktop entries via GIO.
    apps = sorted((app for app in Gio.AppInfo.get_all() if app.should_show()),
                  key=lambda app: (app.get_display_name() or "").casefold())
    all_apps = False

    def run_app(app):
        try:
            if not app.launch([], None):
                show_error("Unable to launch " + app.get_display_name())
                return
        except GLib.Error as err:
            show_error(str(err))
            return
        dismiss()

    def add_app(title, icon, callback):
        row = Gtk.ListBoxRow()
        row.action = callback
        h = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        custom = HERE.parent/'icons'/(('chromium' if title=='Browser' else title.lower())+'.png')
        if isinstance(icon,str) and custom.is_file():
            img = Gtk.Image.new_from_pixbuf(GdkPixbuf.Pixbuf.new_from_file_at_scale(str(custom),26,26,True))
        elif isinstance(icon, str):
            img = Gtk.Image.new_from_icon_name(icon, Gtk.IconSize.LARGE_TOOLBAR)
        elif icon:
            img = Gtk.Image.new_from_gicon(icon, Gtk.IconSize.LARGE_TOOLBAR)
        else:
            img = Gtk.Image.new_from_icon_name("application-x-executable", Gtk.IconSize.LARGE_TOOLBAR)
        h.pack_start(img, False, False, 0)
        label = Gtk.Label(label=title, xalign=0)
        label.set_ellipsize(Pango.EllipsizeMode.END)
        h.pack_start(label, True, True, 0)
        row.add(h)
        listing.add(row)

    def populate(*_):
        for child in listing.get_children():
            listing.remove(child)
        term = search.get_text().casefold().strip()
        heading.set_text("Search results" if term else "All applications" if all_apps else "Favorites")
        if not all_apps and not term:
            for title, icon, names in FAVORITES:
                if executable(names):
                    add_app(title, icon, lambda n=names: command(n))
        else:
            for app in apps:
                name = app.get_display_name() or ""
                info = " ".join((name, app.get_description() or "", app.get_executable() or "")).casefold()
                if term and not all(word in info for word in term.split()):
                    continue
                add_app(name, app.get_icon(), lambda a=app: run_app(a))
        rows = listing.get_children()
        if not rows:
            unavailable = Gtk.Label(label="No matching apps")
            row = Gtk.ListBoxRow()
            row.add(unavailable)
            row.set_activatable(False)
            listing.add(row)
        else:
            listing.select_row(rows[0])
        listing.show_all()

    def toggle_all(*_):
        nonlocal all_apps
        all_apps = not all_apps
        search.set_text("")
        all_button.set_label("‹  Favorites" if all_apps else "All applications  ›")
        populate()

    listing.connect("row-activated", lambda _, row: getattr(row,"action",lambda:None)())
    search.connect("changed", populate)
    search.connect("activate", lambda *_: getattr(listing.get_selected_row(),"action",lambda:None)())
    all_button.connect("clicked", toggle_all)

    footer = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=7)
    footer.set_name("footer")
    status = Gtk.Label(label="", xalign=0)
    status.set_name("status")
    status.set_line_wrap(True)
    status.set_max_width_chars(32)
    footer.pack_start(status, True, True, 0)
    lockbtn = Gtk.Button(label="Lock")
    lockbtn.connect("clicked", lambda *_: command(("i3lock",), "-c", "101010"))
    footer.pack_end(lockbtn, False, False, 0)
    exitbtn = Gtk.Button(label="End session")
    footer.pack_end(exitbtn, False, False, 0)
    confirm = False

    def end_session(*_):
        nonlocal confirm
        if not confirm:
            confirm = True
            exitbtn.set_label("Confirm logout")
            show_error("Ends this sxwm session. Save open work first.")
            return
        command(("xdotool",), "sleep", "0.2", "key", "--clearmodifiers", "super+shift+e")

    exitbtn.connect("clicked", end_session)
    outer.pack_start(footer, False, False, 0)
    win.connect("delete-event", lambda *_: (dismiss(), True)[1])
    win.connect("key-press-event", lambda _,event: (dismiss(),True)[1] if event.keyval==Gdk.KEY_Escape else False)

    def outside(_, event):
        x,y = win.get_position()
        w,h = win.get_size()
        if not (x <= event.x_root < x+w and y <= event.y_root < y+h):
            dismiss()
            return True
        return False
    win.add_events(Gdk.EventMask.BUTTON_PRESS_MASK)
    win.connect("button-press-event", outside)
    populate()
    win.show_all()
    search.grab_focus()
    display = Gdk.Display.get_default()
    monitor = display.get_primary_monitor() or display.get_monitor(0)
    if monitor:
        area = monitor.get_workarea()
        geometry = monitor.get_geometry()
        w,h = win.get_size()
        panel = 58 if area.y+area.height >= geometry.y+geometry.height else 0
        win.move(area.x+6, max(area.y+6, area.y+area.height-h-panel-6))
    # A popup is override-redirect on X11; grab input explicitly.
    try:
        result = seat.grab(win.get_window(), Gdk.SeatCapabilities.ALL, True, None, None, None, None)
        grabbed = result == Gdk.GrabStatus.SUCCESS
    except (TypeError, GLib.Error):
        grabbed = False
    if not grabbed:
        win.get_window().focus(Gdk.CURRENT_TIME)
    Gtk.main()

if __name__ == "__main__":
    if "--check" in sys.argv:
        name, avatar = profile()
        print("Heritage profile:", name, "| avatar:", avatar)
        assert name
        assert executable(("definitely-not-a-real-command-heritage",)) is None
        print("Profile and command lookup checks passed.")
    else:
        try:
            main()
        except ImportError:
            # Rofi remains an emergency fallback if GTK/PyGObject has not been installed.
            if shutil.which("rofi"):
                os.execvp("rofi", ["rofi", "-show", "drun"])
            raise
