#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include <U8g2_for_TFT_eSPI.h>
#include <ArduinoJson.h>
#include <time.h>
#include <esp_sleep.h>
#include "wifi_config.h"

// TFT дисплей
TFT_eSPI tft = TFT_eSPI(); // Дисплей ST7789
U8g2_for_TFT_eSPI u8f;      // U8g2 шрифти з підтримкою кирилиці

// WebServer
WebServer server(80);
bool serverStarted = false;

// Стан WiFi з'єднання
enum WiFiState {
    WIFI_ST_DISCONNECTED,
    WIFI_ST_SCANNING,
    WIFI_ST_CONNECTING,
    WIFI_ST_CONNECTED
};

WiFiState wifiState = WIFI_ST_DISCONNECTED;
unsigned long lastWifiCheck = 0;
String connectedSSID = "";

// Режим роботи пристрою
enum DeviceMode {
    MODE_ACTIVE,
    MODE_SLEEPING
};

DeviceMode deviceMode = MODE_ACTIVE;
unsigned long lastActivityTime = 0;

// NTP - часовий пояс Київ (EET-2 / EEST-3)
const char* NTP_SERVER  = "pool.ntp.org";
const char* TZ_INFO     = "EET-2EEST,M3.5.0/3,M10.5.0/4";
bool ntpSynced = false;

const char* DAYS_UA[] = {
    "Неділя", "Понеділок", "Вівторок", "Середа",
    "Четвер", "П'ятниця", "Субота"
};

// Значки стану WiFi
const char* ICON_NO_WIFI   = "[X]";
const char* ICON_SEARCHING = "[~]";
const char* ICON_CONNECTED = "[#]";

// Кнопка - антидребезг
unsigned long lastButtonPress = 0;
const unsigned long BUTTON_DEBOUNCE_MS = 300;

// Друк тексту U8g2 з автоматичним перенесенням рядків
void u8fPrintWrapped(const String &text, int x, int y, int lineH) {
    int maxX = tft.width() - 5;
    u8f.setCursor(x, y);
    const char* p = text.c_str();
    while (*p) {
        if (*p == '\n') {
            y += lineH;
            u8f.setCursor(x, y);
            p++;
            continue;
        }
        // Перенесення перед початком нового символу (не continuation byte)
        if ((*p & 0xC0) != 0x80) {
            if (u8f.getCursorX() > maxX - 12) {
                y += lineH;
                u8f.setCursor(x, y);
            }
        }
        u8f.write((uint8_t)*p);
        p++;
    }
}

// Малювання рядка статусу WiFi у верхньому правому куті
void drawWifiIcon(const char* icon, uint16_t color) {
    int iconWidth = 3 * 6 * 2;
    tft.setTextColor(color, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(tft.width() - iconWidth - 5, 5);
    tft.print(icon);
}

// Відображення тексту на дисплеї (з іконкою стану)
void displayText(const String &text, bool showWifiIcon = true) {
    tft.fillScreen(TFT_BLACK);

    u8f.setFont(u8g2_font_10x20_t_cyrillic);
    u8f.setFontMode(0);
    u8f.setForegroundColor(TFT_WHITE);
    u8f.setBackgroundColor(TFT_BLACK);
    u8fPrintWrapped(text, 5, 20, 22);

    if (showWifiIcon) {
        if (wifiState == WIFI_ST_CONNECTED) {
            drawWifiIcon(ICON_CONNECTED, TFT_GREEN);
        } else {
            drawWifiIcon(ICON_NO_WIFI, TFT_RED);
        }
    }
}

// Інформаційне повідомлення на дисплеї
void displayInfo(const String &line1, const String &line2 = "", uint16_t color = TFT_CYAN) {
    tft.fillScreen(TFT_BLACK);

    u8f.setFont(u8g2_font_10x20_t_cyrillic);
    u8f.setFontMode(0);
    u8f.setForegroundColor(color);
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setCursor(5, 26);
    u8f.print(line1);
    if (line2.length() > 0) {
        u8f.setCursor(5, 50);
        u8f.print(line2);
    }
}

// Вібромотор - імпульс заданої тривалості
void vibrateMotor() {
    Serial.println("[Vibro] Pulse");
    digitalWrite(VIBRO_PIN, HIGH);
    delay(VIBRO_DURATION_MS);
    digitalWrite(VIBRO_PIN, LOW);
}

// Відображення годинника на дисплеї
void displayClock() {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        displayInfo("Clock error", "NTP not synced", TFT_RED);
        return;
    }

    tft.fillScreen(TFT_BLACK);

    // Час ЧЧ:ММ:СС - textSize=4 (кожен символ 6*4=24px шириною)
    char timeBuf[9];
    strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", &timeinfo);

    tft.setTextSize(4);
    int timeWidth = 8 * 6 * 4; // 8 символів * 6px * size4
    int timeX = (tft.width() - timeWidth) / 2;
    int timeY = (tft.height() / 2) - 24;
    tft.setTextColor(TFT_BLUE, TFT_BLACK);
    tft.setCursor(timeX, timeY);
    tft.print(timeBuf);

    // День тижня — U8g2 кириличний шрифт, по центру
    const char* dayName = DAYS_UA[timeinfo.tm_wday];
    u8f.setFont(u8g2_font_10x20_t_cyrillic);
    u8f.setFontMode(0);
    u8f.setForegroundColor(TFT_YELLOW);
    u8f.setBackgroundColor(TFT_BLACK);
    // Підрахунок UTF-8 символів для центрування
    int dayChars = 0;
    const char* dp = dayName;
    while (*dp) { if ((*dp & 0xC0) != 0x80) dayChars++; dp++; }
    int dayWidth = dayChars * 10; // 10px на символ у шрифті 10x20
    int dayX = (tft.width() - dayWidth) / 2;
    int dayY = timeY + 55; // baseline нижче годинника
    u8f.setCursor(dayX, dayY);
    u8f.print(dayName);

    // Дата
    char dateBuf[20];
    strftime(dateBuf, sizeof(dateBuf), "%d.%m.%Y", &timeinfo);

    int dateLen = strlen(dateBuf);
    int dateWidth = dateLen * 10;

    int dateX = (tft.width() - dateWidth) / 2;
    int dateY = dayY + 28;

    u8f.setForegroundColor(TFT_YELLOW);
    u8f.setCursor(dateX, dateY);
    u8f.print(dateBuf);

    // WiFi іконка
    if (wifiState == WIFI_ST_CONNECTED) {
        drawWifiIcon(ICON_CONNECTED, TFT_GREEN);
    } else {
        drawWifiIcon(ICON_NO_WIFI, TFT_RED);
    }
}

