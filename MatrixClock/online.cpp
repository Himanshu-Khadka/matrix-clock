#include "online.h"
#include "api.h"
#include "config.h"
#include "lock.h"
#include "ota.h"
#include "page.h"
#include "version.h"
#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_netif.h>

#define LOG HWCDCSerial

static App *app;
static WebServer server(80);
static DNSServer dns;
static const IPAddress AP_IP(192, 168, 4, 1);

// ---------- the web page ----------

static void sendFile(const char *type, const uint8_t *data, size_t size, bool packed, bool keep) {
  if (packed) server.sendHeader("Content-Encoding", "gzip");
  server.sendHeader("Cache-Control", keep ? "max-age=604800" : "no-store");
  server.send_P(200, type, (const char *)data, size);
}

// A new version sent from the page as a file, for when the clock itself can't get to GitHub.
static std::string fileProblem;

static void receiveFile() {
  HTTPUpload &u = server.upload();
  static uint32_t got, size;
  if (u.status == UPLOAD_FILE_START) {
    got = 0;
    size = strtoul(server.arg("size").c_str(), nullptr, 10);
    fileProblem = "";
    Lock lock;
    Updates &up = app->updates;
    if (server.header("X-Clock") != "1") fileProblem = "Only the clock's own page can change things.";
    else if (up.phase == UPDATE_CHECKING || up.phase == UPDATE_LOADING || up.phase == UPDATE_READY || app->restartAt) fileProblem = "Already busy with an update.";
    else if (app->ringing != RING_NONE) fileProblem = "Stop the alarm first.";
    else if (size < 100000 || size > MAX_FIRMWARE) fileProblem = "That isn't MatrixClock.bin.";
    if (fileProblem.empty()) { up.phase = UPDATE_LOADING; up.percent = 0; up.fromFile = true; up.problem = ""; }
    return;
  }
  if (!fileProblem.empty()) return;
  if (u.status == UPLOAD_FILE_WRITE && u.currentSize) {
    if (!got) {
      if (!otaIsProgram(u.buf, u.currentSize)) fileProblem = "That isn't MatrixClock.bin.";   // the factory file and others
      else if (!otaBegin(size, "")) fileProblem = "The new version doesn't fit.";
    }
    if (fileProblem.empty() && (got + u.currentSize > size || !otaWrite(u.buf, u.currentSize))) fileProblem = "The file couldn't be written.";
    got += u.currentSize;
    if (size) { Lock lock; app->updates.percent = min(100ULL, got * 100ULL / size); }
  } else if (u.status == UPLOAD_FILE_END) {
    if (got != size) fileProblem = "The file didn't arrive whole. Try again.";
    else if (!otaFinish(OTA_FROM_FILE)) fileProblem = "The file is damaged, so it wasn't installed.";
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    fileProblem = "The file didn't arrive whole. Try again.";
  }
  if (!fileProblem.empty()) otaCancel();
  if (fileProblem.empty() && u.status != UPLOAD_FILE_END) return;
  Lock lock;
  app->updates.fromFile = false;
  app->updates.phase = fileProblem.empty() ? UPDATE_READY : UPDATE_IDLE;   // ready: the main loop restarts
  app->updates.problem = fileProblem;
}

static void fileReceived() {
  if (fileProblem.empty()) server.send(200, "application/json", "{}");
  else server.send(400, "application/json", ("{\"error\":\"" + fileProblem + "\"}").c_str());
}

