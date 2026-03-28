
#include <Arduino.h>

#include <Wire.h> // Only needed for Arduino 1.6.5 and earlier
#include <SPI.h>
#include <Adafruit_Sensor.h>

// Include the BME280 library
#include <Adafruit_BME280.h>

// Include the display library
#include "SSD1306Wire.h"

// Include the UI lib
#include "OLEDDisplayUi.h"

// Include the CircularBuffer library
#include <CircularBuffer.hpp>

// Include the OneButton library
#include "OneButton.h"

// Define pin for button
#define PIN_INPUT 0

#define VERSION "3.0"

// Initialize the OLED display using Wire library
SSD1306Wire display(0x3c, 8, 9);
OLEDDisplayUi ui(&display);

// Initialize the BME280 sensor
Adafruit_BME280 bme; // I2C

unsigned long delayTime;

// Variables to hold sensor values
float temperature_value = 20;
float humidity_value = 50;
float pressure_value = 1013;
float sealevel_pressure_hpa = 1013.25;
float altitude_value = 0;
float dewpoint_value = 0;

uint32_t temperature_count = 0;
float temperature_sum = 0;
float temperature_mean = 0;
float temperature_lastmean = 0;
float temperature_min = 2000;
float temperature_max = -2000;
CircularBuffer<float, 96> temp_buffer;
CircularBuffer<float, 96> temp_longtime;

int sample_time = 1; // minutes

bool weather_mode = false;
bool clicked = false;
bool long_clicked = false;
bool double_clicked = false;

const uint8_t activeSymbol[] PROGMEM = {
    0B00000000,
    0B00000000,
    0B00011000,
    0B00100100,
    0B01000010,
    0B01000010,
    0B00100100,
    0B00011000};

const uint8_t inactiveSymbol[] PROGMEM = {
    0B00000000,
    0B00000000,
    0B00000000,
    0B00000000,
    0B00011000,
    0B00011000,
    0B00000000,
    0B00000000};

// int buttonState = 0; // variable for reading the pushbutton status
OneButton button(PIN_INPUT, false, false);

void click(void *oneButton)
{
  clicked = true;
  double_clicked = false;
  long_clicked = false;
}

void doubleClick(void *oneButton)
{
  clicked = false;
  double_clicked = true;
  long_clicked = false;
}

void longPress(void *oneButton)
{
  clicked = false;
  double_clicked = false;
  long_clicked = true;
}

void versionOverlay(OLEDDisplay *display, OLEDDisplayUiState *state)
{
  display->setTextAlignment(TEXT_ALIGN_RIGHT);
  display->setFont(ArialMT_Plain_10);
  display->drawString(128, 0, String(VERSION));
}

void drawFrameTemperature(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  display->setTextAlignment(TEXT_ALIGN_CENTER_BOTH);
  display->setFont(ArialMT_Plain_16);
  String description_str = String("Temperatur");
  display->drawString(64 + x, 45 + y, description_str);

  String value_str = String(temperature_value, 1) + (" °C");
  display->setFont(ArialMT_Plain_24);
  display->drawString(64 + x, 20 + y, value_str);
}

void drawFrameHumiditiy(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  display->setTextAlignment(TEXT_ALIGN_CENTER_BOTH);
  display->setFont(ArialMT_Plain_16);
  String description_str = String("Luftfeuchtigkeit");
  display->drawString(64 + x, 45 + y, description_str);

  String value_str = String(humidity_value, 1) + (" %");
  display->setFont(ArialMT_Plain_24);
  display->drawString(64 + x, 20 + y, value_str);
}

void drawFramePressure(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  display->setTextAlignment(TEXT_ALIGN_CENTER_BOTH);
  display->setFont(ArialMT_Plain_16);
  String description_str = String("Luftdruck");
  display->drawString(64 + x, 45 + y, description_str);

  String value_str = String(pressure_value, 1) + (" hPa");
  display->setFont(ArialMT_Plain_16);
  display->drawString(64 + x, 20 + y, value_str);
}

void drawFrameAltitude(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  display->setTextAlignment(TEXT_ALIGN_CENTER_BOTH);
  display->setFont(ArialMT_Plain_24);
  String description_str = String("Höhe");
  display->drawString(64 + x, 45 + y, description_str);

  String value_str = String(altitude_value) + (" m");
  display->setFont(ArialMT_Plain_16);
  display->drawString(64 + x, 20 + y, value_str);
}

void drawFrameSecondaryInfo(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setFont(ArialMT_Plain_10);

  String temp0_str = String("Temperatur:  ") + temperature_value + (" °C");
  String temp1_str = String("Luftdruck:   ") + pressure_value + (" hPa");
  String temp2_str = String("Luftfeuchte: ") + humidity_value + (" %");
  // String temp2_str = String("Höhe:    ") + altitude_value + (" m");
  String temp3_str = String("Taupunkt:    ") + dewpoint_value + (" °C");

  display->drawString(5 + x, 5 + y, temp0_str);
  display->drawString(5 + x, 15 + y, temp1_str);
  display->drawString(5 + x, 25 + y, temp2_str);
  display->drawString(5 + x, 35 + y, temp3_str);
}

