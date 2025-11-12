# Xiaozhi Robot - Vietnamese Music Version

Phiên bản cải tiến của Xiaozhi AI Robot với hỗ trợ tiếng Việt và tích hợp phát nhạc streaming.

## Tổng quan dự án

Xiaozhi Robot là một trợ lý AI giọng nói thông minh chạy trên ESP32, hỗ trợ hơn 70 loại board phát triển khác nhau. Dự án này là phiên bản tùy chỉnh với các tính năng:

- ✅ Hỗ trợ đa ngôn ngữ (Tiếng Việt, Tiếng Anh, Tiếng Trung, v.v.)
- ✅ Phát nhạc streaming qua WebSocket
- ✅ Cập nhật firmware OTA (Over-The-Air)
- ✅ Giao thức điều khiển IoT qua MCP (Model Context Protocol)
- ✅ Giao diện cảm ứng với LVGL
- ✅ Hỗ trợ GIF và JPEG animated

## Cấu trúc code

```
Xiaozhi-Robot/
├── main/                              # Code ứng dụng chính
│   ├── application.cc/h              # Logic ứng dụng chính
│   ├── ota.cc/h                      # Cập nhật firmware OTA
│   ├── mcp_server.cc/h               # MCP protocol server
│   ├── device_state_event.h          # Quản lý state events
│   │
│   ├── assets/                       # Tài nguyên tĩnh
│   │   ├── locales/                  # File đa ngôn ngữ
│   │   │   ├── vi-VN/               # Tiếng Việt
│   │   │   ├── zh-CN/               # Tiếng Trung
│   │   │   ├── en-US/               # Tiếng Anh
│   │   │   └── ...                  # 20+ ngôn ngữ khác
│   │   └── lang_config.h            # Header ngôn ngữ (auto-generated)
│   │
│   ├── boards/                       # Code board-specific
│   │   ├── common/
│   │   │   ├── esp32_music.cc/h     # Music streaming
│   │   │   ├── board.h              # Base board class
│   │   │   └── wifi_board.h         # WiFi board base
│   │   ├── yunliao-s3/              # Board Yunliao S3
│   │   ├── waveshare-c6-lcd-1.69/   # Waveshare ESP32-C6
│   │   ├── otto-robot/              # Otto humanoid robot
│   │   └── ...                      # 70+ boards khác
│   │
│   ├── display/                      # Hệ thống hiển thị
│   │   ├── lcd_display.cc/h         # LCD display driver
│   │   ├── emote_display.cc/h       # Emotion animation
│   │   └── lvgl_display/            # LVGL UI framework
│   │       ├── gif/                 # GIF decoder
│   │       └── jpg/                 # JPEG encoder
│   │
│   └── protocols/                    # Communication protocols
│       ├── websocket_protocol.cc    # WebSocket
│       └── mqtt_protocol.cc         # MQTT
│
├── components/                       # Custom ESP-IDF components
│   └── xiaozhi_custom_emoji/        # Custom animated emojis
│       ├── src/
│       │   ├── music.c              # Music icon GIF
│       │   └── green_robot.c        # Green robot GIF
│       └── include/
│           └── xiaozhi_custom_emoji.h
│
├── managed_components/               # ESP Component Manager
│   └── txp666__otto-emoji-gif-component/  # Otto robot emojis
│
├── scripts/                          # Build & utility scripts
│   ├── gen_lang.py                  # Language generator
│   ├── convert_gif_to_c.py          # GIF to C converter
│   ├── release.py                   # Build & package firmware
│   ├── versions.py                  # Version management
│   ├── Image_Converter/             # LVGL image tools
│   ├── spiffs_assets/               # SPIFFS generation
│   └── p3_tools/                    # Audio format tools
│
├── docs/                            # Documentation
│   ├── mcp-protocol.md              # MCP protocol spec
│   ├── mcp-usage.md                 # IoT control guide
│   └── websocket.md                 # WebSocket protocol
│
├── partitions/                      # Partition tables
│   └── v2/                         # Version 2 partitions
│       ├── 4m.csv
│       ├── 8m.csv
│       └── 16m.csv
│
├── CMakeLists.txt                   # Root CMake config
├── sdkconfig.defaults               # Default SDK config
└── README.md                        # This file
```

## Các component chính

