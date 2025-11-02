#include <ArduinoJson.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <NTPClient.h>
#include <SPI.h>
#include <TFT_eSPI.h>  // 屏幕驱动库
#include <WiFiUdp.h>

// 中文字符库，需要使用汉字取模软件PCtoLCD2002.exe
#include "font.h"

// 天气图标库，需要使用图片取模软件ImageConverter565.exe
#include "pic.h"

// 项目配置文件
#include "config.h"

// OTA相关配置（用于cxgf.ino）
#define app_code "weather_clock"     // OTA项目代码
#define app_version 3                // 当前固件版本号

// ===========================================================
// 全局对象实例化
// ===========================================================

// NTP时间客户端
unsigned long epochTime;
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, NTP_SERVER);

// Web服务器
ESP8266WebServer webServer(WEB_SERVER_PORT);

// TFT屏幕驱动
TFT_eSPI tft = TFT_eSPI();

// ===========================================================
// WiFi 相关变量
// ===========================================================
int wifiMode = 0;                         // WiFi模式：0=STA模式, 1=AP模式

// ===========================================================
// 天气相关变量
// ===========================================================
const char* host = WEATHER_API_HOST;      // 天气API服务器地址
const int httpPort = WEATHER_API_PORT;    // 天气API服务器端口
String reqUserKey = WEATHER_API_KEY;      // 天气API密钥
String reqLocation = WEATHER_LOCATION;    // 查询城市
String reqUnit = WEATHER_UNIT;            // 温度单位

// 当前天气信息
String now_address = "";                  // 当前城市
String now_temperature = "";              // 当前温度（字符串）
String now_weather = "";                  // 当前天气描述
String now_weather_code = "";             // 当前天气代码（字符串）
int now_weather_code_temp;                // 当前天气代码（整数）
int now_temperature_temp;                 // 当前温度（整数）
int next_weather_code_temp;               // 明天天气代码

// ===========================================================
// 闹钟相关变量
// ===========================================================
int alarm_hour = -1;                      // 闹钟小时（-1表示未设置）
int alarm_minute = -1;                    // 闹钟分钟（-1表示未设置）
bool alarm_enabled = false;               // 闹钟是否启用
bool alarm_triggered = false;             // 闹钟是否已触发
unsigned long alarm_start_time = 0;       // 闹钟触发时间
bool icon_flash_state = false;            // 图标闪烁状态

// ===========================================================
// 时间管理变量
// ===========================================================
unsigned long lastWeatherUpdate = 0;      // 上次天气更新时间（毫秒）
unsigned long lastTimeUpdate = 0;         // 上次时间更新时间（毫秒）

// ===========================================================
// 辅助函数
// ===========================================================

/**
 * 设置文本显示样式（辅助函数）
 * @param x X坐标
 * @param y Y坐标
 * @param color 文字颜色
 * @param size 文字大小
 */
void setTextStyle(int32_t x, int32_t y, uint32_t color, uint8_t size) {
    tft.setCursor(x, y, 1);
    tft.setTextColor(color);
    tft.setTextSize(size);
}

/**
 * 显示带前导零的数字
 * @param value 要显示的数值
 * @param x X坐标
 * @param y Y坐标
 * @param color 颜色
 * @param size 大小
 */
void printWithLeadingZero(int value, int32_t x, int32_t y, uint32_t color, uint8_t size) {
    setTextStyle(x, y, color, size);
    if (value < 10) {
        tft.print("0");
    }
    tft.print(value);
}

// ===========================================================
// 字体显示函数
// ===========================================================

/**
 * 显示单个汉字
 * @param x 显示位置X坐标
 * @param y 显示位置Y坐标
 * @param c 汉字字符数组（UTF-8编码，3字节）
 * @param color 显示颜色
 */
void showMyFont(int32_t x, int32_t y, char c[3], uint32_t color) {
    // 自动获取字库数组的长度
    const int chineseCount = sizeof(CHINESE) / sizeof(CHINESE[0]);
    
    // 在字库中查找对应的汉字并显示
    for (int k = 0; k < chineseCount; k++) {
        if (CHINESE[k].Index[0] == c[0] && CHINESE[k].Index[1] == c[1] &&
            CHINESE[k].Index[2] == c[2]) {
            tft.drawBitmap(x, y, CHINESE[k].CN_Id, CHINESE[k].CN_width, 16, color);
            break;
        }
    }
}

/**
 * 显示多个汉字
 * @param x 起始位置X坐标
 * @param y 起始位置Y坐标
 * @param str 汉字字符串
 * @param color 显示颜色
 */
