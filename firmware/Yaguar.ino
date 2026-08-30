#include <DFRobotDFPlayerMini.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_GFX.h>
#include <LittleFS.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>

// ===== НАСТРОЙКИ =====
// ===== ПИНЫ =====
#define OLED_SDA 4          // D2 — SDA дисплея (I2C)
#define OLED_SCL 5          // D1 — SCL дисплея (I2C)
#define BTN_EQ 14           // D5 — эквалайзер 
#define BTN_NEXT 12         // D6 — следующий трек
#define BTN_PREV 13         // D7 — предыдущий трек
#define BTN_SLEEP 16        // D0 — переключение источника (SD/USB)
#define POT_PIN A0          // A0 — потенциометр громкости
#define BUSY_PIN 0          // D3 — BUSY от DFPlayer (сигнал окончания трека)

// ===== НАСТРОЙКИ ВРЕМЕНИ (в миллисекундах) =====
#define VOLUME_DISPLAY_TIME 3000   // сколько показывать громкость (Миллисекунды)
#define EQ_DISPLAY_TIME 2000       // сколько показывать эквалайзер (Миллисекунды)
#define SOFT_START_DELAY 15000     // тихий режим при старте (Миллисекунды)
#define SOFT_START_FADE 3000       // плавное нарастание громкости (Миллисекунды)
#define BUSY_TIMEOUT 5000          // сброс BUSY если завис (Миллисекунды)
#define WATCHDOG_TIMEOUT 300000    // перезагрузка если трек завис (Миллисекунды)

// ===== НАСТРОЙКИ ГРОМКОСТИ =====
#define QUIET_VOL 5                // громкость во время тихого старта (0-30)
#define MAX_VOL 30                 // максимальная громкость (0-30) 

// ===== НАСТРОЙКИ ЭКРАНА =====
#define FONT_SIZE 1.5                // размер шрифта для названия трека (1-3)
#define VOLUME_FONT_SIZE 3         // размер шрифта для громкости
#define EQ_FONT_SIZE 2            // размер шрифта для эквалайзера

// ===== НАСТРОЙКИ Wi-Fi =====
#define WIFI_SSID "Yaguar-AP"     // имя Wi-Fi сети
#define WIFI_PASS "12345678"       // пароль Wi-Fi

// ============================================================
//  ДАЛЬШЕ КОД!
// ============================================================

// ===== ПИНЫ EEPROM =====
#define EEPROM_TRACK_ADDR 0
#define EEPROM_SOURCE_ADDR 1

// ===== ОБЪЕКТЫ =====
Adafruit_SSD1306 display(128, 64, &Wire, -1);
DFRobotDFPlayerMini myDFPlayer;
ESP8266WebServer server(80);

// ===== ПЕРЕМЕННЫЕ =====
int currentTrack = 1;
int volume = 15;
int trackCount = 0;
String trackNumbers[300];
String trackNames[300];
int currentSource = 1;
bool imageMode = false;
bool softStartActive = true;
unsigned long softStartTime = 0;
int quietVol = QUIET_VOL;
int targetVol = 0;
int currentFadeVol = 5;
bool trackPlaying = false;
bool busyLocked = false;
unsigned long trackStartTime = 0;

int currentEQ = 0;
const char* eqNames[] = {"Normal", "Pop", "Rock", "Jazz", "Classic", "Bass"};
bool showEQ = false;
unsigned long eqShowTime = 0;
bool showVolume = false;
unsigned long volumeShowTime = 0;

// ===== КОМАНДА DFPLAYER =====
void sendDFCommand(uint8_t cmd, uint8_t param) {
  uint8_t packet[] = {0x7E, 0xFF, 0x06, cmd, 0x00, param, 0xEF};
  Serial.write(packet, sizeof(packet));
}

