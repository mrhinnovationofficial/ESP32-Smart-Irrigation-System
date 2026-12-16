# Installation Guide – ESP32 IoT Smart Irrigation System

## 1. Requirements

Before starting, prepare the following:

- ESP32 DevKit V1
- Soil Moisture Sensor
- DHT11 Sensor
- OLED Display (I2C)
- Relay Module
- DC Water Pump
- LEDs and Buzzer
- Connecting Wires

## 2. Software Requirements

Install the following software:

- Arduino IDE
- ESP32 Board Package

## 3. Required Libraries

Install these libraries through Arduino IDE Library Manager:

- DHT sensor library
- Adafruit GFX Library
- Adafruit SSD1306

## 4. Hardware Setup

1. Refer to the wiring diagrams in the Wiring-Diagrams folder.
2. Connect the sensors and display according to the guide.
3. Connect the relay module and pump using a suitable low-voltage DC supply.
4. Double-check all connections before powering the system.

## 5. Uploading the Code

1. Open the Arduino IDE.
2. Open the ESP32 project source code.
3. Select the appropriate ESP32 board.
4. Select the correct communication port.
5. Check the Wi-Fi configuration in the code.
6. Verify and upload the code to the ESP32.

## 6. Testing the System

After uploading:

- Check the OLED display.
- Observe the soil moisture readings.
- Check temperature and humidity readings.
- Test the LED indicators.
- Check the web dashboard.
- Verify that the pump control operates correctly.

## 7. Important Notes

- Check sensor connections before powering the system.
- Use an appropriate power supply for the pump.
- Do not power the pump directly from an ESP32 GPIO pin.
- Keep water away from the ESP32 and other electronic components.

**Project by MRH Innovation**