void showMyFonts(int32_t x, int32_t y, char str[], uint32_t color) {
    int x0 = x;
    // UTF-8编码中，每个汉字占3个字节
    for (int i = 0; i < strlen(str); i += 3) {
        showMyFont(x0, y, str + i, color);
        x0 += 17;  // 每个汉字宽度为16像素，间隔1像素
    }
}

// ===========================================================
// 系统初始化和主循环
// ===========================================================

/**
 * 系统初始化函数
 * 在设备启动或复位后执行一次
 */
void setup() {
    // ===== 第一步：cxgf初始化（WiFi连接和OTA） =====
    // 注意：cxgf_setup()内部会调用Serial.begin(9600)
    cxgf_setup();
    
    // ===== 第二步：初始化其他外设 =====
    
    // 配置按钮引脚（用于停止闹钟）
    pinMode(BUTTON_PIN, INPUT_PULLUP);  // 使用内部上拉电阻

    // 初始化TFT屏幕
    tft.init();
    tft.setRotation(SCREEN_ROTATION);  // 设置屏幕旋转方向

    // ===== 第三步：检查WiFi连接状态 =====
    if (WiFi.status() == WL_CONNECTED) {
        // cxgf已成功连接WiFi
        wifiMode = 0;  // 设置为STA模式
        Serial.println("WiFi already connected by cxgf");
        Serial.print("IP: ");
        Serial.println(WiFi.localIP());
        
        // 初始化时间客户端
        timeClient.begin();
        timeClient.setTimeOffset(TIMEZONE_OFFSET);
        
        // 初始化屏幕显示
        initDisplay();
        
        // 立即加载天气和时间数据
        Serial.println("Loading weather data...");
        Display_Weather();
        Display_Time();
        Serial.println("Initialization complete!");
        
        // 设置更新时间戳
        lastWeatherUpdate = millis();
        lastTimeUpdate = millis();
    } else {
        // cxgf未连接（可能在AP模式），显示提示信息
        wifiMode = 1;  // AP模式
        showAPModeInfo();
    }

    // ===== 第四步：启动Web服务器（功能扩展） =====
    // 注意：cxgf的server已经在80端口运行（AP模式时）
    // 只在STA模式时启动我们的webServer
    if (wifiMode == 0) {
        webServer.begin();
        webServer.on(WEB_PATH_ALARM, handleAlarm);        // 闹钟设置页面
        webServer.on(WEB_PATH_SET_ALARM, setAlarm);       // 闹钟配置处理
        Serial.println("Web server started on port 80");
    }
}

/**
 * 主循环函数
 * 持续执行，处理时间显示、天气更新和闹钟检查
 */
void loop() {
    // 处理cxgf的逻辑（AP模式的Web配置）
    cxgf_loop();
    
    // 检查WiFi状态变化（从AP模式切换到STA模式）
    static bool wasConnected = false;
    bool isConnected = (WiFi.status() == WL_CONNECTED);
    
    if (!wasConnected && isConnected) {
        // 刚刚连接成功，初始化显示和服务
        Serial.println("WiFi connected! Initializing...");
        wifiMode = 0;
        timeClient.begin();
        timeClient.setTimeOffset(TIMEZONE_OFFSET);
        initDisplay();
        
        // 启动Web服务器
        webServer.begin();
        webServer.on(WEB_PATH_ALARM, handleAlarm);
        webServer.on(WEB_PATH_SET_ALARM, setAlarm);
        
        // 立即更新天气和时间（第一次）
        Serial.println("Loading weather data...");
        Display_Weather();
        Display_Time();
        Serial.println("Initialization complete!");
        
        // 设置更新时间戳
        lastWeatherUpdate = millis();
        lastTimeUpdate = millis();
    }
    wasConnected = isConnected;
    
    // 仅在STA模式下处理功能逻辑
    if (wifiMode == 0) {
        // 处理Web服务器客户端请求
        webServer.handleClient();
    
    unsigned long currentMillis = millis();

        // 检查按钮状态（按下时为LOW，因为使用了INPUT_PULLUP）
        if (digitalRead(BUTTON_PIN) == LOW) {
            // 按钮被按下，停止闹钟闪烁
            if (alarm_triggered) {
                alarm_triggered = false;
                // 重新显示天气图标（停止闪烁）
                tft.fillRect(68, 68, 60, 60, TFT_BLACK);
                Display_Weather_Icon(now_weather_code_temp);
                delay(200);  // 防抖动延迟
            }
        }

        // 定期刷新天气信息
        if (currentMillis - lastWeatherUpdate >= WEATHER_REFRESH_INTERVAL) {
            Display_Weather();
            lastWeatherUpdate = currentMillis;
        }
        
        // 定期刷新时间显示
        if (currentMillis - lastTimeUpdate >= TIME_REFRESH_INTERVAL) {
            Display_Time();
            checkAlarm();  // 检查闹钟
            lastTimeUpdate = currentMillis;
        }
        
        // 闹钟触发后显示闪烁动画
        if (alarm_triggered) {
            handleAlarmFlash();
        }
    }
    
    delay(10);  // 短暂延迟，避免CPU占用过高
}