void drawFrameStatistics(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  display->setTextAlignment(TEXT_ALIGN_LEFT);
  display->setFont(ArialMT_Plain_10);

  String temp1_str = String("Min Temp:  ") + temperature_min + (" °C");
  String temp2_str = String("Max Temp: ") + temperature_max + (" °C");
  String temp3_str = String("Mittel Temp: ") + temperature_mean + (" °C");

  display->drawString(5 + x, 5 + y, temp1_str);
  display->drawString(5 + x, 15 + y, temp2_str);
  display->drawString(5 + x, 35 + y, temp3_str);
}

void drawFrame3(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  // float avg = 0.;
  display->setTextAlignment(TEXT_ALIGN_RIGHT);
  display->setFont(ArialMT_Plain_10);
  display->drawString(128, 0, String(temperature_max + 2.));
  display->drawString(128, 24, String(temperature_value));
  display->drawString(128, 54, String(temperature_min - 2.));
  // display->drawVerticalLine(100, 0, 64);
  for (int i = 0; i < temp_buffer.size(); i++)
  {
    // avg += temp_buffer[i];
    int j = int(64. * ((temp_buffer[i] - float(temperature_min - 2.)) / float((temperature_max + 2.) - (temperature_min - 2.)))); // min temp 10; max temp 30; 20 deg should be in the middle
    // Serial.print(temp_buffer[i]);
    // Serial.print("(");
    // Serial.print(y);
    // Serial.print(") ");
    display->setPixel(i + x, 64 - j + y);
  }
  // Serial.println();
  // avg = avg / temp_buffer.size();
  // Serial.println(avg);
}

void drawFrame4(OLEDDisplay *display, OLEDDisplayUiState *state, int16_t x, int16_t y)
{
  // float avg = 0.;
  display->setTextAlignment(TEXT_ALIGN_RIGHT);
  display->setFont(ArialMT_Plain_10);
  display->drawString(128, 0, String(temperature_max + 2.));
  display->drawString(128, 24, String(temperature_value));
  display->drawString(128, 54, String(temperature_min - 2.));
  // draw short vertical line every
  // for (int j = 0; j < 6; ++j)
  // {
  //   display->drawVerticalLine(24, j*8, 2);
  //   display->drawVerticalLine(48, j*8, 2);
  //   display->drawVerticalLine(72, j*8, 2);
  // }
  display->drawVerticalLine(24, 8, 2);
  display->drawVerticalLine(48, 8, 2);
  display->drawVerticalLine(72, 8, 2);
  display->drawVerticalLine(24, 48, 2);
  display->drawVerticalLine(48, 48, 2);
  display->drawVerticalLine(72, 48, 2);

  for (int i = 0; i < temp_longtime.size(); i++)
  {
    // avg += temp_buffer[i];
    int j = int(64. * ((temp_longtime[i] - float(temperature_min - 2.)) / float((temperature_max + 2.) - (temperature_min - 2.)))); // min temp 10; max temp 30; 20 deg should be in the middle
    // Serial.print(temp_buffer[i]);
    // Serial.print("(");
    // Serial.print(y);
    // Serial.print(") ");
    display->setPixel(i + x, 64 - j + y);
  }
  // Serial.println();
  // avg = avg / temp_buffer.size();
  // Serial.println(avg);
}

// This array keeps function pointers to all frames
// frames are the single views that slide in
FrameCallback frames[] = {drawFrameTemperature, drawFrameHumiditiy, drawFramePressure, drawFrameAltitude, drawFrameSecondaryInfo, drawFrameStatistics}; //, drawFrame3, drawFrame4 };

// how many frames are there?
int frameCount = 6;

// Overlays are statically drawn on top of a frame eg. a clock
OverlayCallback overlays[] = {versionOverlay};
int overlaysCount = 1;

void printValues()
{
  Serial.print("Temperature = ");
  Serial.print(bme.readTemperature());
  Serial.println(" °C");

  Serial.print("Pressure = ");

  Serial.print(bme.readPressure() / 100.0F);
  Serial.println(" hPa");

  Serial.print("Approx. Altitude = ");
  Serial.print(bme.readAltitude(sealevel_pressure_hpa));
  Serial.println(" m");

  Serial.print("Humidity = ");
  Serial.print(bme.readHumidity());
  Serial.println(" %");

  Serial.println();
}

