/**
 * CHƯƠNG TRÌNH TEST IR SENSORS (Độc lập)
 * 
 * Mục đích: Debug 2 cảm biến hồng ngoại (IR Left, IR Right)
 * 
 * CÁCH SỬ DỤNG:
 * 
 * Option 1: Gọi trực tiếp từ main.cc
 * -----------------------------------------
 * Thêm vào main/main.cc:
 * 
 *   #include "test_ir_sensors.h"
 * 
 *   extern "C" void app_main(void) {
 *       // ... code init ...
 *       
 *       // Chạy test IR sensors thay vì ứng dụng chính
 *       test_ir_sensors();  // Chạy mãi, không return
 *       
 *       // HOẶC chạy dưới dạng task nền
 *       // start_ir_test_task();
 *       // app.Start();  // Chạy bình thường
 *   }
 * 
 * Option 2: Chạy qua serial command (nếu có REPL/console)
 * ---------------------------------------------------------
 * Gõ lệnh: test_ir_sensors()
 * 
 * Option 3: Tạo standalone main (không dùng Application)
 * ---------------------------------------------------------
 * Tạo file main_ir_test.cc:
 * 
 *   #include "test_ir_sensors.h"
 *   extern "C" void app_main(void) {
 *       test_ir_sensors();
 *   }
 * 
 * Compile: idf.py -DMAIN_COMPONENT=main_ir_test build
 * 
 * 
 * OUTPUT LOG MẪU:
 * ===============
 * 
 * I (1234) IR_TEST: =================================
 * I (1234) IR_TEST: IR SENSORS TEST PROGRAM
 * I (1234) IR_TEST: =================================
 * I (1234) IR_TEST: IR Left Pin:  GPIO 2
 * I (1234) IR_TEST: IR Right Pin: GPIO 8
 * I (1234) IR_TEST: 
 * I (1234) IR_TEST: IR Sensor Logic:
 * I (1234) IR_TEST:   0 = CLEAR (no obstacle)
 * I (1234) IR_TEST:   1 = OBSTACLE (detected)
 * I (1234) IR_TEST: 
 * I (1234) IR_TEST: GPIO configured, starting continuous read...
 * I (1234) IR_TEST: Press Ctrl+C to stop
 * I (1234) IR_TEST: =================================
 * I (1456) IR_TEST: [#0001] IR_Left=0 (raw=0) 🟢 CLEAR | IR_Right=0 (raw=0) 🟢 CLEAR
 * I (1656) IR_TEST: [#0002] IR_Left=0 (raw=0) 🟢 CLEAR | IR_Right=0 (raw=0) 🟢 CLEAR
 * I (1856) IR_TEST: [#0003] IR_Left=1 (raw=1) 🔴 OBSTACLE | IR_Right=0 (raw=0) 🟢 CLEAR
 * W (1856) IR_TEST: >>> LEFT SENSOR: OBSTACLE DETECTED! <<<
 * I (2056) IR_TEST: [#0004] IR_Left=1 (raw=1) 🔴 OBSTACLE | IR_Right=1 (raw=1) 🔴 OBSTACLE
 * W (2056) IR_TEST: >>> RIGHT SENSOR: OBSTACLE DETECTED! <<<
 * E (2056) IR_TEST: !!! BOTH SENSORS TRIGGERED - FRONT OBSTACLE !!!
 * I (2256) IR_TEST: [#0005] IR_Left=0 (raw=0) 🟢 CLEAR | IR_Right=1 (raw=1) 🔴 OBSTACLE
 * I (2256) IR_TEST: >>> LEFT SENSOR: Obstacle cleared
 * 
 * 
 * KIỂM TRA PHẦN CỨNG:
 * ===================
 * 1. Kiểm tra kết nối:
 *    - IR Left:  GPIO 2 → IR sensor left OUT pin
 *    - IR Right: GPIO 8 → IR sensor right OUT pin
 *    - VCC: 3.3V hoặc 5V (tùy module)
 *    - GND: GND
 * 
 * 2. Logic level:
 *    - IR sensor OUT = HIGH (1) khi phát hiện vật cản
 *    - IR sensor OUT = LOW (0) khi không có vật cản
 * 
 * 3. Khoảng cách phát hiện:
 *    - Thường: 2-30cm (tùy module và điện trở điều chỉnh)
 *    - Điều chỉnh bằng chiết áp trên module
 * 
 * 4. Test:
 *    - Đưa tay hoặc vật cản gần cảm biến
 *    - Quan sát log thay đổi từ CLEAR → OBSTACLE
 * 
 * 5. Nếu luôn = 1 hoặc luôn = 0:
 *    - Kiểm tra nguồn điện
 *    - Kiểm tra dây nối
 *    - Điều chỉnh chiết áp độ nhạy trên module
 */

// File này chỉ chứa documentation, code thực thi ở test_ir_sensors.cc