// ===== ЗАГРУЗКА ПЛЕЙЛИСТА =====
void loadPlaylist(int source) {
  trackCount = 0;
  String filename = (source == 1) ? "/playlist_sd.txt" : "/playlist_usb.txt";
  File file = LittleFS.open(filename, "r");
  if (!file) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("NO PLAYLIST");
    display.display();
    return;
  }
  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    int sep = line.indexOf('|');
    if (sep != -1) {
      trackNumbers[trackCount] = line.substring(0, sep);
      trackNames[trackCount] = line.substring(sep + 1);
      trackCount++;
    }
  }
  file.close();
}

// ===== КАРТИНКА =====
void displayImage() {
  File file = LittleFS.open("/image.bin", "r");
  if (!file) {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("NO IMAGE");
    display.display();
    return;
  }
  uint8_t buffer[1024];
  file.read(buffer, 1024);
  file.close();
  display.clearDisplay();
  for (int y = 0; y < 64; y++) {
    for (int x = 0; x < 128; x++) {
      int byteIndex = (y / 8) * 128 + x;
      int bit = y % 8;
      if (buffer[byteIndex] & (1 << bit)) {
        display.drawPixel(x, y, SSD1306_WHITE);
      }
    }
  }
  display.display();
}

// ===== ОБНОВЛЕНИЕ ДИСПЛЕЯ =====
void updateDisplay() {
  if (imageMode) {
    displayImage();
    return;
  }
  
  if (showVolume) {
    if (millis() - volumeShowTime < VOLUME_DISPLAY_TIME) {
      display.clearDisplay();
      display.setTextSize(VOLUME_FONT_SIZE);
      display.setCursor(10, 20);
      display.println("VOL");
      display.setCursor(10, 50);
      display.setTextSize(2);
      display.println(volume);
      display.display();
      return;
    } else {
      showVolume = false;
    }
  }
  
  if (showEQ) {
    if (millis() - eqShowTime < EQ_DISPLAY_TIME) {
      display.clearDisplay();
      display.setTextSize(EQ_FONT_SIZE);
      display.setCursor(10, 20);
      display.print("EQ:");
      display.setCursor(10, 45);
      display.setTextSize(1);
      display.println(eqNames[currentEQ]);
      display.display();
      return;
    } else {
      showEQ = false;
    }
  }
  
  display.clearDisplay();
  display.setTextSize(FONT_SIZE);
  display.setCursor(0, 20);
  
  if (trackCount > 0 && currentTrack <= trackCount) {
    String name = trackNames[currentTrack - 1];
    display.println(name);
  } else {
    display.println("No Track");
  }
  
  display.display();
}

// ===== ПЕРЕКЛЮЧЕНИЕ ТРЕКА =====
void playTrack(int num) {
  if (num < 1) num = trackCount;
  if (num > trackCount) num = 1;
  currentTrack = num;
  myDFPlayer.play(currentTrack);
  delay(100);
  trackPlaying = true;
  busyLocked = false;
  trackStartTime = millis();
  
  EEPROM.write(EEPROM_TRACK_ADDR, currentTrack);
  EEPROM.commit();
  
  updateDisplay();
}

// ===== ПЕРЕКЛЮЧЕНИЕ ЭКВАЛАЙЗЕРА =====
void nextEQ() {
  currentEQ++;
  if (currentEQ > 5) currentEQ = 0;
  myDFPlayer.EQ(currentEQ);
  showEQ = true;
  eqShowTime = millis();
  updateDisplay();
}

// ===== ПЕРЕКЛЮЧЕНИЕ ИСТОЧНИКА =====
void toggleSource() {
  if (currentSource == 1) {
    currentSource = 2;
  } else {
    currentSource = 1;
  }
  EEPROM.write(EEPROM_SOURCE_ADDR, currentSource);
  EEPROM.commit();
  
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(0, 20);
  display.println(currentSource == 1 ? "SD" : "USB");
  display.display();
  delay(1000);
  
  ESP.reset();
}