void setup()
{
  Serial.begin(115200);
  pinMode(BUILTIN_LED, OUTPUT);

  delay(2000);

  Serial.println("-------------------------");
  Serial.println("Setup");
  Serial.println("Version: " + String(VERSION));
  Serial.println("-------------------------");

  ui.setTargetFPS(30);

  // Customize the active and inactive symbol
  ui.setActiveSymbol(activeSymbol);
  ui.setInactiveSymbol(inactiveSymbol);

  // You can change this to
  // TOP, LEFT, BOTTOM, RIGHT
  ui.setIndicatorPosition(BOTTOM);

  // Defines where the first frame is located in the bar.
  ui.setIndicatorDirection(LEFT_RIGHT);

  // You can change the transition that is used
  // SLIDE_LEFT, SLIDE_RIGHT, SLIDE_UP, SLIDE_DOWN
  ui.setFrameAnimation(SLIDE_LEFT);

  // Add frames
  ui.setFrames(frames, frameCount);

  ui.disableAutoTransition();

  // Add overlays
  ui.setOverlays(overlays, overlaysCount);

  // Initialising the UI will init the display too.
  ui.init();

  display.flipScreenVertically();

  // pinMode(PIN_INPUT, INPUT);

  button.attachClick(click, &button);
  button.attachDoubleClick(doubleClick, &button);
  button.attachLongPressStart(longPress, &button);

  button.setLongPressIntervalMs(1000);

  if (!bme.begin(0x76, &Wire))
  {
    Serial.println("Could not find a valid BME280 sensor, check wiring!");
    while (1)
      ;
  }

  if (!weather_mode)
  {
    Serial.println("-- Default Test --");
    Serial.println("normal mode, 16x oversampling for all, filter off,");
    Serial.println("0.5ms standby period");
    delayTime = 5000;
  }
  else
  {
    // weather monitoring
    Serial.println("-- Weather Station Scenario --");
    Serial.println("forced mode, 1x temperature / 1x humidity / 1x pressure oversampling,");
    Serial.println("filter off");
    bme.setSampling(Adafruit_BME280::MODE_FORCED,
                    Adafruit_BME280::SAMPLING_X1, // temperature
                    Adafruit_BME280::SAMPLING_X1, // pressure
                    Adafruit_BME280::SAMPLING_X1, // humidity
                    Adafruit_BME280::FILTER_OFF);

    // suggested rate is 1/60Hz (1m)
    delayTime = 60000; // in milliseconds
  }

  delay(1000); // Wait a second

  // Take an initial measurement of the sealevel pressure
  pressure_value = bme.readPressure() / 100.0F;
  Serial.println("Pressure hPa: " + String(pressure_value, 1));
  sealevel_pressure_hpa = bme.seaLevelForAltitude(146.0, pressure_value);
  Serial.println("Sealevel Pressure hPa: " + String(sealevel_pressure_hpa));

  Serial.println();
}

int remainingTimeBudgetTemp = 0;
int nextFrameDelay = 700;
unsigned long last_millis = 0;

void loop()
{
  // Delay between measurements.
  // Serial.println("Loop.");

  int remainingTimeBudget = ui.update();
  // Serial.print(F(" | Time Budget: "));
  // Serial.print(remainingTimeBudget);
  // Serial.print(F(" Temp: "));
  // Serial.println(remainingTimeBudgetTemp);

  // buttonState = digitalRead(PIN_INPUT);
  button.tick();

  if (remainingTimeBudgetTemp <= 0)
  {
    // Only needed in forced mode! In normal mode, you can remove the next line.
    bme.takeForcedMeasurement(); // has no effect in normal mode
    printValues();

    // Take a new measurement
    temperature_value = bme.readTemperature();
    humidity_value = bme.readHumidity();
    pressure_value = bme.readPressure() / 100.0F;
    altitude_value = bme.readAltitude(sealevel_pressure_hpa);
    float v = log10(humidity_value / 100.0F * 6.1078 * exp10((7.5 * temperature_value) / (237.3 + temperature_value)) / 6.1078);
    dewpoint_value = (237.3 * v) / (7.5 - v);

    temperature_sum += temperature_value;
    temperature_count++;

    temperature_mean = temperature_sum / temperature_count;

    if ((millis() - last_millis) > (1000 * 60 * sample_time) || millis() < last_millis)
    {
      last_millis = millis();
      temp_longtime.push(temperature_mean);
      temperature_count = 0;
      temperature_sum = 0.;
      temperature_lastmean = temperature_mean;
    }
    temperature_min = min(temperature_min, temperature_value);
    temperature_max = max(temperature_max, temperature_value);

    remainingTimeBudgetTemp = delayTime;
  }

  // Check if the button is pressed
  if (clicked && nextFrameDelay <= 0)
  {
    ui.nextFrame();
    Serial.println("Next Frame");
    nextFrameDelay = 500;
    clicked = false;
  }

  if (double_clicked)
  {
    ui.previousFrame();
    Serial.println("Previous Frame");
    nextFrameDelay = 500;
    double_clicked = false;
  }

  if (remainingTimeBudget > 0)
  {
    // You can do some work here
    // Don't do stuff if you are below your
    // time budget.
    remainingTimeBudgetTemp -= remainingTimeBudget;
    nextFrameDelay -= remainingTimeBudget;
    delay(remainingTimeBudget);
    // delay(min(delayMS, (uint32_t)remainingTimeBudget));
  }
  // The coordinates define the left starting point of the text
  // display.drawString(0, 11, "Temperature:\nHumidity");
}
