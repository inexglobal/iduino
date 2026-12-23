// เก็บตัวแอปไว้ในเครื่อง ให้เปิดได้ตอนไม่มีอินเทอร์เน็ต (เปลี่ยนเลขรุ่นเมื่อแก้ไฟล์)
const CACHE = 'iduino-r4-v2';
const FILES = ['./', 'app.webmanifest', 'icon-192.png', 'icon-512.png'];
self.addEventListener('install', e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener('activate', e => e.waitUntil(caches.keys().then(k => Promise.all(k.filter(n => n.startsWith('iduino-r4-') && n !== CACHE).map(n => caches.delete(n)))).then(() => self.clients.claim())));
self.addEventListener('fetch', e => {
  if (e.request.method !== 'GET' || new URL(e.request.url).origin !== location.origin) return; // คำสั่งถึงบอร์ดไม่ผ่านแคช
  e.respondWith(caches.match(e.request, { ignoreSearch: true }).then(r => r || fetch(e.request)));
});
