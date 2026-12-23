/*
  R4_LED_Web : หน้าเว็บทดสอบไฟ LED Matrix 12x8 ของ Arduino UNO R4 WiFi
  1) เลือกบอร์ด Arduino UNO R4 WiFi แล้วอัปโหลด (ไม่ต้องลงไลบรารีเพิ่ม)
  2) ครั้งแรก ต่อ WiFi ชื่อ R4-Matrix ด้วยรหัสด้านล่าง แล้วเปิด http://192.168.4.1
  3) กด "WiFi" ในหน้าเว็บเพื่อเลือกเราเตอร์ เมื่อต่อได้ เลขที่อยู่ใหม่จะวิ่งบนแผงไฟ
  ถ้าต่อเราเตอร์ไม่ได้ บอร์ดจะกลับมาปล่อย WiFi ชื่อ R4-Matrix เอง
*/
#include <WiFiS3.h>
#include <Arduino_LED_Matrix.h>
#include <EEPROM.h>

const char AP_NAME[] = "R4-Matrix";
const char AP_PASS[] = "ledtest1234";   // เปลี่ยนได้ ต้องยาวอย่างน้อย 8 ตัว

const int MAX_FRAMES = 24;
ArduinoLEDMatrix matrix;
WiFiServer server(80);

uint32_t frames[MAX_FRAMES][3];         // 1 เฟรม = 96 บิต
int frameCount = 1;
int frameNow = 0;
unsigned long frameDelay = 200;
unsigned long lastFrame = 0;

const int MAX_COLS = 640;               // ข้อความวิ่ง 1 ไบต์ = 1 คอลัมน์ บิต 0 คือแถวบนสุด
uint8_t strip[MAX_COLS];
int stripLen = 0;                       // 0 = ไม่ได้แสดงข้อความ
int stripPos = 0;

// ---------- WiFi ----------
const uint32_t SAVED_MARK = 0x52344C31;
struct SavedWifi { uint32_t mark; char ssid[33]; char pass[64]; };
SavedWifi saved;                        // เครือข่ายที่ต่อสำเร็จครั้งล่าสุด (เก็บใน EEPROM)
char wantSsid[33], wantPass[64];        // เครือข่ายที่ผู้ใช้เพิ่งเลือก

const int MAX_NETS = 12;
struct Net { char ssid[33]; int rssi; bool locked; };
Net nets[MAX_NETS];
int netCount = 0;
int scanId = 0;                         // เพิ่มขึ้นทุกครั้งที่ค้นหาเสร็จ

bool routerMode = false;                // true = ต่อเราเตอร์อยู่, false = ปล่อย WiFi เอง
int wifiError = 0;                      // 1 = ต่อเครือข่ายที่เลือกไม่ได้, 2 = เราเตอร์หลุด
char ipText[20] = "192.168.4.1";
enum Job { JOB_NONE, JOB_SCAN, JOB_JOIN, JOB_AP };
Job job = JOB_NONE;                     // งานที่ทำหลังตอบเบราว์เซอร์แล้ว
unsigned long lastCheck = 0;
int lostCount = 0;
char boardId[8] = "0000";               // มาจากเลข MAC ใช้แยกเมื่อมีหลายบอร์ด

