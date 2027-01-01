#!/usr/bin/env python3
import gi,math,subprocess,sys,datetime,shutil,os
from pathlib import Path
gi.require_version('Gtk','3.0')
gi.require_version('Gdk','3.0')
gi.require_version('GdkX11','3.0')
from gi.repository import GdkX11
from gi.repository import Gtk,Gdk,GLib,GdkPixbuf
import cairo
from notices import Inbox
HERE=Path(__file__).resolve().parent
ICONS=HERE.parent/'icons'
HOME=Path.home()
PREF=HOME/'.config/heritage'
APPS=[('XFE','system-file-manager','xfe'),('Browser','chromium','heritage-browser'),
      ('GIMP','gimp','gimp'),('st','utilities-terminal','heritage-terminal'),
      ('Ark','ark','ark'),('Steam','steam','steam')]
def execute(*args):
    try:subprocess.Popen(args,start_new_session=True)
    except OSError as e:
        d=Gtk.MessageDialog(buttons=Gtk.ButtonsType.CLOSE,text=str(e))
        d.run()
        d.destroy()
def script(name,*args):execute(sys.executable,str(HERE/(name+'.py')),*args)
def pix(name,fallback,size):
    file=ICONS/(name+'.png')
    if file.is_file():return GdkPixbuf.Pixbuf.new_from_file_at_scale(str(file),size,size,True)
    theme=Gtk.IconTheme.get_default()
    for key in (fallback,'application-x-executable','image-missing'):
        try:return theme.load_icon(key,size,Gtk.IconLookupFlags.FORCE_SIZE)
        except GLib.Error:pass
    blank=GdkPixbuf.Pixbuf.new(GdkPixbuf.Colorspace.RGB,True,8,size,size)
    blank.fill(0x8a9accff)
    return blank
def image(name,fallback,size):return Gtk.Image.new_from_pixbuf(pix(name,fallback,size))
def button(child,title,cb):
    b=Gtk.Button()
    b.add(child)
    b.set_tooltip_text(title)
    b.connect('clicked',lambda *_:cb())
    return b
def glass(win,name):
    win.set_name(name)
    win.set_wmclass('heritage','Heritage')
    visual=win.get_screen().get_rgba_visual()
    if visual:win.set_visual(visual)
    win.set_decorated(False)
    win.set_keep_above(True)
    win.set_skip_taskbar_hint(True)
def area():
    d=Gdk.Display.get_default()
    return (d.get_primary_monitor() or d.get_monitor(0)).get_geometry()
def art(name,fallback,orb=False):
    s=38 if orb else 33
    pic=pix(name,fallback,s)
    canvas=Gtk.DrawingArea()
    canvas.set_size_request(61 if orb else 37,60 if orb else 46)
    def draw(widget,c):
        w=widget.get_allocated_width()
        h=widget.get_allocated_height()
        mid=w/2
        if orb:
            c.translate(0,h/2-30)
            for rad,color in [(29,(0,0,0,.56)),(27.6,(.95,.9,1,.94))]:
                c.arc(mid,30,rad,0,2*math.pi)
                c.set_source_rgba(*color)
                c.fill()
            g=cairo.RadialGradient(mid-8,13,2,mid,30,27)
            for i,r,b in [(0,.91,1),(.39,.57,.93),(.74,.28,.61),(.93,.18,.39),(1,.69,1)]:
                g.add_color_stop_rgb(i,r,r*.70,b)
            c.arc(mid,30,26.7,0,2*math.pi)
            c.set_source(g)
            c.fill()
        x=round(mid-pic.get_width()/2)
        y=round((60-pic.get_height())/2) if orb else 4
        Gdk.cairo_set_source_pixbuf(c,pic,x+1,y+2)
        mask=c.get_source()
        c.set_source_rgba(0,0,0,.78)
        c.mask(mask)
        Gdk.cairo_set_source_pixbuf(c,pic,x,y)
        c.paint()
        if orb:
            c.translate(mid,16)
            c.scale(21,10)
            c.arc(0,0,1,0,2*math.pi)
            c.set_source_rgba(1,1,1,.24)
            c.fill()
        else:
            c.translate(0,2*(y+pic.get_height())+2)
            c.scale(1,-1)
            Gdk.cairo_set_source_pixbuf(c,pic,x,y)
            gradient=cairo.LinearGradient(0,y+pic.get_height(),0,y+pic.get_height()-8)
            gradient.add_color_stop_rgba(0,1,1,1,.42)
            gradient.add_color_stop_rgba(1,1,1,1,0)
            c.mask(gradient)
        return True
    canvas.connect('draw',draw)
    return canvas
def clear(box):
    for w in box.get_children():w.destroy()
