#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "OneButton.h"

#include <HTTPClient.h>

#include <WebServer.h>
#include <WiFiUdp.h>
#include <StreamString.h>
#include <LittleFS.h>
#include <Updater.h>
#include <PicoOTA.h>

#include <Preferences.h>
Preferences preferences;

// Shown on the web page; bump this for each release so an update can be confirmed.
#define FW_VERSION "1.1.0"

// Login for the /update page. Change the password before deploying, or set it
// to "" to allow updates without a login.
#define OTA_USER     "admin"
#define OTA_PASSWORD ""

#define PIN_INPUT1 4
#define PIN_INPUT2 6
#define PIN_INPUT3 7
#define PIN_INPUT4 9
#define PIN_INPUT5 11
#define PIN_INPUT6 13

#define PIN_LED_ON 2

//const char* serverIP = "192.168.1.217";
//const int port = 8266;
//IPAddress broadcast = IPAddress(224, 0, 1, 3);

#define ARDUINO_WIZNET_ANY_PICO (defined(ARDUINO_WIZNET_5100S_EVB_PICO) || defined(ARDUINO_WIZNET_5100S_EVB_PICO2) || \
                                 defined(ARDUINO_WIZNET_5500_EVB_PICO) || defined(ARDUINO_WIZNET_5500_EVB_PICO2) || \
                                 defined(ARDUINO_WIZNET_6300_EVB_PICO) || defined(ARDUINO_WIZNET_6300_EVB_PICO2))

#if ARDUINO_WIZNET_ANY_PICO
#define WIZNET_RSTn 20
#define WIZNET_CS   17
#define WIZNET_INT  21

#if defined(ARDUINO_WIZNET_5100S_EVB_PICO) || defined(ARDUINO_WIZNET_5100S_EVB_PICO2)
#include <W5100lwIP.h>
Wiznet5100lwIP eth(WIZNET_CS /* chip select */, SPI, WIZNET_INT /* interrupt */);
#elif defined(ARDUINO_WIZNET_6300_EVB_PICO) || defined(ARDUINO_WIZNET_6300_EVB_PICO2)
#include <W6300lwIP.h>
Wiznet6300lwIP eth(WIZNET_CS /* chip select */, SPI, WIZNET_INT /* interrupt */);
#else
#include <W5500lwIP.h>
Wiznet5500lwIP eth(WIZNET_CS /* chip select */, SPI, WIZNET_INT /* interrupt */);
#endif
#endif

#if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
#include <WiFi.h>
String WifiSSID;
String WifiPassword;
#endif

#if !(ARDUINO_WIZNET_ANY_PICO || defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W))
#error "No network interface available for this board: select a WIZNET5100S/5500/6300 Ethernet board or a Pico W/2W Wi-Fi board."
#endif

OneButton button1(PIN_INPUT1, true, true);
OneButton button2(PIN_INPUT2, true, true);
OneButton button3(PIN_INPUT3, true, true);
OneButton button4(PIN_INPUT4, true, true);
OneButton button5(PIN_INPUT5, true, true);
OneButton button6(PIN_INPUT6, true, true);

#define I2C_SDA_PIN  26
#define I2C_SCL_PIN  27
#define WIRE_DEVICE Wire1

#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels
#define OLED_RESET     -1 // Reset pin # (or -1 if sharing Arduino reset pin)
#define SCREEN_ADDRESS 0x3C  // Address 0x3C default

String FPP_server;
String StaticIP;
String StaticMask;
String StaticGateway;

// Each button can target a different kind of controller, at its own host.
// Action picks which request Param feeds; its choices (and meaning) depend
// on Target, same as for TARGET_SB below.
#define TARGET_FPP 0
#define TARGET_SB  1
#define NUM_TARGETS 2

// FPP_SLOT:     POST /api/command {"command":"Trigger Command Preset Slot","args":[param]}
// FPP_PLAYLIST: POST /api/command {"command":"Start Playlist","args":[param]} (param = playlist name)
#define FPP_SLOT     0
#define FPP_PLAYLIST 1
#define NUM_FPP_ACTIONS 2

// SB_TRIGGER: POST /api/trigger?input=<param>   (param = 1 or 2)
// SB_PLAY:    POST /api/play {"file":<param>}    (param = sequence filename)
// SB_STOP:    POST /api/stop                     (param unused)
#define SB_TRIGGER 0
#define SB_PLAY    1
#define SB_STOP    2
#define NUM_SB_ACTIONS 3

#define NUM_BUTTONS 6