// ===========================================================
// 屏幕显示辅助函数
// ===========================================================

/**
 * 初始化屏幕显示（WiFi连接成功后）
 */
void initDisplay() {
    tft.fillScreen(TFT_BLACK);
    
    // 绘制屏幕分隔线
    tft.drawLine(0, 23, 128, 23, TFT_WHITE);
    tft.drawLine(0, 60, 128, 60, TFT_WHITE);
    
    // 显示IP地址
    Display_IP_Address();
}

/**
 * 显示AP模式配置引导信息（英文）
 * 引导用户通过手机连接WiFi热点并配置
 */
void showAPModeInfo() {
    tft.fillScreen(TFT_BLACK);
    
    // 标题
    tft.setCursor(15, 5);
    tft.setTextColor(TFT_CYAN);
    tft.setTextSize(2);
    tft.println("WiFi Setup");
    
    // 分隔线
    tft.drawLine(0, 25, 128, 25, TFT_WHITE);
    
    // 步骤1
    tft.setCursor(3, 30);
    tft.setTextColor(TFT_YELLOW);
    tft.setTextSize(1);
    tft.println("1.Use phone/PC");
    tft.setCursor(3, 40);
    tft.println("  to connect:");
    
    tft.setCursor(3, 55);
    tft.setTextColor(TFT_GREEN);
    tft.setTextSize(1);
    tft.print("  WiFi: ");
    tft.println(AP_SSID);
    
    tft.setCursor(3, 67);
    tft.print("  Pass: ");
    tft.println(AP_PASSWORD);
    
    // 步骤2
    tft.setCursor(3, 85);
    tft.setTextColor(TFT_YELLOW);
    tft.println("2.Open browser");
    tft.setCursor(3, 95);
    tft.println("  and visit:");
    
    tft.setCursor(3, 110);
    tft.setTextColor(TFT_MAGENTA);
    tft.setTextSize(1);
    tft.print("  ");
    // 获取AP的IP地址，如果没有则显示默认
    IPAddress apIP = WiFi.softAPIP();
    if (apIP[0] == 0) {
        tft.println("192.168.4.1");
    } else {
        tft.println(apIP.toString());
    }
    
    // 步骤3
    tft.setCursor(3, 125);
    tft.setTextColor(TFT_YELLOW);
    tft.println("3.Config your");
    tft.setCursor(3, 135);
    tft.println("  WiFi and save");
    
    // 底部提示
    tft.drawLine(0, 150, 128, 150, TFT_WHITE);
    tft.setCursor(10, 153);
    tft.setTextColor(TFT_CYAN);
    tft.setTextSize(1);
    tft.println("Waiting...");
}

// ===========================================================
// WiFi 连接管理
// ===========================================================
// 注意：WiFi连接已由cxgf.ino模块接管
// - WiFi配置存储在EEPROM中（由cxgf管理）
// - AP模式自动启动（连接失败时）
// - 配置页面：http://192.168.4.1/（AP模式下）
// ===========================================================

// ===========================================================
// 时间显示功能
// ===========================================================

/**
 * 显示时间信息
 * 包括时、分、秒、星期、年、月、日
 * 采用局部刷新策略以减少屏幕闪烁
 */
