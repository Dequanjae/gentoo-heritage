'use strict';
const $=id=>document.getElementById(id)
const wallpapers=['Bison0','Bison-Snow0','Bison-Snow1','Bison-Snow2','Forest1','Geese0','Goat0','goat1','goat2','ffoot crab']
const favorites=['XFE','Chromium','GIMP','Terminal','Ark','Steam','X File Image','X File Write']
const folders=['Home','File system','Documents','Downloads','Pictures','Music','Videos']
const utilities=['Network','Sound','Display','Appearance','System Settings','Ask Larry','Power']
const icons={'Home':'home','File system':'root',Network:'network','System Settings':'settings','Ask Larry':'larry-face',XFE:'xfe',Chromium:'chromium',GIMP:'gimp',Steam:'steam',Terminal:'/st',Ark:'/ark','X File Image':'/xfi','X File Write':'/xfw'}
const glyph={Power:'⏻',Display:'▣',Appearance:'◈',Sound:'◖))'}
function icon(name){
 if(glyph[name])return '<i>'+glyph[name]+'</i>'
 const key=icons[name]||name
 return '<img alt="" src="'+(key.startsWith('/')?'preview/ui'+key:'personal/icons/'+key)+'.webp">'
}
function btn(name,withIcon=true){
 const b=document.createElement('button')
 b.innerHTML=(withIcon?icon(name):'')+'<span>'+name+'</span>'
 b.onclick=()=>openApp(name)
 return b
}
function clock(){
 const d=new Date()
 $('clock').textContent=d.toLocaleTimeString('en-US',{hour:'2-digit',minute:'2-digit'})+'\n'+d.toLocaleDateString('en-US',{weekday:'short',month:'short',day:'2-digit'})
}
clock();setInterval(clock,1000)
let wall=0,all=false
function choose(i){
 wall=i
 $('desk').style.backgroundImage='url("personal/Wallpaper/'+encodeURIComponent(wallpapers[i])+'.webp")'
 if($('wall'))$('wall').value=String(i)
}
setInterval(()=>choose((wall+1+Math.floor(Math.random()*9))%10),600000)
for(const name of folders.slice(0,5)){
 const b=btn(name)
 b.onclick=()=>{
  document.querySelectorAll('#shortcuts button').forEach(el=>el.classList.toggle('picked',el===b))
  hidePanels()
 }
 b.ondblclick=()=>openApp(name)
 b.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();openApp(name)}}
 $('shortcuts').append(b)
}
for(const name of favorites.slice(0,6)){
 const b=btn(name)
 b.title=name
 b.setAttribute('aria-label',name)
 b.lastElementChild.remove()
 b.dataset.app=name
 $('pins').append(b)
}
for(const name of ['Home','Documents','Downloads','Pictures','File system'])$('places').append(btn(name))
$('places').insertAdjacentHTML('beforeend','<b>Quick settings</b>')
for(const name of utilities)$('places').append(btn(name))
for(const name of ['XFE','Terminal','Ask Larry','System Settings','Power'])$('context').append(btn(name))
function populate(){
 const q=$('search').value.toLowerCase().trim()
 const results=(all||q?[...favorites,...utilities].sort():favorites).filter(x=>x.toLowerCase().includes(q))
 $('heading').textContent=q?'Search results':all?'All applications':'Favorites'
 $('all').textContent=all?'‹ Favorites':'All applications ›'
 $('list').replaceChildren(...results.map(n=>btn(n)))
 if(!results.length)$('list').textContent='No matching apps'
 else $('list').firstElementChild.classList.add('current')
 $('list').scrollTop=0
}
function hidePanels(){
 for(const key of ['launcher','bubble','context'])$(key).hidden=true
}
function menu(){
 const show=$('launcher').hidden
 hidePanels()
 if(show){
  $('launcher').hidden=false
  all=false;$('search').value='';populate();$('search').focus()
 }
}
$('search').oninput=populate
$('all').onclick=()=>{all=!all;$('search').value='';populate()}
$('search').onkeydown=e=>{
 const entries=[...$('list').children]
 if(!entries.length)return
 const current=$('list').querySelector('.current')
 if(e.key==='Enter')current?.click()
 if(['ArrowDown','ArrowUp'].includes(e.key)){
  e.preventDefault()
  const i=(entries.indexOf(current)+(e.key==='ArrowDown'?1:-1)+entries.length)%entries.length
  current?.classList.remove('current')
  entries[i].classList.add('current')
  entries[i].scrollIntoView({block:'nearest'})
 }
}
$('orb').onclick=menu
function larry(help){
 hidePanels()
 $('bubble').hidden=false
 $('headline').textContent=help?'Ask Larry':'Larry'
 $('message').textContent=help?'Super + E opens XFE. Super + Enter starts st. Right-click the panel for settings and power.':'No notifications'
 $('tip').textContent=help?'Notifications':'Ask Larry'
 $('tip').onclick=()=>larry(!help)
}
$('cow').onclick=()=>$('bubble').hidden?larry(false):hidePanels()
$('dismiss').onclick=hidePanels
function active(name){
 for(const el of $('pins').children)el.classList.toggle('active',el.dataset.app===name)
}
$('close').onclick=()=>{$('window').hidden=true;active('')}
function openApp(name){
 hidePanels()
 if(name==='Ask Larry'){larry(true);return}
 const content=$('content')
 content.className='content'
 content.replaceChildren()
 $('window').hidden=false
 $('title').textContent=name
 active(folders.includes(name)?'XFE':name)
 if(folders.includes(name)||name==='XFE'){
  const home=['Home','XFE'].includes(name)
  $('title').textContent='Xfe — '+(home?'/home/dylan':name==='File system'?'/':'/home/dylan/'+name)
  content.innerHTML='<div>File　 Edit　 Bookmarks　 View　 Panel　 Help</div><hr>'
  content.append(btn('Home'),btn('File system'))
  content.insertAdjacentHTML('beforeend','<hr>')
  if(home){
   for(const n of folders.slice(2)){
    const button=btn(n);button.className='folder'
    button.ondblclick=button.onclick;button.onclick=null
    button.onkeydown=e=>{if(e.key==='Enter')openApp(n)}
    content.append(button)
   }
  }else content.append('Sample folder · No local files accessed')
 }else if(name==='System Settings'||name==='Appearance'){
  if(name==='System Settings')for(const n of ['Display','Network','Sound','Ask Larry','Power'])content.append(btn(n))
  const label=document.createElement('label')
  label.textContent='Wallpaper '
  const select=document.createElement('select');select.id='wall'
  wallpapers.forEach((n,i)=>select.add(new Option(n,i)))
  select.value=String(wall);select.onchange=()=>choose(Number(select.value))
  label.append(select);content.append(label)
  const toggle=document.createElement('input');toggle.type='checkbox';toggle.checked=!$('shortcuts').hidden
  toggle.onchange=()=>$('shortcuts').hidden=!toggle.checked
  const line=document.createElement('label');line.append(toggle,' Show desktop shortcuts');content.append(line)
 }else if(name==='Terminal'){
  content.classList.add('terminal')
  content.innerHTML=icon('gentoo')+'  Gentoo Linux  ·  SXWM\n\ndylan@gentoo ~ $ ▏'
 }else if(name==='Power'){
  content.append('Preview only. Power actions are disabled.',document.createElement('hr'))
  for(const label of ['Lock','Suspend','Restart','Shut down','Log out']){
   const b=btn(label,false);b.disabled=true;content.append(b)
  }
 }else{
  if(icons[name]||glyph[name])content.innerHTML=icon(name)+' '
  content.append(name+' is a native desktop action. This offline preview cannot launch it.')
 }
}
for(const b of document.querySelectorAll('[data-open]'))b.onclick=()=>openApp(b.dataset.open)
$('desk').oncontextmenu=e=>{
 if(e.target.closest('input,select'))return
 e.preventDefault();hidePanels()
 const c=$('context');c.hidden=false
 c.style.left=Math.max(0,Math.min(e.clientX,innerWidth-c.offsetWidth-5))+'px'
 c.style.top=Math.max(0,Math.min(e.clientY,innerHeight-c.offsetHeight-5))+'px'
}
$('desk').onpointerdown=e=>{
 if(!e.target.closest('#launcher,#bubble,#context,#bar'))hidePanels()
 if(!e.target.closest('#shortcuts'))document.querySelectorAll('.picked').forEach(b=>b.classList.remove('picked'))
}
document.onkeydown=e=>{
 if(e.key==='Escape'){
  if(['context','launcher','bubble'].every(k=>$(k).hidden))$('close').click()
  else hidePanels()
 }
}