class Dock:
    def __init__(self):
        css=Gtk.CssProvider()
        css.load_from_path(str(HERE/'dock.css'))
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(),css,700)
        self.win=Gtk.Window()
        glass(self.win,'dock')
        self.win.set_type_hint(Gdk.WindowTypeHint.DOCK)
        self.win.set_accept_focus(False)
        self.win.stick()
        self.win.set_resizable(False)
        overlay=Gtk.Overlay()
        self.win.add(overlay)
        slab=Gtk.Box()
        slab.set_margin_top(14)
        slab.set_name('slab')
        overlay.add(slab)
        orb=button(art('gentoo','start-here',True),'Gentoo Heritage',lambda:script('menu'))
        orb.set_name('orb')
        orb.set_halign(Gtk.Align.START)
        orb.set_valign(Gtk.Align.END)
        overlay.add_overlay(orb)
        slab.pack_start(Gtk.Label(width_chars=1),False,False,26)
        for title,fallback,cmd in APPS:
            slab.pack_start(button(art('chromium' if cmd=='heritage-browser' else title.lower(),fallback),title,lambda a=cmd:execute(a)),False,False,0)
        self.tasks=Gtk.Box(spacing=2)
        slab.pack_start(self.tasks,True,True,6)
        self.net=Gtk.Image()
        self.bat=Gtk.Label()
        self.clock=Gtk.Label(justify=Gtk.Justification.CENTER)
        self.clock.set_name('clock')
        self.pins=Gtk.Box()
        slab.pack_start(self.pins,False,False,0)
        slab.pack_start(button(self.net,'Network',lambda:execute('nm-connection-editor')),False,False,0)
        slab.pack_start(button(image('sound','audio-volume-high',19),'Sound',lambda:execute('pavucontrol')),False,False,0)
        slab.pack_start(self.bat,False,False,2)
        face=Gtk.Overlay()
        face.add(image('larry-face','dialog-information',36))
        self.badge=Gtk.Label(halign=Gtk.Align.END,valign=Gtk.Align.START)
        self.badge.set_name('counter')
        face.add_overlay(self.badge)
        slab.pack_start(button(face,'Larry notifications',lambda:self.change('Show')),False,False,3)
        slab.pack_end(button(self.clock,'System settings',lambda:script('control')),False,False,0)
        self.win.add_events(Gdk.EventMask.BUTTON_PRESS_MASK)
        self.win.connect('button-press-event',self.context)
        self.win.connect('destroy',Gtk.main_quit)
        self.place()
        self.win.show_all()
        self.win.get_screen().connect('monitors-changed',lambda *_:self.place())
        self.popup=None
        self.timer=None
        self.inbox=Inbox(self.change)
        self.change('update')
        self.previous=None
        self.desktop=None
        self.win.get_screen().connect('composited-changed',lambda *_:self.shortcuts())
        self.shortcuts()
        self.tick()
        GLib.timeout_add_seconds(2,self.tick)
    def shortcuts(self):
        if self.desktop:self.desktop.destroy()
        self.desktop=None
        if not self.win.get_screen().is_composited():return
        m=area()
        w=Gtk.Window(type=Gtk.WindowType.POPUP)
        self.desktop=w
        w.set_name('desktop-icons')
        w.set_type_hint(Gdk.WindowTypeHint.DESKTOP)
        w.set_visual(w.get_screen().get_rgba_visual())
        w.set_accept_focus(False)
        w.set_keep_below(True)
        column=Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=14)
        w.add(column)
        targets=[('Home','home',HOME),('File System','root',Path('/')),
                 ('Documents','Documents',HOME/'Documents'),('Downloads','Downloads',HOME/'Downloads'),
                 ('Pictures','Pictures',HOME/'Pictures')]
        def activate(b,event,path):
            if event.button==3:return self.context(b,event)
            if event.button!=1:return False
            for other in column.get_children():other.set_active(other==b)
            if event.type==Gdk.EventType.DOUBLE_BUTTON_PRESS:execute('xfe',str(path))
            return True
        for title,key,path in targets:
            if not path.is_dir():continue
            b=Gtk.ToggleButton()
            inner=Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=2)
            inner.add(image(key,'user-home' if key=='home' else 'folder',44))
            inner.add(Gtk.Label(label=title))
            b.add(inner)
            b.connect('button-press-event',activate,path)
            column.add(b)
        w.move(m.x+12,m.y+18)
        w.show_all()
        w.get_window().lower()
    def place(self):
        m=area()
        self.win.set_size_request(m.width,62)
        self.win.move(m.x,m.y+m.height-62)
        GLib.idle_add(self.strut)
    def strut(self):
        wid=str(self.win.get_window().get_xid())
        m=area()
        size=self.win.get_screen().get_height()-m.y-m.height+52
        for prop,values in [('_NET_WM_STRUT_PARTIAL',[0,0,0,size,0,0,0,0,0,0,m.x,m.x+m.width-1]),('_NET_WM_STRUT',[0,0,0,size])]:
            execute('xprop','-id',wid,'-f',prop,'32c','-set',prop,','.join(map(str,values)))
        return False
    def tick(self):
        self.clock.set_text(datetime.datetime.now().strftime('%I:%M %p\n%a, %b %d'))
        interfaces=[]
        for path in Path('/sys/class/net').glob('*/operstate'):
            try:
                if path.read_text().strip()=='up': interfaces.append(path.parent)
            except OSError:pass
        icon='network-wireless' if any((p/'wireless').exists() for p in interfaces) else 'network-wired' if interfaces else 'network-offline'
        self.net.set_from_icon_name(icon,Gtk.IconSize.SMALL_TOOLBAR)
        for capacity in Path('/sys/class/power_supply').glob('BAT*/capacity'):
            try:self.bat.set_text(capacity.read_text().strip()+'%')
            except OSError:pass
            break
        try: lines=subprocess.check_output(['wmctrl','-lx'],text=True,errors='replace',timeout=.6).splitlines()
        except (OSError,subprocess.SubprocessError):return True
        rows=[line.split(None,4) for line in lines]
        rows=[r for r in rows if len(r)==5 and r[1]!='-1' and r[2].lower()!='heritage.heritage']
        if rows!=self.previous:
            self.previous=rows
            clear(self.tasks)
            for wid,desk,cls,host,title in rows[:max(0,(area().width-650)//43)]:
                key=cls.split('.')[-1].lower()
                self.tasks.add(button(image(key,key,24),title,lambda i=wid:execute('wmctrl','-ia',i)))
            self.tasks.show_all()
        return True
    def context(self,w,e):
        if e.button!=3:return False
        menu=Gtk.Menu()
        for label,cb in [('Open XFE',lambda:execute('xfe')),('Terminal',lambda:execute('heritage-terminal')),
                         ('Ask Larry',lambda:self.change('Help')),('System Settings',lambda:script('control')),
                         ('Power',lambda:script('control','power'))]:
            item=Gtk.MenuItem(label=label)
            item.connect('activate',lambda _,f=cb:f())
            menu.append(item)
        self.context_menu=menu
        menu.show_all()
        menu.popup_at_pointer(e)
        return True
    def hide(self):
        if self.timer:GLib.source_remove(self.timer)
        self.timer=None
        if self.popup:self.popup.destroy()
        self.popup=None
    def change(self,mode):
        items=self.inbox.items
        if mode=='Show':
            for item in items.values():item['unread']=False
        count=sum(i['unread'] for i in items.values())
        self.badge.set_text(str(count))
        self.badge.set_visible(count>0)
        clear(self.pins)
        for key,item in list(reversed(items.items())):
            if item['pin'] and len(self.pins.get_children())<3:
                self.pins.add(button(image('notice',item['icon'],18),item['title'],lambda i=key:self.panel(i)))
        self.pins.show_all()
        if mode=='update':
            if self.popup:self.panel()
        elif mode=='Help':self.panel(helping=True)
        elif mode=='Show':self.panel()
        elif mode=='new' and not (PREF/'quiet').exists():self.panel(next(reversed(items)),auto=True)
    def panel(self,key=None,auto=False,helping=False):
        self.hide()
        w=Gtk.Window(type=Gtk.WindowType.POPUP)
        self.popup=w
        glass(w,'popup')
        row=Gtk.Box(spacing=4)
        w.add(row)
        row.pack_start(image('larry','dialog-information',72),False,False,0)
        box=Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=5)
        box.set_name('bubble')
        row.add(box)
        def label(msg):
            l=Gtk.Label(label=msg,xalign=0)
            l.set_line_wrap(True)
            l.set_max_width_chars(32)
            box.add(l)
        def actions(*pairs):
            bar=Gtk.Box(spacing=4)
            for name,cb in pairs:bar.add(button(Gtk.Label(label=name),name,cb))
            box.add(bar)
        items=self.inbox.items
        keys=list(reversed(items))
        if helping:
            label('Ask Larry')
            label('Super + E opens XFE. Super + Enter starts st. Right-click the panel for settings and power.')
        elif items:
            if key not in items:key=keys[0]
            item=items[key]
            if not auto:
                item['unread']=False
                n=sum(i['unread'] for i in items.values())
                self.badge.set_text(str(n))
                self.badge.set_visible(n>0)
            label(item['title'][:65])
            label(item['body'][:185])
            def toggle():
                item['pin']=not item['pin']
                self.change('update')
            actions(('Unpin' if item['pin'] else 'Pin',toggle),('Dismiss',lambda:self.inbox.close(key)),
                    ('Next',lambda:self.panel(keys[(keys.index(key)+1)%len(keys)])))
        else:label('No notifications')
        actions(('Ask Larry',lambda:self.panel(helping=True)),('Close',self.hide))
        w.show_all()
        m=area()
        width,height=w.get_size()
        w.move(m.x+m.width-width-12,m.y+m.height-height-68)
        if auto and items[key]['timeout']!=0:
            def expire():
                self.timer=None
                self.hide()
                return False
            self.timer=GLib.timeout_add(max(1000,items[key]['timeout'] if items[key]['timeout']>0 else 5500),expire)
if __name__=='__main__':
    dock=Dock()
    Gtk.main()