### 1. Application Core ([`application.cc`](main/application.cc))
- Quản lý vòng đời ứng dụng
- Xử lý state machine (Idle, Listening, Speaking, Connecting)
- Tích hợp MCP server và device state events
- Hỗ trợ OTA updates

### 2. Music Streaming ([`esp32_music.cc`](main/boards/common/esp32_music.cc))
- Phát nhạc qua HTTP streaming
- Detect nội dung tiếng Việt
- Quản lý playlist và playback control

### 3. MCP Server ([`mcp_server.cc`](main/mcp_server.cc))
- Model Context Protocol để điều khiển IoT
- Tool registration với JSON schema
- Callback mechanism cho tool calls
- WebSocket transport layer

### 4. Display System
- **[`LcdDisplay`](main/display/lcd_display.cc)**: LVGL-based display
- **[`EmoteDisplay`](main/display/emote_display.cc)**: Emotion animations
- **[`EmojiWidget`](main/boards/esp-hi/emoji_display.cc)**: Emoji animations
- **[`OttoEmojiDisplay`](main/boards/otto-robot/otto_emoji_display.cc)**: Otto robot emojis

### 5. Multi-language Support
- Hỗ trợ 20+ ngôn ngữ
- Auto-generate header từ JSON files
- Script: [`gen_lang.py`](scripts/gen_lang.py)
- Languages: [`assets/locales/`](main/assets/locales/)

### 6. Custom Emoji Component
- Component: [`xiaozhi_custom_emoji`](components/xiaozhi_custom_emoji/)
- Convert GIF script: [`convert_gif_to_c.py`](scripts/convert_gif_to_c.py)
- Available emojis: `music`, `green_robot`, `happy`, v.v.

## Hướng dẫn Build

### 1. Cài đặt môi trường

**IDE: Visual Studio Code**
- Download: https://code.visualstudio.com/

**Framework: ESP-IDF**
- Version: v5.4.1 hoặc v5.5.1
- Cài đặt: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/

**Git**
- Download: https://git-scm.com/

### 2. Clone repository

```bash
git clone https://gitlab-new.bap.jp/robotics/ai-robot.git
cd ai-robot
```

### 3. Chọn board và configure

```bash
# Set target (ví dụ: ESP32-S3)
idf.py set-target esp32s3

# Mở menuconfig
idf.py menuconfig
```

**Trong menuconfig:**
- `Xiaozhi Assistant` → `Board Type` → Chọn board của bạn
- `Partition Table` → `Custom partition CSV file` → Chọn partition phù hợp
- `Serial flasher config` → `Flash size` → Chọn dung lượng flash

### 4. Build và flash

```bash
# Build
idf.py build

# Flash và monitor
idf.py flash monitor

# Hoặc sử dụng script release
python scripts/release.py [board-name]
```

## Boards được hỗ trợ