// NTP синхронізація
void syncNTP() {
    Serial.println("[NTP] Syncing time...");
    configTzTime(TZ_INFO, NTP_SERVER);

    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 5000)) {
        ntpSynced = true;
        Serial.printf("[NTP] Time: %02d:%02d:%02d\n",
                      timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    } else {
        Serial.println("[NTP] Failed to sync");
    }
}

// Обробка POST /display
void handleDisplay() {
    if (server.hasArg("plain")) {
        String text = server.arg("plain");
        displayText(text, false);
        server.send(200, "text/plain", "OK");
        Serial.println("Received: " + text);

        // Скидаємо таймер бездіяльності
        lastActivityTime = millis();

        // Вібрація
        vibrateMotor();
    } else {
        server.send(400, "text/plain", "No data received");
    }
}

// Спроба підключення до конкретної мережі
bool tryConnect(const char* ssid, const char* password) {
    Serial.printf("[WiFi] Connecting to: %s\n", ssid);

    wifiState = WIFI_ST_CONNECTING;
    displayInfo(ICON_SEARCHING + String(" Connecting..."), String(ssid), TFT_YELLOW);
    drawWifiIcon(ICON_SEARCHING, TFT_YELLOW);

    if (password != nullptr && strlen(password) > 0) {
        WiFi.begin(ssid, password);
    } else {
        WiFi.begin(ssid);
    }

    unsigned long startAttempt = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startAttempt) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(300);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        connectedSSID = String(ssid);
        wifiState = WIFI_ST_CONNECTED;
        Serial.printf("[WiFi] Connected! IP: %s  SSID: %s\n",
                      WiFi.localIP().toString().c_str(), ssid);

        displayInfo(ICON_CONNECTED + String(" Connected!"),
                    "IP: " + WiFi.localIP().toString(), TFT_GREEN);
        drawWifiIcon(ICON_CONNECTED, TFT_GREEN);
        return true;
    }

    Serial.printf("[WiFi] Failed to connect to %s\n", ssid);
    WiFi.disconnect(true);
    delay(200);
    return false;
}

