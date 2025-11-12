#include "robot_control.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_timer.h"
#include "esp_log.h"

static const char *TAG = "robot_control";

// Configuration
static robot_config_t s_config;
static bool s_initialized = false;

// State variables
static robot_state_t s_current_state = ROBOT_STATE_IDLE;
static uint64_t s_action_start_time = 0;
static uint64_t s_turn_start_time = 0;
static uint64_t s_phase_start_time = 0;
static bool s_is_moving_forward = false;
static bool s_was_moving_forward = false;

// Auto-stop timer for voice commands
static esp_timer_handle_t s_auto_stop_timer = NULL;

// PWM configuration
#define LEDC_TIMER              LEDC_TIMER_0
#define LEDC_MODE               LEDC_LOW_SPEED_MODE
#define LEDC_DUTY_RES           LEDC_TIMER_8_BIT
#define LEDC_FREQUENCY          (5000)
#define LEDC_CHANNEL_ENA        LEDC_CHANNEL_0
#define LEDC_CHANNEL_ENB        LEDC_CHANNEL_1

// Helper functions
static uint64_t get_millis(void) {
    return esp_timer_get_time() / 1000ULL;
}

static void motor_pwm_init(void) {
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_MODE,
        .timer_num        = LEDC_TIMER,
        .duty_resolution  = LEDC_DUTY_RES,
        .freq_hz          = LEDC_FREQUENCY,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    ledc_channel_config_t ledc_channel_ena = {
        .speed_mode     = LEDC_MODE,
        .channel        = LEDC_CHANNEL_ENA,
        .timer_sel      = LEDC_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = s_config.motor_ena_pin,
        .duty           = 0,
        .hpoint         = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel_ena));

    ledc_channel_config_t ledc_channel_enb = {
        .speed_mode     = LEDC_MODE,
        .channel        = LEDC_CHANNEL_ENB,
        .timer_sel      = LEDC_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = s_config.motor_enb_pin,
        .duty           = 0,
        .hpoint         = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel_enb));
}

static void move_forward_internal(void) {
    ESP_LOGI(TAG, "=== MOVE FORWARD START ===");
    ESP_LOGI(TAG, "Config: STBY=%d, ENA=%d, ENB=%d, IN1=%d, IN2=%d, IN3=%d, IN4=%d",
             s_config.motor_stby_pin, s_config.motor_ena_pin, s_config.motor_enb_pin,
             s_config.motor_in1_pin, s_config.motor_in2_pin, s_config.motor_in3_pin, s_config.motor_in4_pin);
    
    ESP_LOGI(TAG, "Step 1: Enable STBY (GPIO %d) = 1", s_config.motor_stby_pin);
    gpio_set_level(s_config.motor_stby_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(10)); // Wait for STBY to stabilize
    
    // Motor A: Reversed to go forward (IN1=1, IN2=0)
    // Motor B: Forward (IN3=1, IN4=0)
    ESP_LOGI(TAG, "Step 2: Set direction - Motor A (IN1=1, IN2=0), Motor B (IN3=1, IN4=0)");
    gpio_set_level(s_config.motor_in1_pin, 1);     // Tiến
    gpio_set_level(s_config.motor_in2_pin, 0);
    gpio_set_level(s_config.motor_in3_pin, 1);     // lùi
    gpio_set_level(s_config.motor_in4_pin, 0);
    
    // Verify GPIO levels
    ESP_LOGI(TAG, "Step 3: Verify GPIO levels - STBY=%d, IN1=%d, IN2=%d, IN3=%d, IN4=%d",
             gpio_get_level(s_config.motor_stby_pin),
             gpio_get_level(s_config.motor_in1_pin),
             gpio_get_level(s_config.motor_in2_pin),
             gpio_get_level(s_config.motor_in3_pin),
             gpio_get_level(s_config.motor_in4_pin));
    
    // Motor A (left wheel) runs 20 units faster to compensate for mechanical difference
    uint32_t duty_a = s_config.motor_speed + 20;
    uint32_t duty_b = s_config.motor_speed;
    
    // Clamp duty_a to max 255
    if (duty_a > 255) duty_a = 255;
    
    ESP_LOGI(TAG, "Step 4: Set PWM duty - Motor A (left)=%lu, Motor B (right)=%lu", duty_a, duty_b);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENA, duty_a);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENB, duty_b);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENA);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
    
    // Get actual duty from hardware
    uint32_t actual_duty_a = ledc_get_duty(LEDC_MODE, LEDC_CHANNEL_ENA);
    uint32_t actual_duty_b = ledc_get_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
    ESP_LOGI(TAG, "Step 5: PWM readback - Motor A duty=%lu, Motor B duty=%lu", actual_duty_a, actual_duty_b);
    
    ESP_LOGI(TAG, "=== MOVE FORWARD COMPLETE ===");
}