// ===== ПЛАВНЫЙ СТАРТ =====
void startSoftStart() {
  softStartActive = true;
  softStartTime = millis();
  int raw = analogRead(POT_PIN);
  targetVol = (raw * 31) / 1024;
  if (targetVol > MAX_VOL) targetVol = MAX_VOL;
  currentFadeVol = quietVol;
  myDFPlayer.volume(currentFadeVol);
}

void updateSoftStart() {
  if (!softStartActive) return;
  unsigned long elapsed = millis() - softStartTime;
  if (elapsed < SOFT_START_DELAY) return;
  if (elapsed < SOFT_START_DELAY + SOFT_START_FADE) {
    int step = (elapsed - SOFT_START_DELAY) / 100;
    int newVol = quietVol + step;
    if (newVol > targetVol) newVol = targetVol;
    if (newVol != currentFadeVol) {
      currentFadeVol = newVol;
      myDFPlayer.volume(currentFadeVol);
    }
    return;
  }
  myDFPlayer.volume(targetVol);
  volume = targetVol;
  softStartActive = false;
  updateDisplay();
}

// ===== КОМБИНАЦИИ КНОПОК =====
void checkCombos() {
  bool b1 = digitalRead(BTN_EQ) == LOW;
  bool b2 = digitalRead(BTN_NEXT) == LOW;
  bool b3 = digitalRead(BTN_PREV) == LOW;
  bool b4 = digitalRead(BTN_SLEEP) == LOW;
  static unsigned long comboStart = 0;
  static bool comboActive = false;

  if (b1 && b2 && b3 && !b4) {
    if (!comboActive) { comboActive = true; comboStart = millis(); }
    if (millis() - comboStart > 2000) {
      imageMode = true;
      displayImage();
      comboActive = false;
    }
  } else if (b2 && b3 && b4 && !b1) {
    if (!comboActive) { comboActive = true; comboStart = millis(); }
    if (millis() - comboStart > 2000) {
      imageMode = false;
      updateDisplay();
      comboActive = false;
    }
  } else {
    comboActive = false;
  }
}
// dvasington77
// ===== Wi-Fi =====
void handleRoot() {
  String html = 
    "<!DOCTYPE html><html><head><meta charset='UTF-8'>"
    "<title>Yaguar Uploader</title>"
    "<style>body{font-family:Arial;text-align:center;padding:20px;}"
    "input,button{font-size:18px;padding:10px;margin:5px;}</style>"
    "</head><body>"
    "<h1>🐆 Yaguar — загрузка</h1>"
    "<form method='POST' enctype='multipart/form-data' action='/upload_sd'>"
    "<h3>SD-карта</h3>"
    "<input type='file' name='file' accept='.txt'><br>"
    "<button type='submit'>⬆ Загрузить для SD</button>"
    "</form>"
    "<form method='POST' enctype='multipart/form-data' action='/upload_usb'>"
    "<h3>USB-флешка</h3>"
    "<input type='file' name='file' accept='.txt'><br>"
    "<button type='submit'>⬆ Загрузить для USB</button>"
    "</form>"
    "<form method='POST' enctype='multipart/form-data' action='/upload_image'>"
    "<h3>🖼 Картинка 128x64</h3>"
    "<input type='file' name='file' accept='.bin'><br>"
    "<button type='submit'>⬆ Загрузить картинку</button>"
    "</form>"
    "</body></html>";
  server.send(200, "text/html", html);
}

void handleUpload(String filename) {
  HTTPUpload &upload = server.upload();
  static File fsUploadFile;
  if (upload.status == UPLOAD_FILE_START) {
    fsUploadFile = LittleFS.open(filename, "w");
    if (!fsUploadFile) { server.send(500, "text/plain", "❌ Ошибка"); return; }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (fsUploadFile) fsUploadFile.write(upload.buf, upload.currentSize);
  } else if (upload.status == UPLOAD_FILE_END) {
    if (fsUploadFile) { fsUploadFile.close(); server.send(200, "text/plain", "✅ OK"); }
  }
}

