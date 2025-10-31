#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266httpUpdate.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include <EEPROM.h>

#define open_ota true
#define basic_ota_url "https://ota.9528.fun/"

// EEPROM地址定义
#define EEPROM_SIZE 512
#define SSID_ADDR 0
#define PASS_ADDR 100
#define SSID_MAX_LEN 32
#define PASS_MAX_LEN 64

// AP模式配置
#define AP_SSID "ESP8266_CXGF"
#define AP_PASSWORD "cxgf666888"

ESP8266WebServer server(80);
bool apMode = false;

// ==================== WiFi配置管理 ====================

// 从EEPROM读取WiFi配置
void readWiFiConfig(String &ssid, String &password) {
  char ssidBuf[SSID_MAX_LEN + 1] = {0};
  char passBuf[PASS_MAX_LEN + 1] = {0};
  
  for (int i = 0; i < SSID_MAX_LEN; i++) {
    ssidBuf[i] = EEPROM.read(SSID_ADDR + i);
    if (ssidBuf[i] == 0) break;
  }
  
  for (int i = 0; i < PASS_MAX_LEN; i++) {
    passBuf[i] = EEPROM.read(PASS_ADDR + i);
    if (passBuf[i] == 0) break;
  }
  
  ssid = String(ssidBuf);
  password = String(passBuf);
}

// 保存WiFi配置到EEPROM
void saveWiFiConfig(String ssid, String password) {
  // 清空原有数据
  for (int i = 0; i < SSID_MAX_LEN; i++) {
    EEPROM.write(SSID_ADDR + i, 0);
  }
  for (int i = 0; i < PASS_MAX_LEN; i++) {
    EEPROM.write(PASS_ADDR + i, 0);
  }
  
  // 写入新数据
  for (int i = 0; i < ssid.length() && i < SSID_MAX_LEN; i++) {
    EEPROM.write(SSID_ADDR + i, ssid[i]);
  }
  for (int i = 0; i < password.length() && i < PASS_MAX_LEN; i++) {
    EEPROM.write(PASS_ADDR + i, password[i]);
  }
  
  EEPROM.commit();
  Serial.println("WiFi配置已保存到flash");
}

// 连接WiFi，最多尝试10次
bool connectWiFi(String ssid, String password) {
  Serial.println("正在连接WiFi: " + ssid);
  WiFi.begin(ssid.c_str(), password.c_str());
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 10) {
    delay(1000);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi连接成功!");
    Serial.print("IP地址: ");
    Serial.println(WiFi.localIP());
    
    // 连接成功，关闭AP模式
    if (apMode) {
      WiFi.softAPdisconnect(true);
      apMode = false;
      server.stop();
      Serial.println("AP模式已关闭");
    }
    return true;
  } else {
    Serial.println("\nWiFi连接失败!");
    return false;
  }
}

// ==================== Web配置服务器 ====================

// Web配置页面HTML
void handleRoot() {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<title>ESP8266 WiFi配置</title>";
  html += "<style>";
  html += "body{font-family:Arial,sans-serif;margin:0;padding:20px;background:#f0f0f0;}";
  html += ".container{max-width:400px;margin:0 auto;background:white;padding:30px;border-radius:10px;box-shadow:0 2px 10px rgba(0,0,0,0.1);}";
  html += "h1{color:#333;text-align:center;margin-bottom:30px;}";
  html += "input{width:100%;padding:12px;margin:8px 0;border:1px solid #ddd;border-radius:5px;box-sizing:border-box;}";
  html += "button{width:100%;padding:12px;background:#4CAF50;color:white;border:none;border-radius:5px;cursor:pointer;font-size:16px;margin-top:10px;}";
  html += "button:hover{background:#45a049;}";
  html += "label{font-weight:bold;color:#555;}";
  html += ".info{background:#e7f3fe;padding:10px;border-radius:5px;margin-bottom:20px;color:#31708f;}";
  html += "</style></head><body>";
  html += "<div class='container'>";
  html += "<h1>WiFi配置</h1>";
  html += "<div class='info'>请输入您的WiFi信息</div>";
  html += "<form action='/save' method='POST'>";
  html += "<label>WiFi名称(SSID):</label>";
  html += "<input type='text' name='ssid' required placeholder='输入WiFi名称'><br>";
  html += "<label>WiFi密码:</label>";
  html += "<input type='password' name='password' required placeholder='输入WiFi密码'><br>";
  html += "<button type='submit'>保存并连接</button>";
  html += "</form></div></body></html>";
  
  server.send(200, "text/html", html);
}

// 处理WiFi配置保存
void handleSave() {
  if (server.hasArg("ssid") && server.hasArg("password")) {
    String ssid = server.arg("ssid");
    String password = server.arg("password");
    
    saveWiFiConfig(ssid, password);
    
    String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'>";
    html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
    html += "<style>body{font-family:Arial;text-align:center;padding:50px;background:#f0f0f0;}";
    html += ".message{background:white;padding:30px;border-radius:10px;box-shadow:0 2px 10px rgba(0,0,0,0.1);max-width:400px;margin:0 auto;}";
    html += "h2{color:#4CAF50;}</style></head><body>";
    html += "<div class='message'><h2>配置成功！</h2>";
    html += "<p>设备正在尝试连接WiFi...</p>";
    html += "<p>如果连接成功，AP模式将自动关闭</p></div></body></html>";
    
    server.send(200, "text/html", html);
    
    delay(2000);
    
    // 尝试连接新的WiFi
    WiFi.disconnect();
    delay(100);
    connectWiFi(ssid, password);
  } else {
    server.send(400, "text/plain", "参数错误");
  }
}

