
#include <Wire.h>
#include <RTClib.h>
#include <SoftwareSerial.h>
#include <LiquidCrystal_I2C.h>

// ============================================================
//  OBJECTS
// ============================================================
RTC_DS3231          rtc;
SoftwareSerial      sim900(7, 8);          // RX=7, TX=8
LiquidCrystal_I2C   lcd(0x27, 16, 2);     // Change to 0x3F if needed

// ============================================================
//  PIN DEFINITIONS
// ============================================================
const int PIN_IR_SENSOR    = 2;
const int PIN_LED          = 3;
const int PIN_BUZZER       = 4;
const int PIN_MEDICINE_BTN = 5;
const int PIN_STOP_BTN     = 6;
const int PIN_REFILL_BTN   = 9;

// ============================================================
//  SETTINGS
// ============================================================
const int   MAX_PILLS       = 30;
const int   LOW_STOCK_LEVEL = 5;
const char* PHONE_NUMBER    = "+91XXXXXXXXXX";   // <-- Change this

// Alarm times  {hour, minute}
const int ALARM_COUNT         = 3;
const int alarmHour[ALARM_COUNT]   = {8,  16, 22};
const int alarmMinute[ALARM_COUNT] = {0,   0,  0};

const unsigned long SNOOZE_DURATION  = 300000UL;  // 5 minutes
const unsigned long REFILL_HOLD_TIME = 3000UL;    // 3-second hold

// ============================================================
//  STATE VARIABLES
// ============================================================
int  totalPills = MAX_PILLS;

// ----- Alarm / Reminder -----
bool alarmActive  = false;
bool snoozeActive = false;
unsigned long snoozeStart = 0;

bool reminderTriggered[ALARM_COUNT] = {false, false, false};
bool doseTakenToday[ALARM_COUNT]    = {false, false, false};

// ----- SMS -----
bool smsSent = false;

// ----- Alarm blink/beep -----
unsigned long alarmPreviousMillis = 0;
bool          alarmToggleState    = false;

// ----- LCD management -----
//   lcdMessageUntil: millis() timestamp until which the LCD
//   is reserved for a priority message. When 0, normal clock
//   display is shown.
unsigned long lcdMessageUntil = 0;

// ----- Button edge detection (non-blocking) -----
bool medicineBtnLast  = HIGH;
bool stopBtnLast      = HIGH;

// ----- Refill long-press -----
unsigned long refillPressStart = 0;
bool          refillHeld       = false;

// ----- IR sensor -----
int          irPreviousState = HIGH;
unsigned long irLastTrigger  = 0;

// ----- Daily reset -----
int lastDay = -1;

// ============================================================
//  HELPER: print two-digit formatted number to Serial
// ============================================================
void printTwoDigit(int v)
{
  if (v < 10) Serial.print('0');
  Serial.print(v);
}

// ============================================================
//  HELPER: print two-digit formatted number to LCD
// ============================================================
void lcdTwoDigit(int v)
{
  if (v < 10) lcd.print('0');
  lcd.print(v);
}

// ============================================================
//  LCD PRIORITY MESSAGE
//   Call this instead of writing directly to LCD.
//   Reserves the LCD for 'durationMs' milliseconds so
//   updateLCD() won't overwrite it.
// ============================================================
void showLCDMessage(const char* line1, const char* line2, unsigned long durationMs)
{
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print(line2);
  lcdMessageUntil = millis() + durationMs;
}

// ============================================================
//  SETUP
// ============================================================
void setup()
{
  Serial.begin(9600);
  sim900.begin(9600);

  // ----- Pins -----
  pinMode(PIN_IR_SENSOR,    INPUT);
  pinMode(PIN_LED,          OUTPUT);
  pinMode(PIN_BUZZER,       OUTPUT);
  pinMode(PIN_MEDICINE_BTN, INPUT_PULLUP);
  pinMode(PIN_STOP_BTN,     INPUT_PULLUP);
  pinMode(PIN_REFILL_BTN,   INPUT_PULLUP);

  digitalWrite(PIN_LED,    LOW);
  digitalWrite(PIN_BUZZER, LOW);

  // ----- RTC -----
  if (!rtc.begin())
  {
    Serial.println(F("ERROR: RTC NOT FOUND! Check wiring."));
    // Flash LED rapidly to signal fault
    while (1)
    {
      digitalWrite(PIN_LED, !digitalRead(PIN_LED));
      delay(200);
    }
  }

  // Uncomment ONCE to set RTC to compile time, then comment again:
  // rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  // ----- LCD -----
  lcd.init();
  lcd.backlight();
  showLCDMessage("Medicine", "Reminder Sys", 2000);

  // ----- Serial banner -----
  Serial.println(F("================================"));
  Serial.println(F("  MEDICINE REMINDER SYSTEM"));
  Serial.println(F("  RTC OK | Pills: 30"));
  Serial.println(F("================================"));
}