static void handleRequest() {
  const String path = server.uri();
  if (path.startsWith("/api/")) {
    Args args = [](const char *name, std::string &value) {
      if (!server.hasArg(name)) return false;
      value = server.arg(name).c_str();
      return true;
    };
    Reply r;
    {
      Lock lock;
      r = apiHandle(*app, server.method() == HTTP_POST, path.c_str(), args, server.header("X-Clock") == "1");
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(r.status, "application/json", r.body.c_str());
    return;
  }
  if (path == "/") { sendFile("text/html; charset=utf-8", PAGE_HTML, sizeof(PAGE_HTML), true, false); return; }
  if (path == "/font.woff2") { sendFile("font/woff2", PAGE_FONT, sizeof(PAGE_FONT), false, true); return; }
  // Anything else, such as a phone checking for internet, is sent to the page. That makes it pop up by itself.
  server.sendHeader("Location", String("http://") + server.client().localIP().toString() + "/");
  server.send(302, "text/plain", "");
}

// ---------- name servers ----------

// The router says which server turns names like api.github.com into addresses. Some routers name one that doesn't
// answer, or none. Public servers fill the places the router leaves empty, and are asked when its own is silent.
static void backUpNames() {
  static const uint8_t PUBLIC[3][4] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {8, 8, 8, 8}};
  esp_netif_t *net = esp_netif_get_default_netif();
  for (int i = 0; net && i < 3; i++) {
    esp_netif_dns_info_t d = {};
    if (esp_netif_get_dns_info(net, (esp_netif_dns_type_t)i, &d) != ESP_OK || d.ip.type != ESP_IPADDR_TYPE_V4 || d.ip.u_addr.ip4.addr) continue;
    d.ip.u_addr.ip4.addr = (uint32_t)IPAddress(PUBLIC[i]);
    esp_netif_set_dns_info(net, (esp_netif_dns_type_t)i, &d);
  }
}

// A name wasn't found. Trying a well-known address tells whether the internet is missing or only the name servers.
static std::string whyNoName(const std::string &host) {
  NetworkClient probe;
  const bool internet = probe.connect(IPAddress(1, 1, 1, 1), 443, 4000);
  probe.stop();
  char text[200];
  if (internet) {
    esp_netif_dns_info_t d = {};
    if (esp_netif_t *net = esp_netif_get_default_netif()) esp_netif_get_dns_info(net, ESP_NETIF_DNS_MAIN, &d);
    snprintf(text, sizeof(text), "the internet works, but no name server found %s (asked %s, 1.1.1.1 and 8.8.8.8)", host.c_str(), IPAddress(d.ip.u_addr.ip4.addr).toString().c_str());
  } else {
    int signal = 0;
    { Lock lock; signal = app->signal; }
    snprintf(text, sizeof(text), "the clock is on your Wi-Fi, but the internet doesn't answer through it (signal %d dBm)", signal);
  }
  return text;
}

// ---------- Wi-Fi ----------

static uint32_t triedAt = 0;
static int tries = 0;
static bool trying = false;
static bool announced = false;

static void startAp() {
  char name[33], pass[65];
  { Lock lock; copyText(name, sizeof(name), app->cfg.apName); copyText(pass, sizeof(pass), app->cfg.apPass); }
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(name, pass);
  dns.start(53, "*", AP_IP);
  LOG.printf("[wifi] join \"%s\" with password \"%s\", then open http://192.168.4.1\n", name, pass);
}

static void connectHome() {
  char name[33], pass[65];
  { Lock lock; copyText(name, sizeof(name), app->cfg.wifiSsid); copyText(pass, sizeof(pass), app->cfg.wifiPass); }
  WiFi.disconnect();
  if (!name[0]) { Lock lock; app->net = NET_NONE; return; }
  // Some Super Minis have a badly matched antenna and only connect at low power, so every second try is quieter.
  WiFi.setTxPower(tries % 2 ? WIFI_POWER_8_5dBm : WIFI_POWER_17dBm);
  WiFi.begin(name, pass[0] ? pass : nullptr);
  triedAt = millis();
  trying = true;
  tries++;
  LOG.printf("[wifi] connecting to \"%s\", try %d\n", name, tries);
}

