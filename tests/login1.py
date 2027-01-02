"""Minimal login1 fixture on the private test bus. Never suspend the runner."""
import os
import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
name = dbus.service.BusName('org.freedesktop.login1', bus, do_not_queue=True)
root = '/org/freedesktop/login1'
session = root + '/session/test'
manager = 'org.freedesktop.login1.Manager'
seat = 'org.freedesktop.login1.Session'


class Manager(dbus.service.Object):
    @dbus.service.method(manager, 'u', 'o')
    def GetSessionByPID(self, pid):
        return session

    @dbus.service.method(manager, 's', 'o')
    def GetSession(self, identifier):
        return session

    @dbus.service.method(manager, 'ssss', 'h')
    def Inhibit(self, what, who, why, mode):
        with open(os.devnull, 'rb') as dummy:
            return dbus.types.UnixFd(dummy.fileno())

    @dbus.service.signal(manager, signature='b')
    def PrepareForSleep(self, active):
        pass

    @dbus.service.method('org.gentoo.Test', 'b', '')
    def Sleep(self, active):
        self.PrepareForSleep(active)


class Session(dbus.service.Object):
    @dbus.service.method(seat, 'b', '')
    def SetLockedHint(self, active):
        pass

    @dbus.service.method(seat, 'b', '')
    def SetIdleHint(self, active):
        pass


objects = Manager(name, root), Session(name, session)
GLib.MainLoop().run()