// Пошук і підключення до WiFi мережі
// totalTimeoutMs = 0 - без обмеження (нескінченні спроби)
// totalTimeoutMs > 0 - обмежений час (для фонового пробудження)
bool scanAndConnect(unsigned long totalTimeoutMs = 0) {
    unsigned long scanStart = millis();

    wifiState = WIFI_ST_SCANNING;
    displayInfo(ICON_SEARCHING + String(" Scanning..."), "WiFi networks", TFT_YELLOW);
    drawWifiIcon(ICON_SEARCHING, TFT_YELLOW);
    Serial.println("[WiFi] Scanning for networks...");

    int n = WiFi.scanNetworks();
    Serial.printf("[WiFi] Found %d networks\n", n);

    if (n <= 0) {
        Serial.println("[WiFi] No networks found");
        displayInfo(ICON_NO_WIFI + String(" No networks"), "Retrying...", TFT_RED);
        drawWifiIcon(ICON_NO_WIFI, TFT_RED);
        return false;
    }

    // Перевірка таймауту
    if (totalTimeoutMs > 0 && (millis() - scanStart) > totalTimeoutMs) {
        Serial.println("[WiFi] Timeout exceeded during scan");
        WiFi.scanDelete();
        return false;
    }

    for (int i = 0; i < n; i++) {
        Serial.printf("  %2d: %-32s  RSSI: %d  %s\n",
                      i + 1, WiFi.SSID(i).c_str(), WiFi.RSSI(i),
                      (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "[open]" : "");
    }

    // Шукаємо відомі мережі
    int bestKnownIdx = -1;
    int bestKnownRSSI = -9999;
    int bestKnownCfg = -1;

    for (int i = 0; i < n; i++) {
        for (int k = 0; k < knownNetworksCount; k++) {
            if (WiFi.SSID(i) == String(knownNetworks[k].ssid)) {
                Serial.printf("[WiFi] Known network found: %s (RSSI: %d)\n",
                              knownNetworks[k].ssid, WiFi.RSSI(i));
                if (WiFi.RSSI(i) > bestKnownRSSI) {
                    bestKnownIdx = i;
                    bestKnownRSSI = WiFi.RSSI(i);
                    bestKnownCfg = k;
                }
            }
        }
    }

    if (bestKnownIdx >= 0) {
        Serial.printf("[WiFi] Best known: %s (RSSI: %d)\n",
                      knownNetworks[bestKnownCfg].ssid, bestKnownRSSI);
        if (tryConnect(knownNetworks[bestKnownCfg].ssid,
                       knownNetworks[bestKnownCfg].password)) {
            WiFi.scanDelete();
            return true;
        }
    }

    // Перевірка таймауту після спроби відомої мережі
    if (totalTimeoutMs > 0 && (millis() - scanStart) > totalTimeoutMs) {
        Serial.println("[WiFi] Timeout exceeded");
        WiFi.scanDelete();
        return false;
    }

    // Шукаємо відкриті мережі
    int bestOpenIdx = -1;
    int bestOpenRSSI = -9999;

    for (int i = 0; i < n; i++) {
        if (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) {
            if (WiFi.RSSI(i) > bestOpenRSSI) {
                bestOpenIdx = i;
                bestOpenRSSI = WiFi.RSSI(i);
            }
        }
    }

    if (bestOpenIdx >= 0) {
        String openSSID = WiFi.SSID(bestOpenIdx);
        Serial.printf("[WiFi] Best open network: %s (RSSI: %d)\n",
                      openSSID.c_str(), bestOpenRSSI);
        if (tryConnect(openSSID.c_str(), nullptr)) {
            WiFi.scanDelete();
            return true;
        }
    }

    Serial.println("[WiFi] No suitable network found");
    displayInfo(ICON_NO_WIFI + String(" No WiFi"), "Will retry...", TFT_RED);
    drawWifiIcon(ICON_NO_WIFI, TFT_RED);
    wifiState = WIFI_ST_DISCONNECTED;

    WiFi.scanDelete();
    return false;
}

// Пошук WiFi з повторними спробами (з обмеженням загального часу)
// Повертає true якщо підключення вдалося
bool scanAndConnectWithRetries(unsigned long totalTimeoutMs = 0) {
    unsigned long startTime = millis();

    while (true) {
        // Перевірка загального таймауту
        if (totalTimeoutMs > 0 && (millis() - startTime) > totalTimeoutMs) {
            Serial.println("[WiFi] Total timeout reached, giving up");
            return false;
        }

        unsigned long remaining = 0;
        if (totalTimeoutMs > 0) {
            unsigned long elapsed = millis() - startTime;
            remaining = (elapsed < totalTimeoutMs) ? (totalTimeoutMs - elapsed) : 0;
        }

        if (scanAndConnect(remaining)) {
            return true;
        }

        // Перевірка таймауту перед паузою
        if (totalTimeoutMs > 0 && (millis() - startTime + WIFI_SCAN_PAUSE_MS) > totalTimeoutMs) {
            Serial.println("[WiFi] Total timeout reached, giving up");
            return false;
        }

        delay(WIFI_SCAN_PAUSE_MS);
    }
}

// Опитування бота - GET-запит для отримання нових повідомлень
String pollPendingMessages() {

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[Poll] WiFi not connected");
        return "";
    }

    String url = String(BOT_SERVER_URL) + "/pending?id=" + String(DEVICE_ID);

    Serial.println("[Poll] Request:");
    Serial.println(url);

    HTTPClient http;
    http.begin(url);
    http.setTimeout(10000);

    int httpCode = http.GET();

    Serial.print("[Poll] HTTP code: ");
    Serial.println(httpCode);

    if (httpCode != 200) {
        http.end();
        return "";
    }

    String payload = http.getString();

    Serial.println("========== RESPONSE ==========");
    Serial.println(payload);
    Serial.println("==============================");

    http.end();

    DynamicJsonDocument doc(2048);

    DeserializationError err = deserializeJson(doc, payload);

    if (err) {
        Serial.print("[JSON] Error: ");
        Serial.println(err.c_str());
        return "";
    }

    // Якщо є поле message
    if (doc["message"].is<String>()) {

        String msg = doc["message"].as<String>();

        Serial.print("[Poll] Message found: ");
        Serial.println(msg);

        return msg;
    }

    Serial.println("[Poll] No message field");

    return "";
}