static void wifiStep() {
  static uint32_t lastLook = 0;
  static bool wasOnline = false;
  if (millis() - lastLook < 200) return;
  lastLook = millis();

  bool connect, newAp, scan;
  char zone[48];
  NetState state;
  {
    Lock lock;
    connect = app->wantConnect;
    newAp = app->wantNewAp;
    scan = app->scan == JOB_WANTED;
    app->wantConnect = app->wantNewAp = false;
    if (scan) app->scan = JOB_BUSY;
    state = app->net;
    copyText(zone, sizeof(zone), app->cfg.zone);
  }
  if (newAp) { delay(600); startAp(); }          // lets the page's answer get out first
  if (connect) { delay(300); tries = 0; wasOnline = false; connectHome(); return; }

  const bool online = WiFi.status() == WL_CONNECTED;
  if (online && !wasOnline) {
    LOG.printf("[wifi] online, address %s\n", WiFi.localIP().toString().c_str());
    configTzTime(zone, "pool.ntp.org", "time.cloudflare.com", "time.google.com");
    if (!announced) announced = MDNS.begin("matrixclock") && MDNS.addService("http", "tcp", 80);
    tries = 0;
  }
  if (online) backUpNames();                     // again and again, because the router's answer replaces the list
  if (!online && wasOnline) triedAt = millis();  // lost it: the time-out starts now
  wasOnline = online;

  if (online) state = NET_ONLINE;
  else if (state == NET_ONLINE) state = NET_CONNECTING;
  else if (state == NET_CONNECTING && millis() - triedAt > WIFI_TIMEOUT_MS) {
    state = NET_FAILED;
    trying = false;
    WiFi.disconnect();                           // searching all the time would keep kicking phones off the clock's own Wi-Fi
    LOG.println("[wifi] could not connect");
  } else if (state == NET_FAILED) {              // later tries happen quietly, less often while a phone is on the clock's Wi-Fi
    uint32_t since = millis() - triedAt;
    if (trying && since > WIFI_TIMEOUT_MS) { WiFi.disconnect(); trying = false; }
    if (since > (WiFi.softAPgetStationNum() ? 5 : 1) * WIFI_RETRY_MS) connectHome();
  }

  if (scan) WiFi.scanNetworks(true);
  int found = WiFi.scanComplete();
  std::vector<FoundWifi> list;
  if (found >= 0) {
    for (int i = 0; i < found; i++) {
      std::string name = WiFi.SSID(i).c_str();
      bool known = name.empty();
      for (FoundWifi &n : list) if (n.name == name) { known = true; if (WiFi.RSSI(i) > n.signal) n.signal = WiFi.RSSI(i); }
      if (!known && list.size() < 20) list.push_back({name, (int)WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN});
    }
    WiFi.scanDelete();
  }

  Lock lock;
  if (!app->wantConnect) app->net = state;
  app->ip = online ? WiFi.localIP().toString().c_str() : "";
  app->signal = online ? WiFi.RSSI() : 0;
  if (found >= 0) { app->networks = list; app->scan = JOB_DONE; }
  else if (app->scan == JOB_BUSY && !scan && found == WIFI_SCAN_FAILED) app->scan = JOB_FAILED;
}

static void networkTask(void *) {
  for (;;) {
    dns.processNextRequest();
    server.handleClient();
    wifiStep();
    delay(3);
  }
}

// ---------- the internet: requests ----------

// The certificates of the well-known authorities, built into the ESP32 core.
extern const uint8_t caBundleStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t caBundleEnd[] asm("_binary_x509_crt_bundle_end");

struct Download {                      // one request; check = make sure the answer really comes from that site
  NetworkClientSecure client;
  HTTPClient http;
  std::string why;                     // what went wrong, in words for the page
  int code = 0;