void Display_Time() {
    // 从NTP服务器更新时间
    timeClient.update();
    epochTime = timeClient.getEpochTime();

    // 打印时间
    int currentSec = timeClient.getSeconds();
    int currentMinute = timeClient.getMinutes();
    int currentHour = timeClient.getHours();
    int weekDay = timeClient.getDay();

    // 将epochTime换算成年月日
    struct tm* ptm = gmtime((time_t*)&epochTime);
    int monthDay = ptm->tm_mday;
    int currentMonth = ptm->tm_mon + 1;
    int currentYear = ptm->tm_year + 1900;

    // 显示秒（红色，2倍大小）
    tft.fillRect(102, 42, 22, 14, TFT_BLACK);
    printWithLeadingZero(currentSec, 102, 42, TFT_RED, 2);

    // 显示分钟（青色，4倍大小，每分钟刷新一次）
    if (currentSec == 0) {
        tft.fillRect(55, 28, 44, 28, TFT_BLACK);
    }
    printWithLeadingZero(currentMinute, 55, 28, TFT_CYAN, 4);

    // 显示小时（青色，4倍大小，每小时刷新一次）
    if (currentMinute == 0 && currentSec == 0) {
        tft.fillRect(1, 28, 44, 28, TFT_BLACK);
    }
    int hourX = (currentHour < 10) ? 25 : 1;  // 个位数右对齐
    setTextStyle(hourX, 28, TFT_CYAN, 4);
    tft.print(currentHour);

    // 时分分隔符
    setTextStyle(40, 28, TFT_CYAN, 4);
    tft.print(":");

    // 月日分隔符
    setTextStyle(89, 5, TFT_CYAN, 2);
    tft.print("/");

    // 每天0点刷新日期和星期
    if (currentHour == 0 && currentMinute == 0 && currentSec == 0) {
        tft.fillRect(102, 5, 22, 14, TFT_BLACK);
        tft.fillRect(5, 5, 24, 14, TFT_BLACK);
    }
    // 显示日期
    printWithLeadingZero(monthDay, 102, 5, TFT_YELLOW, 2);
    
    // 显示星期（使用数组简化）
    const char* weekDays[] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
    if (weekDay >= 0 && weekDay <= 6) {
        setweekday(5, 5, 2, (char*)weekDays[weekDay]);
    }

    // 每月1号刷新月份
    if (monthDay == 1 && currentHour == 0 && currentMinute == 0 && currentSec == 0) {
        tft.fillRect(65, 5, 22, 14, TFT_BLACK);
    }
    // 显示月份
    int monthX = (currentMonth < 10) ? 77 : 65;  // 个位数右对齐
    setTextStyle(monthX, 5, TFT_YELLOW, 2);
    tft.print(currentMonth);
}

/**
 * 显示星期信息
 * @param cursor_x X坐标
 * @param cursor_y Y坐标
 * @param textsize 文字大小
 * @param weekday 星期字符串
 */
void setweekday(int cursor_x, int cursor_y, int textsize, char weekday[]) {
    tft.setCursor(cursor_x, cursor_y, 1);
    tft.setTextColor(TFT_YELLOW);
    tft.setTextSize(textsize);
    showMyFonts(cursor_x, cursor_y, weekday, TFT_GOLD);
}

// ===========================================================
// 天气信息获取和显示
// ===========================================================

/**
 * 解析心知天气API返回的JSON数据
 * @param client WiFi客户端，包含API响应数据
 */
void parseInfo(WiFiClient client) {
    const size_t capacity = JSON_ARRAY_SIZE(2) + JSON_OBJECT_SIZE(2) +
                            2 * JSON_OBJECT_SIZE(3) + JSON_OBJECT_SIZE(6) + 1024;
    DynamicJsonDocument doc(capacity);

    deserializeJson(doc, client);

    // 解析JSON数据结构
    JsonObject results_0 = doc["results"][0];

    // 获取城市名称
    JsonObject results_0_location = results_0["location"];
    const char* results_0_location_name = results_0_location["name"];

    // 获取今日天气信息
    JsonObject results_0_now = results_0["daily"][0];
    const char* results_0_now_text = results_0_now["text_day"];          // 天气描述
    const char* results_0_now_code = results_0_now["code_day"];          // 天气代码
    const char* results_0_now_temperature = results_0_now["low"];        // 最低温度

    // 保存解析结果到全局变量
    now_address = results_0_location_name;
    now_weather = results_0_now_text;
    now_weather_code_temp = results_0_now["code_day"].as<int>();
    now_temperature_temp = results_0_now["low"].as<int>();

    // 获取明天的天气代码
    next_weather_code_temp = results_0["daily"][1]["code_day"].as<int>();
}

/**
 * 显示天气信息
 * 通过HTTP请求心知天气API获取数据并显示
 */