static void move_backward_internal(void) {
    gpio_set_level(s_config.motor_stby_pin, 1);
    // Motor A: Backward - reverse of forward (IN1=0, IN2=1)
    // Motor B: Backward (IN3=0, IN4=1)
    gpio_set_level(s_config.motor_in1_pin, 0);
    gpio_set_level(s_config.motor_in2_pin, 1);
    gpio_set_level(s_config.motor_in3_pin, 0);
    gpio_set_level(s_config.motor_in4_pin, 1);
    
    // Motor A (left) runs 20 units faster
    uint32_t duty_a = s_config.motor_speed + 20;
    uint32_t duty_b = s_config.motor_speed;
    if (duty_a > 255) duty_a = 255;
    
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENA, duty_a);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENB, duty_b);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENA);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
}

static void turn_left_internal(void) {
    gpio_set_level(s_config.motor_stby_pin, 1);
    // Motor A: Backward, Motor B: Forward → Turn left
    // Motor A should run BACKWARD, Motor B should run FORWARD to pivot left
    gpio_set_level(s_config.motor_in1_pin, 0); // A IN1 = 0
    gpio_set_level(s_config.motor_in2_pin, 1); // A IN2 = 1
    gpio_set_level(s_config.motor_in3_pin, 1); // B IN3 = 1
    gpio_set_level(s_config.motor_in4_pin, 0); // B IN4 = 0
    
    // Motor A (left) runs 20 units faster
    uint32_t duty_a = s_config.motor_speed + 20;
    uint32_t duty_b = s_config.motor_speed;
    if (duty_a > 255) duty_a = 255;
    
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENA, duty_a);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENB, duty_b);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENA);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
}

static void turn_right_internal(void) {
    ESP_LOGI(TAG, "turn_right_internal: Setting STBY=1");
    gpio_set_level(s_config.motor_stby_pin, 1);
    
    ESP_LOGI(TAG, "turn_right_internal: Setting IN1=1, IN2=0, IN3=0, IN4=1");
    gpio_set_level(s_config.motor_in1_pin, 1);
    gpio_set_level(s_config.motor_in2_pin, 0);
    gpio_set_level(s_config.motor_in3_pin, 0);
    gpio_set_level(s_config.motor_in4_pin, 1);
    
    // Motor A (left) runs 20 units faster
    uint32_t duty_a = s_config.motor_speed + 20;
    uint32_t duty_b = s_config.motor_speed;
    if (duty_a > 255) duty_a = 255;
    
    ESP_LOGI(TAG, "turn_right_internal: Setting PWM - Motor A=%lu, Motor B=%lu", duty_a, duty_b);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENA, duty_a);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENB, duty_b);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENA);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
    ESP_LOGI(TAG, "turn_right_internal: DONE");
}

static void stop_motors_internal(void) {
    gpio_set_level(s_config.motor_stby_pin, 0);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENA, 0);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_ENB, 0);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENA);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_ENB);
}

