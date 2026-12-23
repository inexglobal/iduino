// เก็บตัวแอปไว้ในเครื่อง ให้เปิดได้ตอนไม่มีอินเทอร์เน็ต (เปลี่ยนเลขรุ่นเมื่อแก้ไฟล์)
const CACHE = 'iduino-r4-v6';
const FILES = ['./', 'app.webmanifest', 'flash.html', 'icon-192.png', 'icon-512.png'];
self.addEventListener('install', e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(k => Promise.all(k.filter(n => n.startsWith('iduino-r4-') && n !== CACHE).map(n => caches.delete(n)))).then(() => self.clients.claim())));
self.addEventListener('fetch', e => {
  if (e.request.method !== 'GET' || new URL(e.request.url).origin !== location.origin) return; // คำสั่งถึงบอร์ดไม่ผ่านแคช
  if (e.request.url.endsWith('.bin')) { // โปรแกรมบอร์ด: เอาตัวล่าสุดก่อน ไม่มีเน็ตค่อยใช้ตัวที่เก็บไว้
    e.respondWith(fetch(e.request).then(async r => { if (r.ok) (await caches.open(CACHE)).put(e.request, r.clone()); return r; }).catch(async () => (await caches.match(e.request)) || Response.error()));
    return;
  }
  e.respondWith(caches.match(e.request, { ignoreSearch: true }).then(r => r || fetch(e.request)));
});