void Display_Weather() {
    // 创建TCP连接到天气API服务器
    WiFiClient client;
    if (!client.connect(host, httpPort)) {
        Serial.println("Weather API connection failed");
        return;
    }

    // 构建心知天气API请求URL
    String url = "/v3/weather/daily.json?key=" + reqUserKey +
                 "&location=" + reqLocation +
                 "&language=zh-Hans&unit=" + reqUnit + "&start=0&days=2";
    
    // 发送HTTP GET请求
    client.print(String("GET ") + url + " HTTP/1.1\r\n" + 
                 "Host: " + host + "\r\n" + 
                 "Connection: close\r\n\r\n");
    
    // 读取HTTP响应状态行
    String status_response = client.readStringUntil('\n');
    Serial.print("status_response: ");
    Serial.println(status_response);

    // 跳过HTTP响应头，定位到JSON数据
    if (client.find("\r\n\r\n")) {
        Serial.println("Found Header End. Start Parsing.");
    }

    // 解析JSON响应数据
    parseInfo(client);

    // 关闭连接
    client.stop();
    Serial.println("closing connection");

    // 显示城市名称
    tft.fillRect(5, 65, 32, 16, TFT_BLACK);
    Serial.println(now_address);
    if (now_address == WEATHER_CITY_DISPLAY) {
        showMyFonts(5, 65, WEATHER_CITY_DISPLAY, TFT_GOLD);
    }

    // 清除天气图标和温度显示区域
    tft.fillRect(5, 105, 64, 16, TFT_BLACK);
    tft.fillRect(68, 68, 60, 60, TFT_BLACK);
    
    // 显示天气图标
    Display_Weather_Icon(now_weather_code_temp);

    // 显示温度
    tft.fillRect(5, 84, 63, 16, TFT_BLACK);
    tft.setCursor(5, 84, 1);
    tft.setTextColor(TFT_SKYBLUE);
    tft.setTextSize(2);
    tft.println(now_temperature_temp);

    // 显示温度单位符号（根据温度值调整位置）
    if ((now_temperature_temp < 10) && (now_temperature_temp >= 0)) {
        showMyFonts(24, 84, "℃", TFT_SKYBLUE);
    } else {
        showMyFonts(40, 84, "℃", TFT_SKYBLUE);
    }
}

// ===========================================================
// Web服务器处理函数
// ===========================================================
// 注意：WiFi配置功能已由cxgf.ino接管
// 本项目的Web服务器仅提供闹钟设置功能
// ===========================================================

/**
 * 显示IP地址
 * 在屏幕底部显示设备的IP地址，方便用户访问Web配置页面
 */
void Display_IP_Address() {
    if (!SHOW_IP_ADDRESS) {
        return;
    }
    
    // 显示IP地址
    tft.setTextColor(TFT_WHITE);
    tft.setCursor(IP_TEXT_X, IP_TEXT_Y);
    tft.setTextSize(1);
    tft.print("IP:" + WiFi.localIP().toString());
}

// ===========================================================
// 闹钟功能
// ===========================================================

/**
 * 处理闹钟设置页面请求
 * 显示闹钟配置表单和当前闹钟状态，针对手机浏览器优化样式
 */