// ===== SETUP =====
void setup() {
  Serial.begin(9600);
  EEPROM.begin(512);

  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) while (true);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Yaguar");
  display.println("LOADING...");
  display.display();

  if (!LittleFS.begin()) { 
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("FS FAIL");
    display.display();
    while (true); 
  }

  if (!myDFPlayer.begin(Serial)) { 
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("DFPLAYER ERR");
    display.display();
    while (true); 
  }

  pinMode(BUSY_PIN, INPUT_PULLUP);
  pinMode(BTN_EQ, INPUT_PULLUP);
  pinMode(BTN_NEXT, INPUT_PULLUP);
  pinMode(BTN_PREV, INPUT_PULLUP);
  pinMode(BTN_SLEEP, INPUT_PULLUP);

  randomSeed(analogRead(A0));

  WiFi.softAP(WIFI_SSID, WIFI_PASS);
  delay(500);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/upload_sd", HTTP_POST, [](){ server.send(200, "text/plain", "OK"); }, [](){ handleUpload("/playlist_sd.txt"); });
  server.on("/upload_usb", HTTP_POST, [](){ server.send(200, "text/plain", "OK"); }, [](){ handleUpload("/playlist_usb.txt"); });
  server.on("/upload_image", HTTP_POST, [](){ server.send(200, "text/plain", "OK"); }, [](){ handleUpload("/image.bin"); });
  server.begin();

  currentSource = EEPROM.read(EEPROM_SOURCE_ADDR);
  if (currentSource != 1 && currentSource != 2) currentSource = 1;

  loadPlaylist(currentSource);
  
  int savedTrack = EEPROM.read(EEPROM_TRACK_ADDR);
  if (savedTrack >= 1 && savedTrack <= trackCount) {
    currentTrack = savedTrack;
  } else {
    currentTrack = 1;
  }

  myDFPlayer.EQ(currentEQ);
  startSoftStart();
  playTrack(currentTrack);
}

// ===== LOOP =====
void loop() {
  server.handleClient();
  updateSoftStart();

  int raw = analogRead(POT_PIN);
  int newVol = (raw * 31) / 1024;
  if (newVol > MAX_VOL) newVol = MAX_VOL;
  if (newVol != volume && !softStartActive) {
    volume = newVol;
    myDFPlayer.volume(volume);
    showVolume = true;
    volumeShowTime = millis();
    updateDisplay();
  }

  if (!busyLocked && trackPlaying && digitalRead(BUSY_PIN) == HIGH) {
    delay(50);
    if (digitalRead(BUSY_PIN) == HIGH) {
      busyLocked = true;
      playTrack(currentTrack + 1);
    }
  }

  if (busyLocked && millis() - trackStartTime > BUSY_TIMEOUT) {
    busyLocked = false;
  }

  if (trackPlaying && millis() - trackStartTime > WATCHDOG_TIMEOUT) {
    Serial.println("⚠️ Трек завис — перезагрузка");
    ESP.reset();
  }

  checkCombos();

  if (digitalRead(BTN_EQ) == LOW) {
    delay(100);
    if (digitalRead(BTN_EQ) == LOW) {
      nextEQ();
    }
    while (digitalRead(BTN_EQ) == LOW) delay(10);
  }

  if (digitalRead(BTN_NEXT) == LOW) {
    delay(100);
    if (digitalRead(BTN_NEXT) == LOW) { 
      playTrack(currentTrack + 1);
    }
    while (digitalRead(BTN_NEXT) == LOW) delay(10);
  }

  if (digitalRead(BTN_PREV) == LOW) {
    delay(100);
    if (digitalRead(BTN_PREV) == LOW) { 
      playTrack(currentTrack - 1);
    }
    while (digitalRead(BTN_PREV) == LOW) delay(10);
  }

  if (digitalRead(BTN_SLEEP) == LOW) {
    delay(100);
    if (digitalRead(BTN_SLEEP) == LOW) {
      toggleSource();
    }
    while (digitalRead(BTN_SLEEP) == LOW) delay(10);
  }

  updateDisplay();
  delay(50);
}
