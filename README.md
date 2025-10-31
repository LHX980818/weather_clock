# ESP8266 天气时钟

一个基于ESP8266和TFT屏幕的智能天气时钟项目，能够显示实时时间、天气信息，并支持闹钟功能。

## 功能特性

- ⏰ **实时时间显示**：通过NTP服务器自动同步北京时间（GMT+8）
- 🌤️ **实时天气信息**：自动获取并显示上海天气、温度和图标
- 📱 **WiFi配置**：通过AP模式快速配置WiFi连接（由cxgf.ino管理）
- 🔔 **闹钟功能**：支持通过Web界面设置闹钟，触发时图标闪烁提醒
- 🎨 **彩色TFT显示**：使用TFT_eSPI库驱动，显示效果美观
- 🔄 **OTA升级**：支持远程固件更新，无需重新烧录（由cxgf.ino提供）

## 硬件要求

### 主要组件

- **主控板**：ESP8266开发板（如NodeMCU、WeMos D1 Mini等）
- **显示屏**：ST7735驱动的TFT彩色屏幕（128x160）
- **电源**：5V USB供电或3.3V电池供电

### 接线说明

**注意**：不同厂家生产的TFT屏幕引脚标识可能不同，请根据实际屏幕标识对应连接。

| TFT引脚 | ESP8266引脚 | 说明 |
|---------|------------|------|
| CS | D8 | 片选 |
| RST (RESET/RES) | D4 | 复位 |
| RS (DC/AD) | D3 | 数据/命令选择 |
| SDA (SDI) | D7 | 数据线 |
| SCK (CLK/SCL) | D5 | 时钟线 |
| LED (BLK) | 3.3V | 背光（直接连接3.3V）|
| GND | GND | 地 |
| VCC | 3.3V | 电源 |

**常见引脚标识对照**：
- **CS** = 片选（Chip Select）
- **RST / RESET / RES** = 复位（Reset）
- **RS / DC / AD** = 数据/命令选择（Register Select / Data/Command）
- **SDA / SDI** = 数据输入（Serial Data In）
- **SCK / CLK / SCL** = 时钟线（Serial Clock）
- **LED / BLK** = 背光控制（Backlight）

### 按钮连接（可选）

| 按钮 | ESP8266引脚 | 说明 |
|------|------------|------|
| 一端 | D0         | 信号线（使用内部上拉） |
| 另一端 | GND      | 地线 |

**按钮功能**：按下可立即停止闹钟闪烁提醒

## 软件依赖

### Arduino IDE库

请在Arduino IDE的库管理器中安装以下库：

1. **ESP8266WiFi** - ESP8266 WiFi支持（ESP8266核心库自带）
2. **ESP8266WebServer** - Web服务器（ESP8266核心库自带）
3. **TFT_eSPI** - TFT屏幕驱动库
4. **ArduinoJson** - JSON数据解析
5. **NTPClient** - NTP时间同步

### TFT_eSPI 配置

**重要：** 如遇到天气栏花屏问题，需要修改TFT_eSPI库配置：

1. 找到TFT_eSPI库文件夹（通常在 `Arduino/libraries/TFT_eSPI/`）
2. 打开 `User_Setup.h` 文件
3. 找到 `// Generic driver for common displays` 行
4. 修改为：
   ```cpp
   #define ST7735_DRIVER
   ```
5. 保存文件后重新编译上传

## 使用说明

### 首次配置

1. **上传代码**
   - 在Arduino IDE中打开 `weather_clock.ino`
   - 选择正确的开发板和端口
   - 点击上传

2. **配置WiFi（由cxgf模块管理）**
   - 首次通电后，设备会自动创建一个WiFi热点（AP模式）
   - 屏幕会显示AP配置信息
   - 使用电脑或手机连接以下WiFi：
     - **SSID**: ESP8266_CXGF
     - **密码**: cxgf666888
   
3. **设置联网WiFi**
   - 在浏览器中输入: `http://192.168.4.1/`
   - 输入您的WiFi名称(SSID)和密码
   - 点击"保存并连接"
   - 设备将自动连接到您的WiFi
   - 连接成功后，AP模式自动关闭
   - 屏幕切换为时钟界面，底部显示IP地址
   - WiFi配置保存在EEPROM中，断电不丢失

