#include "wifi_board.h"
#include "codecs/no_audio_codec.h"
#include "display/lcd_display.h"
#include "system_reset.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "mcp_server.h"
#include "lamp_controller.h"
#include "led/single_led.h"
#include "robot_control.h"

#include <wifi_station.h>
#include <esp_log.h>
#include <driver/i2c_master.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <driver/spi_common.h>
#include <driver/gpio.h>
#include <esp_timer.h>

#if defined(LCD_TYPE_ILI9341_SERIAL)
#include "esp_lcd_ili9341.h"
#endif

#if defined(LCD_TYPE_GC9A01_SERIAL)
#include "esp_lcd_gc9a01.h"
static const gc9a01_lcd_init_cmd_t gc9107_lcd_init_cmds[] = {
    //  {cmd, { data }, data_size, delay_ms}
    {0xfe, (uint8_t[]){0x00}, 0, 0},
    {0xef, (uint8_t[]){0x00}, 0, 0},
    {0xb0, (uint8_t[]){0xc0}, 1, 0},
    {0xb1, (uint8_t[]){0x80}, 1, 0},
    {0xb2, (uint8_t[]){0x27}, 1, 0},
    {0xb3, (uint8_t[]){0x13}, 1, 0},
    {0xb6, (uint8_t[]){0x19}, 1, 0},
    {0xb7, (uint8_t[]){0x05}, 1, 0},
    {0xac, (uint8_t[]){0xc8}, 1, 0},
    {0xab, (uint8_t[]){0x0f}, 1, 0},
    {0x3a, (uint8_t[]){0x05}, 1, 0},
    {0xb4, (uint8_t[]){0x04}, 1, 0},
    {0xa8, (uint8_t[]){0x08}, 1, 0},
    {0xb8, (uint8_t[]){0x08}, 1, 0},
    {0xea, (uint8_t[]){0x02}, 1, 0},
    {0xe8, (uint8_t[]){0x2A}, 1, 0},
    {0xe9, (uint8_t[]){0x47}, 1, 0},
    {0xe7, (uint8_t[]){0x5f}, 1, 0},
    {0xc6, (uint8_t[]){0x21}, 1, 0},
    {0xc7, (uint8_t[]){0x15}, 1, 0},
    {0xf0,
    (uint8_t[]){0x1D, 0x38, 0x09, 0x4D, 0x92, 0x2F, 0x35, 0x52, 0x1E, 0x0C,
                0x04, 0x12, 0x14, 0x1f},
    14, 0},
    {0xf1,
    (uint8_t[]){0x16, 0x40, 0x1C, 0x54, 0xA9, 0x2D, 0x2E, 0x56, 0x10, 0x0D,
                0x0C, 0x1A, 0x14, 0x1E},
    14, 0},
    {0xf4, (uint8_t[]){0x00, 0x00, 0xFF}, 3, 0},
    {0xba, (uint8_t[]){0xFF, 0xFF}, 2, 0},
};
#endif
 
#define TAG "CompactWifiBoardLCD"
#define LED_CONTROL_GPIO GPIO_NUM_48  // Đổi từ GPIO 20 (conflict với robot motor IN1) sang GPIO 48 (free pin)

class CompactWifiBoardLCD : public WifiBoard {
private:
 
    Button boot_button_;
    LcdDisplay* display_;

