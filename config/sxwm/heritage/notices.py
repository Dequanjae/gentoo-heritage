"""Small session-only notification inbox. Never writes message text to disk."""
from gi.repository import Gio,GLib
NAME='org.freedesktop.Notifications'
OWN='org.gentoo.Heritage'
XML="""<node>
<interface name="org.freedesktop.Notifications">
<method name="Notify"><arg type="s"/><arg type="u"/><arg type="s"/><arg type="s"/><arg type="s"/><arg type="as"/><arg type="a{sv}"/><arg type="i"/><arg type="u" direction="out"/></method>
<method name="CloseNotification"><arg type="u"/></method>
<method name="GetCapabilities"><arg type="as" direction="out"/></method>
<method name="GetServerInformation"><arg type="s" direction="out"/><arg type="s" direction="out"/><arg type="s" direction="out"/><arg type="s" direction="out"/></method>
<signal name="NotificationClosed"><arg type="u"/><arg type="u"/></signal>
</interface>
<interface name="org.gentoo.Heritage"><method name="Show"/><method name="Help"/></interface>
</node>"""

class Inbox:
    def __init__(self,changed):
        self.changed=changed
        self.items={}
        self.serial=0
        self.bus=Gio.bus_get_sync(Gio.BusType.SESSION,None)
        self.node=Gio.DBusNodeInfo.new_for_xml(XML)
        for interface in self.node.interfaces:
            name=interface.name
            self.bus.register_object('/'+name.replace('.','/'),interface,self.handle,None,None)
            Gio.bus_own_name_on_connection(self.bus,name,Gio.BusNameOwnerFlags.DO_NOT_QUEUE,None,
                lambda conn,n:print('Service already in use:',n,flush=True))
    def close(self,key,reason=2):
        if self.items.pop(key,None) is not None:
            self.bus.emit_signal(None,'/org/freedesktop/Notifications',NAME,
                'NotificationClosed',GLib.Variant('(uu)',(key,reason)))
            self.changed('update')
    def handle(self,bus,sender,path,interface,method,params,reply):
        values=params.unpack()
        result=None
        if method=='GetCapabilities':result=GLib.Variant('(as)',(['body'],))
        elif method=='GetServerInformation':result=GLib.Variant('(ssss)',('Larry','Gentoo Heritage','1.0','1.2'))
        elif method=='CloseNotification':self.close(values[0],3)
        elif method=='Notify':
            app,old,icon,title,body,actions,hints,timeout=values
            self.serial+=1
            key=old if old in self.items else self.serial
            prior=self.items.pop(key,{})
            if len(self.items)>=80:
                victim=next((i for i,v in self.items.items() if not v['pin']),next(iter(self.items)))
                self.close(victim,1)
            self.items[key]=dict(title=(title or app)[:120],body=body[:700],icon=icon if icon and '/' not in icon else 'dialog-information',
                pin=prior.get('pin',False),unread=True,timeout=timeout)
            result=GLib.Variant('(u)',(key,))
            self.changed('new')
        elif method in ('Help','Show'):self.changed(method)
        reply.return_value(result)
