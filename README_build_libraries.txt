
Build Problems
==============
Current new toolhain and library have build errors.
- toolchain g++ 15.2 and
- library ESP32_Multitasking_Network_Suite

Verified succesful PIOARDUINO build process with
- "esp32dev" board
- using g++ v14.2
- using following libraries

PACKAGES:
 - contrib-piohome @ 3.4.4
 - framework-arduinoespressif32 @ 3.3.5
 - framework-arduinoespressif32-libs @ 5.5.0+sha.9bb7aa84fe
 - tool-esptoolpy @ 5.1.0
 - tool-mklittlefs @ 3.2.0
 - toolchain-xtensa-esp-elf @ 14.2.0+20251107

Dependency Graph
|-- SPI @ 3.3.5
|-- Wire @ 3.3.5
|-- LightweightSTL @ 1.0.15+sha.d33c94a
|-- ESP32_Multitasking_Network_Suite @ 1.0.6+sha.4903f98
|-- ThreadSafePing @ 1.0.8+sha.8c322dd
|-- PicoMQTT @ 1.3.0+sha.8518da5
|-- MQTT @ 2.5.3
|-- sMQTTBroker @ 0.1.9+sha.582481b
|-- LittleFS @ 3.3.5
|-- ThreadSafeFS @ 1.1.0
|-- WiFi @ 3.3.5
