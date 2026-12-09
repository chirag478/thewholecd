// Minimal service worker: lets phones install THE WHOLE CD as an app.
// It does not cache anything, so every visit always gets the latest version.
self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (e) => e.waitUntil(self.clients.claim()));
self.addEventListener("fetch", () => {});