    void InitializeSpi() {
        spi_bus_config_t buscfg = {};
        buscfg.mosi_io_num = DISPLAY_MOSI_PIN;
        buscfg.miso_io_num = GPIO_NUM_NC;
        buscfg.sclk_io_num = DISPLAY_CLK_PIN;
        buscfg.quadwp_io_num = GPIO_NUM_NC;
        buscfg.quadhd_io_num = GPIO_NUM_NC;
        buscfg.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));
    }

    void InitializeLcdDisplay() {
        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_handle_t panel = nullptr;
        // 液晶屏控制IO初始化
        ESP_LOGD(TAG, "Install panel IO");
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = DISPLAY_SPI_MODE;
        io_config.pclk_hz = 40 * 1000 * 1000;  // 40MHz - restored original speed
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        // 初始化液晶屏驱动芯片
        ESP_LOGD(TAG, "Install LCD driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.rgb_ele_order = DISPLAY_RGB_ORDER;
        panel_config.bits_per_pixel = 16;
#if defined(LCD_TYPE_ILI9341_SERIAL)
        ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(panel_io, &panel_config, &panel));
#elif defined(LCD_TYPE_GC9A01_SERIAL)
        ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(panel_io, &panel_config, &panel));
        gc9a01_vendor_config_t gc9107_vendor_config = {
            .init_cmds = gc9107_lcd_init_cmds,
            .init_cmds_size = sizeof(gc9107_lcd_init_cmds) / sizeof(gc9a01_lcd_init_cmd_t),
        };        
#else
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));
#endif
        
        esp_lcd_panel_reset(panel);

        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);
#ifdef  LCD_TYPE_GC9A01_SERIAL
        panel_config.vendor_config = &gc9107_vendor_config;