int    btnType[NUM_BUTTONS];
int    btnAction[NUM_BUTTONS];
String btnHost[NUM_BUTTONS];
String btnParam[NUM_BUTTONS];

Adafruit_SSD1306 display = Adafruit_SSD1306(SCREEN_WIDTH, SCREEN_HEIGHT, &WIRE_DEVICE, OLED_RESET);

WebServer server(80);

bool   otaOk = false;
String otaError;

void handleRoot() {
  StreamString temp;
  temp.reserve(3200); // Preallocate a large chunk to avoid memory fragmentation

  temp.printf(
    "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>" BOARD_NAME " FPP Buttons</title>"
    "<style>"
      ":root{--bg:#0f172a;--panel:#1e293b;--text:#e2e8f0;--accent:#38bdf8;--accent-dark:#0ea5e9;--muted:#94a3b8}"
      "*{box-sizing:border-box}"
      "body{margin:0;padding:16px;background:var(--bg);color:var(--text);font-family:-apple-system,Segoe UI,Roboto,Arial,sans-serif}"
      "h1{font-size:1.3rem;margin:0 0 4px}"
      ".sub{color:var(--muted);font-size:.85rem;margin-bottom:16px}"
      ".card{background:var(--panel);border-radius:10px;padding:14px 16px;margin-bottom:14px;box-shadow:0 1px 3px rgba(0,0,0,.4)}"
      ".card h2{font-size:.85rem;margin:0 0 10px;color:var(--accent);text-transform:uppercase;letter-spacing:.04em}"
      "label{display:block;font-size:.8rem;color:var(--muted);margin-top:8px}"
      "input[type=text],input[type=password]{width:100%%;padding:8px;margin-top:4px;border-radius:6px;border:1px solid #334155;background:#0f172a;color:var(--text);font-size:.95rem}"
      "button,input[type=submit]{margin-top:12px;padding:9px 16px;border:none;border-radius:6px;background:var(--accent-dark);color:#fff;font-weight:600;cursor:pointer;font-size:.9rem}"
      "button:active,input[type=submit]:active{background:var(--accent)}"
      ".grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}"
      ".grid form{margin:0}"
      ".grid button{width:100%%;margin:0;padding:16px 0;font-size:1.2rem}"
      "dl{margin:0;display:grid;grid-template-columns:auto 1fr;gap:4px 12px;font-size:.9rem}"
      "dt{color:var(--muted)}"
      "dd{margin:0}"
      ".flash{padding:12px 16px;border-radius:8px;margin-bottom:14px;font-weight:600;font-size:.9rem}"
      ".flash.ok{background:rgba(34,197,94,.15);border:1px solid #22c55e;color:#86efac}"
      ".flash.fail{background:rgba(239,68,68,.15);border:1px solid #ef4444;color:#fca5a5}"
    "</style></head><body>"
    "<h1>FPP Buttons</h1>"
    "<div class='sub'>" BOARD_NAME " &middot; Firmware " FW_VERSION " (" __DATE__ " " __TIME__ ") &middot; Free heap: %d bytes</div>",
    rp2040.getFreeHeap());

  if (server.hasArg("btn") && server.hasArg("result")) {
    int btn = server.arg("btn").toInt();
    bool ok = server.arg("result") == "ok";
    int code = server.arg("code").toInt();
    if (ok) {
      temp.printf("<div class='flash ok'>Button %d triggered successfully</div>", btn);
    } else if (code > 0) {
      temp.printf("<div class='flash fail'>Button %d failed (HTTP %d)</div>", btn, code);
    } else {
      temp.printf("<div class='flash fail'>Button %d failed (connection error %d)</div>", btn, code);
    }
  }

#if ARDUINO_WIZNET_ANY_PICO
  temp.printf(
    "<div class='card'><h2>Status</h2><dl>"
    "<dt>Connection</dt><dd>Ethernet</dd>"
    "<dt>IP Address</dt><dd>%s</dd>"
    "</dl></div>",
    eth.connected() ? eth.localIP().toString().c_str() : "not connected");
#endif
#if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
  {
    bool isAP = (WiFi.getMode() == WIFI_AP);
    temp.printf(
      "<div class='card'><h2>Status</h2><dl>"
      "<dt>Mode</dt><dd>%s</dd>"
      "<dt>SSID</dt><dd>%s</dd>"
      "<dt>IP Address</dt><dd>%s</dd>"
      "</dl></div>",
      isAP ? "Access Point (fallback)" : "Station",
      isAP ? "FPP_Buttons" : WifiSSID.c_str(),
      (isAP ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str());
  }
#endif

  temp.print(
    "<div class='card'><h2>Manual Trigger</h2><div class='grid'>"
    "<form action='/trigger'><input type='hidden' name='BTN' value='1'><button>1</button></form>"
    "<form action='/trigger'><input type='hidden' name='BTN' value='2'><button>2</button></form>"
    "<form action='/trigger'><input type='hidden' name='BTN' value='3'><button>3</button></form>"
    "<form action='/trigger'><input type='hidden' name='BTN' value='4'><button>4</button></form>"
    "<form action='/trigger'><input type='hidden' name='BTN' value='5'><button>5</button></form>"
    "<form action='/trigger'><input type='hidden' name='BTN' value='6'><button>6</button></form>"
    "</div></div>");

  temp.print(
    "<div class='card'><h2>Button Targets</h2>"
    "<form action='/buttons'>"
    "<table style='width:100%;border-collapse:collapse;font-size:.85rem'>"
    "<tr style='color:var(--muted);text-align:left'><th>Btn</th><th>Target</th><th>Action</th><th>Host</th><th>Param</th></tr>");
  static const char* kTargetNames[NUM_TARGETS]       = { "FPP", "SB Controller" };
  static const char* kFppActionNames[NUM_FPP_ACTIONS] = { "Trigger slot", "Start playlist" };
  static const char* kSbActionNames[NUM_SB_ACTIONS]   = { "Trigger input", "Play file", "Stop" };
  for (int i = 0; i < NUM_BUTTONS; i++) {
    bool isSB = (btnType[i] == TARGET_SB);
    const char* const *actionNames = isSB ? kSbActionNames : kFppActionNames;
    int numActions = isSB ? NUM_SB_ACTIONS : NUM_FPP_ACTIONS;
    temp.print("<tr><td>");
    temp.print(i + 1);
    temp.print("</td><td><select name='type");
    temp.print(i + 1);
    temp.print("'>");
    for (int t = 0; t < NUM_TARGETS; t++) {
      temp.print("<option value='");
      temp.print(t);
      temp.print("'");
      if (btnType[i] == t) temp.print(" selected");
      temp.print(">");
      temp.print(kTargetNames[t]);
      temp.print("</option>");
    }
    temp.print("</select></td><td><select name='action");
    temp.print(i + 1);
    temp.print("'>");
    for (int a = 0; a < numActions; a++) {
      temp.print("<option value='");
      temp.print(a);
      temp.print("'");
      if (btnAction[i] == a) temp.print(" selected");
      temp.print(">");
      temp.print(actionNames[a]);
      temp.print("</option>");
    }
    temp.print("</select></td><td><input type='text' name='host");
    temp.print(i + 1);
    temp.print("' value='");
    temp.print(btnHost[i]);
    temp.print("' style='width:100%'></td><td><input type='text' name='param");
    temp.print(i + 1);
    temp.print("' value='");
    temp.print(btnParam[i]);
    temp.print("' style='width:70px'></td></tr>");
  }
  temp.print(
    "</table>"
    "<p style='color:var(--muted);font-size:.75rem;margin-top:8px'>Param: Trigger slot/input = slot or input "
    "number, Start playlist/Play file = name, Stop = unused.</p>"
    "<input type='submit' value='Save'> "
    "<button type='button' id='find'>Find SB devices</button>"
    "</form><div id='found' style='font-size:.85rem;margin-top:10px'></div></div>"
    "<script>"
    "const F=document.getElementById('find'),L=document.getElementById('found');"
    "const N=n=>document.getElementsByName(n)[0];"
    "F.onclick=async()=>{"
      "F.disabled=true;L.textContent='Searching...';"
      "try{"
        "const res=await fetch('/discover');if(!res.ok)throw 0;"
        "const txt=await res.text();L.textContent='';"
        "for(const line of txt.split('\\n')){"
          "const i=line.indexOf(' ');if(i<0)continue;"
          "const ip=line.slice(0,i);let d;try{d=JSON.parse(line.slice(i+1))}catch(e){continue}"
          "if(d.type!=='sbpixel16'&&d.type!=='sbplayer')continue;"
          "const row=document.createElement('div'),s=document.createElement('select');"
          "s.add(new Option('Use for button...',''));"
          "for(let b=1;b<=6;b++)s.add(new Option('Button '+b,b));"
          "s.onchange=()=>{const b=s.value;if(!b)return;"
            "N('type'+b).value=1;N('action'+b).value=0;N('param'+b).value='1';"
            "N('host'+b).value=ip;s.value='';N('param'+b).focus()};"
          "row.append(d.name+' ('+ip+') ',s);L.append(row)"
        "}"
        "L.append(L.childElementCount?'Pick a button, check Action/Param, then Save.':'No SB devices found.')"
      "}catch(e){L.textContent='Search failed.'}"
      "F.disabled=false"
    "};"
    "</script>");

#if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
  temp.printf(
    "<div class='card'><h2>Wi-Fi</h2>"
    "<form action='/wifi'>"
    "<label>SSID</label><input type='text' name='SSID' value='%s'>"
    "<label>Password</label><input type='password' name='PASSWORD' value='%s'>"
    "<input type='submit' value='Save &amp; Reboot'>"
    "</form></div>",
    WifiSSID.c_str(), WifiPassword.c_str());
#endif

  temp.printf(
    "<div class='card'><h2>Static IP (blank = DHCP)</h2>"
    "<form action='/ip'>"
    "<label>IP Address</label><input type='text' name='ADDRESS' value='%s'>"
    "<label>Subnet Mask</label><input type='text' name='MASK' value='%s'>"
    "<label>Gateway</label><input type='text' name='GATEWAY' value='%s'>"
    "<input type='submit' value='Save &amp; Reboot'>"
    "</form></div>"
    "<div class='card'><h2>Firmware</h2>"
    "<form action='/update'><button>Update Firmware</button></form></div>"
    "</body></html>",
    StaticIP.c_str(), StaticMask.c_str(), StaticGateway.c_str());

  server.send(200, "text/html", temp);
}

// Discovery protocol shared by SBPixel16 and SB Player (sb_discovery.h in their
// firmware): broadcast SBDISCOVER, and each device replies with one JSON datagram.
#define SB_DISCOVERY_PORT 48950
#define SB_REPLY_PORT     48951
#define SB_DISCOVERY_MS   1000
#define SB_MAX_DEVICES    32

IPAddress broadcastAddress() {
#if ARDUINO_WIZNET_ANY_PICO
  IPAddress ip = eth.localIP();
  IPAddress mask = eth.subnetMask();
#else
  bool isAP = (WiFi.getMode() == WIFI_AP);
  IPAddress ip = isAP ? WiFi.softAPIP() : WiFi.localIP();
  IPAddress mask = isAP ? IPAddress(255, 255, 255, 0) : WiFi.subnetMask();
#endif
  IPAddress bcast;
  for (int i = 0; i < 4; i++) bcast[i] = ip[i] | (uint8_t)~mask[i];
  return bcast;
}

// Returns one "<ip> <json>" line per device that answered.
void handleDiscover() {
  WiFiUDP udp;
  if (!udp.begin(SB_REPLY_PORT)) {
    server.send(500, "text/plain", "UDP failed");
    return;
  }
  IPAddress bcast = broadcastAddress();
  IPAddress seen[SB_MAX_DEVICES];
  int count = 0;
  int sent = 0;
  String out;
  uint32_t start = millis();
  while (millis() - start < SB_DISCOVERY_MS) {
    // Ask twice in case a packet is lost.
    if (sent == 0 || (sent == 1 && millis() - start > SB_DISCOVERY_MS / 3)) {
      udp.beginPacket(bcast, SB_DISCOVERY_PORT);
      udp.write((const uint8_t *)"SBDISCOVER", 10);
      udp.endPacket();
      sent++;
    }
    if (udp.parsePacket() <= 0) {
      delay(5);
      continue;
    }
    char buf[256];
    int len = udp.read((uint8_t *)buf, sizeof(buf) - 1);
    if (len <= 0) continue;
    buf[len] = 0;
    if (strncmp(buf, "{\"sb\":1,", 8) != 0 || strpbrk(buf, "\r\n")) continue;
    IPAddress from = udp.remoteIP();
    bool known = false;
    for (int i = 0; i < count; i++) known |= (seen[i] == from);
    if (known || count >= SB_MAX_DEVICES) continue;
    seen[count++] = from;
    out += from.toString() + " " + buf + "\n";
  }
  udp.stop();
  server.send(200, "text/plain", out);
}

// Draws the main OLED screen, leaving the bottom status line alone.
void drawMainScreen() {
  display.fillRect(0, 0, 128, 45, BLACK);
  display.setCursor(0, 0);
  display.print("FPP Buttons v" FW_VERSION);
  display.setCursor(0, 9);
#if ARDUINO_WIZNET_ANY_PICO
  display.print("Ethernet");
  IPAddress ip = eth.localIP();
#else
  bool isAP = (WiFi.getMode() == WIFI_AP);
  display.print(isAP ? "AP:" : "SSID:");
  display.print(isAP ? String("FPP_Buttons") : WifiSSID.substring(0, 16));
  IPAddress ip = isAP ? WiFi.softAPIP() : WiFi.localIP();
#endif
  display.setCursor(0, 18);
  display.print("IP:");
  display.print(ip);
  // Button targets, three to a row
  static const char* kShortNames[NUM_TARGETS] = { "FPP", "SB" };
  for (int i = 0; i < NUM_BUTTONS; i++) {
    int t = (btnType[i] >= 0 && btnType[i] < NUM_TARGETS) ? btnType[i] : TARGET_FPP;
    display.setCursor((i % 3) * 42, 28 + (i / 3) * 8);
    display.print(i + 1);
    display.print(":");
    display.print(kShortNames[t]);
  }
  display.display();
}

// Replaces the bottom status line of the OLED.
void showStatus(const String &msg) {
  display.fillRect(0, 45, 128, 16, BLACK);
  display.setCursor(0, 45);
  display.print(msg);
  display.display();
}

bool otaAuthorized() {
  return strlen(OTA_PASSWORD) == 0 || server.authenticate(OTA_USER, OTA_PASSWORD);
}

void handleUpdatePage() {
  if (!otaAuthorized()) {
    server.requestAuthentication();
    return;
  }
  server.send(200, "text/html",
    "<!DOCTYPE html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>Firmware Update</title></head>"
    "<body style='background:#0f172a;color:#e2e8f0;font-family:sans-serif;padding:16px'>"
    "<h1>Firmware Update</h1>"
    "<p>" BOARD_NAME ", running " FW_VERSION " (" __DATE__ " " __TIME__ ")</p>"
    "<p>Choose the .bin file (not .uf2) built for this board.</p>"
    "<form method='POST' action='/update' enctype='multipart/form-data'>"
    "<input type='file' accept='.bin' name='firmware' required> "
    "<input type='submit' value='Update'></form>"
    "<p><a href='/' style='color:#38bdf8'>Back</a></p></body></html>");
}

String updaterError() {
  StreamString msg;
  Update.printError(msg);
  msg.trim();
  return msg;
}

// Removes any staged image, and the command telling the bootloader to install it.
void clearStagedUpdate() {
  LittleFS.remove(_OTA_COMMAND_FILE);
  LittleFS.remove("firmware.bin");
}

// Update.end() does not report a failed final write, so check what was stored.
bool stagedUpdateValid(size_t expectedSize) {
  File f = LittleFS.open("firmware.bin", "r");
  if (!f) return false;
  size_t stored = f.size();
  f.close();
  return stored == expectedSize && LittleFS.exists(_OTA_COMMAND_FILE);
}

void otaFail(const String &reason) {
  otaError = reason;
  Serial.println("Update failed: " + reason);
  showStatus("Update failed");
}

// Called repeatedly while the file arrives. The image is staged in LittleFS;
// the bootloader installs it on the next reboot.
void handleUpdateUpload() {
  static size_t lastShown;
  HTTPUpload &upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    otaOk = false;
    otaError = "";
    lastShown = 0;
    if (!otaAuthorized()) {
      otaError = "Not authorized";
      return;
    }
    if (!upload.filename.endsWith(".bin")) {
      otaFail("Not a .bin file");
      return;
    }
    showStatus("Updating...");
    // A previous update leaves its image behind; free that space first.
    LittleFS.begin();
    clearStagedUpdate();
    FSInfo info;
    LittleFS.info(info);
    size_t freeSpace = info.totalBytes - info.usedBytes;
    // Keep 16KB spare for filesystem overhead.
    if ((size_t)server.clientContentLength() + 16384 > freeSpace) {
      otaFail("Not enough filesystem space, build with Flash Size 1MB sketch / 1MB FS");
      return;
    }
    if (!Update.begin(freeSpace, U_FLASH)) {
      otaFail(updaterError());
    }
  } else if (upload.status == UPLOAD_FILE_WRITE && otaError.isEmpty()) {
    // A renamed .uf2 would be installed as-is and leave the board unbootable.
    if (upload.totalSize == 0 && upload.currentSize >= 4 && memcmp(upload.buf, "UF2\n", 4) == 0) {
      Update.end();
      otaFail("This is a .uf2 file, use the .bin");
      return;
    }
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      String reason = updaterError();
      Update.end();
      otaFail(reason);
      return;
    }
    size_t received = upload.totalSize + upload.currentSize;
    if (received - lastShown >= 65536) {
      lastShown = received;
      showStatus("Updating... " + String(received / 1024) + "KB");
    }
  } else if (upload.status == UPLOAD_FILE_END && otaError.isEmpty()) {
    if (upload.totalSize == 0) {
      Update.end();
      otaFail("Empty file");
    } else if (!Update.end(true)) {
      otaFail(updaterError());
    } else if (!stagedUpdateValid(upload.totalSize)) {
      clearStagedUpdate();
      otaFail("Image was not stored completely");
    } else {
      otaOk = true;
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED && otaError.isEmpty()) {
    Update.end();
    otaFail("Upload aborted");
  }
}