### Phổ biến
- **yunliao-s3**: Xiaozhi Yunliao S3 (2.8" display, 4G support)
- **waveshare-c6-lcd-1.69**: Waveshare ESP32-C6 LCD 1.69"
- **waveshare-c6-touch-amoled-1.43**: Waveshare C6 AMOLED
- **otto-robot**: Otto humanoid robot với servo control
- **esp-hi**: ESP32-S3 development board

### Xem danh sách đầy đủ
```bash
python scripts/release.py --list-boards
```

Chi tiết từng board: [`main/boards/README.md`](main/boards/README.md)

## Thêm GIF động mới

### 1. Convert GIF sang C array

```bash
python scripts/convert_gif_to_c.py input.gif components/xiaozhi_custom_emoji/src/emoji_name.c
```

### 2. Thêm declaration vào header

Edit [`components/xiaozhi_custom_emoji/include/xiaozhi_custom_emoji.h`](components/xiaozhi_custom_emoji/include/xiaozhi_custom_emoji.h):

```c
// Declare new emoji
LV_IMAGE_DECLARE(emoji_name);
```

### 3. Thêm vào mapping table

Edit [`components/xiaozhi_custom_emoji/src/xiaozhi_custom_emoji_utils.c`](components/xiaozhi_custom_emoji/src/xiaozhi_custom_emoji_utils.c):

```c
extern const lv_image_dsc_t emoji_name;

static const custom_emoji_map_t custom_emoji_maps[] = {
    {"emoji_name", &emoji_name},
    // ...existing entries...
    {NULL, NULL}
};
```

### 4. Sử dụng trong code

```cpp
display->SetEmotion("emoji_name");
```

## Device States

Application có 5 states chính:

1. **kDeviceStateUnknown**: Chưa khởi tạo
2. **kDeviceStateIdle**: Chờ wake word (`STANDBY`)
3. **kDeviceStateConnecting**: Đang kết nối server
4. **kDeviceStateListening**: Đang nghe user (`LISTENING`)
5. **kDeviceStateSpeaking**: Đang phát audio (`SPEAKING`)

State transitions được quản lý bởi [`DeviceStateEventManager`](main/device_state_event.h).

## MCP Protocol

Xiaozhi hỗ trợ Model Context Protocol để điều khiển IoT devices:

- WebSocket transport
- Tool registration với JSON schema
- Automatic state updates
- Comprehensive documentation: [`docs/mcp-usage.md`](docs/mcp-usage.md)

## Tính năng nâng cao

### OTA Updates
- Class: [`Ota`](main/ota.cc)
- Hỗ trợ HTTPS firmware downloads
- Validation với SHA256
- Automatic rollback on failure

### Music Streaming
- Class: [`Esp32Music`](main/boards/common/esp32_music.cc)
- HTTP audio streaming
- Vietnamese content detection
- Playlist management

### Multi-language
- 20+ languages supported
- Auto-generate từ JSON: [`gen_lang.py`](scripts/gen_lang.py)
- Easy to add new languages

### LVGL Image Converter
- GUI tool: [`scripts/Image_Converter/lvgl_tools_gui.py`](scripts/Image_Converter/lvgl_tools_gui.py)
- Batch conversion
- Multiple color formats
- Compression support

## Development Guidelines

### Branch Strategy
- **main**: Production-ready code
- **feature/your-name**: Individual feature branches
- ⚠️ **Never push directly to main**

### Coding Standards
- Follow Google C++ Style Guide
- Use meaningful variable names
- Add comments for complex logic
- Test on real hardware before PR

### Adding New Board

1. Create directory: `main/boards/your-board/`
2. Create files:
   - `your_board.cc` - Board initialization
   - `config.h` - Pin definitions
   - `config.json` - Build configuration
   - `README.md` - Documentation

3. Build with:
```bash
python scripts/release.py your-board
```

Chi tiết: [`main/boards/README.md`](main/boards/README.md)

## Scripts hữu ích

### Build & Release
```bash
# Build single board
python scripts/release.py board-name

# Build with variant
python scripts/release.py board-name --name variant-name

# List all boards
python scripts/release.py --list-boards
```

### Language Generation
```bash
# Generate language header
python scripts/gen_lang.py vi-VN main/assets/lang_config.h
```

### Image Conversion
```bash
# Convert images for LVGL
python scripts/Image_Converter/lvgl_tools_gui.py
```

## Tài liệu tham khảo

- [Custom Board Guide](main/boards/README.md)
- [MCP Protocol Specification](docs/mcp-protocol.md)
- [MCP Usage for IoT Control](docs/mcp-usage.md)
- [WebSocket Protocol](docs/websocket.md)
- [Otto Robot Guide](main/boards/otto-robot/README.md)

## Troubleshooting

### Build Errors
1. Check ESP-IDF version ( v5.5.1)
2. Clean build: `idf.py fullclean`
3. Check partition table size
4. Verify board config in menuconfig

### Emoji Not Found
```
W (xxx) EmojiCollection: Emoji not found: xxx
```
→ Check emoji được khai báo trong [`xiaozhi_custom_emoji.h`](components/xiaozhi_custom_emoji/include/xiaozhi_custom_emoji.h)

### Flash Size Issues
```
Error: Image size exceeds flash partition
```
→ Tăng Flash size trong menuconfig hoặc chọn partition table lớn hơn

## Contributing

1. Fork repository
2. Create feature branch: `git checkout -b feature/your-feature`
3. Commit changes: `git commit -m 'Add some feature'`
4. Push to branch: `git push origin feature/your-feature`
5. Create Pull Request

## License

Tham khảo file LICENSE trong repository.

## Credits

- Original Xiaozhi Project: https://github.com/78/xiaozhi-esp32
- LVGL Graphics Library: https://lvgl.io/
- ESP-IDF Framework: https://github.com/espressif/esp-idf
- Otto Robot: https://www.ottodiy.com/

---

**Maintained by**: BAP Robotics Team  
**Last Updated**: 2025-01-XX