4. **后续使用**
   - 设备会自动记住WiFi配置（存储在EEPROM）
   - 每次通电后自动连接并显示时间、天气信息
   - 如果WiFi连接失败，会自动重新进入AP模式等待配置
   - 连接成功时会自动检查并执行OTA固件更新（如果有新版本）

### 设置闹钟

1. 确保设备已连接到WiFi网络
2. 找到设备的IP地址（可在路由器管理界面查看，或查看屏幕底部显示）
3. 在浏览器中访问: `http://[设备IP]/alarm`
4. 设置闹钟时间并勾选"启用闹钟"
5. 点击提交保存设置

**闹钟触发行为**：
- 屏幕上的天气图标会闪烁提醒（持续1分钟）
- 按下按钮（D0连接的按钮）可立即停止闪烁
- 1分钟后自动停止闪烁

## 配置文件说明

所有可配置参数都集中在 `config.h` 文件中，您可以根据需要修改：

### WiFi配置
```cpp
#define AP_SSID "ESP8266_CXGF"          // AP模式的WiFi名称
#define AP_PASSWORD "cxgf666888"         // AP模式的WiFi密码
```

### 天气API配置
```cpp
#define WEATHER_API_KEY "your_api_key"   // 心知天气API密钥
#define WEATHER_LOCATION "shanghai"      // 城市名称（拼音，用于API查询）
#define WEATHER_CITY_DISPLAY "上海"      // 城市显示名称（中文，显示在屏幕上）
```