// Called once the whole request has been received.
void handleUpdateDone() {
  if (!otaAuthorized()) {
    server.requestAuthentication();
    return;
  }
  if (!otaOk) {
    server.send(400, "text/plain", "Update failed: " + (otaError.isEmpty() ? String("no file received") : otaError));
    return;
  }
  otaOk = false;
  showStatus("Update OK, rebooting");
  server.client().setNoDelay(true);
  server.send(200, "text/html",
    "<meta http-equiv='refresh' content='25;URL=/'>Update received. Installing and rebooting...");
  delay(100);
  server.client().stop();
  rp2040.reboot();
}

void handleNotFound() {
  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";

  for (uint8_t i = 0; i < server.args(); i++) {
    message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
  }
  server.send(404, "text/plain", message);
}

static void handleClick1() {
  FireButton(0);
}

static void handleClick2() {
  FireButton(1);
}

static void handleClick3() {
  FireButton(2);
}

static void handleClick4() {
  FireButton(3);
}

static void handleClick5() {
  FireButton(4);
}

static void handleClick6() {
  FireButton(5);
}

void setup() {
  button1.attachClick(handleClick1);
  button2.attachClick(handleClick2);
  button3.attachClick(handleClick3);
  button4.attachClick(handleClick4);
  button5.attachClick(handleClick5);
  button6.attachClick(handleClick6);

  Serial.begin(115200);
  delay(5000);
  Serial.println();
  Serial.println("Starting Up, firmware " FW_VERSION);

  Wire.begin();
  WIRE_DEVICE.setSDA(I2C_SDA_PIN);
  WIRE_DEVICE.setSCL(I2C_SCL_PIN);

  preferences.begin("Button", false);

  FPP_server = preferences.getString("fpp_server", "192.168.5.198");
  StaticIP = preferences.getString("static_ip", "");
  StaticMask = preferences.getString("static_mask", "");
  StaticGateway = preferences.getString("static_gateway", "");

  // Per-button target config; a never-configured button defaults to the
  // legacy single FPP server (migration from before per-button targets
  // existed) with its own button number as the FPP preset slot.
  for (int i = 0; i < NUM_BUTTONS; i++) {
    String n = String(i + 1);
    btnType[i]   = preferences.getInt(("btn" + n + "type").c_str(), TARGET_FPP);
    btnAction[i] = preferences.getInt(("btn" + n + "action").c_str(), SB_TRIGGER);
    btnHost[i]   = preferences.getString(("btn" + n + "host").c_str(), FPP_server);
    btnParam[i]  = preferences.getString(("btn" + n + "param").c_str(), n);
  }

#if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
  WifiSSID = preferences.getString("ssid", "");
  WifiPassword = preferences.getString("password", "");
#endif
  display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS); // Address 0x3C default

  display.setRotation(2);
  display.clearDisplay();
  display.display();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.display(); // actually display all of the above

  display.clearDisplay();
  display.setCursor(0, 0);

  display.print("Attempting to connect to network...");
  display.display();