static int read_ir_stable(gpio_num_t pin) {
    const int samples = 2;
    const int stable_threshold = 2;
    int count = 0;
    
    for (int i = 0; i < samples; i++) {
        count += gpio_get_level(pin);
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    
    return (count >= stable_threshold) ? 1 : 0;
}

static int get_distance_internal(void) {
    gpio_set_level(s_config.ultrasonic_trig_pin, 0);
    esp_rom_delay_us(2);
    gpio_set_level(s_config.ultrasonic_trig_pin, 1);
    esp_rom_delay_us(10);
    gpio_set_level(s_config.ultrasonic_trig_pin, 0);
    
    // Wait for echo
    uint64_t start = esp_timer_get_time();
    while (gpio_get_level(s_config.ultrasonic_echo_pin) == 0) {
        if (esp_timer_get_time() - start > 10000) {
            return -1; // Timeout
        }
    }
    
    uint64_t pulse_start = esp_timer_get_time();
    while (gpio_get_level(s_config.ultrasonic_echo_pin) == 1) {
        if (esp_timer_get_time() - pulse_start > 50000) {
            return -1; // Timeout
        }
    }
    
    uint64_t pulse_end = esp_timer_get_time();
    unsigned long duration = pulse_end - pulse_start;
    
    if (duration == 0) return -1;
    
    int distance = (duration * 0.034) / 2;
    return (distance >= 2 && distance <= 400) ? distance : -1;
}

// Public API
esp_err_t robot_control_init(const robot_config_t *config) {
    ESP_LOGI(TAG, "robot_control_init called");
    
    if (s_initialized) {
        ESP_LOGW(TAG, "Already initialized, returning error");
        return ESP_ERR_INVALID_STATE;
    }
    
    if (config == NULL) {
        ESP_LOGE(TAG, "Config is NULL!");
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "Copying config - TRIG=%d, ECHO=%d, STBY=%d, ENA=%d, IN1=%d, IN2=%d, ENB=%d, IN3=%d, IN4=%d, IR_L=%d, IR_R=%d",
        config->ultrasonic_trig_pin, config->ultrasonic_echo_pin,
        config->motor_stby_pin, config->motor_ena_pin,
        config->motor_in1_pin, config->motor_in2_pin,
        config->motor_enb_pin, config->motor_in3_pin, config->motor_in4_pin,
        config->ir_left_pin, config->ir_right_pin);
    
    memcpy(&s_config, config, sizeof(robot_config_t));
    
    ESP_LOGI(TAG, "Configuring GPIO pins...");
    
    // Configure GPIO pins
    gpio_config_t io_conf = {};
    
    // Ultrasonic
    ESP_LOGI(TAG, "Configuring ultrasonic TRIG pin %d as OUTPUT", s_config.ultrasonic_trig_pin);
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << s_config.ultrasonic_trig_pin);
    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);
    
    ESP_LOGI(TAG, "Configuring ultrasonic ECHO pin %d as INPUT", s_config.ultrasonic_echo_pin);
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << s_config.ultrasonic_echo_pin);
    gpio_config(&io_conf);
    
    // Motor pins
    ESP_LOGI(TAG, "Configuring motor control pins as OUTPUT");
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << s_config.motor_stby_pin) |
                           (1ULL << s_config.motor_in1_pin) |
                           (1ULL << s_config.motor_in2_pin) |
                           (1ULL << s_config.motor_in3_pin) |
                           (1ULL << s_config.motor_in4_pin);
    gpio_config(&io_conf);
    ESP_LOGI(TAG, "Motor GPIO configured: STBY=%d, IN1=%d, IN2=%d, IN3=%d, IN4=%d",
        s_config.motor_stby_pin, s_config.motor_in1_pin, s_config.motor_in2_pin,
        s_config.motor_in3_pin, s_config.motor_in4_pin);
    
    // IR sensors (skip if GPIO_NUM_NC)
    if (s_config.ir_left_pin != GPIO_NUM_NC && s_config.ir_right_pin != GPIO_NUM_NC) {
        ESP_LOGI(TAG, "Configuring IR sensor pins %d, %d as INPUT", s_config.ir_left_pin, s_config.ir_right_pin);
        io_conf.mode = GPIO_MODE_INPUT;
        io_conf.pin_bit_mask = (1ULL << s_config.ir_left_pin) | (1ULL << s_config.ir_right_pin);
        gpio_config(&io_conf);
    } else {
        ESP_LOGW(TAG, "IR sensors disabled (pins not configured)");
    }
    
    // Initialize PWM for motors
    ESP_LOGI(TAG, "Initializing PWM for motor control...");
    motor_pwm_init();
    ESP_LOGI(TAG, "PWM initialized - ENA pin=%d, ENB pin=%d", s_config.motor_ena_pin, s_config.motor_enb_pin);
    
    // Initialize state
    s_current_state = ROBOT_STATE_IDLE;
    s_is_moving_forward = false;
    s_was_moving_forward = false;
    
    s_initialized = true;
    ESP_LOGI(TAG, "Robot control initialized successfully!");
    
    return ESP_OK;
}

