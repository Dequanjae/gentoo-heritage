from pathlib import Path
import sys
sys.path.insert(0,str(Path('config/sxwm/heritage').resolve()))
from notices import Inbox,GLib,Gio,XML
class Reply:
    def return_value(self,v):self.value=v
class Stub:
    def emit_signal(self,*args):pass
assert len(Gio.DBusNodeInfo.new_for_xml(XML).interfaces)==2
i=Inbox.__new__(Inbox)
i.items={}
i.bus=Stub()
i.serial=0
i.changed=lambda _:None
def send(old):
    args=GLib.Variant('(susssasa{sv}i)',('Test',old,'','Hello','Example',[],{},-1))
    reply=Reply()
    i.handle(None,None,None,None,'Notify',args,reply)
    return reply.value.unpack()[0]
key=send(0)
i.items[key]['pin']=True
assert send(key)==key and i.items[key]['pin']
for _ in range(90):send(0)
assert len(i.items)==80 and key in i.items
i.close(key)
assert key not in i.items
print('Notification replacement, pinning, limits and dismissal passed.')