#if ARDUINO_WIZNET_ANY_PICO
  SPI.setRX(16);
  SPI.setCS(17);
  SPI.setSCK(18);
  SPI.setTX(19);

  // get the chip out of reset
  pinMode(WIZNET_RSTn, OUTPUT);
  digitalWrite(WIZNET_RSTn, LOW);
  delayMicroseconds(500);
  digitalWrite(WIZNET_RSTn, HIGH);
  delay(1);
  Serial.println("Starting Ethernet port");

  if(!StaticIP.isEmpty()) {
    IPAddress ip;
    ip.fromString(StaticIP);
    IPAddress gw;
    gw.fromString(StaticGateway);
    IPAddress mask;
    mask.fromString(StaticMask);
    eth.config(ip, gw, mask, gw);
  }
  // Start the Ethernet port
  if (!eth.begin()) {
    Serial.println("No wired Ethernet hardware detected. Check pinouts, wiring.");
    display.setCursor(0,16);
    display.print("No wired Ethernet hardware detected");
    display.display();
    while (1) {
      delay(1000);
    }
  }

  while (!eth.connected()) {
    Serial.print(".");
    delay(500);
  }

  Serial.println("");
  Serial.println("Ethernet connected");
  Serial.println("IP address: ");
  Serial.println(eth.localIP());
