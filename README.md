# Smart Medicine Reminder System

An Arduino Nano-based medicine reminder system built to track pill stock, trigger scheduled dosage alarms, and send SMS alerts using a DS3231 RTC module, 16x2 I2C LCD, IR sensor, and SIM900 GSM module.

## Features
- **Scheduled Alarms:** Supports up to 3 daily alarm times (default: 08:00, 16:00, and 22:00) using the DS3231 real-time clock.
- **Audio & Visual Alerts:** Triggers a buzzer and LED indicator at each scheduled dose.
- **Stock Tracking:** Monitors medicine count (default max: 30 pills) with a low-stock threshold (default: 5 pills) and IR sensor detection.
- **SMS Notifications:** Integrates with a SIM900 GSM module to send alerts to a configured phone number.
- **User Controls:** Dedicated push buttons to confirm medicine taken, stop the alarm, and reset/refill stock.
- **LCD Interface:** Displays time, reminders, and status on a 16x2 I2C LCD.

## Hardware Components
- Arduino Nano
- DS3231 RTC Module
- 16x2 I2C LCD Display (Address: `0x27`, or `0x3F` if needed)
- SIM900 GSM Module
- IR Sensor
- LED
- Buzzer
- 3× Push Buttons (Medicine, Stop, Refill)

## Pinout Configuration

| Component | Arduino Pin |
| :--- | :--- |
| IR Sensor | D2 |
| LED | D3 |
| Buzzer | D4 |
| Medicine Button | D5 |
| Stop Button | D6 |
| SIM900 RX | D7 |
| SIM900 TX | D8 |
| Refill Button | D9 |

*(The DS3231 RTC and 16x2 I2C LCD connect via the standard I2C pins using `Wire.h`.)*

## Required Libraries
Install these libraries in the Arduino IDE before compiling:
- `Wire.h` (built-in)
- `RTClib.h`
- `SoftwareSerial.h` (built-in)
- `LiquidCrystal_I2C.h`

## Setup & Usage
1. Open the `.ino` sketch in the Arduino IDE.
2. Update the `PHONE_NUMBER` constant (`+91XXXXXXXXXX`) with your target number before uploading to the board.
   > **Note:** Keep the placeholder number when pushing changes to a public repository.
3. Adjust `MAX_PILLS`, `LOW_STOCK_LEVEL`, `alarmHour`, and `alarmMinute` if needed.
4. Select **Arduino Nano** and the correct COM port, then click **Upload**.

## Author
**K. Imran**  
B.Tech Electronics and Communication Engineering, Dr. M.G.R. Educational and Research Institute  
[GitHub](https://github.com/kimranprofile-ux)
```[cite: 1, 3]
