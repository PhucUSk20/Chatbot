# HƯỚNG DẪN TEST IR SENSORS

## Cách 1: Test nhanh (Sửa main.cc tạm thời)

1. Mở file `main/main.cc`
2. Thêm include ở đầu file:
```cpp
#include "test_ir_sensors.h"
```

3. Sửa hàm `app_main()`:
```cpp
extern "C" void app_main(void)
{
    // Init cơ bản
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }
    
    // COMMENT dòng này:
    // auto &app = Application::GetInstance();
    // app.Start();
    
    // THÊM dòng này:
    test_ir_sensors();  // Test IR mãi mãi
}
```

4. Build và flash:
```bash
idf.py build flash monitor
```

## Cách 2: Chạy song song với app chính

Trong `app_main()`, sau khi init:
```cpp
// Start IR test task in background
start_ir_test_task();

// Run main application
auto &app = Application::GetInstance();
app.Start();
```

## Cách 3: Tạo component riêng (không sửa code gốc)

Copy file `main_ir_test.cc.example` → `main_ir_test.cc` rồi build riêng.

---

## Output log mẫu:

```
I (1234) IR_TEST: =================================
I (1234) IR_TEST: IR SENSORS TEST PROGRAM
I (1234) IR_TEST: =================================
I (1234) IR_TEST: IR Left Pin:  GPIO 2
I (1234) IR_TEST: IR Right Pin: GPIO 8
I (1456) IR_TEST: [#0001] IR_Left=0 (raw=0) 🟢 CLEAR | IR_Right=0 (raw=0) 🟢 CLEAR
I (1656) IR_TEST: [#0002] IR_Left=1 (raw=1) 🔴 OBSTACLE | IR_Right=0 (raw=0) 🟢 CLEAR
W (1656) IR_TEST: >>> LEFT SENSOR: OBSTACLE DETECTED! <<<
```

## Kiểm tra phần cứng:

- GPIO 2 → IR Left OUT
- GPIO 8 → IR Right OUT
- VCC → 3.3V hoặc 5V
- GND → GND

Logic: 0 = CLEAR, 1 = OBSTACLE (vật cản phát hiện)

Điều chỉnh độ nhạy bằng chiết áp trên module IR.
