#undef __ARM_FP
#include "mbed.h"
#include "lcd.h"
#include "keypad.h"
#include "DHT11.h"

DHT11 dht(PB_6);
DigitalOut warningLED(PB_14);    
unsigned char key;

char Message1[] = "temp limit:";
char Message2[] = "humid limit:";
char Message3[] = "Display Y:A / N:B";
char Message4[] = "Edit Y:A / N:B";
char WarningMsg[] = "Limit Exceeding !";

int tempLimit = 0;
int humidLimit = 0;

DigitalOut redLED(PC_5);
DigitalOut greenLED(PC_6);
DigitalOut blueLED(PC_7);

#define PERIOD_WIDTH_MS 20
#define PULSE_WIDTH_90_DEGREE   2400
#define PULSE_WIDTH_0_DEGREE    1500
#define PULSE_WIDTH_N_90_DEGREE 650

#define DRY_SOIL_THRESHOLD 30.0f

AnalogIn moistureSensor(PC_0);
PwmOut motor0(PA_6);  // Sprinkler
PwmOut motor1(PA_7);  // Light-based servo

InterruptIn LDRSensor_DO1(PD_2);
InterruptIn LDRSensor_DO2(PB_12);

AnalogIn LDRSensor_AO1(PA_0);
AnalogIn LDRSensor_AO2(PA_4);

Ticker moistureTicker;

int getNumberFromKeypad() {
    int value = 0;
    while (1) {
        key = getkey();
        if (key >= '0' && key <= '9') {
            lcd_write_data(key);
            value = value * 10 + (key - '0');
        } else if (key == 'F') {
            break;
        }
    }
    return value;
}

void promptMessage(const char* msg) {
    lcd_write_cmd(0x01);
    lcd_write_cmd(0x80);
    for (int i = 0; msg[i] != '\0'; i++) {
        lcd_write_data(msg[i]);
    }
    lcd_write_cmd(0xC0);
}

void sprinklerControl() {
    float rawValue = moistureSensor.read();
    float moisturePercent = (1.0f - rawValue) * 100.0f;
    printf("[Moisture Check] %.1f%%\n", moisturePercent);

    if (moisturePercent >= DRY_SOIL_THRESHOLD) {
        printf("Soil dry! Sprinkler ON.\n");
        motor0.pulsewidth_us(PULSE_WIDTH_90_DEGREE);
        blueLED = 1;
        redLED = 0;
        greenLED = 0;
    } else {
        printf("Soil ok. Sprinkler OFF.\n");
        motor0.pulsewidth_us(PULSE_WIDTH_0_DEGREE);
        blueLED = 0;
        redLED = 0;
        greenLED = 0;
    }
}

void lightControlISR() {
    if (LDRSensor_DO1.read() == 1 && LDRSensor_DO2.read() == 1) {
        printf("[Light ISR] It is Dark! Moving servo.\n");
        motor1.pulsewidth_us(PULSE_WIDTH_90_DEGREE);
        redLED = 0;
        greenLED = 0;
        blueLED = 0;
    } else {
        printf("[Light ISR] Bright detected. Servo reset.\n");
        motor1.pulsewidth_us(PULSE_WIDTH_0_DEGREE);
        redLED = 1;
        greenLED = 1;
        blueLED = 0;
    }
}

InterruptIn button(PB_0);   
volatile bool sprinklerState = false;  

void buttonToggleISR() {
    sprinklerState = !sprinklerState;  
    if (sprinklerState) {
        printf("[Button] Sprinkler ON (manual override)\n");
        motor0.pulsewidth_us(PULSE_WIDTH_90_DEGREE);
        warningLED = 1;
    } else {
        printf("[Button] Sprinkler OFF (manual override)\n");
        motor0.pulsewidth_us(PULSE_WIDTH_0_DEGREE);
        warningLED = 0;
    }
}

int main() {

    lcd_init();
    warningLED = 0;

    redLED = 0;
    greenLED = 0;
    blueLED = 0;

    motor0.period_ms(PERIOD_WIDTH_MS);
    motor0.pulsewidth_us(PULSE_WIDTH_0_DEGREE);

    motor1.period_ms(PERIOD_WIDTH_MS);
    motor1.pulsewidth_us(PULSE_WIDTH_0_DEGREE);

    button.fall(&buttonToggleISR);
    button.mode(PullUp);  

    LDRSensor_DO1.rise(&lightControlISR);
    LDRSensor_DO1.fall(&lightControlISR);
    LDRSensor_DO2.rise(&lightControlISR);
    LDRSensor_DO2.fall(&lightControlISR);

    moistureTicker.attach(&sprinklerControl, 2.0f); // every 2 seconds

    promptMessage(Message1);   
    tempLimit = getNumberFromKeypad();

    promptMessage(Message2);   
    humidLimit = getNumberFromKeypad();

    lcd_write_cmd(0x01);
    lcd_write_cmd(0x80);
    const char* doneMsg = "Limits set!";
    for (int i = 0; doneMsg[i] != '\0'; i++) lcd_write_data(doneMsg[i]);
    thread_sleep_for(1000);

    while (1) {
        int temp, humid;
        int result = dht.readTemperatureHumidity(temp, humid);

        if (result == 0) {   // valid reading
            if (temp > tempLimit || humid > humidLimit) {
                lcd_write_cmd(0x01);
                lcd_write_cmd(0x80);
                for (int i = 0; WarningMsg[i] != '\0'; i++) {
                    lcd_write_data(WarningMsg[i]);
                }

                for (int i = 0; i < 5; i++) {
                    warningLED = 1;
                    redLED = 1;
                    greenLED = 0;
                    blueLED = 0;
                    thread_sleep_for(300);

                    warningLED = 0;
                    redLED = 0;
                    thread_sleep_for(300);
                }
            } else {
                char buf[21];
                lcd_write_cmd(0x01);
                lcd_write_cmd(0x80);
                sprintf(buf, "Temp: %dC", temp);
                for (int i = 0; buf[i] != '\0'; i++) lcd_write_data(buf[i]);

                lcd_write_cmd(0xC0);
                sprintf(buf, "Humid: %d%%", humid);
                for (int i = 0; buf[i] != '\0'; i++) lcd_write_data(buf[i]);

                warningLED = 0;
                redLED = 0;
                greenLED = 0;
                blueLED = 0;
            }
        }

        thread_sleep_for(2000); // refresh every 2 sec
    }
}