void handleAlarm() {
    String html = "<!DOCTYPE html><html><head>";
    html += "<meta charset='utf-8'>";
    html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
    html += "<title>闹钟设置</title>";
    html += "<style>";
    html += "* { margin: 0; padding: 0; box-sizing: border-box; }";
    html += "body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Arial, sans-serif; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); min-height: 100vh; padding: 20px; }";
    html += ".container { max-width: 400px; margin: 0 auto; }";
    html += ".card { background: white; border-radius: 16px; box-shadow: 0 8px 32px rgba(0,0,0,0.1); padding: 30px; margin-bottom: 20px; }";
    html += "h1 { color: #333; font-size: 24px; margin-bottom: 10px; text-align: center; }";
    html += ".subtitle { color: #666; font-size: 14px; text-align: center; margin-bottom: 24px; }";
    html += ".form-group { margin-bottom: 20px; }";
    html += "label { display: block; color: #555; font-size: 14px; margin-bottom: 8px; font-weight: 500; }";
    html += ".time-input { display: flex; gap: 10px; align-items: center; }";
    html += "input[type='number'] { flex: 1; padding: 12px 16px; border: 2px solid #e0e0e0; border-radius: 8px; font-size: 18px; text-align: center; transition: border-color 0.3s; }";
    html += "input[type='number']:focus { outline: none; border-color: #667eea; }";
    html += ".time-sep { font-size: 24px; font-weight: bold; color: #667eea; }";
    html += ".checkbox-group { display: flex; align-items: center; padding: 12px; background: #f5f5f5; border-radius: 8px; }";
    html += "input[type='checkbox'] { width: 24px; height: 24px; margin-right: 12px; cursor: pointer; }";
    html += ".checkbox-label { color: #555; font-size: 16px; cursor: pointer; flex: 1; }";
    html += ".btn { width: 100%; padding: 14px; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: white; border: none; border-radius: 8px; font-size: 16px; font-weight: 600; cursor: pointer; transition: transform 0.2s; }";
    html += ".btn:active { transform: translateY(1px); }";
    html += ".status-card { background: #f0f7ff; border-radius: 8px; padding: 16px; margin-bottom: 20px; border-left: 4px solid #667eea; }";
    html += ".status-title { color: #667eea; font-weight: 600; margin-bottom: 8px; }";
    html += ".status-text { color: #555; font-size: 14px; }";
    html += ".status-time { font-size: 32px; color: #667eea; font-weight: bold; text-align: center; margin: 10px 0; }";
    html += ".back-link { display: block; text-align: center; margin-top: 16px; color: white; text-decoration: none; font-size: 14px; }";
    html += ".icon { font-size: 48px; text-align: center; margin-bottom: 16px; }";
    html += "</style></head><body>";
    html += "<div class='container'>";
    html += "<div class='card'>";
    html += "<div class='icon'>⏰</div>";
    html += "<h1>闹钟设置</h1>";
    html += "<p class='subtitle'>设置您的闹钟时间</p>";
    
    // 当前状态显示
    html += "<div class='status-card'>";
    html += "<div class='status-title'>当前状态</div>";
    if (alarm_enabled) {
        html += "<div class='status-text'>闹钟已启用</div>";
        html += "<div class='status-time'>";
        html += alarm_hour < 10 ? "0" : "";
        html += String(alarm_hour);
        html += ":";
        html += alarm_minute < 10 ? "0" : "";
        html += String(alarm_minute);
        html += "</div>";
    } else {
        html += "<div class='status-text'>闹钟已禁用</div>";
    }
    html += "</div>";
    
    // 设置表单
    html += "<form action='/setAlarm' method='post'>";
    html += "<div class='form-group'>";
    html += "<label>闹钟时间</label>";
    html += "<div class='time-input'>";
    html += "<input type='number' name='hour' min='0' max='23' value='" + String(alarm_hour >= 0 ? alarm_hour : 0) + "' placeholder='时'>";
    html += "<span class='time-sep'>:</span>";
    html += "<input type='number' name='minute' min='0' max='59' value='" + String(alarm_minute >= 0 ? alarm_minute : 0) + "' placeholder='分'>";
    html += "</div>";
    html += "</div>";
    html += "<div class='form-group'>";
    html += "<div class='checkbox-group'>";
    html += "<input type='checkbox' id='enabled' name='enabled' " + String(alarm_enabled ? "checked" : "") + ">";
    html += "<label for='enabled' class='checkbox-label'>启用闹钟</label>";
    html += "</div>";
    html += "</div>";
    html += "<button type='submit' class='btn'>💾 保存设置</button>";
    html += "</form>";
    html += "</div>";
    html += "<a href='/' class='back-link'>← 返回设置</a>";
    html += "</div>";
    html += "</body></html>";
    webServer.send(200, "text/html", html);
}

/**
 * 处理闹钟设置提交
 * 保存闹钟配置到内存
 */
void setAlarm() {
    alarm_hour = webServer.arg("hour").toInt();
    alarm_minute = webServer.arg("minute").toInt();
    alarm_enabled = webServer.hasArg("enabled");
    
    // 确保时间值在有效范围内
    if (alarm_hour < 0 || alarm_hour > 23) alarm_hour = 0;
    if (alarm_minute < 0 || alarm_minute > 59) alarm_minute = 0;
    
    String html = "<!DOCTYPE html><html><head>";
    html += "<meta charset='utf-8'>";
    html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
    html += "<meta http-equiv='refresh' content='2;url=/alarm'>";
    html += "<title>设置成功</title>";
    html += "<style>";
    html += "* { margin: 0; padding: 0; box-sizing: border-box; }";
    html += "body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Arial, sans-serif; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); min-height: 100vh; display: flex; align-items: center; justify-content: center; padding: 20px; }";
    html += ".card { background: white; border-radius: 16px; box-shadow: 0 8px 32px rgba(0,0,0,0.1); padding: 40px; text-align: center; max-width: 400px; }";
    html += ".icon { font-size: 64px; margin-bottom: 20px; }";
    html += "h1 { color: #333; font-size: 24px; margin-bottom: 16px; }";
    html += ".time { font-size: 48px; color: #667eea; font-weight: bold; margin: 20px 0; }";
    html += ".message { color: #666; font-size: 16px; margin-bottom: 8px; }";
    html += ".redirect { color: #999; font-size: 14px; }";
    html += "</style></head><body>";
    html += "<div class='card'>";
    html += "<div class='icon'>✅</div>";
    html += "<h1>设置成功</h1>";
    if (alarm_enabled) {
        html += "<div class='time'>";
        html += alarm_hour < 10 ? "0" : "";
        html += String(alarm_hour);
        html += ":";
        html += alarm_minute < 10 ? "0" : "";
        html += String(alarm_minute);
        html += "</div>";
        html += "<p class='message'>闹钟已启用</p>";
    } else {
        html += "<p class='message'>闹钟已禁用</p>";
    }
    html += "<p class='redirect'>2秒后自动返回...</p>";
    html += "</div>";
    html += "</body></html>";
    webServer.send(200, "text/html", html);
    
    // 重置闹钟触发状态
    alarm_triggered = false;
}