void robot_control_deinit(void) {
    if (!s_initialized) return;
    
    stop_motors_internal();
    s_initialized = false;
    ESP_LOGI(TAG, "Robot control deinitialized");
}

robot_state_t robot_get_state(void) {
    return s_current_state;
}

esp_err_t robot_move_forward(unsigned long duration_ms) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    
    s_current_state = ROBOT_STATE_MOVING_FORWARD;
    s_action_start_time = get_millis();
    s_was_moving_forward = true;
    s_is_moving_forward = true;
    
    // Update action_duration based on parameter
    if (duration_ms == 0) {
        // Duration = 0 means run forever (until stop command)
        s_config.action_duration_ms = UINT32_MAX;  // ~49 days
        ESP_LOGI(TAG, "Moving forward FOREVER (until stop command)");
    } else {
        // Run for specific duration
        s_config.action_duration_ms = duration_ms;
        ESP_LOGI(TAG, "Moving forward for %lu ms", duration_ms);
    }
    
    move_forward_internal();
    return ESP_OK;
}

esp_err_t robot_stop(void) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    
    s_current_state = ROBOT_STATE_IDLE;
    s_was_moving_forward = false;
    s_is_moving_forward = false;
    stop_motors_internal();
    
    ESP_LOGI(TAG, "Robot stopped");
    return ESP_OK;
}

esp_err_t robot_turn_left(unsigned long duration_ms, bool resume_forward) {
    if (!s_initialized) return ESP_ERR_INVALID_STATE;
    
    s_was_moving_forward = resume_forward;
    s_current_state = ROBOT_STATE_TURNING_LEFT;
    s_turn_start_time = get_millis();
    s_is_moving_forward = false;
    turn_left_internal();
    
    ESP_LOGI(TAG, "Turning left for %lu ms, resume: %d", duration_ms, resume_forward);
    return ESP_OK;
}

esp_err_t robot_turn_right(unsigned long duration_ms, bool resume_forward) {
    ESP_LOGI(TAG, "robot_turn_right called: duration=%lu, resume=%d", duration_ms, resume_forward);
    
    if (!s_initialized) {
        ESP_LOGE(TAG, "robot_turn_right FAILED: Robot not initialized!");
        return ESP_ERR_INVALID_STATE;
    }
    
    ESP_LOGI(TAG, "Robot initialized OK, setting state to TURNING_RIGHT");
    s_was_moving_forward = resume_forward;
    s_current_state = ROBOT_STATE_TURNING_RIGHT;
    s_turn_start_time = get_millis();
    s_is_moving_forward = false;
    
    ESP_LOGI(TAG, "Calling turn_right_internal()...");
    turn_right_internal();
    
    ESP_LOGI(TAG, "Turning right for %lu ms, resume: %d - SUCCESS", duration_ms, resume_forward);
    return ESP_OK;
}