#endif
        display_ = new SpiLcdDisplay(panel_io, panel,
                                    DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting && !WifiStation::GetInstance().IsConnected()) {
                ResetWifiConfiguration();
            }
            app.ToggleChatState();
        });
    }

    // InitializeLedGpio() removed - GPIO 20 now used for robot motor control (IN2)

    void InitializeRobotGpio() {
        // IMPORTANT: Initialize all robot GPIO pins to LOW immediately
        // This prevents floating pins from interfering with LCD/I2S/SPI
        ESP_LOGI(TAG, "Initializing robot GPIO pins to safe state...");
        
        gpio_config_t io_conf = {};
        io_conf.intr_type = GPIO_INTR_DISABLE;
        io_conf.mode = GPIO_MODE_OUTPUT;
        io_conf.pull_down_en = GPIO_PULLDOWN_ENABLE;
        io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
        
        // Set all motor control pins to OUTPUT LOW
        io_conf.pin_bit_mask = (1ULL << ROBOT_MOTOR_STBY_PIN) |  // GPIO 38 - STBY
                               (1ULL << ROBOT_MOTOR_PWA_PIN) |   // GPIO 39 - Motor A PWM
                               (1ULL << ROBOT_MOTOR_IN1_PIN) |   // GPIO 20 - Motor A IN1
                               (1ULL << ROBOT_MOTOR_IN2_PIN) |   // GPIO 19 - Motor A IN2
                               (1ULL << ROBOT_MOTOR_PWB_PIN) |   // GPIO 41 - Motor B PWM
                               (1ULL << ROBOT_MOTOR_IN3_PIN) |   // GPIO 42 - Motor B IN3
                               (1ULL << ROBOT_MOTOR_IN4_PIN);    // GPIO 1  - Motor B IN4
        gpio_config(&io_conf);
        
        // Set all to LOW immediately
        gpio_set_level(ROBOT_MOTOR_STBY_PIN, 0);  // STBY LOW = standby mode
        gpio_set_level(ROBOT_MOTOR_PWA_PIN, 0);
        gpio_set_level(ROBOT_MOTOR_IN1_PIN, 0);
        gpio_set_level(ROBOT_MOTOR_IN2_PIN, 0);
        gpio_set_level(ROBOT_MOTOR_PWB_PIN, 0);
        gpio_set_level(ROBOT_MOTOR_IN3_PIN, 0);
        gpio_set_level(ROBOT_MOTOR_IN4_PIN, 0);
        
        ESP_LOGI(TAG, "Robot GPIO pins initialized to LOW (safe state)");
    }

    void InitializeRobot() {
        robot_config_t robot_config = {
            .ultrasonic_trig_pin = ROBOT_ULTRASONIC_TRIG_PIN,
            .ultrasonic_echo_pin = ROBOT_ULTRASONIC_ECHO_PIN,
            .motor_stby_pin = ROBOT_MOTOR_STBY_PIN,
            .motor_ena_pin = ROBOT_MOTOR_PWA_PIN,
            .motor_in1_pin = ROBOT_MOTOR_IN1_PIN,
            .motor_in2_pin = ROBOT_MOTOR_IN2_PIN,
            .motor_enb_pin = ROBOT_MOTOR_PWB_PIN,
            .motor_in3_pin = ROBOT_MOTOR_IN3_PIN,
            .motor_in4_pin = ROBOT_MOTOR_IN4_PIN,
            .ir_left_pin = ROBOT_IR_LEFT_PIN,
            .ir_right_pin = ROBOT_IR_RIGHT_PIN,
            .safe_distance_cm = 12,         // Khoảng cách an toàn (cm)
            .motor_speed = 100,             // Tốc độ động cơ tối đa (0-255)
            .action_duration_ms = UINT32_MAX,  // Mặc định chạy mãi (will be overridden by robot_move_forward)
            .back_duration_ms = 800,        // Thời gian lùi khi tránh vật cản (ms)
            .turn_180_duration_ms = 800,    // Thời gian quay 180° (ms)
            .turn_command_duration_ms = 1000  // Thời gian quẹo trái/phải theo lệnh (ms)
        };

        esp_err_t ret = robot_control_init(&robot_config);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize robot control: %s", esp_err_to_name(ret));
            return;
        }

        // AUTONOMOUS MODE ENABLED - Uses 3 sensors: Ultrasonic + 2 IR sensors
        ESP_LOGI(TAG, "Starting autonomous robot task...");
        xTaskCreatePinnedToCore([](void *arg) {
            ESP_LOGI(TAG, "Robot update task started on Core 1");
            while (true) {
                robot_update();
                vTaskDelay(pdMS_TO_TICKS(200));  // 200ms update interval
            }
        }, "robot_task", 8192, NULL, 3, NULL, 1);  // Stack: 8KB, Priority: 3, Core: 1

        ESP_LOGI(TAG, "Robot control initialized successfully (AUTONOMOUS MODE ENABLED)");
    }

    void InitializeTools() {
        // NOTE: GPIO 20 now used for robot motor control (IN2), LED control disabled
        
        /* LED CONTROL DISABLED - GPIO 20 used for robot
        // XÓA LampController - không dùng nữa
        // static LampController lamp(LAMP_GPIO);
        
        // LED state management - using struct to bundle state together
        struct LedState {
            bool is_on;
            esp_timer_handle_t auto_off_timer;
        };
        static LedState* led_state = nullptr;
        
        // Initialize state if needed
        if (led_state == nullptr) {
            led_state = new LedState{false, nullptr};
            
            // Callback tự động tắt đèn sau 20 giây
            auto auto_off_callback = [](void* arg) {
                LedState* state = (LedState*)arg;
                gpio_set_level(LED_CONTROL_GPIO, 0);  // Tắt đèn
                state->is_on = false;
                ESP_LOGI(TAG, "LED auto turned OFF after 20s - GPIO 20 = LOW");
            };
            
            // Tạo timer (chưa start)
            esp_timer_create_args_t timer_args = {
                .callback = auto_off_callback,
                .arg = led_state,
                .dispatch_method = ESP_TIMER_TASK,
                .name = "led_auto_off",
                .skip_unhandled_events = false
            };
            esp_timer_create(&timer_args, &led_state->auto_off_timer);
        }
        
        // LED control tool with state management
        auto& mcp_server = McpServer::GetInstance();
        
        // Tool: Get LED status
        mcp_server.AddTool("self.led.get_status",
            "Lấy trạng thái hiện tại của đèn LED.\n"
            "Sử dụng tool này khi người dùng hỏi:\n"
            "- Đèn đang bật hay tắt?\n"
            "- Đèn có sáng không?\n"
            "- Đèn đang sáng hay đang tắt?\n"
            "- Kiểm tra trạng thái đèn",
            PropertyList(),
            [](const PropertyList& properties) -> ReturnValue {
                cJSON* json = cJSON_CreateObject();
                cJSON_AddBoolToObject(json, "is_on", led_state->is_on);
                cJSON_AddStringToObject(json, "message", 
                    led_state->is_on ? "Đèn đang sáng" : "Đèn đang tắt");
                ESP_LOGI(TAG, "LED get_status called: is_on=%d", led_state->is_on);
                return json;
            });
        
        // Tool: Control LED on GPIO 20 with auto-off
        mcp_server.AddTool("self.led.control",
            "Bật hoặc tắt đèn LED. KHÔNG kiểm tra trạng thái trước, chỉ thực hiện lệnh.\n"
            "Sử dụng tool này khi người dùng yêu cầu:\n"
            "- Bật đèn / Mở đèn / Bật đèn lên\n"
            "- Tắt đèn / Tắt đèn đi\n"
            "- Cho đèn sáng lên\n"
            "- Tắt hết đèn\n"
            "Đèn sẽ tự động tắt sau 30 giây khi được bật.",
            PropertyList({
                Property("set_on", kPropertyTypeBoolean)
            }),
            [](const PropertyList& properties) -> ReturnValue {
                bool set_on = properties["set_on"].value<bool>();
                
                // Dừng timer cũ nếu đang chạy
                if (esp_timer_is_active(led_state->auto_off_timer)) {
                    esp_timer_stop(led_state->auto_off_timer);
                }
                
                // Điều khiển GPIO 20: HIGH (1) = bật, LOW (0) = tắt
                if (set_on) {
                    gpio_set_level(LED_CONTROL_GPIO, 1);  // Lên HIGH
                    led_state->is_on = true;

                    // Bật timer tự động tắt sau 30 giây (30,000,000 microseconds)
                    esp_timer_start_once(led_state->auto_off_timer, 30 * 1000000);
                    ESP_LOGI(TAG, "LED turned ON - GPIO 20 = HIGH (auto-off in 20s)");
                } else {
                    gpio_set_level(LED_CONTROL_GPIO, 0);  // Xuống LOW
                    led_state->is_on = false;
                    ESP_LOGI(TAG, "LED turned OFF - GPIO 20 = LOW");
                }
                
                // Simple JSON response
                cJSON* json = cJSON_CreateObject();
                cJSON_AddBoolToObject(json, "success", true);
                cJSON_AddBoolToObject(json, "is_on", led_state->is_on);
                cJSON_AddStringToObject(json, "message", 
                    set_on ? "Đèn đã được bật (tự tắt sau 20s)" : "Đèn đã được tắt");
                
                return json;
            });
        */ // END LED CONTROL DISABLED

        auto& mcp_server = McpServer::GetInstance();
        
        // ===== ROBOT CONTROL TOOLS =====
        
        // Tool: Move robot forward
        mcp_server.AddTool("self.robot.move_forward",
            "Di chuyển robot tiến lên phía trước.\n"
            "Sử dụng tool này khi người dùng yêu cầu:\n"
            "- 'Đi tới' / 'Chạy tới' / 'Tiến lên' → Chạy MÃI (không có thời gian) → duration_seconds = 0\n"
            "- 'Chạy trong 5 giây' / 'Đi tới 10 giây' → Chạy có thời gian → duration_seconds = giá trị cụ thể\n"
            "Robot sẽ tự động tránh vật cản trong quá trình di chuyển.\n"
            "LƯU Ý: Nếu user KHÔNG nói rõ thời gian, phải set duration_seconds = 0 để chạy mãi.",
            PropertyList({
                Property("duration_seconds", kPropertyTypeInteger)
            }),
            [](const PropertyList& properties) -> ReturnValue {
                // Check if duration_seconds is provided, default to 0 (infinite)
                int duration_sec = 0;
                try {
                    duration_sec = properties["duration_seconds"].value<int>();
                } catch (...) {
                    // Parameter not provided or invalid, use default (0 = infinite)
                    duration_sec = 0;
                }
                
                esp_err_t ret = robot_move_forward(duration_sec * 1000);
                
                cJSON* json = cJSON_CreateObject();
                cJSON_AddBoolToObject(json, "success", ret == ESP_OK);
                if (ret == ESP_OK) {
                    if (duration_sec == 0) {
                        cJSON_AddStringToObject(json, "message", "Robot đang chạy tới, nói 'dừng lại' để dừng nha!");
                        ESP_LOGI(TAG, "Robot moving forward FOREVER (until stop command)");
                    } else {
                        cJSON_AddStringToObject(json, "message", 
                            ("Robot đang chạy trong " + std::to_string(duration_sec) + " giây").c_str());
                        ESP_LOGI(TAG, "Robot moving forward for %d seconds", duration_sec);
                    }
                } else {
                    cJSON_AddStringToObject(json, "error", "Không thể khởi động robot");
                }
                return json;
            });
        
        // Tool: Stop robot
        mcp_server.AddTool("self.robot.stop",
            "Dừng robot ngay lập tức.\n"
            "Sử dụng tool này khi người dùng yêu cầu:\n"
            "- Dừng lại / Stop\n"
            "- Đứng yên / Ngừng di chuyển\n"
            "- Thôi đi / Đừng đi nữa",
            PropertyList(),
            [](const PropertyList& properties) -> ReturnValue {
                esp_err_t ret = robot_stop();
                
                cJSON* json = cJSON_CreateObject();
                cJSON_AddBoolToObject(json, "success", ret == ESP_OK);
                if (ret == ESP_OK) {
                    cJSON_AddStringToObject(json, "message", "Robot đã dừng");
                    ESP_LOGI(TAG, "Robot stopped");
                } else {
                    cJSON_AddStringToObject(json, "error", "Không thể dừng robot");
                }
                return json;
            });
        
        // Tool: Turn robot left
        mcp_server.AddTool("self.robot.turn_left",
            "Quẹo robot sang trái.\n"
            "Sử dụng tool này khi người dùng yêu cầu:\n"
            "- Rẽ trái / Quẹo trái / Quay trái\n"
            "- Sang trái / Đi sang trái",
            PropertyList({
                Property("resume_forward", kPropertyTypeBoolean)
            }),
            [](const PropertyList& properties) -> ReturnValue {
                bool resume = properties["resume_forward"].value<bool>();
                
                esp_err_t ret = robot_turn_left(1000, resume);
                
                cJSON* json = cJSON_CreateObject();
                cJSON_AddBoolToObject(json, "success", ret == ESP_OK);
                if (ret == ESP_OK) {
                    cJSON_AddStringToObject(json, "message", 
                        resume ? "Robot quẹo trái, sau đó tiếp tục tiến" : "Robot quẹo trái");
                    ESP_LOGI(TAG, "Robot turning left, resume=%d", resume);
                } else {
                    cJSON_AddStringToObject(json, "error", "Không thể quẹo trái");
                }
                return json;
            });
        
        // Tool: Turn robot right
        mcp_server.AddTool("self.robot.turn_right",
            "Quẹo robot sang phải.\n"
            "Sử dụng tool này khi người dùng yêu cầu:\n"
            "- Rẽ phải / Quẹo phải / Quay phải\n"
            "- Sang phải / Đi sang phải",
            PropertyList({
                Property("resume_forward", kPropertyTypeBoolean)
            }),
            [](const PropertyList& properties) -> ReturnValue {
                ESP_LOGI(TAG, "MCP Tool: self.robot.turn_right called");
                
                bool resume = properties["resume_forward"].value<bool>();
                ESP_LOGI(TAG, "MCP Tool: resume_forward = %d", resume);
                
                ESP_LOGI(TAG, "MCP Tool: Calling robot_turn_right(1000, %d)...", resume);
                esp_err_t ret = robot_turn_right(1000, resume);
                ESP_LOGI(TAG, "MCP Tool: robot_turn_right returned: %d (ESP_OK=%d)", ret, ESP_OK);
                
                cJSON* json = cJSON_CreateObject();
                cJSON_AddBoolToObject(json, "success", ret == ESP_OK);
                if (ret == ESP_OK) {
                    cJSON_AddStringToObject(json, "message", 
                        resume ? "Robot quẹo phải, sau đó tiếp tục tiến" : "Robot quẹo phải");
                    ESP_LOGI(TAG, "Robot turning right SUCCESS, resume=%d", resume);
                } else {
                    cJSON_AddStringToObject(json, "error", "Không thể quẹo phải");
                    ESP_LOGE(TAG, "Robot turning right FAILED with error code: %d", ret);
                }
                return json;
            });
        
        // Tool: Get robot status
        mcp_server.AddTool("self.robot.get_status",
            "Lấy trạng thái hiện tại của robot và các cảm biến.\n"
            "Sử dụng tool này khi người dùng hỏi:\n"
            "- Robot đang làm gì?\n"
            "- Có vật cản không?\n"
            "- Khoảng cách phía trước bao xa?\n"
            "- Kiểm tra trạng thái robot",
            PropertyList(),
            [](const PropertyList& properties) -> ReturnValue {
                robot_state_t state = robot_get_state();
                int distance = robot_get_distance();
                bool ir_left = robot_get_ir_left();
                bool ir_right = robot_get_ir_right();
                
                const char* state_str;
                switch (state) {
                    case ROBOT_STATE_IDLE: state_str = "Dừng"; break;
                    case ROBOT_STATE_MOVING_FORWARD: state_str = "Đang tiến"; break;
                    case ROBOT_STATE_AVOIDING_BACK: state_str = "Đang lùi tránh vật cản"; break;
                    case ROBOT_STATE_AVOIDING_TURN: state_str = "Đang quay tránh vật cản"; break;
                    case ROBOT_STATE_TURNING_LEFT: state_str = "Đang quẹo trái"; break;
                    case ROBOT_STATE_TURNING_RIGHT: state_str = "Đang quẹo phải"; break;
                    default: state_str = "Không xác định"; break;
                }
                
                cJSON* json = cJSON_CreateObject();
                cJSON_AddStringToObject(json, "state", state_str);
                cJSON_AddNumberToObject(json, "distance_cm", distance);
                cJSON_AddBoolToObject(json, "obstacle_left", ir_left);
                cJSON_AddBoolToObject(json, "obstacle_right", ir_right);
                
                char message[256];
                snprintf(message, sizeof(message), 
                    "Trạng thái: %s, Khoảng cách: %dcm, Trái: %s, Phải: %s",
                    state_str, distance, 
                    ir_left ? "Có vật cản" : "Trống",
                    ir_right ? "Có vật cản" : "Trống");
                cJSON_AddStringToObject(json, "message", message);
                
                ESP_LOGI(TAG, "Robot status: %s", message);
                return json;
            });
    }

public:
    CompactWifiBoardLCD() :
        boot_button_(BOOT_BUTTON_GPIO) {
        // ====================================================================
        // FINAL: LCD CS + Backlight removed, RST restored
        // LCD: 5 GPIO (21,40,45,47 + CS→GND hardware), Backlight→3.3V (always 100%)
        // Robot: 11 GPIO (17,18,19,20,38,39,41,42,1,2,8) - IN3 now on GPIO 42
        // ====================================================================
        InitializeSpi();
        InitializeLcdDisplay();
        InitializeButtons();
        InitializeRobot();    // ENABLED - Full robot with RST control
        InitializeTools();
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            GetBacklight()->RestoreBrightness();
        }
        
    }

    virtual Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    virtual AudioCodec* GetAudioCodec() override {
#ifdef AUDIO_I2S_METHOD_SIMPLEX
        static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
#else
        static NoAudioCodecDuplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN);
#endif
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }

    virtual Backlight* GetBacklight() override {
        if (DISPLAY_BACKLIGHT_PIN != GPIO_NUM_NC) {
            static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
            return &backlight;
        }
        return nullptr;
    }
};

DECLARE_BOARD(CompactWifiBoardLCD);
