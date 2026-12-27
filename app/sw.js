// Copia locale dell'app, per aprirla senza rete. Non vede ne' il diario ne' il codice.
"use strict";
const CACHE = "scbb-diario-@VERSION@";
const FILES = ["./", "manifest.webmanifest", "icon-180.png", "icon-512.png"];

self.addEventListener("install", (event) => {
  event.waitUntil(caches.open(CACHE).then((cache) => cache.addAll(FILES.map((f) => new Request(f, { cache: "reload" })))));
});
self.addEventListener("activate", (event) => {
  event.waitUntil(caches.keys().then((names) =>
    Promise.all(names.filter((n) => n.startsWith("scbb-diario-") && n !== CACHE).map((n) => caches.delete(n)))));
});
self.addEventListener("fetch", (event) => {
  if (event.request.method !== "GET") return;
  const { pathname } = new URL(event.request.url);
  const page = pathname.endsWith("/") || pathname.endsWith("/index.html");
  event.respondWith(caches.open(CACHE)
    .then((cache) => cache.match(page ? "./" : event.request))
    .then((found) => found || fetch(event.request)));
});