/**
 * 处理闹钟触发时的图标闪烁效果
 * 闹钟触发后，天气图标会闪烁提醒
 */
void handleAlarmFlash() {
    unsigned long currentMillis = millis();
    
    // 闹钟触发后闪烁指定时长
    if (currentMillis - alarm_start_time > ALARM_FLASH_DURATION) {
        alarm_triggered = false;
        
        // 停止闪烁，重新显示天气图标
        tft.fillRect(68, 68, 60, 60, TFT_BLACK);
        Display_Weather_Icon(now_weather_code_temp);
        return;
    }
    
    // 闪烁效果：图标显示/隐藏交替
    if (currentMillis % ALARM_FLASH_INTERVAL < ALARM_FLASH_INTERVAL / 2) {
        if (icon_flash_state == false) {
            // 清除天气图标（隐藏）
            tft.fillRect(68, 68, 60, 60, TFT_BLACK);
            icon_flash_state = true;
        }
    } else {
        if (icon_flash_state == true) {
            // 重新显示天气图标
            Display_Weather_Icon(now_weather_code_temp);
            icon_flash_state = false;
        }
    }
}

/**
 * 检查是否到达闹钟时间
 * 如果当前时间匹配闹钟设置，触发闹钟
 */
void checkAlarm() {
    if (!alarm_enabled || alarm_hour < 0 || alarm_minute < 0) {
        return;
    }
    
    int currentHour = timeClient.getHours();
    int currentMinute = timeClient.getMinutes();
    int currentSecond = timeClient.getSeconds();
    
    // 检查当前时间是否等于闹钟设置时间
    if (currentHour == alarm_hour && currentMinute == alarm_minute && 
        currentSecond == 0 && !alarm_triggered) {
        // 触发闹钟
        alarm_triggered = true;
        alarm_start_time = millis();
        icon_flash_state = false;
    }
}

// ===========================================================
// 天气图标显示
// ===========================================================

/**
 * 根据天气代码显示对应的天气图标和文字
 * @param weather_code 心知天气API返回的天气代码
 * 
 * 天气代码说明（部分）：
 * 0-3: 晴天/夜晚晴
 * 4-9: 多云/阴
 * 10-20: 雨/雷阵雨/雨夹雪
 * 21-25: 雪/暴雪
 * 26-29: 浮尘/沙尘暴
 * 30-31: 雾/霾
 * 32-36: 风/飓风/龙卷风
 * 37-38: 冷/热
 * 99: 未知
 */