// ============================================================
//  LOOP
// ============================================================
void loop()
{
  DateTime now = rtc.now();

  printTime(now);
  resetDailyFlags(now);
  checkReminder(now);
  handleButtons(now);
  countPills();
  handleSnooze();
  lowMedicineAlert();
  updateAlarm();
  updateLCD(now);        // Must be LAST so priority messages can set lcdMessageUntil
}

// ============================================================
//  PRINT TIME TO SERIAL (once per second)
// ============================================================
void printTime(DateTime now)
{
  static unsigned long lastPrint = 0;

  if (millis() - lastPrint < 1000) return;
  lastPrint = millis();

  Serial.print(F("Time: "));
  printTwoDigit(now.hour());
  Serial.print(':');
  printTwoDigit(now.minute());
  Serial.print(':');
  printTwoDigit(now.second());
  Serial.print(F(" | Pills: "));
  Serial.println(totalPills);
}

// ============================================================
//  DAILY FLAG RESET
// ============================================================
void resetDailyFlags(DateTime now)
{
  if (now.day() == lastDay) return;

  lastDay = now.day();

  for (int i = 0; i < ALARM_COUNT; i++)
  {
    reminderTriggered[i] = false;
    doseTakenToday[i]    = false;
  }

  Serial.println(F("New day – reminder flags reset."));
}

// ============================================================
//  CHECK REMINDER TIMES
// ============================================================
void checkReminder(DateTime now)
{
  for (int i = 0; i < ALARM_COUNT; i++)
  {
    if (now.hour()   == alarmHour[i]   &&
        now.minute() == alarmMinute[i] &&
        !reminderTriggered[i]          &&
        !doseTakenToday[i])
    {
      reminderTriggered[i] = true;
      alarmActive = true;

      Serial.print(F("Reminder "));
      Serial.print(i + 1);
      Serial.println(F(" activated."));

      showLCDMessage("TIME TO TAKE", "YOUR MEDICINE!", 3000);
    }
  }
}

// ============================================================
//  ALARM OUTPUT  (non-blocking blink + beep)
// ============================================================
void updateAlarm()
{
  if (!alarmActive)
  {
    digitalWrite(PIN_LED, LOW);
    noTone(PIN_BUZZER);
    alarmToggleState = false;
    return;
  }

  if (millis() - alarmPreviousMillis >= 500)
  {
    alarmPreviousMillis = millis();
    alarmToggleState = !alarmToggleState;

    digitalWrite(PIN_LED, alarmToggleState ? HIGH : LOW);

    if (alarmToggleState)
      tone(PIN_BUZZER, 1000);
    else
      noTone(PIN_BUZZER);
  }
}

// ============================================================
//  IR SENSOR – PILL COUNTING
//   Counts a pill only when:
//     - Alarm is active (so random IR breaks are ignored)
//     - Leading edge LOW detected with 1 s debounce
// ============================================================
void countPills()
{
  int currentState = digitalRead(PIN_IR_SENSOR);

  if (irPreviousState == HIGH &&
      currentState    == LOW  &&
      alarmActive              &&
      millis() - irLastTrigger > 1000UL)
  {
    irLastTrigger = millis();

    if (totalPills > 0)
    {
      totalPills--;
      Serial.print(F("Pill detected. Remaining: "));
      Serial.println(totalPills);
    }

    // Mark dose taken and silence alarm
    for (int i = 0; i < ALARM_COUNT; i++)
    {
      if (reminderTriggered[i] && !doseTakenToday[i])
      {
        doseTakenToday[i] = true;
        break;
      }
    }

    alarmActive  = false;
    snoozeActive = false;

    showLCDMessage("Pill Detected", "Alarm Cleared", 2000);
  }

  irPreviousState = currentState;
}

// ============================================================
//  BUTTON HANDLING  (non-blocking edge detection)
// ============================================================
void handleButtons(DateTime now)
{
  bool medicineBtnNow = digitalRead(PIN_MEDICINE_BTN);
  bool stopBtnNow     = digitalRead(PIN_STOP_BTN);
  bool refillBtnNow   = digitalRead(PIN_REFILL_BTN);

  // ---- Medicine Taken button (falling edge) ----
  if (medicineBtnLast == HIGH && medicineBtnNow == LOW)
  {
    // Mark current active reminder as taken
    for (int i = 0; i < ALARM_COUNT; i++)
    {
      if (reminderTriggered[i] && !doseTakenToday[i])
      {
        doseTakenToday[i] = true;
        break;
      }
    }

    alarmActive  = false;
    snoozeActive = false;

    if (totalPills > 0)
      totalPills--;

    Serial.println(F("Medicine taken (button)."));
    showLCDMessage("Medicine", "Taken!", 2000);
  }
  medicineBtnLast = medicineBtnNow;

  // ---- Snooze / Stop button (falling edge) ----
  if (stopBtnLast == HIGH && stopBtnNow == LOW)
  {
    if (alarmActive)
    {
      alarmActive  = false;
      snoozeActive = true;
      snoozeStart  = millis();

      Serial.println(F("Alarm snoozed for 5 minutes."));
      showLCDMessage("Snoozed!", "5 Min...", 2000);
    }
  }
  stopBtnLast = stopBtnNow;

  // ---- Refill button (3-second hold) ----
  if (refillBtnNow == LOW)
  {
    if (refillPressStart == 0)
      refillPressStart = millis();

    if (!refillHeld && millis() - refillPressStart >= REFILL_HOLD_TIME)
    {
      refillHeld  = true;
      totalPills  = MAX_PILLS;
      smsSent     = false;

      Serial.println(F("Container refilled. Pills reset to 30."));
      showLCDMessage("Container", "Refilled!", 2000);
    }
  }
  else
  {
    refillPressStart = 0;
    refillHeld       = false;
  }
}