#endif
#if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
 if(!StaticIP.isEmpty())
 {
  IPAddress ip;
  ip.fromString(StaticIP);
  IPAddress gw;
  gw.fromString(StaticGateway);
  IPAddress mask;
  mask.fromString(StaticMask);
  WiFi.config(ip, gw, mask, gw);
 }
  WiFi.mode(WIFI_STA);
  WiFi.begin(WifiSSID.c_str(), WifiPassword.c_str());

  // Wait for connection
  if (WiFi.waitForConnectResult(30000) != WL_CONNECTED) {
    Serial.println("Unable to connect to network...");
    display.clearDisplay();
    display.setCursor(0,0);
    display.print("Unable to connect to network");
    display.display();
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),IPAddress(255, 255, 255, 0) );
    WiFi.softAP("FPP_Buttons", "password");
    //delay(10000);
    //rp2040.reboot();
  }
  Serial.println("Wifi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
#endif
  display.clearDisplay();
  drawMainScreen();

  server.on("/", handleRoot);
  server.on("/inline", []() {
    server.send(200, "text/plain", "this works as well");
  });

  server.on("/buttons", HTTPMethod::HTTP_GET, []() {
    for (int i = 0; i < NUM_BUTTONS; i++) {
      String n = String(i + 1);
      if (server.hasArg("type" + n)) {
        btnType[i] = server.arg("type" + n).toInt();
        preferences.putInt(("btn" + n + "type").c_str(), btnType[i]);
      }
      if (server.hasArg("action" + n)) {
        btnAction[i] = server.arg("action" + n).toInt();
        preferences.putInt(("btn" + n + "action").c_str(), btnAction[i]);
      }
      if (server.hasArg("host" + n)) {
        btnHost[i] = server.arg("host" + n);
        preferences.putString(("btn" + n + "host").c_str(), btnHost[i]);
      }
      if (server.hasArg("param" + n)) {
        btnParam[i] = server.arg("param" + n);
        preferences.putString(("btn" + n + "param").c_str(), btnParam[i]);
      }
    }
    drawMainScreen();
    server.sendHeader("Location", "/");
    server.send(303);
  });

  server.on("/trigger", HTTPMethod::HTTP_GET, []() {
    String redirect = "/";
    if (server.hasArg("BTN")) {
      int btn = server.arg("BTN").toInt();
      if (btn >= 1 && btn <= NUM_BUTTONS) {
        int httpCode = FireButton(btn - 1);
        bool ok = (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_CREATED);
        redirect = "/?btn=" + String(btn) + "&result=" + (ok ? "ok" : "fail") + "&code=" + String(httpCode);
      }
    }
    server.sendHeader("Location", redirect);
    server.send(303);
  });

  #if defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W)
    server.on("/wifi",HTTPMethod::HTTP_GET, []() {
      bool changed = false;
      if (server.hasArg("SERVER") ) {
      FPP_server = server.arg("SERVER");
      preferences.putString("fpp_server", FPP_server);
      Serial.println(FPP_server);
    }
    if (server.hasArg("SSID") ) {
      WifiSSID = server.arg("SSID");
      preferences.putString("ssid", WifiSSID);
      Serial.println(WifiSSID);
      changed = true;
    }
    if (server.hasArg("PASSWORD") ) {
      WifiPassword = server.arg("PASSWORD");
      preferences.putString("password", WifiPassword);
      Serial.println(WifiPassword);
      changed = true;
    }
    server.sendHeader("Location","/");        // Add a header to respond with a new location for the browser to go to the home page again
    server.send(303); 
    if(changed){rp2040.reboot();}
  });
  #endif
  server.on("/ip",HTTPMethod::HTTP_GET, []() {
      bool changed = false;
      if (server.hasArg("ADDRESS") ) {
      StaticIP = server.arg("ADDRESS");
      preferences.putString("static_ip", StaticIP);
      Serial.println(StaticIP);
    }
    if (server.hasArg("MASK") ) {
      StaticMask = server.arg("MASK");
      preferences.putString("static_mask", StaticMask);
      Serial.println(StaticMask);
      changed = true;
    }
    if (server.hasArg("GATEWAY") ) {
      StaticGateway = server.arg("GATEWAY");
      preferences.putString("static_gateway", StaticGateway);
      Serial.println(StaticGateway);
      changed = true;
    }
    server.sendHeader("Location","/");        // Add a header to respond with a new location for the browser to go to the home page again
    server.send(303); 
    if(changed){rp2040.reboot();}
  });
  server.on("/discover", HTTPMethod::HTTP_GET, handleDiscover);
  server.on("/update", HTTPMethod::HTTP_GET, handleUpdatePage);
  server.on("/update", HTTPMethod::HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("HTTP server started");

  pinMode(PIN_LED_ON, OUTPUT);
  digitalWrite(PIN_LED_ON, HIGH);
}

void loop() {
  // put your main code here, to run repeatedly:
  button1.tick();
  button2.tick();
  button3.tick();
  button4.tick();
  button5.tick();
  button6.tick();
  server.handleClient();
  // You can implement other code in here or just wait a while
  delay(10);
}

// FPP: POST /api/command { "command":"Trigger Command Preset Slot", "args":[slot] }
int sendFPPSlot(const String &host, const String &slot) {
  String data = "{\"command\":\"Trigger Command Preset Slot\",\"args\":[\"" + slot + "\"]}";
  HTTPClient client;
  client.begin("http://" + host + "/api/command");
  client.addHeader("Content-Type", "application/json");
  int httpCode = client.POST(data);
  client.end();
  return httpCode;
}

// FPP: POST /api/command { "command":"Start Playlist", "args":[name] }
int sendFPPPlaylist(const String &host, const String &name) {
  String data = "{\"command\":\"Start Playlist\",\"args\":[\"" + name + "\"]}";
  HTTPClient client;
  client.begin("http://" + host + "/api/command");
  client.addHeader("Content-Type", "application/json");
  int httpCode = client.POST(data);
  client.end();
  return httpCode;
}

// SBPixel16 and SB Player both speak this API:
// POST /api/trigger?input=1|2 (no body)
int sendSBTrigger(const String &host, const String &input) {
  HTTPClient client;
  client.begin("http://" + host + "/api/trigger?input=" + input);
  int httpCode = client.POST("");
  client.end();
  return httpCode;
}

// POST /api/play { "file": name }
int sendSBPlay(const String &host, const String &file) {
  HTTPClient client;
  client.begin("http://" + host + "/api/play");
  client.addHeader("Content-Type", "application/json");
  int httpCode = client.POST("{\"file\":\"" + file + "\"}");
  client.end();
  return httpCode;
}

// POST /api/stop (no body)
int sendSBStop(const String &host) {
  HTTPClient client;
  client.begin("http://" + host + "/api/stop");
  int httpCode = client.POST("");
  client.end();
  return httpCode;
}

// Sends button idx (0-based) to whatever it's configured to target, and
// updates the OLED with the result. Returns the HTTP status code (or a
// negative esptool-style error from HTTPClient on a connection failure).
int FireButton(int idx) {
  const String &host = btnHost[idx];
  const String &param = btnParam[idx];
  int httpCode;
  switch (btnType[idx]) {
    case TARGET_SB:
      switch (btnAction[idx]) {
        case SB_PLAY: httpCode = sendSBPlay(host, param); break;
        case SB_STOP: httpCode = sendSBStop(host); break;
        default:      httpCode = sendSBTrigger(host, param); break;
      }
      break;
    default:
      switch (btnAction[idx]) {
        case FPP_PLAYLIST: httpCode = sendFPPPlaylist(host, param); break;
        default:            httpCode = sendFPPSlot(host, param); break;
      }
      break;
  }

  int btn = idx + 1;
  display.fillRect(0, 45, 128, 16, BLACK);
  display.setCursor(0, 45);
  if (httpCode > 0) {
    Serial.print("HTTP POST Status: ");
    Serial.println(httpCode);
    if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_CREATED) {
      Serial.println("Data sent successfully!");
      display.print("Btn ");
      display.print(btn);
      display.print(" sent success");
    } else {
      Serial.println("Error sending data");
      display.print("Btn ");
      display.print(btn);
      display.print(" sent failed ");
      display.print(httpCode);
    }
  } else {
    Serial.print("Error during HTTP POST: ");
    Serial.println(httpCode);
    display.print("Error HTTP ");
    display.print(httpCode);
  }
  display.display();
  return httpCode;
}