// 启动AP模式和Web服务器
void startAPMode() {
  Serial.println("启动AP模式...");
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  
  IPAddress IP = WiFi.softAPIP();
  Serial.print("AP IP地址: ");
  Serial.println(IP);
  Serial.println("请连接到 " + String(AP_SSID) + " 并访问 http://" + IP.toString());
  
  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.begin();
  
  apMode = true;
}

// 在loop中需要调用此函数来处理Web请求
void cxgf_loop() {
  if (apMode) {
    server.handleClient();
  }
}

// ==================== OTA固件更新 ====================

// 执行固件更新
void checkForUpdates(String upUrl) {
  Serial.println("开始下载固件更新...");

  t_httpUpdate_return ret = ESPhttpUpdate.update(upUrl);

  switch (ret) {
    case HTTP_UPDATE_FAILED:
      Serial.printf("固件更新失败 Error (%d): %s\n", ESPhttpUpdate.getLastError(), ESPhttpUpdate.getLastErrorString().c_str());
      break;
    case HTTP_UPDATE_NO_UPDATES:
      Serial.println("没有可用的固件更新");
      break;
    case HTTP_UPDATE_OK:
      Serial.println("固件更新成功！设备将重启...");
      break;
  }
}

// 获取最新固件版本号
// 返回值：-2=异常/超时, -1=项目不存在, 0=固件未上传, >0=最新版本号
int getNewestVersion() {
  Serial.println("正在检查固件更新...");
  
  WiFiClient client;
  HTTPClient http;
  
  // 构建请求URL
  String url = String(basic_ota_url) + "get_newest_v?app_code=" + app_code;
  Serial.println("请求URL: " + url);
  
  // 设置超时时间为5秒
  http.setTimeout(5000);
  
  if (!http.begin(client, url)) {
    Serial.println("HTTP连接失败");
    return -2;
  }
  
  // 发送GET请求
  int httpCode = http.GET();
  
  if (httpCode > 0) {
    Serial.printf("HTTP状态码: %d\n", httpCode);
    
    if (httpCode == HTTP_CODE_OK) {
      String payload = http.getString();
      Serial.println("响应数据: " + payload);
      
      // 解析JSON
      StaticJsonDocument<200> doc;
      DeserializationError error = deserializeJson(doc, payload);
      
      if (error) {
        Serial.print("JSON解析失败: ");
        Serial.println(error.c_str());
        http.end();
        return -2;
      }
      
      if (doc.containsKey("v")) {
        int version = doc["v"];
        Serial.printf("服务器最新版本: %d\n", version);
        http.end();
        return version;
      } else {
        Serial.println("JSON格式错误：缺少v字段");
        http.end();
        return -2;
      }
    } else {
      Serial.printf("HTTP请求失败，状态码: %d\n", httpCode);
      http.end();
      return -2;
    }
  } else {
    Serial.printf("HTTP请求错误: %s\n", http.errorToString(httpCode).c_str());
    http.end();
    return -2;
  }
}

// 执行OTA更新检查
void performOTACheck() {
  Serial.println("\n===== 开始OTA检查 =====");
  Serial.printf("当前版本: %d\n", app_version);
  
  // 获取最新版本号
  int newestVersion = getNewestVersion();
  
  // 处理异常情况
  if (newestVersion == -2) {
    Serial.println("获取版本信息失败（超时或异常），跳过OTA更新");
    return;
  }
  
  if (newestVersion == -1) {
    Serial.println("项目不存在，跳过OTA更新");
    return;
  }
  
  if (newestVersion == 0) {
    Serial.println("固件未上传，跳过OTA更新");
    return;
  }
  
  // 比较版本号
  if (newestVersion > app_version) {
    Serial.printf("发现新版本: %d -> %d\n", app_version, newestVersion);
    
    // 构建固件下载URL
    String upUrl = String(basic_ota_url) + app_code + "/" + String(newestVersion) + ".bin";
    Serial.println("固件URL: " + upUrl);
    
    // 调用更新函数
    checkForUpdates(upUrl);
  } else {
    Serial.printf("当前已是最新版本 (服务器: %d, 当前: %d)\n", newestVersion, app_version);
  }
  
  Serial.println("===== OTA检查完成 =====\n");
}

// ==================== 初始化配置 ====================

void cxgf_setup(){
  Serial.begin(9600);
  Serial.println("\n\n===== ESP8266 启动 =====");
  
  EEPROM.begin(EEPROM_SIZE);
  
  // 从flash读取WiFi配置
  String saved_ssid, saved_password;
  readWiFiConfig(saved_ssid, saved_password);
  
  bool connected = false;
  
  // 如果有保存的WiFi配置，尝试连接
  if (saved_ssid.length() > 0) {
    Serial.println("找到保存的WiFi配置");
    connected = connectWiFi(saved_ssid, saved_password);
  } else {
    Serial.println("未找到保存的WiFi配置");
  }
  
  // 如果没有配置或连接失败，启动AP模式
  if (!connected) {
    startAPMode();
  }
  
  // 如果连接成功且开启了OTA
  if (connected && open_ota) {
    performOTACheck();
  }
}

