#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

// GPIO pins for IR sensors from config.h
#define IR_LEFT_PIN  GPIO_NUM_2
#define IR_RIGHT_PIN GPIO_NUM_8

static const char *TAG = "IR_TEST";

// Read IR sensor with debouncing
static int read_ir_stable(gpio_num_t pin) {
    const int samples = 5;
    int count = 0;
    
    for (int i = 0; i < samples; i++) {
        count += gpio_get_level(pin);
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    
    // Return 1 if majority of samples are HIGH (obstacle detected)
    return (count >= 3) ? 1 : 0;
}

extern "C" void test_ir_sensors(void) {
    ESP_LOGI(TAG, "=================================");
    ESP_LOGI(TAG, "IR SENSORS TEST PROGRAM");
    ESP_LOGI(TAG, "=================================");
    ESP_LOGI(TAG, "IR Left Pin:  GPIO %d", IR_LEFT_PIN);
    ESP_LOGI(TAG, "IR Right Pin: GPIO %d", IR_RIGHT_PIN);
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "IR Sensor Logic:");
    ESP_LOGI(TAG, "  0 = CLEAR (no obstacle)");
    ESP_LOGI(TAG, "  1 = OBSTACLE (detected)");
    ESP_LOGI(TAG, "");
    
    // Configure GPIO pins as INPUT
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << IR_LEFT_PIN) | (1ULL << IR_RIGHT_PIN);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);
    
    ESP_LOGI(TAG, "GPIO configured, starting continuous read...");
    ESP_LOGI(TAG, "Press Ctrl+C to stop");
    ESP_LOGI(TAG, "=================================");
    
    int loop_count = 0;
    int left_prev = -1;
    int right_prev = -1;
    
    while (true) {
        // Read both sensors with debouncing
        int ir_left = read_ir_stable(IR_LEFT_PIN);
        int ir_right = read_ir_stable(IR_RIGHT_PIN);
        
        // Read raw values (no debouncing) for comparison
        int ir_left_raw = gpio_get_level(IR_LEFT_PIN);
        int ir_right_raw = gpio_get_level(IR_RIGHT_PIN);
        
        // Print detailed info every cycle
        ESP_LOGI(TAG, "[#%04d] IR_Left=%d (raw=%d) %s | IR_Right=%d (raw=%d) %s", 
                 loop_count,
                 ir_left, ir_left_raw, 
                 ir_left ? " OBSTACLE" : " CLEAR",
                 ir_right, ir_right_raw,
                 ir_right ? " OBSTACLE" : " CLEAR");
        
        // Print state change events
        if (ir_left != left_prev && left_prev != -1) {
            if (ir_left == 1) {
                ESP_LOGW(TAG, ">>> LEFT SENSOR: OBSTACLE DETECTED! <<<");
            } else {
                ESP_LOGI(TAG, ">>> LEFT SENSOR: Obstacle cleared");
            }
        }
        
        if (ir_right != right_prev && right_prev != -1) {
            if (ir_right == 1) {
                ESP_LOGW(TAG, ">>> RIGHT SENSOR: OBSTACLE DETECTED! <<<");
            } else {
                ESP_LOGI(TAG, ">>> RIGHT SENSOR: Obstacle cleared");
            }
        }
        
        // Both sensors triggered
        if (ir_left == 1 && ir_right == 1) {
            ESP_LOGE(TAG, "!!! BOTH SENSORS TRIGGERED - FRONT OBSTACLE !!!");
        }
        
        left_prev = ir_left;
        right_prev = ir_right;
        loop_count++;
        
        // Delay 200ms between reads (5 times per second)
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

// Alternative: Create FreeRTOS task for continuous monitoring
extern "C" void start_ir_test_task(void) {
    xTaskCreate([](void* arg) {
        test_ir_sensors();
    }, "ir_test", 4096, NULL, 5, NULL);
}
