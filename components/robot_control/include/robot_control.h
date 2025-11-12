#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "driver/gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

// Robot states
typedef enum {
    ROBOT_STATE_IDLE,
    ROBOT_STATE_MOVING_FORWARD,
    ROBOT_STATE_AVOIDING_BACK,
    ROBOT_STATE_AVOIDING_TURN,
    ROBOT_STATE_TURNING_LEFT,
    ROBOT_STATE_TURNING_RIGHT
} robot_state_t;

// Configuration structure
typedef struct {
    // Ultrasonic sensor pins
    gpio_num_t ultrasonic_trig_pin;
    gpio_num_t ultrasonic_echo_pin;
    
    // Motor driver pins
    gpio_num_t motor_stby_pin;
    gpio_num_t motor_ena_pin;
    gpio_num_t motor_in1_pin;
    gpio_num_t motor_in2_pin;
    gpio_num_t motor_enb_pin;
    gpio_num_t motor_in3_pin;
    gpio_num_t motor_in4_pin;
    
    // IR sensor pins
    gpio_num_t ir_left_pin;
    gpio_num_t ir_right_pin;
    
    // Parameters
    int safe_distance_cm;
    int motor_speed;
    unsigned long action_duration_ms;
    unsigned long back_duration_ms;
    unsigned long turn_180_duration_ms;
    unsigned long turn_command_duration_ms;
} robot_config_t;

// Initialize robot control system
esp_err_t robot_control_init(const robot_config_t *config);

// Deinitialize robot control
void robot_control_deinit(void);

// Get current robot state
robot_state_t robot_get_state(void);

// Control commands (to be called from custom tools)
esp_err_t robot_move_forward(unsigned long duration_ms);
esp_err_t robot_stop(void);
esp_err_t robot_turn_left(unsigned long duration_ms, bool resume_forward);
esp_err_t robot_turn_right(unsigned long duration_ms, bool resume_forward);

// Get sensor readings
int robot_get_distance(void);
bool robot_get_ir_left(void);
bool robot_get_ir_right(void);

// State machine update (call this in a task loop)
void robot_update(void);

#ifdef __cplusplus
}
#endif