  bool open(const std::string &url, bool check) {
    const size_t from = url.find("://") + 3;
    const std::string host = url.substr(from, url.find_first_of(":/", from) - from);
    IPAddress address;
    if (Network.hostByName(host.c_str(), address) != 1) {
      why = whyNoName(host);
      LOG.printf("[web] %s\n", why.c_str());
      return false;
    }
    if (check) client.setCACertBundle(caBundleStart, caBundleEnd - caBundleStart);
    else client.setInsecure();
    client.setHandshakeTimeout(30);
    http.useHTTP10(true);
    http.setUserAgent("MatrixClock");                         // GitHub only answers programs that say who they are
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);   // GitHub passes downloads on to another address
    http.setConnectTimeout(10000);
    http.setTimeout(10000);
    if (!http.begin(client, url.c_str())) { why = "the address is wrong"; return false; }
    const unsigned before = ESP.getFreeHeap(), block = ESP.getMaxAllocHeap();
    code = http.GET();
    if (code == 200) return true;
    char text[160], detail[80] = "";
    const int error = code < 0 ? client.lastError(detail, sizeof(detail)) : 0;
    if (code > 0) snprintf(text, sizeof(text), "%s answered %d", host.c_str(), code);
    else if (error < -1) snprintf(text, sizeof(text), "the secure connection to %s failed, error -0x%04X, %u KB free, largest %u KB", host.c_str(), -error, before / 1024, block / 1024);
    else snprintf(text, sizeof(text), "%s didn't answer in time, code %d, %u KB free", host.c_str(), code, before / 1024);
    why = text;
    LOG.printf("[web] %s %s\n", text, detail);
    return false;
  }
  ~Download() { http.end(); }
};

static bool fetch(const std::string &url, String &body, bool check, Download &d) {
  if (d.open(url, check)) body = d.http.getString();
  if (d.code == 200 && !body.length()) d.why = "the answer was empty";
  return body.length() > 0;
}

static bool fetch(const std::string &url, String &body) {   // for public weather data only
  Download d;
  return fetch(url, body, false, d);
}

// ---------- the internet: new versions from GitHub ----------

static void updateProblem(const std::string &text) {
  LOG.printf("[update] %s\n", text.c_str());
  Lock lock;
  app->updates.phase = UPDATE_FAILED;
  app->updates.problem = text;
  app->wantInstall = false;
}

static void checkVersion() {
  { Lock lock; app->updates.phase = UPDATE_CHECKING; }
  String body;
  Release r;
  std::string why;
  int code = 0;
  for (int attempt = 0; attempt < 3 && !body.length(); attempt++) {
    if (attempt) delay(3000);
    Download d;
    if (fetch(releaseUrl(), body, true, d)) break;
    why = d.why;
    code = d.code;
    if (code > 0) break;                                    // GitHub did answer: asking again won't change it
  }
  if (!body.length()) {
    if (code == 404) updateProblem("No version has been published on GitHub yet, or the repository is private.");
    else if (code == 403 || code == 429) updateProblem("GitHub has had too many questions from your network. The clock tries again within the hour.");
    else updateProblem("Couldn't reach GitHub: " + why + ". The clock tries again within the hour.");
    return;
  }
  if (!releaseParse(body.c_str(), r)) { updateProblem("GitHub's newest release has no firmware the clock can use."); return; }
  Lock lock;
  app->updates.latest = r;
  app->updates.checkedAt = time(nullptr);
  app->updates.phase = UPDATE_IDLE;
  if (r.build != app->updates.badBuild) app->updates.problem = "";
  if (!app->newVersion()) app->wantInstall = false;
  LOG.printf("[update] latest is %s, this is %s\n", versionText(r.build).c_str(), versionText(FW_BUILD).c_str());
}

static void installVersion() {
  Release r;
  { Lock lock; r = app->updates.latest; app->updates.phase = UPDATE_LOADING; app->updates.percent = 0; app->updates.problem = ""; }
  if (!otaRoom()) { updateProblem("There is no room for updates. Flash the clock once more by USB with the Minimal SPIFFS partition scheme."); return; }
  LOG.printf("[update] installing %s\n", r.tag);

  // Checking the certificates of GitHub's file server takes more memory than the clock can always spare. It isn't
  // needed: the fingerprint came over a checked line, and otaFinish() refuses a file that doesn't match it.
  Download d;
  if (!d.open(firmwareUrl(r), false)) { updateProblem("The new version couldn't be downloaded: " + d.why + ". The clock tries again within the hour."); return; }
  if (d.http.getSize() != (int)r.size) { updateProblem("The download has the wrong size. The clock tries again within the hour."); return; }
  if (!otaBegin(r.size, r.sha256)) { otaCancel(); updateProblem("The new version doesn't fit."); return; }
  NetworkClient *in = d.http.getStreamPtr();
  static uint8_t part[2048];
  uint32_t got = 0, movedAt = millis();
  while (got < r.size) {
    int n = in->available();
    if (n > 0) n = in->read(part, min((size_t)min(n, (int)sizeof(part)), (size_t)(r.size - got)));
    if (n > 0) {
      if (!otaWrite(part, n)) break;
      got += n;
      movedAt = millis();
      Lock lock;
      app->updates.percent = got * 100ULL / r.size;
    } else {
      if (millis() - movedAt > 20000) break;
      delay(5);
    }
  }
  if (got < r.size) { otaCancel(); updateProblem("The download stopped halfway. The clock tries again within the hour."); return; }
  if (!otaFinish(r.build)) { updateProblem("The download was damaged, so it wasn't installed. The clock tries again within the hour."); return; }
  Lock lock;
  app->updates.phase = UPDATE_READY;             // the main loop restarts as soon as nothing is ringing
  app->wantInstall = false;
}