int robot_get_distance(void) {
    if (!s_initialized) return -1;
    int distance = get_distance_internal();
    // Debug log every 10 reads (reduce spam)
    static int log_counter = 0;
    if (++log_counter >= 10) {
        ESP_LOGI(TAG, "Ultrasonic distance: %d cm", distance);
        log_counter = 0;
    }
    return distance;
}

bool robot_get_ir_left(void) {
    if (!s_initialized) return false;
    if (s_config.ir_left_pin == GPIO_NUM_NC) return false;  // IR disabled
    return read_ir_stable(s_config.ir_left_pin) == 1;
}

bool robot_get_ir_right(void) {
    if (!s_initialized) return false;
    if (s_config.ir_right_pin == GPIO_NUM_NC) return false;  // IR disabled
    return read_ir_stable(s_config.ir_right_pin) == 1;
}

void robot_update(void) {
    if (!s_initialized) return;
    
    uint64_t now = get_millis();
    int dist = get_distance_internal();
    // IR sensors - return 0 (no obstacle) if disabled
    int irL = (s_config.ir_left_pin == GPIO_NUM_NC) ? 0 : read_ir_stable(s_config.ir_left_pin);
    int irR = (s_config.ir_right_pin == GPIO_NUM_NC) ? 0 : read_ir_stable(s_config.ir_right_pin);
    
    // State machine logic
    if (s_current_state == ROBOT_STATE_MOVING_FORWARD && 
        now - s_action_start_time >= s_config.action_duration_ms) {
        s_current_state = ROBOT_STATE_IDLE;
        s_was_moving_forward = false;
        s_is_moving_forward = false;
        stop_motors_internal();
        ESP_LOGI(TAG, "Action duration expired, stopping");
        return;
    }
    
    if (s_current_state == ROBOT_STATE_MOVING_FORWARD) {
        if ((dist > 0 && dist < s_config.safe_distance_cm) || irL == 1 || irR == 1) {
            s_current_state = ROBOT_STATE_AVOIDING_BACK;
            s_phase_start_time = now;
            s_is_moving_forward = false;
            move_backward_internal();
            ESP_LOGI(TAG, "Obstacle detected, backing up");
        } else if (!s_is_moving_forward) {
            s_is_moving_forward = true;
            move_forward_internal();
        }
    }
    else if (s_current_state == ROBOT_STATE_AVOIDING_BACK && 
             now - s_phase_start_time >= s_config.back_duration_ms) {
        s_current_state = ROBOT_STATE_AVOIDING_TURN;
        s_phase_start_time = now;
        turn_left_internal();
        ESP_LOGI(TAG, "Turning 180 degrees");
    }
    else if (s_current_state == ROBOT_STATE_AVOIDING_TURN && 
             now - s_phase_start_time >= s_config.turn_180_duration_ms) {
        s_current_state = ROBOT_STATE_MOVING_FORWARD;
        s_action_start_time += (s_config.back_duration_ms + s_config.turn_180_duration_ms);
        if (s_action_start_time > now) s_action_start_time = now;
        s_is_moving_forward = true;
        move_forward_internal();
        ESP_LOGI(TAG, "Resuming forward movement");
    }
    else if ((s_current_state == ROBOT_STATE_TURNING_LEFT || 
              s_current_state == ROBOT_STATE_TURNING_RIGHT) && 
             now - s_turn_start_time >= s_config.turn_command_duration_ms) {
        if (s_was_moving_forward) {
            s_current_state = ROBOT_STATE_MOVING_FORWARD;
            s_action_start_time = now;
            s_is_moving_forward = true;
            move_forward_internal();
            ESP_LOGI(TAG, "Turn complete, resuming forward");
        } else {
            s_current_state = ROBOT_STATE_IDLE;
            s_is_moving_forward = false;
            stop_motors_internal();
            ESP_LOGI(TAG, "Turn complete, stopping");
        }
    }
}