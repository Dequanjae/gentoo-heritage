import sys
from gi.repository import Gio, GLib
bus=Gio.bus_get_sync(Gio.BusType.SESSION,None)
bus.call_sync('org.gentoo.Heritage','/org/gentoo/Heritage','org.gentoo.Heritage',
              'Help' if 'help' in sys.argv else 'Show',None,None,Gio.DBusCallFlags.NONE,3000,None)