// Looks once an hour, and installs when the moment is right.
static void updateStep(bool online) {
  static uint32_t nextCheck = UPDATE_FIRST_MS;
  bool check, install;
  {
    Lock lock;
    if (app->updates.phase == UPDATE_READY || app->updates.fromFile || app->restartAt || !online || !app->clock) {
      if (!online && app->wantCheck) { app->wantCheck = app->wantInstall = false; app->updates.phase = UPDATE_IDLE; }
      return;
    }
    check = app->wantCheck || (app->cfg.autoUpdate && (int32_t)(millis() - nextCheck) >= 0);
    app->wantCheck = false;
  }
  if (check) {
    checkVersion();
    nextCheck = millis() + UPDATE_EVERY_MS;
  }
  {
    Lock lock;
    install = app->updates.phase == UPDATE_IDLE && !app->updates.onTrial && app->mayInstall();
  }
  if (install) installVersion();
}

// ---------- the internet: weather and place search ----------

static void internetTask(void *) {
  uint32_t nextWeather = 0;
  for (;;) {
    delay(200);
    bool online, weather, places;
    float lat, lon;
    std::string search;
    time_t now;
    {
      Lock lock;
      now = app->clock;
      online = app->net == NET_ONLINE;
      weather = online && now && (app->wantWeather || (int32_t)(millis() - nextWeather) >= 0);
      places = app->places == JOB_WANTED;
      if (weather) app->wantWeather = false;
      if (places) { app->places = JOB_BUSY; search = app->placesSearch; }
      lat = app->cfg.lat;
      lon = app->cfg.lon;
    }
    updateStep(online);
    if (places) {
      String body;
      bool ok = online && fetch(placesUrl(search.c_str()), body);
      Lock lock;
      if (ok) app->placesFound = placesParse(body.c_str());
      app->places = ok ? JOB_DONE : JOB_FAILED;
    }
    if (weather) {
      String body;
      Weather w;
      bool ok = fetch(weatherUrl(lat, lon), body)   // only public weather goes over this line
                 && weatherParse(body.c_str(), w);
      nextWeather = millis() + (ok ? WEATHER_EVERY_MS : WEATHER_RETRY_MS);
      Lock lock;
      if (ok && !app->wantWeather) { w.readAt = time(nullptr); app->weather = w; }   // unless the place changed meanwhile
      LOG.printf("[weather] %s\n", ok ? weatherWords(w.code) : "no answer, trying again in a minute");
    }
  }
}

void onlineBegin(App &a) {
  app = &a;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setHostname("matrixclock");
  WiFi.mode(WIFI_AP_STA);
  startAp();
  { Lock lock; app->net = app->cfg.wifiSsid[0] ? NET_CONNECTING : NET_NONE; }
  connectHome();
  static const char *WANTED[] = {"X-Clock"};
  server.collectHeaders(WANTED, 1);
  server.on("/api/firmware", HTTP_POST, fileReceived, receiveFile);
  server.onNotFound(handleRequest);
  server.begin();
  xTaskCreate(networkTask, "network", 8192, nullptr, 2, nullptr);
  xTaskCreate(internetTask, "internet", 12288, nullptr, 1, nullptr);
}
