#!/usr/bin/env python3
import gi,sys,subprocess,shutil
from pathlib import Path
gi.require_version('Gtk','3.0')
from gi.repository import Gtk,Gdk,GLib
here=Path(__file__).resolve().parent
prefs=Path.home()/'.config/heritage'
prefs.mkdir(parents=True,exist_ok=True)
power='power' in sys.argv
w=Gtk.Window(title='Gentoo Heritage — '+('Power' if power else 'System Settings'))
w.set_border_width(14)
w.set_default_size(430,270)
w.connect('destroy',Gtk.main_quit)
box=Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=9)
w.add(box)
title=Gtk.Label(xalign=0)
title.set_markup('<b>'+('Power options' if power else 'Desktop settings')+'</b>')
box.add(title)
grid=Gtk.Grid(column_spacing=8,row_spacing=8,column_homogeneous=True)
box.add(grid)
status=Gtk.Label(xalign=0)
status.set_line_wrap(True)
status.set_max_width_chars(50)
def action(label,icon,cmd,confirm=False):
    idx=len(grid.get_children())
    b=Gtk.Button(label=label)
    b.set_image(Gtk.Image.new_from_icon_name(icon,Gtk.IconSize.LARGE_TOOLBAR))
    b.set_always_show_image(True)
    b.set_size_request(183,46)
    grid.attach(b,idx%2,idx//2,1,1)
    def run(*_):
        if confirm:
            d=Gtk.MessageDialog(transient_for=w,modal=True,message_type=Gtk.MessageType.QUESTION,
                buttons=Gtk.ButtonsType.OK_CANCEL,text=label+'? Save your work first.')
            ok=d.run()==Gtk.ResponseType.OK
            d.destroy()
            if not ok:return
        try:
            if cmd[0]=='dbus-send':
                subprocess.run(cmd,timeout=45,check=True,capture_output=True,text=True)
            else:subprocess.Popen(cmd)
        except subprocess.CalledProcessError as e:status.set_text(e.stderr.strip())
        except (OSError,subprocess.TimeoutExpired) as e:status.set_text(str(e))
    b.connect('clicked',run)
if power:
    action('Lock','system-lock-screen',['i3lock','-c','101010'])
    for label,method,icon in [('Suspend','Suspend','system-suspend'),('Restart','Reboot','system-reboot'),('Shut down','PowerOff','system-shutdown')]:
        action(label,icon,['dbus-send','--system','--print-reply','--dest=org.freedesktop.login1',
            '/org/freedesktop/login1','org.freedesktop.login1.Manager.'+method,'boolean:true'],True)
    action('Log out','system-log-out',['xdotool','key','--clearmodifiers','super+shift+e'],True)
else:
    walls=Path.home()/'Pictures/Wallpapers'
    action('Wallpapers','preferences-desktop-wallpaper',['xfe',str(walls if walls.is_dir() else here.parent/'Wallpaper' if (here.parent/'Wallpaper').is_dir() else Path.home())])
    action('Display','video-display',['arandr'])
    action('Network','network-wired',['nm-connection-editor'])
    action('Sound','audio-volume-high',['pavucontrol'])
    action('Notifications','dialog-information',[sys.executable,str(here/'larry.py'),'show'])
    action('Power','system-shutdown',[sys.executable,__file__,'power'])
    if shutil.which('lxappearance'):action('Appearance','preferences-desktop-theme',['lxappearance'])
    f=prefs/'wallpaper-interval'
    spin=Gtk.SpinButton.new_with_range(1,120,1)
    try:minutes=int(f.read_text())/60
    except (OSError,ValueError):minutes=10
    spin.set_value(minutes)
    spin.connect('value-changed',lambda x:f.write_text(str(x.get_value_as_int()*60)))
    line=Gtk.Box(spacing=10)
    line.add(Gtk.Label(label='Change wallpaper every (minutes)'))
    line.add(spin)
    box.add(line)
    quiet=prefs/'quiet'
    toggle=Gtk.CheckButton(label='Silence Larry pop-ups')
    toggle.set_active(quiet.exists())
    toggle.connect('toggled',lambda x:quiet.touch() if x.get_active() else quiet.unlink(missing_ok=True))
    box.add(toggle)
box.add(status)
w.show_all()
Gtk.main()