**获取天气API密钥：**
1. 访问 [心知天气官网](https://www.seniverse.com/)
2. 注册账号并登录
3. 在控制台获取免费API密钥
4. 将密钥填入 `config.h` 的 `WEATHER_API_KEY`

**修改显示城市：**
- `WEATHER_LOCATION`：用于API查询的城市拼音（如 "beijing", "guangzhou"）
- `WEATHER_CITY_DISPLAY`：屏幕上显示的中文名称（需要确保字库中有对应汉字）

### IP地址显示
```cpp
#define SHOW_IP_ADDRESS true             // 是否显示IP地址
#define IP_TEXT_X 5                      // IP地址显示X坐标
#define IP_TEXT_Y 140                    // IP地址显示Y坐标
```

## 项目结构

```
weather_clock/
├── weather_clock.ino    # 主程序文件
├── config.h             # 配置文件
├── font.h               # 中文字体数据（MyFont_1.h）
├── pic.h                # 天气图标数据
├── README.md            # 项目说明文档
└── 备注.txt             # 原始备注
```

## 功能详解

### 时间显示
- 自动从NTP服务器同步时间（默认使用阿里云NTP服务器）
- 显示年、月、日、星期、时、分、秒
- 采用局部刷新策略，减少屏幕闪烁

### 天气显示
- 每约2分钟自动刷新天气数据
- 显示当前城市、温度和天气图标
- 支持多种天气类型（晴、阴、雨、雪等）

### Web界面
访问设备提供的Web界面可以进行以下操作：
- `/` - WiFi配置页面（根路径）
- `/alarm` - 闹钟设置页面

**界面特性：**
- 现代化渐变色背景
- 响应式设计，完美适配手机屏幕
- 优雅的动画效果
- 清晰的表单布局和输入提示

## 故障排除

### 屏幕显示异常
- 检查TFT_eSPI配置是否正确（参见"TFT_eSPI配置"章节）
- 确认接线是否正确
- 尝试调整 `config.h` 中的 `SCREEN_ROTATION` 参数

### 无法连接WiFi
- 检查WiFi名称和密码是否正确
- 确保路由器支持2.4GHz频段（ESP8266不支持5GHz）
- 尝试重新配置WiFi

### 天气信息无法显示
- 检查心知天气API密钥是否有效
- 确认城市名称拼写正确
- 检查网络连接是否正常

## 自定义修改

### 修改显示城市
1. 打开 `config.h`
2. 修改以下两个配置：
   - `WEATHER_LOCATION`：改为您的城市拼音（如 "beijing", "guangzhou"）
   - `WEATHER_CITY_DISPLAY`：改为对应的中文名称（如 "北京", "广州"）
3. 确保 `font.h` 字库中包含该城市名称的汉字
4. 重新编译上传

### 自定义Web界面样式
在 `handleSetting()` 和 `handleAlarm()` 函数中修改CSS样式：
- 修改渐变色：调整 `background: linear-gradient(...)` 的颜色值
- 修改按钮颜色：调整 `.btn` 的 `background` 属性
- 修改卡片圆角：调整 `.card` 的 `border-radius` 值

### 添加更多汉字
如需显示字库中没有的汉字：
1. 使用汉字取模软件 `PCtoLCD2002.exe` 生成字模
2. 将字模数据添加到 `font.h` 文件
3. 更新 `CHINESE` 数组

### 自定义天气图标
1. 使用图片取模软件 `ImageConverter565.exe` 生成图标数据
2. 将数据添加到 `pic.h` 文件
3. 在 `Display_Weather_Icon()` 函数中添加对应的case

## 开发者信息

本项目基于ESP8266和Arduino平台开发，采用模块化设计，便于扩展和自定义。

### 主要技术栈
- **平台**: Arduino / ESP8266
- **语言**: C/C++
- **库**: TFT_eSPI, ArduinoJson, NTPClient, ESP8266WiFi, ESP8266WebServer
- **API**: 心知天气API
- **OTA**: cxgf模块（EEPROM配置 + HTTP升级）

### 项目文件说明

| 文件 | 说明 |
|------|------|
| `weather_clock.ino` | 主程序文件，包含所有核心功能 |
| `cxgf.ino` | OTA升级和WiFi管理模块（不可修改） |
| `config.h` | 配置文件，包含所有可配置参数 |
| `font.h` | 中文字体点阵数据 |
| `pic.h` | 天气图标点阵数据 |
| `README.md` | 项目使用说明文档 |
| `OPTIMIZATION.md` | 代码优化说明文档 |
| `INTEGRATION.md` | cxgf集成说明文档 |

### OTA升级

本项目集成了cxgf.ino模块，支持远程固件更新：

**配置OTA服务器（在cxgf.ino中）：**
```cpp
#define open_ota true
#define basic_ota_url "http://your-ota-server:port/"
```

**设置项目标识（在weather_clock.ino中）：**
```cpp
#define app_code "weather_clock"
#define app_version 1
```

**升级流程：**
1. 设备启动并连接WiFi成功后自动检查更新
2. 如果服务器有新版本，自动下载并安装
3. 安装完成后设备自动重启
4. 无需连接USB线，远程即可完成固件升级

**注意事项：**
- 版本号必须递增（服务器版本 > 当前版本）
- 需要稳定的网络连接
- 升级过程中请勿断电

## 许可证

本项目仅供学习和个人使用。

## 更新日志

### v1.2 (当前版本)
- 🔄 **集成cxgf.ino模块**，实现OTA远程升级功能
- 📡 **WiFi管理重构**，使用EEPROM存储配置（更可靠）
- ⚡ **启动流程优化**，自动AP模式配置更流畅
- 🔧 **修复按钮功能**，正确实现闹钟停止逻辑
- 📝 **代码优化**，使用millis()替代计数器，提升精度
- 🎯 **动态数组长度**，showMyFont使用sizeof自动计算
- 📚 **完善文档**，新增INTEGRATION.md说明集成细节

### v1.1
- ✨ Web界面全面美化，采用现代化设计
- 📱 完美适配手机浏览器，响应式布局
- 🎨 添加渐变色背景和优雅动画效果
- 📍 配置页面路径改为根路径（`/`），更方便访问
- 🌆 默认城市改为上海
- 💻 恢复IP地址显示功能（在屏幕底部）
- 🔄 优化WiFi连接反馈，增加加载动画

### v1.0
- 基础时间和天气显示功能
- WiFi配置功能
- 闹钟功能
- Web配置界面

---

**享受您的智能天气时钟！** 🎉