// Запуск/перезапуск веб-сервера
void ensureServerRunning() {
    if (!serverStarted) {
        server.on("/display", HTTP_POST, handleDisplay);
        server.begin();
        serverStarted = true;
        Serial.println("[Server] Started on port 80");
    }
}

// Зупинка веб-сервера
void stopServer() {
    if (serverStarted) {
        server.close();
        serverStarted = false;
        Serial.println("[Server] Stopped");
    }
}

// Увімкнення підсвітки дисплея
void backlightOn() {
    digitalWrite(BACKLIGHT_PIN, HIGH);
}

// Вимкнення підсвітки дисплея
void backlightOff() {
    digitalWrite(BACKLIGHT_PIN, LOW);
}

// Перехід до активного режиму
void enterActiveMode() {
    deviceMode = MODE_ACTIVE;
    lastActivityTime = millis();
    backlightOn();

    // Підключення до WiFi (без таймауту - чекаємо)
    if (WiFi.status() != WL_CONNECTED) {
        WiFi.mode(WIFI_STA);
        scanAndConnectWithRetries(0);
    }

    // Синхронізація NTP
    if (WiFi.status() == WL_CONNECTED) {
        syncNTP();
    }

    // Показати годинник
    displayClock();

    // Запуск сервера
    ensureServerRunning();

    Serial.println("[Mode] ACTIVE");
}

// Фонова перевірка при пробудженні по таймеру
void backgroundCheck() {
    Serial.println("[Wake] Timer — background check");
    backlightOn();

    // Підключення до WiFi з таймаутом 120 секунд
    WiFi.mode(WIFI_STA);
    bool connected = scanAndConnectWithRetries(WIFI_WAKEUP_TIMEOUT_MS);

    if (!connected) {
        Serial.println("[Wake] WiFi failed within timeout, going back to sleep");
        backlightOff();
        return; // Повернення до enterSleep() - повторний сон
    }

    // Синхронізація NTP
    syncNTP();

    delay(2000);
    // Показати годинник на 3 секунди
    displayClock();
    delay(CLOCK_DISPLAY_BRIEF_MS);
    
    delay(500);

    // Опитати бота на нові повідомлення
    String msg = "";

for (int i = 0; i < 3; i++) {
    msg = pollPendingMessages();
    if (msg.length() > 0) break;
    delay(500);
}

    if (msg.length() > 0) {
        // Є нове повідомлення - показати і перейти в активний режим
        Serial.println("[Wake] New message received!");
        displayText(msg);
        vibrateMotor();

        // Перейти в активний режим
        deviceMode = MODE_ACTIVE;
        lastActivityTime = millis();
        ensureServerRunning();
        Serial.println("[Mode] ACTIVE (new message)");
        return;
    }

    // Немає повідомлень - відключити WiFi і заснути
    Serial.println("[Wake] No messages, going back to sleep");
    stopServer();
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    wifiState = WIFI_ST_DISCONNECTED;
    backlightOff();
    // Повернення до enterSleep() - повторний сон
}