// ---------- เลข IP วิ่งบนแผงไฟ ----------
const uint8_t DIGITS[10][5] = {{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
                               {7,4,7,1,7},{7,4,7,5,7},{7,1,1,2,2},{7,5,7,5,7},{7,5,7,1,7}};
int ipLoops = 0;
int ipPos = 0;
unsigned long lastIpStep = 0;

const char PAGE[] = R"rawpage(<!DOCTYPE html>
<html lang="th"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>i-Duino R4 WiFi</title>
<link rel="manifest" href="/app.webmanifest"><link rel="icon" href="/icon.png"><link rel="apple-touch-icon" href="/icon.png">
<meta name="theme-color" content="#0b2b2a"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="i-Duino R4 WiFi">
<style>
*{box-sizing:border-box}
body{margin:0;min-height:100vh;background:#0b2b2a;color:#eef4fb;font:16px/1.45 system-ui,"Noto Sans Thai",sans-serif}
main{max-width:520px;margin:auto;padding:16px}
header{display:flex;justify-content:space-between;align-items:center;gap:12px}
h1{font-size:clamp(21px,6.2vw,28px);margin:0;color:#ffc145;white-space:nowrap}
#st{font-size:13px;white-space:nowrap;padding:5px 12px;border-radius:99px;background:#ffc145;color:#0b2b2a}
#st.bad{background:#4a1f2b;color:#ff9c94}
#pcb{background:#051a1a;border-radius:20px;padding:14px;margin:14px 0;box-shadow:0 6px 0 #17605b}
#g{display:grid;grid-template-columns:repeat(12,1fr);gap:4px;touch-action:none;cursor:pointer;user-select:none;-webkit-user-select:none}
#g i{aspect-ratio:1;border-radius:24%;background:#1b4644;pointer-events:none}
#g i.on{background:#ff6350;box-shadow:0 0 9px #ff4b3e}
h2{font-size:18px;margin:18px 0 8px}
.r{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.r.two{grid-template-columns:repeat(2,1fr)}
button{font:inherit;min-height:46px;border:2px solid #2c7a73;border-radius:12px;background:#113c3a;color:#eef4fb;padding:4px 8px}
button:active,button.on{background:#ffc145;border-color:#ffc145;color:#0b2b2a}
button:focus-visible{outline:3px solid #fff;outline-offset:2px}
label{display:block;margin-top:14px}input[type=range]{width:100%;height:36px;accent-color:#ffc145}
input[type=text],input[type=password]{font:inherit;width:100%;height:46px;border:2px solid #2c7a73;border-radius:12px;background:#051a1a;color:#eef4fb;padding:0 12px}
.box{background:#113c3a;border-radius:16px;padding:14px;margin-top:10px}.box[hidden]{display:none}.box h2{margin-top:0}.box p{margin:8px 0}
.box button{background:#0b2b2a}.box .go{background:#ffc145;border-color:#ffc145;color:#0b2b2a;width:100%;margin-top:12px}
#nl button{display:flex;justify-content:space-between;gap:10px;width:100%;margin-top:6px;text-align:left;align-items:center;overflow-wrap:anywhere}#nl button.on{background:#ffc145}
.found a{display:block;padding:12px 14px;margin-top:8px;border-radius:12px;background:#ffc145;color:#0b2b2a;text-decoration:none;overflow-wrap:anywhere}
#nl small{flex:none}.ex{display:flex;align-items:center;gap:8px;margin-top:6px}.ex span{flex:1;overflow-wrap:anywhere}.ex button{flex:none}#tm{margin:8px 0;color:#ffc145}#wm{color:#ffc145}ol{margin:8px 0;padding-left:22px}
</style></head><body><main>
<header><h1>i-Duino R4 WiFi</h1><span id="st" role="status">กำลังเชื่อมต่อ</span></header>
<div class="r" style="margin-top:12px"><button id="wb">WiFi</button><button id="fb">ค้นหาบอร์ด</button><button id="ib">ติดตั้ง</button></div>
<section class="box" id="fx" hidden><h2>ค้นหาบอร์ดในวงแลน</h2><p id="fm" role="status"></p><div class="found" id="fl"></div><button id="fs" style="margin-top:10px">หยุดค้นหา</button></section>
<section class="box" id="wx" hidden><h2>เชื่อมต่อ WiFi</h2><p id="wn"></p><p id="wm" role="status"></p>
<button id="sc">ค้นหาเครือข่าย</button><div id="nl"></div>
<label for="ss">ชื่อ WiFi (2.4 GHz)</label><input id="ss" type="text" maxlength="32" autocomplete="off" autocapitalize="none">
<label for="pw">รหัสผ่าน (เว้นว่างถ้าไม่มี)</label><input id="pw" type="password" maxlength="63" autocomplete="off">
<label><input id="sh" type="checkbox"> แสดงรหัสผ่าน</label>
<button id="jo" class="go">เชื่อมต่อ</button><button id="ap" style="width:100%;margin-top:8px">ให้บอร์ดปล่อย WiFi เอง</button></section>
<section class="box" id="ix" hidden><h2>ติดตั้งบนเครื่องนี้</h2><ol id="il"></ol><p id="in"></p></section>
<div id="pcb"><div id="g"></div></div>
<h2>วาดเอง แตะหรือลากบนแผงไฟ</h2>
<div class="r"><button id="all">เปิดหมด</button><button id="none">ปิดหมด</button><button id="inv">สลับติดดับ</button></div>
<h2>ข้อความวิ่ง</h2><input id="tx" type="text" maxlength="100" placeholder="พิมพ์ข้อความ ไทยหรืออังกฤษ" aria-label="ข้อความวิ่ง" autocomplete="off">
<div class="r two" style="margin-top:8px"><button id="tg">แสดงข้อความ</button><button id="tc">ล้างช่องพิมพ์</button></div><p id="tm" role="status"></p>
<details><summary>ตัวอย่างข้อความ</summary><div id="te"></div></details>
<h2>ลวดลายสำเร็จรูป</h2><div class="r two" id="ps"></div>
<label for="sp">ความเร็วภาพเคลื่อนไหว <span id="sv"></span></label><input id="sp" type="range" min="60" max="600" step="20" value="440">
</main><script>
const $=i=>document.getElementById(i),W=12,H=8;
const mk=f=>Array.from({length:96},(_,i)=>f(i%W,i/W|0)?1:0);
const art=s=>mk((x,y)=>(s[y]||'')[x]=='#');
const seq=(n,f)=>Array.from({length:n},(_,t)=>mk((x,y)=>f(x,y,t)));
const edge=(x,y)=>y==0?x:x==11?11+y:y==7?18+11-x:x==0?29+7-y:-1;
const fish=['...###...#','.#####.##','#.########','#########','.#####.##','...###...#'];
const PAT=[
['หัวใจเต้น',[art(['','..##...##','.####.####','.#########','..#######','...#####','....###','.....#']),art(['','','...##.##','...#####','....###','.....#'])]],
['หน้ายิ้ม',[art(['...######','..#......#','.#..#..#..#','.#........#','.#.#....#.#','.#..####..#','..#......#','...######'])]],
['ทักทาย HI',[art(['','.#...#.###','.#...#..#','.#####..#','.#...#..#','.#...#..#','.#...#.###'])]],
['ดาววิบวับ',seq(6,(x,y,t)=>(x*7+y*13+x*y*3+t*5)%11<2)],
['คลื่น',seq(12,(x,y,t)=>y>=Math.round(3.5+2.4*Math.sin((x+t)*Math.PI/6)))],
['ปลาว่าย',seq(22,(x,y,t)=>(fish[y-1]||'')[x-11+t]=='#')],
['ลูกศรวิ่ง',seq(6,(x,y,t)=>{const d=y<4?y:7-y;return((x-d-t)%6+6)%6<2})],
['ไฟวิ่งรอบขอบ',seq(4,(x,y,t)=>{const e=edge(x,y);return e>=0&&((e-t)%4+4)%4<2})],
['ตารางสลับ',seq(2,(x,y,t)=>(x+y+t)%2)],
['ไล่แถวหาดวงเสีย',seq(20,(x,y,t)=>t<8?y==t:x==t-8)]];
let cur=mk(()=>0),play=null,tick=0,timer=0,pi=-1,busy=false,next=null,paint=null,strip=null;
$('g').innerHTML='<i></i>'.repeat(96);const dots=[...$('g').children];
$('ps').innerHTML=PAT.map((p,i)=>'<button data-i="'+i+'">'+p[0]+'</button>').join('');
const show=()=>dots.forEach((d,i)=>d.className=cur[i]?'on':'');
const hex=a=>{let s='';for(let i=0;i<96;i+=4)s+=(a[i]*8+a[i+1]*4+a[i+2]*2+a[i+3]).toString(16);return s};
const ms=()=>660-$('sp').value,step=()=>strip?Math.round(ms()/2):ms();
const state=(ok,t)=>{$('st').className=ok?'':'bad';$('st').textContent=t};
const get=u=>{const c=new AbortController(),k=setTimeout(()=>c.abort(),4000);return fetch(u,{signal:c.signal,cache:'no-store'}).then(r=>{if(!r.ok)throw 0;return r.text()}).finally(()=>clearTimeout(k))};
// ส่งทีละคำสั่ง ถ้าลากเร็วจะส่งเฉพาะภาพล่าสุด
const send=async()=>{next=strip?'/text?d='+step()+'&c='+strip.map(v=>(v+256).toString(16).slice(1)).join(''):'/set?d='+ms()+'&f='+(play||[cur]).map(hex).join('.');if(busy)return;busy=true;
 while(next){const u=next;next=null;try{await get(u);state(1,'ส่งถึงบอร์ดแล้ว')}catch(e){state(0,'ติดต่อบอร์ดไม่ได้')}}busy=false};
const run=()=>{clearInterval(timer);if(play&&play.length>1)timer=setInterval(()=>{tick=(tick+1)%play.length;cur=[...play[tick]];show()},step())};
const mark=()=>[...$('ps').children].forEach((b,i)=>b.className=i==pi?'on':'');
const still=a=>{play=strip=null;pi=-1;clearInterval(timer);cur=a;show();mark();send()};
$('all').onclick=()=>still(mk(()=>1));$('none').onclick=()=>still(mk(()=>0));$('inv').onclick=()=>still(cur.map(v=>1-v));
$('ps').onclick=e=>{const b=e.target.closest('button');if(!b)return;pi=+b.dataset.i;strip=null;play=PAT[pi][1];tick=0;cur=[...play[0]];show();mark();run();send()};
const speed=()=>$('sv').textContent='('+ms()+' มิลลิวินาทีต่อภาพ)';
$('sp').oninput=speed;$('sp').onchange=()=>{run();if(play)send()};speed();
const cell=e=>{const r=$('g').getBoundingClientRect(),x=Math.floor((e.clientX-r.left)/r.width*W),y=Math.floor((e.clientY-r.top)/r.height*H);return x<0||y<0||x>=W||y>=H?-1:y*W+x};
const put=e=>{const i=cell(e);if(i>=0&&cur[i]!=paint){cur[i]=paint;still(cur)}};
$('g').onpointerdown=e=>{const i=cell(e);if(i<0)return;paint=1-cur[i];$('g').setPointerCapture(e.pointerId);put(e)};
$('g').onpointermove=e=>{if(paint!==null)put(e)};
$('g').onpointerup=$('g').onpointercancel=()=>{paint=null};
// ---------- ข้อความวิ่ง ----------
// ตัวอักษร 5x7 จุด: 7 แถว แถวละ 1 หลักฐาน 32
const FONT={};
const setFont=t=>t.split(' ').forEach(g=>{const a=[...g];FONT[a[0]]=a.slice(1).map(c=>parseInt(c,32))});
setFont('Aehhvhhh Buhhuhhu Cehggghe Duhhhhhu Evgguggv Fvgguggg Gehgnhhf Hhhhvhhh Ie44444e J72222ic Khikokih Lggggggv Mhrllhhh Nhhpljhh Oehhhhhe Puhhuggg Qehhhlid Ruhhukih Sfgge11u Tv444444 Uhhhhhhe Vhhhhha4 Whhhllla Xhha4ahh Yhhha444 Zv1248gv 0ehjlphe 14c4444e 2eh1248v 3v2421he 426aiv22 5vgu11he 668guhhe 7v124888 8ehhehhe 9ehhf12c a00e1fhf bggmphhu c00egghe d11djhhf e00ehvge f698s888 g0fhhf1e hggmphhh i40c444e j20622ic kggikoki lc44444e m00qllhh n00mphhh o00ehhhe p00uhugg q00djf11 r00mpggg s00ege1u t88s8896 u00hhhjd v00hhha4 w00hhlla x00ha4ah y00hhf1e z00v248v !4444404 ?eh12404 .00000cc ,0000c48 :0cc0cc0 ;0cc0c48 -000v000 +044v440 =00v0v00 /01248g0 %op248j3 (2488842 )8422248 &cik8lid *04lel40 #aavavaa @eh1dlle _000000v <248g842 >8421248 $4fke5u4 ♥0avve40 °ciic000 ฿4ululu4 →042v240 ★44veeah');
const glyph=c=>{const r=FONT[c],o=[];for(let x=4;x>=0;x--){let v=0;r.forEach((b,y)=>{if(b>>x&1)v|=1<<y});o.push(v)}while(o[0]===0)o.shift();while(o[o.length-1]===0)o.pop();return o};
// อักษรนอกชุด เช่น ภาษาไทย วาดด้วยฟอนต์ของเครื่องแล้วย่อเหลือสูง 8 จุด
const paintText=t=>{const Z=12,c=document.createElement('canvas'),g=c.getContext('2d',{willReadFrequently:true}),F='600 100px "Noto Sans Thai",Thonburi,"Leelawadee UI",Tahoma,sans-serif';g.font=F;
 const m=g.measureText(t),up=m.actualBoundingBoxAscent,h=up+m.actualBoundingBoxDescent;if(!(h>0))return[0,0];const k=8*Z/Math.max(h,60),l=m.actualBoundingBoxLeft,w=Math.max(1,Math.ceil((l+m.actualBoundingBoxRight)*k*1.12/Z));
 c.width=w*Z;c.height=8*Z;g.font=F;g.setTransform(k*1.12,0,0,k,l*k*1.12,up*k);g.fillText(t,0,0);const d=g.getImageData(0,0,w*Z,8*Z).data,o=[];
 for(let x=0;x<w;x++){let v=0;for(let y=0;y<8;y++){let n=0;for(let b=0;b<Z;b++)for(let a=0;a<Z;a++)n+=d[((y*Z+b)*w*Z+x*Z+a)*4+3];if(n/(Z*Z*255)>.42)v|=1<<y}o.push(v)}return o};
const toStrip=t=>{const o=[];for(const p of t.match(/[\u0e00-\u0e3e\u0e40-\u0e7f]+|[^]/gu)||[]){if(p==' '){o.push(0,0,0);continue}o.push(...(FONT[p]?glyph(p):paintText(p)),0)}o.pop();return o};
const roll=a=>{strip=a;pi=-1;mark();play=Array.from({length:a.length+12},(_,t)=>mk((x,y)=>(a[x+t-12]||0)>>y&1));tick=0;cur=[...play[0]];show();run()};
const text=()=>{const t=$('tx').value.trim();if(!t)return $('tm').textContent='พิมพ์ข้อความก่อน';const a=toStrip(t);if(a.length>640)return $('tm').textContent='ข้อความยาวเกินไป ลดลงอีกนิด';$('tm').textContent='';roll(a);send()};
const EX=['HELLO i-Duino','WELCOME','THANK YOU','OPEN 9:00-18:00','SALE 50%','HAPPY NEW YEAR 2027','I ♥ ARDUINO','TEMP 28°C','สวัสดี','ยินดีต้อนรับ','ขอบคุณ','ทดสอบ 1 2 3'];
$('te').innerHTML=EX.map((t,i)=>'<div class="ex"><span>'+t+'</span><button data-c="'+i+'">คัดลอก</button><button data-u="'+i+'">ใช้เลย</button></div>').join('');
// หน้าเว็บบนบอร์ดไม่มี HTTPS จึงต้องมีวิธีคัดลอกสำรอง
const copy=async t=>{try{await navigator.clipboard.writeText(t);return true}catch(e){const a=document.createElement('textarea');a.value=t;a.style.cssText='position:fixed;top:0;opacity:0';document.body.append(a);a.select();let ok=false;try{ok=document.execCommand('copy')}catch(e){}a.remove();return ok}};
$('te').onclick=async e=>{const b=e.target.closest('button');if(!b)return;if(b.dataset.u){$('tx').value=EX[b.dataset.u];text();return}const ok=await copy(EX[b.dataset.c]);b.textContent=ok?'คัดลอกแล้ว':'คัดลอกไม่ได้';setTimeout(()=>b.textContent='คัดลอก',1500)};
$('tg').onclick=text;$('tx').onkeydown=e=>{if(e.key=='Enter'&&!e.isComposing)text()};$('tc').onclick=()=>{$('tx').value='';$('tx').focus()};
// ดึงภาพที่บอร์ดแสดงอยู่ตอนเปิดหน้า
get('/state').then(t=>{if(busy||play)return;strip=null;if(t[0]=='T'){roll(t.slice(1).match(/../g).map(h=>parseInt(h,16)));state(1,'เชื่อมต่อแล้ว');return}const f=t.trim().split('.').map(s=>[...s].flatMap(c=>{const v=parseInt(c,16);return[v>>3&1,v>>2&1,v>>1&1,v&1]}));cur=[...f[0]];if(f.length>1){play=f;run()}show();state(1,'เชื่อมต่อแล้ว')}).catch(()=>state(0,'ติดต่อบอร์ดไม่ได้'));
// ---------- ค้นหาบอร์ดในวงแลน ----------
const NETS=['192.168.1','192.168.0','192.168.100','192.168.2','192.168.10','192.168.4','172.20.10','10.0.0'];
const PRE=/^(10|192\.168|172\.(1[6-9]|2\d|3[01]))(\.\d{1,3}){1,2}$/;
let hunt=0;
const who=async ip=>{const c=new AbortController(),k=setTimeout(()=>c.abort(),2000);try{const r=await(await fetch('http://'+ip+'/who',{signal:c.signal,cache:'no-store'})).json();return r.r4led===1?{ip,id:String(r.id).slice(0,8)}:null}catch(e){return null}finally{clearTimeout(k)}};
const last=()=>{try{return localStorage.getItem('r4ip')||''}catch(e){return''}};
const keep=ip=>{try{localStorage.setItem('r4ip',ip)}catch(e){}};
// ถามทีละ 40 ที่อยู่ ไล่ทีละวงแลน หยุดเมื่อเจอ
const search=async(first,tell,found)=>{const me=++hunt,old=last(),seen=new Set(),cut=a=>a.split('.').slice(0,3).join('.');
 const all=[...new Set([...first,cut(old),...NETS])].filter(a=>PRE.test(a)&&a.split('.').length==3&&a.split('.').every(n=>+n<256));
 const hit=b=>{if(b&&me==hunt&&!seen.has(b.ip)){seen.add(b.ip);keep(b.ip);found(b)}};
 if(PRE.test(cut(old)))hit(await who(old));
 for(const net of all){let n=1,done=0;
  await Promise.all(Array.from({length:40},async()=>{while(n<255&&me==hunt){const b=await who(net+'.'+n++);hit(b);done++;if(me==hunt)tell('กำลังค้นหาในวง '+net+'.x '+Math.round(done/2.54)+'%')}}));
  if(me!=hunt)return seen.size;if(seen.size)break}
 tell(seen.size?'พบ '+seen.size+' บอร์ด แตะเพื่อเปิด':'ไม่พบบอร์ด ตรวจว่าเครื่องนี้ต่อ WiFi เดียวกับบอร์ด หรือดูเลขที่วิ่งบนแผงไฟ');return seen.size};
const card=(list,b)=>{const a=document.createElement('a');a.href='http://'+b.ip+'/';a.textContent='i-Duino R4 WiFi รหัส '+b.id+'  '+b.ip;list.append(a)};
const look=()=>{$('fx').hidden=false;$('fl').textContent='';$('fs').textContent='หยุดค้นหา';
 return search([location.hostname.split('.').slice(0,3).join('.')].filter(a=>a!='192.168.4'),t=>$('fm').textContent=t,b=>card($('fl'),b)).then(n=>{if($('fm').textContent.indexOf('กำลัง')<0)$('fs').textContent='ค้นหาอีกครั้ง';return n})};
const quit=()=>{hunt++;$('fm').textContent='หยุดแล้ว';$('fs').textContent='ค้นหาอีกครั้ง'};
$('fs').onclick=()=>$('fs').textContent=='หยุดค้นหา'?quit():look();
$('fb').onclick=()=>{const open=$('fx').hidden;$('wx').hidden=$('ix').hidden=true;if(open)look();else{quit();$('fx').hidden=true}};
if(PRE.test(location.hostname.split('.').slice(0,3).join('.'))&&!location.hostname.startsWith('192.168.4.'))keep(location.hostname);
// ---------- เมนู WiFi ----------
let info=null,wait=0;
const say=t=>$('wm').textContent=t;
const post=(u,b)=>fetch(u,{method:'POST',headers:{'X-R4':'1','Content-Type':'application/x-www-form-urlencoded'},body:b||''}).then(r=>{if(!r.ok)throw 0});
const wifi=async()=>{info=JSON.parse(await get('/wifi'));
 $('wn').textContent=info.router?'ต่ออยู่กับ '+info.ssid+' ที่อยู่ http://'+info.ip:'บอร์ดปล่อย WiFi เองชื่อ '+info.ap+' ที่อยู่ http://'+info.ip;
 $('ap').hidden=!info.router;$('nl').textContent='';
 for(const [n,r,k] of info.nets){const b=document.createElement('button'),a=document.createElement('span'),c=document.createElement('small');a.textContent=n;c.textContent=(k?'มีรหัส ':'ไม่มีรหัส ')+(r>-60?'แรง':r>-75?'ปานกลาง':'อ่อน');b.append(a,c);b.onclick=()=>{$('ss').value=n;[...$('nl').children].forEach(x=>x.className=x==b?'on':'');$('pw').focus()};$('nl').append(b)}
 return info};
const trouble=()=>say(info.error==1?'ต่อเครือข่ายที่เลือกไม่ได้ ตรวจชื่อ รหัส และต้องเป็นคลื่น 2.4 GHz':info.error==2?'หลุดจากเราเตอร์ บอร์ดจึงกลับมาปล่อย WiFi เอง':'');
$('wb').onclick=()=>{$('wx').hidden=!$('wx').hidden;$('ix').hidden=$('fx').hidden=true;hunt++;if(!$('wx').hidden)wifi().then(trouble).catch(()=>say('ติดต่อบอร์ดไม่ได้'))};
$('sh').onchange=()=>$('pw').type=$('sh').checked?'text':'password';
const poll=(ok,fail,left)=>{clearTimeout(wait);wait=setTimeout(async()=>{try{await wifi();if(ok())return}catch(e){}left>1?poll(ok,fail,left-1):fail()},2500)};
$('sc').onclick=async()=>{try{await wifi();const id=info.scan,ap=info.ap,r=info.router;await post('/scan');
 say(r?'กำลังค้นหา':'กำลังค้นหา WiFi ของบอร์ดจะหายไปครู่หนึ่ง ถ้าเครื่องหลุด ให้ต่อ '+ap+' ใหม่แล้วกลับมาหน้านี้');
 poll(()=>info.scan!=id&&(say(info.nets.length?'เลือกเครือข่ายแล้วใส่รหัสผ่าน':'ไม่พบเครือข่าย พิมพ์ชื่อเองได้'),true),()=>say('ยังติดต่อบอร์ดไม่ได้ ต่อ '+ap+' แล้วกดค้นหาอีกครั้ง'),24)}catch(e){say('ติดต่อบอร์ดไม่ได้')}};
$('jo').onclick=async()=>{const n=$('ss').value,p=$('pw').value,size=t=>new TextEncoder().encode(t).length;
 if(!n||size(n)>32)return say('ใส่ชื่อ WiFi ไม่เกิน 32 ไบต์');if(p&&(size(p)<8||size(p)>63))return say('รหัสผ่านต้องยาว 8 ถึง 63 ตัว');
 try{await post('/join','s='+encodeURIComponent(n)+'&p='+encodeURIComponent(p));$('pw').value='';
 say('บอร์ดกำลังต่อ '+n+' ให้ย้ายเครื่องนี้ไปต่อ '+n+' ด้วย หน้านี้จะหาบอร์ดให้เอง หรือเปิด http:// ตามเลขที่วิ่งบนแผงไฟ ถ้าไม่มีเลขวิ่ง แปลว่าต่อไม่ได้ ให้กลับมาต่อ WiFi ของบอร์ด');setTimeout(()=>{if(info.error!=1&&!info.router)look()},15000);
 poll(()=>info.router&&info.ssid==n?(say('ต่อสำเร็จ'),true):info.error==1?(trouble(),quit(),$('fx').hidden=true,true):false,()=>{},40)}catch(e){say('ส่งคำสั่งไม่สำเร็จ')}};
$('ap').onclick=async()=>{try{const ap=info.ap;await post('/ap');say('บอร์ดกำลังปล่อย WiFi ชื่อ '+ap+' ต่อแล้วเปิด http://192.168.4.1')}catch(e){say('ส่งคำสั่งไม่สำเร็จ')}};
// ---------- ติดตั้ง ----------
let ask=null;addEventListener('beforeinstallprompt',e=>{e.preventDefault();ask=e});
if(matchMedia('(display-mode: standalone)').matches||navigator.standalone)$('ib').hidden=true;
const ua=navigator.userAgent,ios=/iPhone|iPad|iPod/.test(ua)||(/Mac/.test(ua)&&navigator.maxTouchPoints>1);
const STEP=ios?['เปิดหน้านี้ใน Safari','กดปุ่มแชร์','เลือก เพิ่มไปยังหน้าจอโฮม แล้วกด เพิ่ม']
:/Android/.test(ua)?['เปิดหน้านี้ใน Chrome','กดเมนูสามจุดมุมขวาบน','เลือก เพิ่มลงในหน้าจอหลัก แล้วยืนยัน']
:/Edg\//.test(ua)?['กดเมนูสามจุดมุมขวาบน','เลือก แอป (Apps)','เลือก ติดตั้งไซต์นี้เป็นแอป']
:/Chrome/.test(ua)?['กดเมนูสามจุดมุมขวาบน','เลือก แคสต์ บันทึก และแชร์','เลือก ติดตั้งหน้าเว็บเป็นแอป']
:/Mac/.test(ua)&&/Safari/.test(ua)?['เปิดเมนู ไฟล์','เลือก เพิ่มไปยัง Dock']:['เปิดหน้านี้ใน Chrome หรือ Edge','เปิดเมนูสามจุด แล้วเลือกติดตั้งหน้าเว็บเป็นแอป'];
$('il').innerHTML=STEP.map(t=>'<li>'+t+'</li>').join('');
$('in').textContent='ไอคอนนี้จะเปิด '+location.origin+' ใช้ได้เมื่อเครื่องนี้อยู่ WiFi เดียวกับบอร์ด';
$('ib').onclick=async()=>{if(ask){const a=ask;ask=null;a.prompt();return}$('ix').hidden=!$('ix').hidden;$('wx').hidden=$('fx').hidden=true;hunt++};
</script></body></html>)rawpage";

const char MANIFEST[] = R"rawjson({"name":"i-Duino R4 WiFi","short_name":"i-Duino R4 WiFi","start_url":"/","scope":"/","display":"standalone","background_color":"#0b2b2a","theme_color":"#0b2b2a","icons":[{"src":"/icon.png","sizes":"192x192","type":"image/png"}]})rawjson";

const uint8_t ICON[] = {
  137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,192,0,0,0,192,
  2,3,0,0,0,47,178,132,148,0,0,0,12,80,76,84,69,11,43,42,255,99,80,27,
  70,68,255,193,69,77,92,189,144,0,0,0,200,73,68,65,84,120,94,237,216,193,9,194,
  48,24,134,225,175,238,208,37,156,166,11,120,241,232,20,142,226,217,155,23,55,105,151,112,
  7,35,161,193,6,68,252,115,8,124,200,251,92,74,11,161,73,121,9,109,37,0,0,224,
  106,144,116,213,243,120,209,178,255,125,56,75,187,214,149,48,32,194,240,41,25,250,172,117,
  86,186,77,122,140,74,247,45,225,121,61,163,214,32,195,248,154,167,100,168,170,117,203,180,
  170,181,92,60,173,251,46,181,6,53,167,97,56,192,80,169,245,48,41,23,153,15,227,123,
  111,45,209,86,237,82,107,144,97,124,205,83,50,84,213,250,45,211,92,43,123,107,155,230,
  52,12,7,24,226,77,32,194,176,165,254,83,50,196,87,86,68,255,52,12,239,96,136,63,
  88,17,134,45,245,159,18,240,199,242,206,151,194,235,27,248,119,15,0,1,47,77,25,161,
  182,250,149,49,145,0,0,0,0,73,69,78,68,174,66,96,130,
};

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// เล่นภาพเคลื่อนไหวบนบอร์ดเอง ปิดหน้าเว็บแล้วก็ยังวิ่งต่อ
void drawStrip() {
  uint32_t f[3] = {0, 0, 0};
  for (int x = 0; x < 12; x++) {
    int c = stripPos - 12 + x;
    if (c < 0 || c >= stripLen) continue;
    for (int y = 0; y < 8; y++)
      if (strip[c] & (1 << y)) { int n = y * 12 + x; f[n / 32] |= 0x80000000UL >> (n % 32); }
  }
  matrix.loadFrame(f);
}

int ipColumn(int col) {                  // คืน 5 บิตของคอลัมน์นั้นในข้อความ IP
  for (const char *p = ipText; *p; p++) {
    int w = *p == '.' ? 2 : 4;
    if (col < w) {
      if (*p == '.') return col == 0 ? 0x10 : 0;
      if (col == 3) return 0;
      int bits = 0;
      for (int y = 0; y < 5; y++)
        if (DIGITS[*p - '0'][y] & (4 >> col)) bits |= 1 << y;
      return bits;
    }
    col -= w;
  }
  return -1;
}

void showIp(int loops) {
  ipLoops = loops;
  ipPos = -12;
  if (loops == 0) {
    if (stripLen > 0) drawStrip();
    else matrix.loadFrame(frames[frameNow]);
  }
}

void playFrames() {
  if (ipLoops > 0) {
    if (millis() - lastIpStep < 130) return;
    lastIpStep = millis();
    uint32_t f[3] = {0, 0, 0};
    for (int x = 0; x < 12; x++) {
      int bits = ipPos + x < 0 ? 0 : ipColumn(ipPos + x);
      if (bits < 0) bits = 0;
      for (int y = 0; y < 5; y++)
        if (bits & (1 << y)) { int n = (y + 1) * 12 + x; f[n / 32] |= 0x80000000UL >> (n % 32); }
    }
    matrix.loadFrame(f);
    ipPos++;
    if (ipPos >= 0 && ipColumn(ipPos) < 0) showIp(ipLoops - 1);
    return;
  }
  if (stripLen > 0) {
    if (millis() - lastFrame < frameDelay) return;
    lastFrame = millis();
    stripPos++;
    if (stripPos >= stripLen + 12) stripPos = 0;
    drawStrip();
    return;
  }
  if (frameCount > 1 && millis() - lastFrame >= frameDelay) {
    lastFrame = millis();
    frameNow = (frameNow + 1) % frameCount;
    matrix.loadFrame(frames[frameNow]);
  }
}

// อ่าน f=<เลขฐานสิบหก 24 ตัว>.<24 ตัว>... คืน false ถ้าข้อมูลผิด
bool setFrames(const char *p) {
  static uint32_t temp[MAX_FRAMES][3];
  int n = 0;
  while (true) {
    if (n >= MAX_FRAMES) return false;
    for (int w = 0; w < 3; w++) {
      uint32_t v = 0;
      for (int i = 0; i < 8; i++) {
        int h = hexValue(*p);
        if (h < 0) return false;
        v = (v << 4) | (uint32_t)h;
        p++;
      }
      temp[n][w] = v;
    }
    n++;
    if (*p == '.') { p++; continue; }
    if (*p == ' ' || *p == '&' || *p == 0) break;
    return false;
  }
  memcpy(frames, temp, sizeof(frames));
  frameCount = n;
  stripLen = 0;
  frameNow = 0;
  lastFrame = millis();
  ipLoops = 0;
  matrix.loadFrame(frames[0]);
  return true;
}

// อ่าน c=<เลขฐานสิบหก 2 ตัวต่อคอลัมน์>
bool setStrip(const char *p) {
  int n = 0;
  for (const char *q = p; hexValue(*q) >= 0; q++) n++;
  if (n < 2 || n % 2 || n / 2 > MAX_COLS || (p[n] != ' ' && p[n] != '&')) return false;
  for (int i = 0; i < n / 2; i++) strip[i] = hexValue(p[i * 2]) * 16 + hexValue(p[i * 2 + 1]);
  stripLen = n / 2;
  stripPos = 0;
  ipLoops = 0;
  lastFrame = millis();
  drawStrip();
  return true;
}

// ให้แอปที่ติดตั้งไว้สั่งไฟได้ (การตั้งค่า WiFi ยังทำได้จากหน้าเว็บของบอร์ดเท่านั้น)
const char CORS[] = "Access-Control-Allow-Origin: *\r\n";

void sendAll(WiFiClient &client, const char *data, size_t len) {
  while (len > 0) {
    size_t n = len > 1024 ? 1024 : len;
    if (client.write((const uint8_t *)data, n) == 0) return;
    data += n;
    len -= n;
    playFrames();
  }
}

void reply(WiFiClient &client, const char *status, const char *type, const char *body, size_t len, const char *extra = "") {
  char head[260];
  int n = snprintf(head, sizeof(head),
    "HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n%s\r\n",
    status, type, (unsigned)len, extra);
  sendAll(client, head, n);
  sendAll(client, body, len);
}

void say(WiFiClient &client, const char *status, const char *body) {
  reply(client, status, "text/plain", body, strlen(body));
}

// ใส่ข้อความลง JSON อย่างปลอดภัย
size_t addJson(char *out, size_t n, size_t cap, const char *t) {
  if (n < cap - 1) out[n++] = '"';
  for (; *t && n < cap - 4; t++) {
    if (*t == '"' || *t == '\\') out[n++] = '\\';
    if ((uint8_t)*t >= 32) out[n++] = *t;
  }
  out[n++] = '"';
  out[n] = 0;
  return n;
}

void replyWifi(WiFiClient &client) {
  static char out[1400];
  size_t cap = sizeof(out);
  size_t n = snprintf(out, cap, "{\"router\":%d,\"error\":%d,\"scan\":%d,\"ip\":\"%s\",\"ap\":\"%s\",\"ssid\":",
    routerMode ? 1 : 0, wifiError, scanId, ipText, AP_NAME);
  n = addJson(out, n, cap, routerMode ? saved.ssid : "");
  n += snprintf(out + n, cap - n, ",\"nets\":[");
  for (int i = 0; i < netCount && n + 100 < cap; i++) {
    n += snprintf(out + n, cap - n, i ? ",[" : "[");
    n = addJson(out, n, cap, nets[i].ssid);
    n += snprintf(out + n, cap - n, ",%d,%d]", nets[i].rssi, nets[i].locked ? 1 : 0);
  }
  n += snprintf(out + n, cap - n, "]}");
  reply(client, "200 OK", "application/json", out, n);
}

// ถอดค่าหนึ่งช่องจากฟอร์ม คืน false ถ้าไม่มีหรือยาวเกิน
bool formValue(const char *body, char key, char *out, size_t cap) {
  const char *p = body;
  while (p && !(p[0] == key && p[1] == '=')) {
    p = strchr(p, '&');
    if (p) p++;
  }
  if (!p) return false;
  p += 2;
  size_t n = 0;
  while (*p && *p != '&') {
    char c = *p++;
    if (c == '+') c = ' ';
    else if (c == '%') {
      int a = hexValue(p[0]);
      int b = a < 0 ? -1 : hexValue(p[1]);
      if (b < 0) return false;
      c = (char)(a * 16 + b);
      p += 2;
    }
    if ((uint8_t)c < 32 || n >= cap - 1) return false;
    out[n++] = c;
  }
  out[n] = 0;
  return true;
}

void handleClient(WiFiClient &client) {
  static char line[1400];               // บรรทัดแรกของคำขอ
  static char header[64];
  static char text[MAX_COLS * 2 + 8];
  static char body[320];
  size_t len = 0, hlen = 0, blen = 0, need = 0;
  bool firstLine = true, inBody = false, done = false, fromPage = false;
  unsigned long start = millis();

  while (client.connected() && !done && millis() - start < 1500) {
    playFrames();
    if (!client.available()) continue;
    char c = client.read();
    if (inBody) {
      body[blen++] = c;
      done = blen >= need;
    } else if (c == '\n') {
      header[hlen] = 0;
      if (firstLine) firstLine = false;
      else if (hlen == 0) {
        inBody = true;
        done = need == 0;
      } else if (!strncasecmp(header, "content-length:", 15)) {
        long v = atol(header + 15);
        if (v < 0 || v >= (long)sizeof(body)) { say(client, "413 Payload Too Large", "too large"); client.stop(); return; }
        need = v;
      } else if (!strncasecmp(header, "x-r4:", 5)) fromPage = true;
      hlen = 0;
    } else if (c != '\r') {
      if (firstLine) { if (len < sizeof(line) - 1) line[len++] = c; }
      else if (hlen < sizeof(header) - 1) header[hlen++] = c;
    }
  }
  line[len] = 0;
  body[blen] = 0;
  if (!done) { client.stop(); return; }

  if (!strncmp(line, "GET / ", 6)) {
    reply(client, "200 OK", "text/html", PAGE, sizeof(PAGE) - 1);
  } else if (!strncmp(line, "GET /set?", 9)) {
    char *f = strstr(line, "&f=");
    char *d = strstr(line, "?d=");
    if (f && setFrames(f + 3)) {
      if (d) frameDelay = constrain(atol(d + 3), 40L, 5000L);
      reply(client, "200 OK", "text/plain", "ok", 2, CORS);
    } else {
      reply(client, "400 Bad Request", "text/plain", "bad", 3, CORS);
    }
  } else if (!strncmp(line, "GET /text?", 10)) {
    char *c = strstr(line, "&c=");
    char *d = strstr(line, "?d=");
    if (c && setStrip(c + 3)) {
      if (d) frameDelay = constrain(atol(d + 3), 30L, 5000L);
      reply(client, "200 OK", "text/plain", "ok", 2, CORS);
    } else {
      reply(client, "400 Bad Request", "text/plain", "bad", 3, CORS);
    }
  } else if (!strncmp(line, "GET /state ", 11)) {
    size_t n = 0;
    if (stripLen > 0) text[n++] = 'T';
    for (int i = 0; i < stripLen; i++) n += snprintf(text + n, sizeof(text) - n, "%02x", strip[i]);
    for (int i = 0; stripLen == 0 && i < frameCount; i++)
      n += snprintf(text + n, sizeof(text) - n, "%s%08lx%08lx%08lx", i ? "." : "",
        (unsigned long)frames[i][0], (unsigned long)frames[i][1], (unsigned long)frames[i][2]);
    reply(client, "200 OK", "text/plain", text, n, CORS);
  } else if (!strncmp(line, "GET /wifi ", 10)) {
    replyWifi(client);
  } else if (!strncmp(line, "GET /who ", 9)) {
    // ให้หน้าเว็บของบอร์ดอื่นหรือหน้าค้นหาถามได้ว่าเครื่องนี้คือ i-Duino R4 WiFi
    int n = snprintf(text, sizeof(text), "{\"r4led\":1,\"id\":\"%s\"}", boardId);
    reply(client, "200 OK", "application/json", text, n, CORS);
  } else if (!strncmp(line, "GET /app.webmanifest ", 21)) {
    reply(client, "200 OK", "application/manifest+json", MANIFEST, sizeof(MANIFEST) - 1);
  } else if (!strncmp(line, "GET /icon.png ", 14)) {
    reply(client, "200 OK", "image/png", (const char *)ICON, sizeof(ICON));
  } else if (!strncmp(line, "POST /", 6)) {
    // รับเฉพาะคำสั่งจากหน้าเว็บนี้ กันเว็บอื่นแอบสั่งเปลี่ยน WiFi
    if (!fromPage) {
      say(client, "403 Forbidden", "forbidden");
    } else if (!strncmp(line, "POST /scan ", 11)) {
      job = JOB_SCAN;
      say(client, "200 OK", "ok");
    } else if (!strncmp(line, "POST /ap ", 9)) {
      job = JOB_AP;
      say(client, "200 OK", "ok");
    } else if (!strncmp(line, "POST /join ", 11)) {
      size_t p = 0;
      bool ok = formValue(body, 's', wantSsid, sizeof(wantSsid)) && formValue(body, 'p', wantPass, sizeof(wantPass));
      p = ok ? strlen(wantPass) : 0;
      if (ok && wantSsid[0] && (p == 0 || p >= 8)) {
        job = JOB_JOIN;
        say(client, "200 OK", "ok");
      } else {
        say(client, "400 Bad Request", "bad");
      }
    } else {
      say(client, "404 Not Found", "not found");
    }
  } else {
    say(client, "404 Not Found", "not found");
  }
  client.stop();
}

// ---------- สลับโหมด WiFi ----------
void wifiOff() {
  server.end();
  WiFi.end();
  delay(1000);
}

void saveIp() {
  IPAddress ip = WiFi.localIP();
  snprintf(ipText, sizeof(ipText), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
}

void startAP() {
  wifiOff();
  routerMode = false;
  for (int i = 0; i < 3; i++) {
    if (WiFi.beginAP(AP_NAME, AP_PASS) == WL_AP_LISTENING) {
      delay(2000);
      server.begin();
      strcpy(ipText, "192.168.4.1");
      Serial.print("WiFi: ");
      Serial.println(AP_NAME);
      Serial.println("Open http://192.168.4.1");
      return;
    }
    wifiOff();
  }
  Serial.println("Cannot start access point, press RESET");
}

bool joinRouter(const char *ssid, const char *pass) {
  Serial.print("Connecting to ");
  Serial.println(ssid);
  wifiOff();
  bool ok = false;
  for (int i = 0; i < 2 && !ok; i++)
    ok = (pass[0] ? WiFi.begin(ssid, pass) : WiFi.begin(ssid)) == WL_CONNECTED;
  if (!ok) return false;
  unsigned long start = millis();       // รอเราเตอร์แจกเลข IP
  while (WiFi.localIP()[0] == 0) {
    if (millis() - start > 10000) return false;
    delay(250);
  }
  saveIp();
  routerMode = true;
  lostCount = 0;
  lastCheck = millis();
  server.begin();
  Serial.print("Open http://");
  Serial.println(ipText);
  showIp(6);
  return true;
}

void scanNets() {
  if (!routerMode) wifiOff();
  int n = WiFi.scanNetworks();
  netCount = 0;
  for (int i = 0; i < n && netCount < MAX_NETS; i++) {
    const char *name = WiFi.SSID(i);
    if (!name || !name[0] || strlen(name) > 32) continue;
    bool seen = false;
    for (int k = 0; k < netCount; k++) if (!strcmp(nets[k].ssid, name)) seen = true;
    if (seen) continue;
    strcpy(nets[netCount].ssid, name);
    nets[netCount].rssi = WiFi.RSSI(i);
    nets[netCount].locked = WiFi.encryptionType(i) != ENC_TYPE_NONE;
    netCount++;
  }
  scanId++;
  if (!routerMode) startAP();
}

void runJob() {
  Job now = job;
  job = JOB_NONE;
  if (now == JOB_NONE) return;
  delay(500);                           // ให้คำตอบถึงเบราว์เซอร์ก่อนตัด WiFi
  if (now == JOB_SCAN) {
    scanNets();
  } else if (now == JOB_JOIN) {
    wifiError = 0;
    if (joinRouter(wantSsid, wantPass)) {
      saved.mark = SAVED_MARK;
      strcpy(saved.ssid, wantSsid);
      strcpy(saved.pass, wantPass);
      EEPROM.put(0, saved);
    } else {
      wifiError = 1;
      startAP();
    }
    memset(wantPass, 0, sizeof(wantPass));
  } else if (now == JOB_AP) {
    memset(&saved, 0, sizeof(saved));   // ลืมเราเตอร์เดิม
    EEPROM.put(0, saved);
    wifiError = 0;
    startAP();
  }
}

void watchRouter() {
  if (!routerMode || millis() - lastCheck < 5000) return;
  lastCheck = millis();
  lostCount = WiFi.status() == WL_CONNECTED ? 0 : lostCount + 1;
  if (lostCount < 4) return;            // หลุดเกิน 20 วินาที ลองต่อใหม่
  if (!joinRouter(saved.ssid, saved.pass)) {
    wifiError = 2;
    startAP();
  }
}

void setup() {
  Serial.begin(115200);
  matrix.begin();
  setFrames("ffffffffffffffffffffffff");       // เปิดไฟทุกดวง 1 วินาทีตอนเริ่ม
  delay(1000);
  setFrames("000000000000000000000000");

  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println("WiFi module not found");
    while (true) delay(1000);
  }
  uint8_t mac[6] = {0};
  WiFi.macAddress(mac);
  snprintf(boardId, sizeof(boardId), "%02X%02X", mac[0] ^ mac[2] ^ mac[4], mac[1] ^ mac[3] ^ mac[5]);
  EEPROM.get(0, saved);
  saved.ssid[32] = 0;
  saved.pass[63] = 0;
  if (saved.mark == SAVED_MARK && saved.ssid[0]) {
    if (joinRouter(saved.ssid, saved.pass)) return;
    wifiError = 1;
  }
  startAP();
}

void loop() {
  playFrames();
  WiFiClient client = server.available();
  if (client) handleClient(client);
  runJob();
  watchRouter();
}
