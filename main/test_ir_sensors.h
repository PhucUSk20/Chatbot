#ifndef TEST_IR_SENSORS_H
#define TEST_IR_SENSORS_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Test IR sensors continuously and print debug information
 * 
 * This function will run forever, printing IR sensor states every 200ms.
 * Press Ctrl+C in monitor to stop.
 */
void test_ir_sensors(void);

/**
 * @brief Start IR sensor test as a FreeRTOS task
 * 
 * Creates a background task for continuous IR sensor monitoring.
 */
void start_ir_test_task(void);

#ifdef __cplusplus
}
#endif

#endif // TEST_IR_SENSORS_H