// Вхід у режим light sleep
// Блокує виконання до пробудження, потім обробляє причину
void enterSleep() {
    deviceMode = MODE_SLEEPING;
    Serial.println("[Sleep] Preparing for light sleep...");

    // Зупинити сервер
    stopServer();

    // Відключити WiFi
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    wifiState = WIFI_ST_DISCONNECTED;

    // Вимкнути підсвітку
    backlightOff();

    // Вимкнути вібро (на всяк випадок)
    digitalWrite(VIBRO_PIN, LOW);

    Serial.println("[Sleep] Entering light sleep...");
    Serial.flush();

    while (deviceMode == MODE_SLEEPING) {
        // Налаштувати джерела пробудження
        esp_sleep_enable_timer_wakeup(WAKE_INTERVAL_US);
        esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0); // LOW = кнопка натиснута

        // Заснути
        esp_light_sleep_start();

        // Прокинулися!
        esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();

        if (cause == ESP_SLEEP_WAKEUP_EXT0) {
            // Кнопка натиснута - перехід в активний режим
            Serial.println("[Wake] Button pressed!");
            enterActiveMode();
            return;
        } else if (cause == ESP_SLEEP_WAKEUP_TIMER) {
            // Таймер 5 хв - фонова перевірка
            backgroundCheck();

            // Якщо backgroundCheck() перевів в ACTIVE - виходимо
            if (deviceMode == MODE_ACTIVE) {
                return;
            }
            // Інакше - залишаємося в циклі, заснемо знову
            Serial.println("[Sleep] Going back to sleep...");
            Serial.flush();
        } else {
            // Інша причина - заснути знову
            Serial.printf("[Wake] Unknown cause: %d, sleeping again\n", cause);
            Serial.flush();
        }
    }
}

// Setup
void setup() {
    Serial.begin(115200);

    // Ініціалізація дисплея
    tft.init();
    tft.setRotation(1);
    u8f.begin(tft);
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_GREEN);
    tft.setCursor(5, 10);
    tft.println("Initializing...");

    // Підсвітка
    pinMode(BACKLIGHT_PIN, OUTPUT);
    backlightOn();

    // Кнопка
    pinMode(BUTTON_PIN, INPUT_PULLUP);

    // Вібромотор
    pinMode(VIBRO_PIN, OUTPUT);
    digitalWrite(VIBRO_PIN, LOW);

    // Режим станції
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true);
    delay(200);

    // Перша спроба підключення (без таймауту - чекаємо скільки потрібно)
    displayInfo(ICON_NO_WIFI + String(" WiFi"), "Searching...", TFT_YELLOW);
    scanAndConnectWithRetries(0);

    // Синхронізація NTP
    if (WiFi.status() == WL_CONNECTED) {
        syncNTP();
    }

    // Запуск сервера після підключення
    ensureServerRunning();

    // Показати годинник
    displayClock();

    // Ініціалізувати таймер бездіяльності
    lastActivityTime = millis();
    deviceMode = MODE_ACTIVE;

    Serial.println("[Setup] Complete. Mode: ACTIVE");
}

// Loop
void loop() {
    // Активний режим
    if (deviceMode == MODE_ACTIVE) {

        // Перевірка з'єднання WiFi
        if (millis() - lastWifiCheck > WIFI_CHECK_INTERVAL_MS) {
            lastWifiCheck = millis();

            if (WiFi.status() != WL_CONNECTED) {
                Serial.println("[WiFi] Connection lost!");
                wifiState = WIFI_ST_DISCONNECTED;
                serverStarted = false;

                displayInfo(ICON_NO_WIFI + String(" WiFi lost"), "Reconnecting...", TFT_RED);
                drawWifiIcon(ICON_NO_WIFI, TFT_RED);

                scanAndConnectWithRetries(0);
                ensureServerRunning();

                displayInfo(ICON_CONNECTED + String(" Reconnected!"),
                            "IP: " + WiFi.localIP().toString(), TFT_GREEN);
                drawWifiIcon(ICON_CONNECTED, TFT_GREEN);

                lastActivityTime = millis();
            }
        }

        // Обробка клієнтів веб-сервера
        if (serverStarted) {
            server.handleClient();
        }

        // Перевірка кнопки в активному режимі - показати годинник
        if (digitalRead(BUTTON_PIN) == LOW) {
            if (millis() - lastButtonPress > BUTTON_DEBOUNCE_MS) {
                lastButtonPress = millis();
                lastActivityTime = millis();
                displayClock();
                Serial.println("[Button] Clock displayed");
            }
        }

        // Перевірка таймера бездіяльності - перехід у сон
        if (millis() - lastActivityTime > SLEEP_INACTIVITY_MS) {
            Serial.println("[Sleep] Inactivity timeout, entering sleep");
            enterSleep();
            // Після повернення з enterSleep() - ми знову в ACTIVE
        }
    }
}