void Display_Weather_Icon(int weather_code) {
#define X 5      // 天气文字显示X坐标
#define Y 105    // 天气文字显示Y坐标
#define pX 68    // 天气图标显示X坐标
#define pY 68    // 天气图标显示Y坐标

    switch (weather_code) {
        case 0:
            showMyFonts(X, Y, "晴", TFT_GREEN);
            tft.pushImage(pX, pY, 51, 51, p0_5151);
            break;
        case 1:
            showMyFonts(X, Y, "夜晚晴", TFT_GREEN);
            tft.pushImage(pX, pY, 51, 52, p1_5152);
            break;
        case 2:
            showMyFonts(X, Y, "晴", TFT_GREEN);
            tft.pushImage(pX, pY, 51, 51, p0_5151);
            break;
        case 3:
            showMyFonts(X, Y, "夜晚晴", TFT_GREEN);
            tft.pushImage(pX, pY, 51, 52, p1_5152);
            break;
        case 4:
            showMyFonts(X, Y, "多云", TFT_GREEN);
            tft.pushImage(pX, pY, 60, 47, p4_6047);
            break;
        case 5:
            showMyFonts(X, Y, "晴间多云", TFT_GREEN);
            tft.pushImage(pX, pY, 60, 44, p5_6044);
            break;
        case 6:
            showMyFonts(X, Y, "晴间多云", TFT_GREEN);
            tft.pushImage(pX, pY, 60, 51, p6_6051);
            break;
        case 7:
            showMyFonts(X, Y, "大部多云", TFT_GREEN);
            tft.pushImage(pX, pY, 60, 42, p7_6042);
            break;
        case 8:
            showMyFonts(X, Y, "大部多云", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 49, p8_5649);
            break;
        case 9:
            showMyFonts(X, Y, "阴", TFT_GREEN);
            tft.pushImage(pX, pY, 60, 40, p9_6040);
            break;
        case 10:
            showMyFonts(X, Y, "阵雨", TFT_GREEN);
            tft.pushImage(pX, pY, 60, 59, p10_6059);
            break;
        case 11:
            showMyFonts(X, Y, "雷阵雨", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 56, p11_5656);
            break;
        case 12: {
            tft.fillRect(X, Y, 64, 16, TFT_BLACK);
            showMyFonts(X, Y, "阵雨冰雹", TFT_GREEN);
            break;
        }
        case 13:
            showMyFonts(X, Y, "小雨", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 54, p13_5654);
            break;
        case 14:
            showMyFonts(X, Y, "中雨", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 54, p14_5654);
            break;
        case 15:
            showMyFonts(X, Y, "大雨", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 54, p15_5654);
            break;
        case 16:
            showMyFonts(X, Y, "暴雨", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 54, p16_5654);
            break;
        case 17:
            showMyFonts(X, Y, "大暴雨", TFT_GREEN);
            tft.pushImage(pX, pY, 57, 54, p17_5754);
            break;
        case 18:
            showMyFonts(X, Y, "特大暴雨", TFT_GREEN);
            tft.pushImage(pX, pY, 57, 54, p18_5754);
            break;
        case 19:
            showMyFonts(X, Y, "冻雨", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 57, p19_5657);
            break;
        case 20:
            showMyFonts(X, Y, "雨夹雪", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 55, p20_5655);
            break;
        case 21:
            showMyFonts(X, Y, "阵雪", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 56, p21_5656);
            break;
        case 22:
            showMyFonts(X, Y, "小雪", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 53, p22_5653);
            break;
        case 23:
            showMyFonts(X, Y, "中雪", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 53, p23_5653);
            break;
        case 24:
            showMyFonts(X, Y, "大雪", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 53, p24_5653);
            break;
        case 25:
            showMyFonts(X, Y, "暴雪", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 56, p25_5656);
            break;
        case 26:
            showMyFonts(X, Y, "浮尘", TFT_GREEN);
            tft.pushImage(pX, pY, 53, 45, p26_5345);
            break;
        case 27:
            showMyFonts(X, Y, "扬沙", TFT_GREEN);
            tft.pushImage(pX, pY, 53, 45, p26_5345);
            break;
        case 28:
            showMyFonts(X, Y, "沙尘暴", TFT_GREEN);
            tft.pushImage(pX, pY, 58, 34, p28_5834);
            break;
        case 29:
            showMyFonts(X, Y, "强沙尘暴", TFT_GREEN);
            tft.pushImage(pX, pY, 58, 34, p28_5834);
            break;
        case 30:
            showMyFonts(X, Y, "雾", TFT_GREEN);
            tft.pushImage(pX, pY, 54, 50, p30_5450);
            break;
        case 31:
            showMyFonts(X, Y, "霾", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 50, p31_5650);
            break;
        case 32:
            showMyFonts(X, Y, "风", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 44, p32_5644);
            break;
        case 33:
            showMyFonts(X, Y, "大风", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 44, p32_5644);
            break;
        case 34:
            showMyFonts(X, Y, "飓风", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 56, p34_5656);
            break;
        case 35:
            showMyFonts(X, Y, "热带风暴", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 56, p34_5656);
            break;
        case 36:
            showMyFonts(X, Y, "龙卷风", TFT_GREEN);
            tft.pushImage(pX, pY, 56, 55, p36_5655);
            break;
        case 37:
            showMyFonts(X, Y, "冷", TFT_GREEN);
            tft.pushImage(pX, pY, 51, 58, p37_5158);
            break;
        case 38:
            showMyFonts(X, Y, "热", TFT_GREEN);
            tft.pushImage(pX, pY, 51, 51, p38_5151);
            break;
        case 99:
            showMyFonts(X, Y, "未知", TFT_GREEN);
            tft.pushImage(pX, pY, 53, 23, p99_5323);
            break;
        default:
            break;
    }
}