// ============================================================
//  SNOOZE HANDLER
// ============================================================
void handleSnooze()
{
  if (!snoozeActive) return;

  if (millis() - snoozeStart >= SNOOZE_DURATION)
  {
    snoozeActive = false;
    alarmActive  = true;

    Serial.println(F("Snooze ended. Alarm reactivated."));
    showLCDMessage("TIME TO TAKE", "YOUR MEDICINE!", 3000);
  }
}

// ============================================================
//  LCD UPDATE  (normal clock + pill count display)
//   Skipped while a priority message is showing.
// ============================================================
void updateLCD(DateTime now)
{
  if (millis() < lcdMessageUntil) return;   // priority message is active

  // Row 0: HH:MM:SS
  lcd.setCursor(0, 0);
  lcdTwoDigit(now.hour());
  lcd.print(':');
  lcdTwoDigit(now.minute());
  lcd.print(':');
  lcdTwoDigit(now.second());
  lcd.print(F("        "));   // clear trailing chars

  // Row 1: Pills count + alarm indicator
  lcd.setCursor(0, 1);
  lcd.print(F("Pills:"));
  lcd.print(totalPills);

  if (alarmActive)
    lcd.print(F(" [!]  "));
  else if (snoozeActive)
    lcd.print(F(" [Zz] "));
  else
    lcd.print(F("      "));
}

// ============================================================
//  LOW MEDICINE ALERT
// ============================================================
void lowMedicineAlert()
{
  if (totalPills <= LOW_STOCK_LEVEL && !smsSent)
  {
    smsSent = true;    // Set BEFORE sending to prevent re-entry on slow SMS

    Serial.print(F("LOW STOCK WARNING: "));
    Serial.print(totalPills);
    Serial.println(F(" pills remaining."));

    showLCDMessage("LOW MEDICINE!", "Sending SMS...", 3000);

    sendSMS();
  }
}

// ============================================================
//  GSM SMS with response validation
// ============================================================
bool waitForResponse(const char* expected, unsigned long timeoutMs)
{
  unsigned long start = millis();
  String response = "";

  while (millis() - start < timeoutMs)
  {
    while (sim900.available())
    {
      char c = sim900.read();
      response += c;
    }

    if (response.indexOf(expected) >= 0)
      return true;
  }

  Serial.print(F("GSM no '"));
  Serial.print(expected);
  Serial.println(F("' in response."));
  Serial.print(F("Got: "));
  Serial.println(response);
  return false;
}

void sendSMS()
{
  Serial.println(F("--- Sending SMS ---"));

  // AT handshake
  sim900.println(F("AT"));
  if (!waitForResponse("OK", 2000))
  {
    Serial.println(F("SMS FAILED: SIM900 not responding."));
    smsSent = false;   // Allow retry next loop
    return;
  }

  // Text mode
  sim900.println(F("AT+CMGF=1"));
  if (!waitForResponse("OK", 2000))
  {
    Serial.println(F("SMS FAILED: Could not set text mode."));
    smsSent = false;
    return;
  }

  // Recipient
  sim900.print(F("AT+CMGS=\""));
  sim900.print(PHONE_NUMBER);
  sim900.println(F("\""));
  if (!waitForResponse(">", 5000))
  {
    Serial.println(F("SMS FAILED: No prompt received."));
    smsSent = false;
    return;
  }

  // Message body
  sim900.print(F("Medicine stock is low. Remaining pills: "));
  sim900.print(totalPills);
  sim900.print(F(". Please refill the container soon."));
  sim900.write(26);   // Ctrl+Z to send

  if (waitForResponse("+CMGS:", 10000))
    Serial.println(F("SMS SENT SUCCESSFULLY."));
  else
  {
    Serial.println(F("SMS FAILED: No send confirmation."));
    smsSent = false;   // Allow retry
  }
}
